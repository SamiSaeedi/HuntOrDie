#include "HuntOrDieSessionSubsystem.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HuntOrDie.h"
#include "Kismet/GameplayStatics.h"
#include "OnlineSubsystem.h"
#include "Online/OnlineSessionNames.h"
#include "SocketSubsystem.h"
#include "Sockets.h"
#include "TimerManager.h"
#include "IPAddress.h"

namespace
{
	const FName SETTING_ROOM_NAME(TEXT("HUNTORDIE_ROOM_NAME"));
	const FName SETTING_HOST_IP(TEXT("HUNTORDIE_HOST_IP"));
}

void UHuntOrDieSessionSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	if (IOnlineSessionPtr Sessions = GetSessionInterface())
	{
		CreateSessionCompleteHandle = Sessions->AddOnCreateSessionCompleteDelegate_Handle(
			FOnCreateSessionCompleteDelegate::CreateUObject(this, &UHuntOrDieSessionSubsystem::OnCreateSessionComplete));
		DestroySessionCompleteHandle = Sessions->AddOnDestroySessionCompleteDelegate_Handle(
			FOnDestroySessionCompleteDelegate::CreateUObject(this, &UHuntOrDieSessionSubsystem::OnDestroySessionComplete));
		FindSessionsCompleteHandle = Sessions->AddOnFindSessionsCompleteDelegate_Handle(
			FOnFindSessionsCompleteDelegate::CreateUObject(this, &UHuntOrDieSessionSubsystem::OnFindSessionsComplete));
		JoinSessionCompleteHandle = Sessions->AddOnJoinSessionCompleteDelegate_Handle(
			FOnJoinSessionCompleteDelegate::CreateUObject(this, &UHuntOrDieSessionSubsystem::OnJoinSessionComplete));
	}

	if (GEngine != nullptr)
	{
		NetworkFailureHandle = GEngine->OnNetworkFailure().AddUObject(this, &UHuntOrDieSessionSubsystem::HandleNetworkFailure);
	}
}

void UHuntOrDieSessionSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(DirectConnectTimeoutHandle);
	}
	if (GEngine != nullptr && NetworkFailureHandle.IsValid())
	{
		GEngine->OnNetworkFailure().Remove(NetworkFailureHandle);
		NetworkFailureHandle.Reset();
	}

	if (IOnlineSessionPtr Sessions = GetSessionInterface())
	{
		Sessions->ClearOnCreateSessionCompleteDelegate_Handle(CreateSessionCompleteHandle);
		Sessions->ClearOnDestroySessionCompleteDelegate_Handle(DestroySessionCompleteHandle);
		Sessions->ClearOnFindSessionsCompleteDelegate_Handle(FindSessionsCompleteHandle);
		Sessions->ClearOnJoinSessionCompleteDelegate_Handle(JoinSessionCompleteHandle);
	}

	Super::Deinitialize();
}

IOnlineSessionPtr UHuntOrDieSessionSubsystem::GetSessionInterface() const
{
	if (IOnlineSubsystem* OSS = IOnlineSubsystem::Get())
	{
		return OSS->GetSessionInterface();
	}
	return nullptr;
}

void UHuntOrDieSessionSubsystem::HostLanSession(const FString& RoomName, int32 MaxPlayers)
{
	PendingRoomName = RoomName.TrimStartAndEnd().IsEmpty() ? TEXT("HuntOrDie Room") : RoomName.TrimStartAndEnd();
	PendingMaxPlayers = FMath::Clamp(MaxPlayers, 2, 6);
	ConfiguredMaxPlayers = PendingMaxPlayers;
	bHasHostActivatedLobby = false;
	bIsLocalHost = false;

	IOnlineSessionPtr Sessions = GetSessionInterface();
	if (!Sessions.IsValid())
	{
		bIsLocalHost = true;
		bHasHostActivatedLobby = true;
		UE_LOG(LogHuntOrDie, Warning, TEXT("[HOD-TRACE] [%s] HostLanSession: OnlineSubsystemNull unavailable! Opening Menu?listen?hod_lobby=1 directly."),
			*GetWorldTraceTag());
		OnLanStatusChanged.Broadcast(TEXT("OnlineSubsystemNull unavailable — opening Listen Server lobby..."));
		UGameplayStatics::OpenLevel(GetWorld(), FName(TEXT("/Game/FirstPerson/Maps/Menu")), true, TEXT("listen?hod_lobby=1"));
		return;
	}

	if (bAwaitingFindSessionsComplete)
	{
		bAwaitingFindSessionsComplete = false;
		Sessions->CancelFindSessions();
	}

	if (Sessions->GetNamedSession(NAME_GameSession) != nullptr)
	{
		bPendingCreateAfterDestroy = true;
		OnLanStatusChanged.Broadcast(TEXT("Cleaning up previous session..."));
		Sessions->DestroySession(NAME_GameSession);
		return;
	}

	InternalCreateSession();
}

