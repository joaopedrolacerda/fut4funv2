#pragma once
#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "FutTypes.h"
#include "FutSessionSubsystem.generated.h"

UCLASS()
class FUT4FUN_API UFutSessionSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()
public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;
    UPROPERTY(BlueprintReadWrite) FFutMatchSettings Settings;
    UPROPERTY(BlueprintReadWrite) FFutPlayerProfile P1;
    UPROPERTY(BlueprintReadWrite) FFutPlayerProfile P2;
    UPROPERTY(BlueprintReadOnly) TArray<FFutPlayerProfile> Players;
    UPROPERTY(BlueprintReadOnly) int32 LocalSeat = 0;
    UPROPERTY(BlueprintReadOnly) bool bPlaying = false;
    UPROPERTY(BlueprintReadWrite) bool bLockCursor = false;
    UPROPERTY(BlueprintReadWrite) bool bCrowd = true;
    UPROPERTY(BlueprintReadWrite) float Volume = 1.f;
    /** Keyboard and mouse bindings for both local seats. */
    UPROPERTY(BlueprintReadWrite) FFutKeyBindings Keys = FFutKeyBindings::Defaults();
    /** Career numbers and drill records for the local player. */
    UPROPERTY(BlueprintReadWrite) FFutCareer Career;
    /** Short message shown over the match, e.g. someone left the room. */
    UPROPERTY(BlueprintReadOnly) FString Notice;
    double NoticeTime = -100;
    void Notify(const FString& Message);
    /** Online (trycloudflare) invite once ready, otherwise the LAN invite. Empty while the tunnel is being created. */
    UPROPERTY(BlueprintReadOnly) FString Invite;
    UPROPERTY(BlueprintReadOnly) FString LanInvite;
    /** Room secret the host checks in PreLogin. */
    UPROPERTY(BlueprintReadOnly) FString RoomToken;
    /** Progress of the Cloudflare tunnel ("Baixando Cloudflare…", "Convite online pronto", …). */
    UPROPERTY(BlueprintReadOnly) FString TunnelStatus;
    UPROPERTY(BlueprintReadOnly) FString LastError;
    UPROPERTY(BlueprintAssignable) FFutRoomChanged OnRoomChanged;
    UPROPERTY(BlueprintAssignable) FFutRoomFailed OnRoomFailed;
    UPROPERTY(BlueprintAssignable) FFutMatchStarted OnMatchStarted;
    UPROPERTY(BlueprintAssignable) FFutInterrupted OnInterrupted;
    UPROPERTY(BlueprintAssignable) FFutRedirected OnRedirected;
    UPROPERTY(BlueprintAssignable) FFutPacketReceived OnPacketReceived;
    UPROPERTY(BlueprintAssignable) FFutLeaveMatch OnLeaveMatch;
    UFUNCTION(BlueprintCallable) void Host();
    UFUNCTION(BlueprintCallable) void Join(const FString& Code);
    UFUNCTION(BlueprintCallable) void StartMatch(EFutMode Mode);
    UFUNCTION(BlueprintCallable) void StartChallenge(EFutChallenge Challenge);
    UFUNCTION(BlueprintCallable) void Leave();
    UFUNCTION(BlueprintCallable) void UpdateProfile();
    void SyncRoom();
    void Fail(const FString& Reason);
    /** Port the room listens on: 7777, or -FutPort=N so tests can run next to an open game. */
    static int32 GetGamePort();
private:
    void Travel(const FString& Address, int32 Port, const FString& Token);
    void SetTunnelStatus(const FString& Status);
    void FinishLeave();
    /** Gives up on a join the host never answers, whatever the reason. */
    void WatchJoin();
    void StopWatchingJoin();
    FTSTicker::FDelegateHandle JoinWatch;
    FTimerHandle LeaveTimer;
    /** Set when the host told us it was closing the room, to explain the disconnect. */
    FString HostFarewell;
    friend class AFutPlayerController;
    TSharedPtr<class FFutTunnel> Tunnel;
    void NetworkFailure(UWorld* World, UNetDriver* Driver, ENetworkFailure::Type Kind, const FString& Reason);
};
