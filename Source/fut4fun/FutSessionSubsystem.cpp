#include "FutSessionSubsystem.h"
#include "FutPlayerController.h"
#include "Gameplay/FutMatch.h"
#include "Net/FutTunnel.h"
#include "Engine/Engine.h"
#include "Engine/PendingNetGame.h"
#include "Engine/World.h"
#include "GeneralProjectSettings.h"
#include "TimerManager.h"
#include "Misc/CommandLine.h"
#include "Kismet/GameplayStatics.h"
#include "Interfaces/IPv4/IPv4Address.h"
#include "SocketSubsystem.h"
#include "IPAddress.h"
#if FUT_WEB
static const TCHAR* const WebRoomsUnavailable = TEXT("Salas online ainda não funcionam no navegador. Use a versão para Windows.");
#else
#include "WebSocketNetDriver.h"
#endif

void UFutSessionSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    P1.DisplayName = TEXT("P1");
    P2.DisplayName = TEXT("P2");
    P2.Seat = P2.Team = P2.RosterIndex = 1;
    Career.BestTimes.SetNum(int32(EFutChallenge::Count));
    Tunnel = MakeShared<FFutTunnel>();
    GEngine->OnNetworkFailure().AddUObject(this, &ThisClass::NetworkFailure);
}
void UFutSessionSubsystem::Deinitialize()
{
    StopWatchingJoin();
    if (Tunnel) Tunnel->Stop();
    Tunnel.Reset();
    if (GEngine) GEngine->OnNetworkFailure().RemoveAll(this);
    Super::Deinitialize();
}
void UFutSessionSubsystem::NetworkFailure(UWorld* World, UNetDriver* Driver, ENetworkFailure::Type Kind, const FString& Reason)
{
    // While a guest is still connecting the engine reports failures without a world, so match the pending driver too.
    const FWorldContext* Context = GetGameInstance()->GetWorldContext();
    const bool bJoining = Context && Context->PendingNetGame && Context->PendingNetGame->NetDriver == Driver;
    if ((World != GetWorld() && !bJoining) || Settings.Mode != EFutMode::Client) return;
    StopWatchingJoin();
    if (Tunnel) Tunnel->Stop();
    TunnelStatus.Reset();
    bPlaying = false;
    Players.Reset();
    Settings.Mode = EFutMode::Training;
    OnInterrupted.Broadcast();
    // Explain the disconnect in plain words; the engine's reason is only useful as a detail.
    FString Message = HostFarewell;
    const bool bOutdated = Kind == ENetworkFailure::OutdatedClient || Kind == ENetworkFailure::OutdatedServer;
    if (Message.IsEmpty())
    {
        switch (Kind)
        {
        case ENetworkFailure::ConnectionLost:
        case ENetworkFailure::ConnectionTimeout:
            Message = TEXT("A conexão com a sala caiu. O anfitrião pode ter saído ou a internet oscilou.");
            break;
        case ENetworkFailure::PendingConnectionFailure:
            Message = TEXT("Não foi possível entrar na sala. Confira o convite e se o anfitrião ainda está nela.");
            break;
        case ENetworkFailure::OutdatedClient:
        case ENetworkFailure::OutdatedServer:
            Message = FString::Printf(TEXT("O anfitrião usa outra versão do jogo (a sua é v%s). Atualizem os dois para a mesma versão."),
                *GetDefault<UGeneralProjectSettings>()->ProjectVersion);
            break;
        default:
            Message = TEXT("A sala foi encerrada.");
            break;
        }
        if (!Reason.IsEmpty() && !bOutdated) Message += TEXT(" (") + Reason + TEXT(")");
    }
    HostFarewell.Reset();
    Fail(Message);
}
void UFutSessionSubsystem::Notify(const FString& Message)
{
    Notice = Message;
    NoticeTime = FPlatformTime::Seconds();
}
void UFutSessionSubsystem::Fail(const FString& Reason)
{
    LastError = Reason;
    OnRoomFailed.Broadcast(Reason);
}
void UFutSessionSubsystem::SetTunnelStatus(const FString& Status)
{
    TunnelStatus = Status;
    OnRoomChanged.Broadcast();
}
int32 UFutSessionSubsystem::GetGamePort()
{
    int32 Port = 7777;
    FParse::Value(FCommandLine::Get(), TEXT("FutPort="), Port);
    return Port;
}
void UFutSessionSubsystem::Host()
{
    if (bPlaying || GetWorld()->GetNetMode() != NM_Standalone) return;
#if FUT_WEB
    Fail(WebRoomsUnavailable);
#else
    GetMutableDefault<UWebSocketNetDriver>()->WebSocketPort = GetGamePort();
    FURL URL;
    URL.Port = GetGamePort();
    if (!GetWorld()->Listen(URL)) return Fail(FString::Printf(TEXT("Não foi possível abrir a sala na porta %d."), GetGamePort()));
    auto* Sockets = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
    FString HostIP;
    TArray<TSharedPtr<FInternetAddr>> Adapters;
    if (Sockets && Sockets->GetLocalAdapterAddresses(Adapters))
    {
        auto IsPrivateLan = [](uint32 RawIP) -> bool
        {
            const uint8 A = (RawIP >> 24) & 0xff, B = (RawIP >> 16) & 0xff;
            return (A == 192 && B == 168) || A == 10 || (A == 172 && B >= 16 && B <= 31);
        };
        for (const auto& Addr : Adapters)
        {
            uint32 Raw = 0;
            Addr->GetIp(Raw);
            const uint8 A = (Raw >> 24) & 0xff;
            if (A == 127 || A == 169 || Raw == 0) continue;
            if (IsPrivateLan(Raw)) { HostIP = Addr->ToString(false); break; }
            if (HostIP.IsEmpty()) HostIP = Addr->ToString(false);
        }
    }
    if (HostIP.IsEmpty())
    {
        bool bBindAll = false;
        HostIP = Sockets->GetLocalHostAddr(*GLog, bBindAll)->ToString(false);
    }
    RoomToken = FGuid::NewGuid().ToString(EGuidFormats::Digits);
    LanInvite = FString::Printf(TEXT("%s:%d#%s"), *HostIP, GetGamePort(), *RoomToken);
    Invite.Reset();
    Settings.Mode = EFutMode::Host;
    LocalSeat = P1.Seat = 0;
    Players = {P1};
    LastError.Reset();
    // -FutNoTunnel keeps a room on the local network only (automated tests, offline play).
    if (FParse::Param(FCommandLine::Get(), TEXT("FutNoTunnel")))
    {
        Invite = LanInvite;
        TunnelStatus = TEXT("Só rede local");
        SyncRoom();
        return;
    }
    TunnelStatus = TEXT("Preparando convite online…");
    SyncRoom();

    TWeakObjectPtr<UFutSessionSubsystem> Weak(this);
    Tunnel->StartHost(GetGamePort(),
        [Weak](const FString& Status) { if (Weak.IsValid()) Weak->SetTunnelStatus(Status); },
        [Weak](const FString& Hostname)
        {
            if (!Weak.IsValid() || Weak->Settings.Mode != EFutMode::Host) return;
            Weak->Invite = Hostname + TEXT("#") + Weak->RoomToken;
            Weak->SetTunnelStatus(TEXT("Convite online pronto"));
        },
        [Weak](const FString& Error)
        {
            if (!Weak.IsValid() || Weak->Settings.Mode != EFutMode::Host) return;
            Weak->Invite = Weak->LanInvite;
            Weak->TunnelStatus = TEXT("Só rede local: ") + Error;
            Weak->OnRoomChanged.Broadcast();
        });
#endif
}
void UFutSessionSubsystem::Travel(const FString& Address, int32 Port, const FString& Token)
{
#if !FUT_WEB
    // WebSocketNetDriver connects to its configured WebSocketPort, not to the URL's port.
    GetMutableDefault<UWebSocketNetDriver>()->WebSocketPort = Port;
#endif
    GetWorld()->GetFirstPlayerController()->ClientTravel(FString::Printf(TEXT("%s:%d?Invite=%s"), *Address, Port, *Token), TRAVEL_Absolute);
    WatchJoin();
}
void UFutSessionSubsystem::WatchJoin()
{
    // The WebSocket driver does not report a refused or dropped socket, and cloudflared opens its local
    // port even when the room is gone. Joining takes a few seconds, so silence this long means it failed.
    constexpr float JoinTimeout = 30.f;
    StopWatchingJoin();
    JoinWatch = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this](float)
    {
        JoinWatch.Reset();
        if (Settings.Mode != EFutMode::Client || !Players.IsEmpty()) return false;
        FinishLeave();
        Fail(FString::Printf(TEXT("A sala não respondeu. Confira se o anfitrião ainda está nela e se vocês usam a mesma versão do jogo (a sua é v%s)."),
            *GetDefault<UGeneralProjectSettings>()->ProjectVersion));
        return false;
    }), JoinTimeout);
}
void UFutSessionSubsystem::StopWatchingJoin()
{
    if (!JoinWatch.IsValid()) return;
    FTSTicker::GetCoreTicker().RemoveTicker(JoinWatch);
    JoinWatch.Reset();
}
void UFutSessionSubsystem::Join(const FString& Code)
{
    if (bPlaying || GetWorld()->GetNetMode() != NM_Standalone) return;
#if FUT_WEB
    Fail(WebRoomsUnavailable);
#else
    FString Endpoint, Token, Address, Port;
    FGuid Guid;
    if (!Code.TrimStartAndEnd().Split(TEXT("#"), &Endpoint, &Token) || !FGuid::ParseExact(Token.TrimStartAndEnd(), EGuidFormats::Digits, Guid))
        return Fail(TEXT("Convite inválido. Cole o convite inteiro, com o # e o código."));
    Token = Guid.ToString(EGuidFormats::Digits);

    const FString Hostname = FFutTunnel::NormalizeHostname(Endpoint);
    FIPv4Address IP;
    const bool bLan = Hostname.IsEmpty() && Endpoint.Split(TEXT(":"), &Address, &Port) && Port.IsNumeric()
        && FIPv4Address::Parse(Address, IP) && IP.ToString() == Address;
    if (Hostname.IsEmpty() && !bLan)
        return Fail(TEXT("Convite inválido. Use o convite copiado na sala (algo.trycloudflare.com#código)."));

    LastError.Reset();
    Settings.Mode = EFutMode::Client;
    Invite = Code.TrimStartAndEnd();
    RoomToken = Token;
    Players.Reset();
    if (bLan)
    {
        TunnelStatus.Reset();
        return Travel(Address, FCString::Atoi(*Port), Token);
    }

    TunnelStatus = TEXT("Preparando conexão…");
    OnRoomChanged.Broadcast();
    TWeakObjectPtr<UFutSessionSubsystem> Weak(this);
    Tunnel->StartClient(Hostname,
        [Weak](const FString& Status) { if (Weak.IsValid()) Weak->SetTunnelStatus(Status); },
        [Weak, Token](int32 LocalPort)
        {
            if (!Weak.IsValid() || Weak->Settings.Mode != EFutMode::Client) return;
            Weak->TunnelStatus = TEXT("Entrando na sala…");
            Weak->OnRoomChanged.Broadcast();
            Weak->Travel(TEXT("127.0.0.1"), LocalPort, Token);
        },
        [Weak](const FString& Error)
        {
            if (!Weak.IsValid() || Weak->Settings.Mode != EFutMode::Client) return;
            Weak->TunnelStatus.Reset();
            Weak->Settings.Mode = EFutMode::Training;
            Weak->Invite.Reset();
            Weak->OnRoomChanged.Broadcast();
            Weak->Fail(Error);
        });
#endif
}
void UFutSessionSubsystem::UpdateProfile()
{
    if (auto* PC = Cast<AFutPlayerController>(GetWorld()->GetFirstPlayerController()))
        PC->ServerProfile(P1);
}
void UFutSessionSubsystem::SyncRoom()
{
    if (GetWorld()->GetNetMode() == NM_Client) return;
    for (auto It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
        if (auto* PC = Cast<AFutPlayerController>(It->Get()); PC && !PC->IsLocalController())
            PC->ClientRoom(Settings, Players, PC->Seat, bPlaying);
    OnRoomChanged.Broadcast();
}
void UFutSessionSubsystem::StartMatch(EFutMode Mode)
{
    if (bPlaying || GetWorld()->GetNetMode() == NM_Client || Mode == EFutMode::Client) return;
    if (Mode == EFutMode::Host)
    {
        if (Players.Num() < 2 || !Players.ContainsByPredicate([](const auto& P){ return P.Team == 0; })
            || !Players.ContainsByPredicate([](const auto& P){ return P.Team == 1; }))
            return Fail(TEXT("Um jogador por equipe é necessário."));
    }
    else
    {
        if (GetWorld()->GetNetMode() != NM_Standalone) return;
        P1.Team = P1.Seat = 0;
        P2.Team = P2.Seat = 1;
        Players = {P1};
        if (Mode == EFutMode::Local) Players.Add(P2);
    }
    Settings.Mode = Mode;
    // A competitive match always ends somehow. Practice rules are applied by the match itself.
    if ((Mode == EFutMode::Local || Mode == EFutMode::Host) && Settings.GoalLimit <= 0 && Settings.TimeLimit <= 0 && !Settings.bKnockout)
        Settings.GoalLimit = 5;
    LocalSeat = 0;
    bPlaying = true;
    if (!GetWorld()->SpawnActor<AFutMatch>())
    {
        bPlaying = false;
        return Fail(TEXT("Erro ao criar partida."));
    }
    SyncRoom();
    OnMatchStarted.Broadcast(Players.Num(), 0, Settings.GoalLimit);
}
void UFutSessionSubsystem::StartChallenge(EFutChallenge Challenge)
{
    Settings.Challenge = Challenge;
    StartMatch(EFutMode::Challenge);
}
void UFutSessionSubsystem::Leave()
{
    // A host with guests says goodbye first, so their screens explain why the room closed.
    if (GetWorld()->GetNetMode() == NM_ListenServer && !GetWorld()->GetTimerManager().IsTimerActive(LeaveTimer))
    {
        bool bGuests = false;
        for (auto It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
            if (auto* PC = Cast<AFutPlayerController>(It->Get()); PC && !PC->IsLocalController())
            {
                PC->ClientFarewell(TEXT("O anfitrião encerrou a sala."));
                bGuests = true;
            }
        if (bGuests)
        {
            UGameplayStatics::SetGamePaused(GetWorld(), false);
            GetWorld()->GetTimerManager().SetTimer(LeaveTimer, FTimerDelegate::CreateUObject(this, &ThisClass::FinishLeave), .35f, false);
            return;
        }
    }
    FinishLeave();
}
void UFutSessionSubsystem::FinishLeave()
{
    StopWatchingJoin();
    // Opening a local map leaves a half-open connection alive, and the game would still count as a guest.
    GEngine->CancelPending(GetWorld());
    UGameplayStatics::SetGamePaused(GetWorld(), false);
    bPlaying = false;
    if (Tunnel) Tunnel->Stop();
    Invite.Reset();
    LanInvite.Reset();
    RoomToken.Reset();
    TunnelStatus.Reset();
    Players.Reset();
    LocalSeat = 0;
    Settings.Mode = EFutMode::Training;
    OnLeaveMatch.Broadcast();
    UGameplayStatics::OpenLevel(GetWorld(), FName(TEXT("/Engine/Maps/Entry")), true);
}