void UHuntOrDieSessionSubsystem::InternalCreateSession()
{
	IOnlineSessionPtr Sessions = GetSessionInterface();
	if (!Sessions.IsValid())
	{
		return;
	}

	FOnlineSessionSettings Settings;
	Settings.NumPublicConnections = PendingMaxPlayers;
	Settings.NumPrivateConnections = 0;
	Settings.bIsLANMatch = true;
	Settings.bUsesPresence = false;
	Settings.bShouldAdvertise = true;
	Settings.bAllowJoinInProgress = true;
	Settings.bAllowJoinViaPresence = false;
	Settings.bIsDedicated = false;
	Settings.Set(SETTING_ROOM_NAME, PendingRoomName, EOnlineDataAdvertisementType::ViaOnlineServiceAndPing);
	Settings.Set(SETTING_HOST_IP, GetLocalIPAddress(), EOnlineDataAdvertisementType::ViaOnlineServiceAndPing);

	OnLanStatusChanged.Broadcast(FString::Printf(TEXT("Creating LAN room '%s' (%d players)..."), *PendingRoomName, PendingMaxPlayers));
	UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] [%s] CreateSession Start: Room='%s', MaxPlayers=%d, bIsLANMatch=true, LocalIP=%s"),
		*GetWorldTraceTag(), *PendingRoomName, PendingMaxPlayers, *GetLocalIPAddress());

	bAwaitingCreateSessionComplete = true;
	const ULocalPlayer* LocalPlayer = GetGameInstance() ? GetGameInstance()->GetFirstGamePlayer() : nullptr;
	if (LocalPlayer != nullptr && LocalPlayer->GetPreferredUniqueNetId().IsValid())
	{
		Sessions->CreateSession(*LocalPlayer->GetPreferredUniqueNetId(), NAME_GameSession, Settings);
	}
	else
	{
		Sessions->CreateSession(0, NAME_GameSession, Settings);
	}
}

void UHuntOrDieSessionSubsystem::OnDestroySessionComplete(FName SessionName, bool bWasSuccessful)
{
	if (bPendingCreateAfterDestroy)
	{
		bPendingCreateAfterDestroy = false;
		InternalCreateSession();
	}
}

void UHuntOrDieSessionSubsystem::OnCreateSessionComplete(FName SessionName, bool bWasSuccessful)
{
	if (!bAwaitingCreateSessionComplete)
	{
		return;
	}
	bAwaitingCreateSessionComplete = false;

	if (!bWasSuccessful)
	{
		bIsLocalHost = false;
		bHasHostActivatedLobby = false;
		OnLanStatusChanged.Broadcast(TEXT("Failed to create LAN session."));
		UE_LOG(LogHuntOrDie, Error, TEXT("[HOD-TRACE] [%s] CreateSession FAILED: Session='%s', Room='%s'"),
			*GetWorldTraceTag(), *SessionName.ToString(), *PendingRoomName);
		return;
	}

	bIsLocalHost = true;
	bHasHostActivatedLobby = true;
	UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] [%s] CreateSession SUCCESS: Session='%s', Room='%s', LocalIP=%s -> Opening Menu?listen?hod_lobby=1 lobby"),
		*GetWorldTraceTag(), *SessionName.ToString(), *PendingRoomName, *GetLocalIPAddress());
	OnLanStatusChanged.Broadcast(TEXT("LAN Lobby ready! Waiting for players..."));

	if (UWorld* World = GetWorld())
	{
		if (World->GetNetMode() == NM_Standalone)
		{
			UGameplayStatics::OpenLevel(World, FName(TEXT("/Game/FirstPerson/Maps/Menu")), true, TEXT("listen?hod_lobby=1"));
		}
		else
		{
			World->ServerTravel(TEXT("/Game/FirstPerson/Maps/Menu?listen?hod_lobby=1"));
		}
	}
}

