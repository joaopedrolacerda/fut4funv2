#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FutTypes.h"
#include "FutChallenge.generated.h"

/**
 * A training drill played alone against the clock in EFutMode::Challenge (standalone only).
 * AFutMatch runs the ball and the athlete; the drill decides which goals count, draws its
 * targets and keeps the progress the HUD shows.
 *  - Aim: hit five targets in the goal mouth, in order.
 *  - Chip: score five goals over a barrier covering the lower part of the goal.
 *  - Slalom: carry the ball through six gates in order, then score.
 */
UCLASS()
class FUT4FUN_API AFutChallenge : public AActor
{
    GENERATED_BODY()
public:
    AFutChallenge();
    void Setup(EFutChallenge InKind);
    void Restart();
    void Stop() { bRunning = false; }
    /** Where the athlete and the ball start each attempt (ball on the turf, Z = 0). */
    void Spots(FVector& Runner, FVector& BallSpot) const;
    /** Whether a ball crossing the attacked goal line here may go in. */
    bool IsGoalOpen(const FVector& Ball) const;
    /** The ball went into the attacked goal. */
    void Shot(const FVector& Ball);
    /** The ball is resting in the net before going back to the spot. */
    bool IsResetting() const { return ResetDelay > 0; }
    /** Advance the drill. Returns true when the ball should go back to the spot. */
    bool Update(float Dt, const FVector& Ball, const FVector& Runner, bool bCarrying, bool bTouched);
    bool IsComplete() const { return bComplete; }
    /** Centre of the current target (Aim) or gate (Slalom). */
    FVector CurrentTarget() const { return Targets.IsValidIndex(Progress) ? Targets[Progress].Center : FVector::ZeroVector; }

    static FString Title(EFutChallenge Kind);
    static FString Description(EFutChallenge Kind);
    static constexpr float ChipHeight = 150.f;

    EFutChallenge Kind = EFutChallenge::Aim;
    int32 Progress = 0;
    int32 Total = 5;
    int32 Attempts = 0;
    float Elapsed = 0;
    bool bStarted = false;
    FString Feedback;
    float FeedbackAge = 10;
private:
    struct FTarget { FVector Center; FVector2D Half; };
    TArray<FTarget> Targets;
    UPROPERTY() TObjectPtr<class UInstancedStaticMeshComponent> Active;
    UPROPERTY() TObjectPtr<class UInstancedStaticMeshComponent> Pending;
    UPROPERTY() TObjectPtr<class UInstancedStaticMeshComponent> Solid;
    UPROPERTY() TObjectPtr<UStaticMesh> Cube;
    UPROPERTY() TObjectPtr<UMaterialInterface> BaseMaterial;
    float ResetDelay = 0;
    float Idle = 0;
    FVector LastBall = FVector::ZeroVector;
    bool bRunning = true;
    bool bComplete = false;
    UInstancedStaticMeshComponent* Group(FLinearColor Color);
    void Say(const FString& Text);
    void Redraw();
};
