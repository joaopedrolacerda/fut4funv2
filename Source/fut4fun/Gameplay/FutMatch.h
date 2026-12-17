#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FutTypes.h"
#include "FutMatch.generated.h"

class AFutBall;
class AFutCharacter;
UCLASS()
class FUT4FUN_API AFutMatch : public AActor
{
    GENERATED_BODY()
public:
    AFutMatch();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
    void SubmitInput(int32 Index, const FFutPlayerInput& Frame);
    UFUNCTION(BlueprintCallable) void RestartIfFinished();
    UPROPERTY(Replicated, BlueprintReadOnly) FFutMatchSnapshot Snapshot;
    UPROPERTY(Replicated, BlueprintReadOnly) int32 LastEliminated = INDEX_NONE;
    UPROPERTY(Replicated, BlueprintReadOnly) TArray<TObjectPtr<AFutCharacter>> Athletes;
    UPROPERTY(Replicated, BlueprintReadOnly) TObjectPtr<AFutBall> Ball;
    UPROPERTY(ReplicatedUsing=OnRep_Rules, BlueprintReadOnly) FFutMatchSettings Rules;
    UPROPERTY(BlueprintAssignable) FFutLeaveMatch OnLeaveMatch;
private:
    UPROPERTY() TObjectPtr<class AFutArena> SpawnedArena;
    UFUNCTION() void OnRep_Rules();
    struct FRunner
    {
        FFutPlayerInput Input;
        FVector Position = FVector::ZeroVector;
        FVector Facing = FVector::ForwardVector;
        FVector Motion = FVector::ZeroVector;
        FVector KickAim = FVector::ZeroVector;
        float Idle = 0, Rest = 0, Jump = 0, Windup = 0, Recovery = 0, Charge = 0;
        float Pace = 0; // Set by the movement step before ball contact.
        float TapDelay = 0;
        // Sprint burst: remaining push-off time and the wait before another one.
        float Burst = 0, BurstCooldown = 0;
        // Time left in which the runner still counts as carrying the ball.
        float Possess = 0;
        // Wait before the chest can cushion the ball again.
        float ChestCooldown = 0;
        bool bConnected = false, bTired = false, bHigh = false, bWasFast = false;
    };
    TArray<FRunner> Runners;
    TMap<FIntPoint, float> Locks;
    FVector Velocity = FVector::ZeroVector;
    float Accumulator = 0, DangerTime = 0;
    int32 LastTouch[2] = {-1, -1};
    int32 DangerTeam = -1;
    TWeakObjectPtr<class AFutPlayerController> TrailOwner;
    int32 TrailSeat = INDEX_NONE;
    void Kickoff();
    void Step(float Dt);
    void Move(int32 I, float Dt);
    void Collide(int32 I, int32 J);
    void Fall(int32 I, FVector Away, float Hit);
    void Touch(int32 I, float Dt);
    void Record(int32 I);
    void Advance(float Dt);
    void EliminateOpponent(int32 ScoringTeam);
    UFUNCTION(NetMulticast, Unreliable) void Sound(float Speed, bool bFrame, bool bGoal);
};