void UHuntOrDieSessionSubsystem::FindLanSessions()
{
	if (bIsLocalHost || bHasHostActivatedLobby)
	{
		return;
	}

	IOnlineSessionPtr Sessions = GetSessionInterface();
	if (!Sessions.IsValid())
	{
		OnLanStatusChanged.Broadcast(TEXT("OnlineSubsystemNull unavailable."));
		return;
	}

	if (bAwaitingFindSessionsComplete)
	{
		return;
	}

	SessionSearch = MakeShared<FOnlineSessionSearch>();
	SessionSearch->bIsLanQuery = true;
	SessionSearch->MaxSearchResults = 20;
	SessionSearch->TimeoutInSeconds = 5.0f;

	bAwaitingFindSessionsComplete = true;
	UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] [%s] FindSessions Start (bIsLanQuery=true)"), *GetWorldTraceTag());
	OnLanStatusChanged.Broadcast(TEXT("Searching for LAN rooms..."));

	const ULocalPlayer* LocalPlayer = GetGameInstance() ? GetGameInstance()->GetFirstGamePlayer() : nullptr;
	if (LocalPlayer != nullptr && LocalPlayer->GetPreferredUniqueNetId().IsValid())
	{
		Sessions->FindSessions(*LocalPlayer->GetPreferredUniqueNetId(), SessionSearch.ToSharedRef());
	}
	else
	{
		Sessions->FindSessions(0, SessionSearch.ToSharedRef());
	}
}

void UHuntOrDieSessionSubsystem::OnFindSessionsComplete(bool bWasSuccessful)
{
	if (!bAwaitingFindSessionsComplete)
	{
		return;
	}
	bAwaitingFindSessionsComplete = false;

	LastFoundSessions.Reset();
	IOnlineSessionPtr Sessions = GetSessionInterface();

	if (bWasSuccessful && SessionSearch.IsValid())
	{
		for (int32 i = 0; i < SessionSearch->SearchResults.Num(); ++i)
		{
			const FOnlineSessionSearchResult& Result = SessionSearch->SearchResults[i];
			if (!Result.IsValid())
			{
				continue;
			}

			FHuntOrDieLanSessionInfo Info;
			Info.SessionIndex = i;

			if (!Result.Session.SessionSettings.Get(SETTING_ROOM_NAME, Info.RoomName) || Info.RoomName.IsEmpty())
			{
				Info.RoomName = Result.Session.OwningUserName.IsEmpty() ? TEXT("LAN Room") : Result.Session.OwningUserName;
			}

			if (!Result.Session.SessionSettings.Get(SETTING_HOST_IP, Info.HostIP) || Info.HostIP.IsEmpty())
			{
				FString ConnectStr;
				if (Sessions.IsValid() && Sessions->GetResolvedConnectString(Result, NAME_GamePort, ConnectStr))
				{
					FString Left, Right;
					Info.HostIP = ConnectStr.Split(TEXT(":"), &Left, &Right) ? Left : ConnectStr;
				}
			}

			Info.MaxPlayers = Result.Session.SessionSettings.NumPublicConnections;
			Info.CurrentPlayers = FMath::Max(1, Info.MaxPlayers - Result.Session.NumOpenPublicConnections);
			LastFoundSessions.Add(Info);
		}
	}

	UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] FindSessions Complete: bWasSuccessful=%s, Found=%d"),
		bWasSuccessful ? TEXT("true") : TEXT("false"), LastFoundSessions.Num());
	for (const FHuntOrDieLanSessionInfo& Info : LastFoundSessions)
	{
		UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE]   Found Session[%d]: Room='%s', HostIP='%s', Players=%d/%d"),
			Info.SessionIndex, *Info.RoomName, *Info.HostIP, Info.CurrentPlayers, Info.MaxPlayers);
	}

	OnLanStatusChanged.Broadcast(FString::Printf(TEXT("Found %d LAN room(s)."), LastFoundSessions.Num()));
	OnLanSessionsFound.Broadcast(LastFoundSessions);
}

