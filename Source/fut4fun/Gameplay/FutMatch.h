#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FutTypes.h"
#include "FutMatch.generated.h"

class AFutBall;
class AFutCharacter;
class AFutChallenge;

// The match simulation lives in three files: FutMatch.cpp (flow, running and collisions),
// FutMatchBall.cpp (touches and ball flight) and FutMatchReplay.cpp (goal celebration and replay).
UCLASS()
class FUT4FUN_API AFutMatch : public AActor
{
    GENERATED_BODY()
public:
    AFutMatch();
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
    void SubmitInput(int32 Index, const FFutPlayerInput& Frame);
    UFUNCTION(BlueprintCallable) void RestartIfFinished();
    /** Cut the goal celebration and replay short (authority only). */
    UFUNCTION(BlueprintCallable) void SkipReplay();
    /** Celebration and replay lengths after a goal, in seconds. */
    static constexpr float CelebrateTime = 1.9f;
    static constexpr float ReplayTime = 4.f;
    static constexpr float GoalPauseTime = CelebrateTime + ReplayTime;
    UPROPERTY(Replicated, BlueprintReadOnly) FFutMatchSnapshot Snapshot;
    UPROPERTY(Replicated, BlueprintReadOnly) int32 LastEliminated = INDEX_NONE;
    UPROPERTY(Replicated, BlueprintReadOnly) TArray<TObjectPtr<AFutCharacter>> Athletes;
    UPROPERTY(Replicated, BlueprintReadOnly) TObjectPtr<AFutBall> Ball;
    UPROPERTY(ReplicatedUsing=OnRep_Rules, BlueprintReadOnly) FFutMatchSettings Rules;
    UPROPERTY(BlueprintAssignable) FFutLeaveMatch OnLeaveMatch;
    /** Training drill, only in EFutMode::Challenge (standalone). */
    UPROPERTY(BlueprintReadOnly) TObjectPtr<AFutChallenge> Challenge;
#if WITH_DEV_AUTOMATION_TESTS
    /** Tests: put the ball somewhere with a velocity, as if this athlete had just played it. */
    void DebugLaunchBall(const FVector& Position, const FVector& NewVelocity, int32 Toucher);
#endif
    /** True while the post-goal pause is in its replay part. */
    bool IsReplaying() const { return Snapshot.bReplay; }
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
        // Wait before another reception sound from this runner.
        float ReceiveQuiet = 0;
        bool bConnected = false, bTired = false, bHigh = false, bWasFast = false;
    };
    struct FReplayPose
    {
        FVector Position = FVector::ZeroVector;
        FRotator Rotation = FRotator::ZeroRotator;
        FVector RunVelocity = FVector::ZeroVector;
        float Swing = 0, Slide = 0, Down = 0, Charge = 0, StrideCycles = 0, BallTap = 0;
        uint8 BurstCount = 0, ChestCount = 0;
    };
    struct FReplayFrame
    {
        double Time = 0;
        FVector Ball = FVector::ZeroVector;
        FQuat BallRotation = FQuat::Identity;
        TArray<FReplayPose> Poses;
    };
    TArray<FRunner> Runners;
    TArray<FReplayFrame> History;
    TMap<FIntPoint, float> Locks;
    FVector Velocity = FVector::ZeroVector;
    float Accumulator = 0, DangerTime = 0;
    int32 LastTouch[2] = {-1, -1};
    int32 DangerTeam = -1;
    // Last athlete to touch the ball, of either team.
    int32 Holder = INDEX_NONE;
    bool bGroanPlayed = false;
    // Goal bookkeeping applied when the celebration and replay are over.
    bool bFinishAfterGoal = false;
    int32 PendingElimination = INDEX_NONE;
    double GoalTime = 0;
    double SlowMotionUntil = 0;
    TWeakObjectPtr<class AFutPlayerController> TrailOwner;
    int32 TrailSeat = INDEX_NONE;
    void Kickoff();
    void Step(float Dt);
    void Move(int32 I, float Dt);
    void Collide(int32 I, int32 J);
    void Fall(int32 I, FVector Away, float Hit);
    void Touch(int32 I, float Dt);
    void Record(int32 I);
    void Received(int32 I, const FVector& Incoming, bool bCarrying);
    void Advance(float Dt);
    void Scored(int32 Team);
    void EliminateOpponent(int32 ScoringTeam);
    void Finish();
    void ComputeMvp();
    // Replay and celebration (FutMatchReplay.cpp).
    void RecordFrame();
    void Celebrate(float Dt);
    void AdvanceInNet(float Dt);
    void ApplyReplay();
    void EndGoalPause();
    /** Draws the ball and athletes Alpha of the way from the previous simulation step to the current one, so motion stays smooth
     *  at any frame rate (the simulation runs at 120 Hz, screens at 30 to 144). Alpha 1 snaps and forgets the previous step. */
    void PlaceActors(float Alpha = 1.f);
    void SavePrevious();
    FVector PrevBall = FVector::ZeroVector;
    TArray<FVector> PrevPositions, PrevFacings;
    UFUNCTION(NetMulticast, Unreliable) void Cue(EFutCue Sound, float Strength);
    UFUNCTION(NetMulticast, Reliable) void CueReliable(EFutCue Sound, float Strength);
};
