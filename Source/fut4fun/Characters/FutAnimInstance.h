#pragma once
#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "FutAnimInstance.generated.h"

UCLASS(Blueprintable)
class FUT4FUN_API UFutAnimInstance : public UAnimInstance
{
    GENERATED_BODY()
public:
    UFutAnimInstance();
    virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
    virtual void NativeUpdateAnimation(float Dt) override;
    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite) TObjectPtr<class UAnimSequence> IdleClip;
    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite) TObjectPtr<class UAnimSequence> WalkClip;
    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite) TObjectPtr<class UAnimSequence> RunClip;
    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite) TObjectPtr<class UAnimSequence> JogBwdClip;
    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite) TObjectPtr<class UAnimSequence> JogLeftClip;
    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite) TObjectPtr<class UAnimSequence> JogRightClip;
    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite) TObjectPtr<class UAnimSequence> SprintClip;
    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite) TObjectPtr<class UAnimSequence> DribbleClip;
    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite) TObjectPtr<class UAnimSequence> JumpClip;
    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite) TObjectPtr<class UAnimSequence> KickChargeClip;
    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite) TObjectPtr<class UAnimSequence> KickStrikeClip;
    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite) TObjectPtr<class UAnimSequence> VolleyClip;
    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite) TObjectPtr<class UAnimSequence> SlideClip;
    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite) TObjectPtr<class UAnimSequence> FallClip;
    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite) TObjectPtr<class UAnimSequence> GuardClip;
    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite) float KickAngle = 61;
    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite) float RecoverySeconds = .34f;
    UPROPERTY(BlueprintReadOnly) float StrideWeight = 0;
    UPROPERTY(BlueprintReadOnly) float AirWeight = 0;
    UPROPERTY(BlueprintReadOnly) float KickWeight = 0;
    UPROPERTY(BlueprintReadOnly) float ControlWeight = 0;
    UPROPERTY(BlueprintReadOnly) float DribbleWeight = 0;
    UPROPERTY(BlueprintReadOnly) float GuardWeight = 0;
    UPROPERTY(BlueprintReadOnly) float BlockWeight = 0;
    UPROPERTY(BlueprintReadOnly) float PlantWeight = 0;
    UPROPERTY(BlueprintReadOnly) float StrikeContact = 0;
    UPROPERTY(BlueprintReadOnly) float SlideWeight = 0;
    UPROPERTY(BlueprintReadOnly) float LandingWeight = 0;
    UPROPERTY(BlueprintReadOnly) float BurstWeight = 0;
    UPROPERTY(BlueprintReadOnly) float ChestWeight = 0;
    UPROPERTY(BlueprintReadOnly) float CelebrateWeight = 0;
    // Chest trap pose at full weight: lean back and chest out (degrees), knee give (cm), arm spread (degrees).
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float ChestLean = 14;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float ChestDip = 6;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float ChestArms = 32;
    // Push-off pose on sprint start, in degrees and centimetres at full weight.
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float BurstLean = 14;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float BurstDip = 7;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float BurstArmSwing = 22;
    UPROPERTY(BlueprintReadOnly) FVector BallLocal = FVector::ZeroVector;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="100", ClampMax="250")) float DribbleRadius = 156;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="100", ClampMax="900")) float BlockApproachSpeed = 480;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0", ClampMax="1")) float BootIKWeight = .92f;
    UPROPERTY(BlueprintReadOnly) float Speed = 0;
    UPROPERTY(BlueprintReadOnly) float Direction = 0;
    UPROPERTY(BlueprintReadOnly) float FootLeftZ = 0;
    UPROPERTY(BlueprintReadOnly) float FootRightZ = 0;
    UPROPERTY(BlueprintReadOnly) float PelvisZ = 0;
    UPROPERTY(BlueprintReadOnly) float JumpHeight = 0;
    UPROPERTY(BlueprintReadOnly) float SlideRemaining = 0;
    UPROPERTY(BlueprintReadOnly) float FallRemaining = 0;
    UPROPERTY(BlueprintReadOnly) float ChargeWeight = 0;
    UPROPERTY(BlueprintReadOnly) float SwingPhase = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TObjectPtr<class UBlendSpace> Locomotion;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float InertialSeconds = .16f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float FootIKRate = 18;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bFootIK = true;
private:
    UPROPERTY(Transient) TWeakObjectPtr<class AFutBall> TrackedBall;
    FVector PreviousBall = FVector::ZeroVector;
    FVector BallMotion = FVector::ZeroVector;
    float LastPower = 0;
    float ClientPhase = 0;
    float StrikeAge = 10;
    float SaveAge = 10;
    float LandingAge = 10;
    float BurstAge = 10;
    int32 LastSaves = 0;
    uint8 LastBurstCount = 0;
    bool bBurstSeeded = false;
    float ChestAge = 10;
    uint8 LastChestCount = 0;
    bool bChestSeeded = false;
};