void UHuntOrDieSessionSubsystem::JoinLanSession(int32 SessionIndex)
{
	IOnlineSessionPtr Sessions = GetSessionInterface();
	if (!Sessions.IsValid() || !SessionSearch.IsValid() || !SessionSearch->SearchResults.IsValidIndex(SessionIndex))
	{
		UE_LOG(LogHuntOrDie, Warning, TEXT("[HOD-TRACE] JoinLanSession FAILED: invalid index %d"), SessionIndex);
		OnLanStatusChanged.Broadcast(TEXT("Invalid LAN session selected."));
		return;
	}

	UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] [%s] JoinLanSession Start: Index=%d"), *GetWorldTraceTag(), SessionIndex);

	bAwaitingJoinSessionComplete = true;
	OnLanStatusChanged.Broadcast(TEXT("Joining LAN room..."));
	const ULocalPlayer* LocalPlayer = GetGameInstance() ? GetGameInstance()->GetFirstGamePlayer() : nullptr;
	if (LocalPlayer != nullptr && LocalPlayer->GetPreferredUniqueNetId().IsValid())
	{
		Sessions->JoinSession(*LocalPlayer->GetPreferredUniqueNetId(), NAME_GameSession, SessionSearch->SearchResults[SessionIndex]);
	}
	else
	{
		Sessions->JoinSession(0, NAME_GameSession, SessionSearch->SearchResults[SessionIndex]);
	}
}

void UHuntOrDieSessionSubsystem::OnJoinSessionComplete(FName SessionName, EOnJoinSessionCompleteResult::Type Result)
{
	if (!bAwaitingJoinSessionComplete)
	{
		return;
	}
	bAwaitingJoinSessionComplete = false;

	if (Result != EOnJoinSessionCompleteResult::Success)
	{
		UE_LOG(LogHuntOrDie, Error, TEXT("[HOD-TRACE] [%s] JoinSession FAILED: Result=%d"), *GetWorldTraceTag(), static_cast<int32>(Result));
		OnLanStatusChanged.Broadcast(TEXT("Failed to join LAN session."));
		return;
	}

	IOnlineSessionPtr Sessions = GetSessionInterface();
	APlayerController* PC = GetGameInstance() ? GetGameInstance()->GetFirstLocalPlayerController() : nullptr;
	FString ConnectString;
	if (Sessions.IsValid() && PC != nullptr && Sessions->GetResolvedConnectString(SessionName, ConnectString))
	{
		UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] [%s] JoinSession SUCCESS: ClientTravel -> %s"), *GetWorldTraceTag(), *ConnectString);
		OnLanStatusChanged.Broadcast(FString::Printf(TEXT("Connecting to %s..."), *ConnectString));
		PC->ClientTravel(ConnectString, TRAVEL_Absolute);
	}
	else
	{
		UE_LOG(LogHuntOrDie, Error, TEXT("[HOD-TRACE] [%s] JoinSession FAILED: Could not resolve ConnectString."), *GetWorldTraceTag());
	}
}

bool UHuntOrDieSessionSubsystem::IsValidIPv4WithOptionalPort(const FString& InAddress, FString& OutNormalizedAddress)
{
	FString Trimmed = InAddress;
	Trimmed.ReplaceInline(TEXT("\r"), TEXT(""));
	Trimmed.ReplaceInline(TEXT("\n"), TEXT(""));
	Trimmed.ReplaceInline(TEXT("\t"), TEXT(""));
	Trimmed.ReplaceInline(TEXT(" "), TEXT(""));
	Trimmed = Trimmed.TrimStartAndEnd();
	if (Trimmed.IsEmpty())
	{
		return false;
	}

	FString HostPart = Trimmed;
	FString PortPart = TEXT("7777");
	if (Trimmed.Contains(TEXT(":")))
	{
		if (!Trimmed.Split(TEXT(":"), &HostPart, &PortPart) || PortPart.IsEmpty() || PortPart.Contains(TEXT(":")))
		{
			return false;
		}
		for (TCHAR Ch : PortPart)
		{
			if (!FChar::IsDigit(Ch))
			{
				return false;
			}
		}
		const int32 PortNum = FCString::Atoi(*PortPart);
		if (PortNum < 1 || PortNum > 65535)
		{
			return false;
		}
	}

	TArray<FString> Octets;
	HostPart.ParseIntoArray(Octets, TEXT("."), false);
	if (Octets.Num() != 4)
	{
		return false;
	}

	for (const FString& Octet : Octets)
	{
		if (Octet.IsEmpty() || Octet.Len() > 3)
		{
			return false;
		}
		for (TCHAR Ch : Octet)
		{
			if (!FChar::IsDigit(Ch))
			{
				return false;
			}
		}
		const int32 Val = FCString::Atoi(*Octet);
		if (Val < 0 || Val > 255)
		{
			return false;
		}
	}

	OutNormalizedAddress = FString::Printf(TEXT("%s:%s"), *HostPart, *PortPart);
	return true;
}

