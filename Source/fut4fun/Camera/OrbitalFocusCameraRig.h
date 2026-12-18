#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "OrbitalFocusCameraRig.generated.h"

UCLASS()
class FUT4FUN_API AOrbitalFocusCameraRig : public AActor
{
    GENERATED_BODY()
public:
    AOrbitalFocusCameraRig();
    virtual void Tick(float Dt) override;
    UFUNCTION(BlueprintCallable) void FocusOn(AActor* Target);
    UFUNCTION(BlueprintPure) AActor* GetFocusTarget() const { return Subject.Get(); }
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<class USpringArmComponent> Arm;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<class UCameraComponent> Lens;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Focus") TObjectPtr<class UCurveFloat> Ease;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera") float FocusSeconds = .68f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera") float ReturnSeconds = .82f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera") float BlendExp = 2.2f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera") float FovReduction = 9.0f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera") float VerticalFov = 66.0f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera") float FocusAperture = 3.5f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera") float WideAperture = 12.0f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera") float AimRate = 10.0f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera") float YawRate = 9.0f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera") float YawLimit = 315.0f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera") float PointerYaw = 24.64f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera") float PointerReach = 190.0f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera") float NearLook = 440.0f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera") float FarLook = 460.0f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera") float AimLook = 700.0f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera") float PlayerLook = 450.0f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera") float PlayerViewHeight = 90.0f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera") float BallViewHeight = 55.0f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera") float MenuRadius = 730.0f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera") float MenuHeight = 270.0f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera") float MenuSpeed = 6.0f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera", meta=(ClampMin="0", ClampMax="45")) float MenuArc = 14.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera", meta=(ClampMin="0.25", ClampMax="0.75")) float MenuScreenX = .65f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera") float MenuFov = 42.0f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera") float DofRate = 8.0f;
    // Brief widening of the view, in degrees, when the local athlete bursts into a sprint.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera") float BurstFovKick = 5.0f;
    // Offsets are expressed in cm along forward, right and world up.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera") FVector NearOffset = FVector(-390,175,960);
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera") FVector FarOffset = FVector(-590,0,570);
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera") FVector AimOffset = FVector(-580,275,710);
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera") FVector PlayerOffset = FVector(-620,120,540);
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera") FVector FocusOffset = FVector(-495,110,315);
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera") FVector MenuTarget = FVector(0,0,90);
    // Goal celebration: a front three-quarter view of the scorer at this distance and height (cm),
    // slowly orbiting at CelebrateOrbit degrees per second.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera") float CelebrateDistance = 400.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera") float CelebrateHeight = 160.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera") float CelebrateOrbit = 14.f;
    // Replay: a broadcast view from the stand, this far to the side and this high, zoomed in by ReplayZoom degrees.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera") float ReplaySide = 2600.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera") float ReplayHeight = 900.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera") float ReplayZoom = 38.f;
private:
    UPROPERTY() TObjectPtr<class AFutArena> Presentation;
    UPROPERTY() TObjectPtr<class AFutMatch> Match;
    UPROPERTY() TWeakObjectPtr<AActor> Subject;
    FVector2D Pointer = FVector2D::ZeroVector;
    FVector FromLocation = FVector::ZeroVector;
    FQuat FromRotation = FQuat::Identity;
    float Yaw = 0, Aim = 0, Time = 0, FromFov = 0, FromStop = 0, FromDistance = 0;
    float BurstAge = 10;
    uint8 LastBurstCount = 0;
    // 0 following play, 1 celebrating a goal, 2 showing the replay.
    uint8 Shot = 0;
    float OrbitStartYaw = 0, OrbitEndYaw = 0, OrbitStartDistance = 0, OrbitStartHeight = 0;
    FVector OrbitStartLook = FVector::ZeroVector;
    bool bFocusing = false, bFollowing = false;
};

