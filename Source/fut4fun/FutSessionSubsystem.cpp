#include "FutSessionSubsystem.h"
#include "FutPlayerController.h"
#include "Gameplay/FutMatch.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Interfaces/IPv4/IPv4Address.h"
#include "SocketSubsystem.h"
#include "IPAddress.h"

void UFutSessionSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    P1.DisplayName = TEXT("P1");
    P2.DisplayName = TEXT("P2");
    P2.Seat = P2.Team = P2.RosterIndex = 1;
    GEngine->OnNetworkFailure().AddUObject(this, &ThisClass::NetworkFailure);
}
void UFutSessionSubsystem::Deinitialize()
{
    if (GEngine) GEngine->OnNetworkFailure().RemoveAll(this);
    Super::Deinitialize();
}
void UFutSessionSubsystem::NetworkFailure(UWorld* World, UNetDriver* Driver, ENetworkFailure::Type Kind, const FString& Reason)
{
    if (World != GetWorld() || Settings.Mode != EFutMode::Client) return;
    bPlaying = false;
    Players.Reset();
    Settings.Mode = EFutMode::Training;
    OnInterrupted.Broadcast();
    Fail(Reason);
}
void UFutSessionSubsystem::Fail(const FString& Reason)
{
    LastError = Reason;
    OnRoomFailed.Broadcast(Reason);
}
void UFutSessionSubsystem::Host()
{
    if (bPlaying || GetWorld()->GetNetMode() != NM_Standalone) return;
    FURL URL;
    URL.Port = 7777;
    if (!GetWorld()->Listen(URL)) return Fail(TEXT("Não foi possível abrir a sala UDP."));
    auto* Sockets = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
    FString HostIP;
    TArray<TSharedPtr<FInternetAddr>> Adapters;
    if (Sockets && Sockets->GetLocalAdapterAddresses(Adapters))
    {
        auto IsPrivateLan = [](uint32 RawIP) -> bool
        {
            const uint8 A = (RawIP >> 24) & 0xff, B = (RawIP >> 16) & 0xff;
            return A == 192 && B == 168 || A == 10 || (A == 172 && B >= 16 && B <= 31);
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
    Invite = HostIP + TEXT(":7777#") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
    Settings.Mode = EFutMode::Host;
    LocalSeat = P1.Seat = 0;
    Players = {P1};
    LastError.Reset();
    SyncRoom();
}
void UFutSessionSubsystem::Join(const FString& Code)
{
    FString Endpoint, Token, Address, Port;
    FGuid Guid;
    FIPv4Address IP;
    if (bPlaying || GetWorld()->GetNetMode() != NM_Standalone) return;
    if (!Code.TrimStartAndEnd().Split(TEXT("#"), &Endpoint, &Token)
        || !Endpoint.Split(TEXT(":"), &Address, &Port) || Port != TEXT("7777")
        || !FIPv4Address::Parse(Address, IP) || IP.ToString() != Address
        || !FGuid::ParseExact(Token, EGuidFormats::Digits, Guid))
        return Fail(TEXT("Use um convite Unreal IPv4:7777#código."));
    LastError.Reset();
    Settings.Mode = EFutMode::Client;
    Invite = Code;
    Players.Reset();
    GetWorld()->GetFirstPlayerController()->ClientTravel(Endpoint + TEXT("?Invite=") + Guid.ToString(EGuidFormats::Digits), TRAVEL_Absolute);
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
    if (Mode == EFutMode::Training) Settings.bKnockout = false;
    Settings.GoalLimit = Mode == EFutMode::Training ? 0 : (Settings.GoalLimit > 0 ? Settings.GoalLimit : 5);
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
void UFutSessionSubsystem::Leave()
{
    UGameplayStatics::SetGamePaused(GetWorld(), false);
    bPlaying = false;
    Invite.Reset();
    Players.Reset();
    LocalSeat = 0;
    Settings.Mode = EFutMode::Training;
    OnLeaveMatch.Broadcast();
    UGameplayStatics::OpenLevel(GetWorld(), FName(TEXT("/Engine/Maps/Entry")), true);
}