void UHuntOrDieSessionSubsystem::JoinByDirectIP(const FString& IPAddress)
{
	FString NormalizedIP;
	if (!IsValidIPv4WithOptionalPort(IPAddress, NormalizedIP))
	{
		UE_LOG(LogHuntOrDie, Warning, TEXT("[HOD-TRACE] [%s] JoinByDirectIP REJECTED: Invalid IP '%s'"),
			*GetWorldTraceTag(), *IPAddress);
		OnLanStatusChanged.Broadcast(TEXT("Invalid IP address!"));
		return;
	}

	PendingDirectIP = NormalizedIP;
	if (APlayerController* PC = GetGameInstance() ? GetGameInstance()->GetFirstLocalPlayerController() : nullptr)
	{
		UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] [%s] JoinByDirectIP: Valid IP (%s) -> ClientTravel"),
			*GetWorldTraceTag(), *NormalizedIP);
		OnLanStatusChanged.Broadcast(FString::Printf(TEXT("Valid IP (%s) — connecting to lobby countdown..."), *NormalizedIP));

		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().ClearTimer(DirectConnectTimeoutHandle);
			World->GetTimerManager().SetTimer(
				DirectConnectTimeoutHandle,
				this,
				&UHuntOrDieSessionSubsystem::HandleDirectConnectTimeout,
				5.0f,
				false
			);
		}

		PC->ClientTravel(NormalizedIP, TRAVEL_Absolute);
	}
}

void UHuntOrDieSessionSubsystem::HandleNetworkFailure(UWorld* World, UNetDriver* NetDriver, ENetworkFailure::Type FailureType, const FString& ErrorString)
{
	if (World == nullptr || World != GetWorld())
	{
		return;
	}

	World->GetTimerManager().ClearTimer(DirectConnectTimeoutHandle);
	UE_LOG(LogHuntOrDie, Error, TEXT("[HOD-TRACE] [%s] Connection FAILED (%s): %s"),
		*GetWorldTraceTag(), ENetworkFailure::ToString(FailureType), *ErrorString);
	OnLanStatusChanged.Broadcast(FString::Printf(
		TEXT("Connection failed (%s): %s"), ENetworkFailure::ToString(FailureType), *ErrorString));
}

void UHuntOrDieSessionSubsystem::HandleDirectConnectTimeout()
{
	if (bIsLocalHost || bHasHostActivatedLobby)
	{
		return;
	}

	if (const UWorld* World = GetWorld())
	{
		if (World->GetNetMode() != NM_Standalone)
		{
			return;
		}
	}

	UE_LOG(LogHuntOrDie, Error, TEXT("[HOD-TRACE] [%s] JoinByDirectIP TIMEOUT: Host not found at %s"),
		*GetWorldTraceTag(), *PendingDirectIP);
	OnLanStatusChanged.Broadcast(TEXT("Host not found or connection failed."));
}

FString UHuntOrDieSessionSubsystem::GetWorldTraceTag() const
{
	if (const UWorld* World = GetWorld())
	{
		return FString::Printf(TEXT("World=%s Port=%d"), *World->GetName(), World->URL.Port);
	}
	return TEXT("World=None Port=0");
}

FString UHuntOrDieSessionSubsystem::SanitizeAlphanumericTeamName(const FString& RawInput)
{
	FString Result;
	for (TCHAR Ch : RawInput)
	{
		if ((Ch >= TEXT('A') && Ch <= TEXT('Z')) ||
			(Ch >= TEXT('a') && Ch <= TEXT('z')) ||
			(Ch >= TEXT('0') && Ch <= TEXT('9')))
		{
			Result.AppendChar(Ch);
		}
	}
	return Result;
}

void UHuntOrDieSessionSubsystem::SetLocalPlayerTeamName(const FString& InTeamName)
{
	const FString Clean = SanitizeAlphanumericTeamName(InTeamName);
	LocalPlayerTeamName = Clean.IsEmpty() ? TEXT("Team1") : Clean;
}

void UHuntOrDieSessionSubsystem::CancelAndLeaveLobby()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(DirectConnectTimeoutHandle);
	}

	bAwaitingCreateSessionComplete = false;
	bAwaitingFindSessionsComplete = false;
	bAwaitingJoinSessionComplete = false;
	bIsLocalHost = false;
	bHasHostActivatedLobby = false;

	if (IOnlineSessionPtr Sessions = GetSessionInterface())
	{
		if (Sessions->GetNamedSession(NAME_GameSession) != nullptr)
		{
			Sessions->DestroySession(NAME_GameSession);
		}
	}

	UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] [%s] CancelAndLeaveLobby -> returning to standalone Menu"), *GetWorldTraceTag());
	if (UWorld* World = GetWorld())
	{
		if (World->GetNetMode() != NM_Standalone)
		{
			UGameplayStatics::OpenLevel(World, FName(TEXT("/Game/FirstPerson/Maps/Menu")), true);
		}
	}
}

FString UHuntOrDieSessionSubsystem::GetLocalIPAddress() const
{
	ISocketSubsystem* SocketSub = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
	if (SocketSub == nullptr)
	{
		return TEXT("127.0.0.1");
	}

	auto IsUsableLANIPv4 = [](const FString& IP) -> bool
	{
		return !IP.IsEmpty()
			&& !IP.Contains(TEXT(":"))
			&& !IP.StartsWith(TEXT("127."))
			&& !IP.StartsWith(TEXT("169.254."))
			&& IP != TEXT("0.0.0.0");
	};

	TArray<TSharedPtr<FInternetAddr>> AdapterAddresses;
	if (SocketSub->GetLocalAdapterAddresses(AdapterAddresses))
	{
		for (int32 i = 0; i < AdapterAddresses.Num(); ++i)
		{
			if (AdapterAddresses[i].IsValid() && AdapterAddresses[i]->IsValid())
			{
				const FString IPStr = AdapterAddresses[i]->ToString(false);
				if (!IPStr.Contains(TEXT(":")))
				{
					UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] Detected Local IPv4 Adapter[%d]: %s"), i, *IPStr);
				}
			}
		}
	}

	// Query OS routing table via an unconnected-data UDP connect() to find the primary active outbound IPv4 adapter
	if (FSocket* ProbeSocket = SocketSub->CreateSocket(NAME_DGram, TEXT("LocalIPProbe"), false))
	{
		TSharedRef<FInternetAddr> RemoteAddr = SocketSub->CreateInternetAddr();
		bool bValidRemote = false;
		RemoteAddr->SetIp(TEXT("8.8.8.8"), bValidRemote);
		RemoteAddr->SetPort(53);

		if (bValidRemote && ProbeSocket->Connect(*RemoteAddr))
		{
			TSharedRef<FInternetAddr> BoundAddr = SocketSub->CreateInternetAddr();
			ProbeSocket->GetAddress(*BoundAddr);
			const FString RoutedIP = BoundAddr->ToString(false);
			if (IsUsableLANIPv4(RoutedIP))
			{
				SocketSub->DestroySocket(ProbeSocket);
				UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] Selected Primary Outbound IP (OS Route): %s"), *RoutedIP);
				return RoutedIP;
			}
		}
		SocketSub->DestroySocket(ProbeSocket);
	}

	for (const TSharedPtr<FInternetAddr>& Addr : AdapterAddresses)
	{
		if (Addr.IsValid() && Addr->IsValid())
		{
			const FString IPStr = Addr->ToString(false);
			if (IsUsableLANIPv4(IPStr))
			{
				UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] Selected Primary IP (Adapter Fallback): %s"), *IPStr);
				return IPStr;
			}
		}
	}

	bool bCanBindAll = false;
	const TSharedRef<FInternetAddr> LocalAddr = SocketSub->GetLocalHostAddr(*GLog, bCanBindAll);
	const FString HostAddrStr = LocalAddr->ToString(false);
	UE_LOG(LogHuntOrDie, Log, TEXT("[HOD-TRACE] Selected Primary IP (GetLocalHostAddr Fallback): %s"), *HostAddrStr);
	return IsUsableLANIPv4(HostAddrStr) ? HostAddrStr : TEXT("127.0.0.1");
}
