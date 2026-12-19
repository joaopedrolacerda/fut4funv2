#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "FutTypes.h"
#include "Gameplay/FutNetGlide.h"
#include "FutCharacter.generated.h"

UCLASS()
class FUT4FUN_API AFutCharacter : public ACharacter
{
    GENERATED_BODY()
public:
    AFutCharacter();
    static constexpr float RunSpeed = 550.f;
    static constexpr float SprintSpeed = 800.f;
    // Shift push-off: duration, extra top speed and the wait before the next one.
    static constexpr float BurstTime = .38f;
    static constexpr float BurstBoost = .2f;
    static constexpr float BurstCooldown = 1.1f;
    static constexpr float StrikeTime = .075f;
    static constexpr float TapDuration = .13f;
    // MF_Unarmed_Jog_Fwd reaches furthest forward just before foot plant.
    static constexpr float LeftContact = .80f;
    static float Cadence(float Speed);
    virtual void BeginPlay() override;
    /** Guests: ACharacter would hold the visible body back for the movement component, which is off here. */
    virtual void PostNetReceiveLocationAndRotation() override { Glide.Receive(*this); }
    void AdvanceNet() { Glide.Advance(*this); }
    static void ApplyKit(USkeletalMeshComponent* Model, int32 Index, int32 Team);
    static void ApplyAppearance(USkeletalMeshComponent* Model, const FFutPlayerProfile& InProfile,
        UStaticMeshComponent* HairAttachment = nullptr, float BaseScale = 1.f);
    static float AthleteScale(const FFutPlayerProfile& InProfile);
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
    UFUNCTION() void ApplyProfile();
    UPROPERTY(ReplicatedUsing=ApplyProfile, BlueprintReadOnly) FFutPlayerProfile Profile;
    UPROPERTY(Replicated, BlueprintReadOnly) float Energy = 1;
    UPROPERTY(Replicated, BlueprintReadOnly) float SlideCooldown = 0;
    UPROPERTY(Replicated, BlueprintReadOnly) int32 Goals = 0;
    UPROPERTY(Replicated, BlueprintReadOnly) bool bEliminated = false;
    UPROPERTY(Replicated, BlueprintReadOnly) int32 Shots = 0;
    UPROPERTY(Replicated, BlueprintReadOnly) int32 Saves = 0;
    UPROPERTY(Replicated, BlueprintReadOnly) float Slide = 0;
    UPROPERTY(Replicated, BlueprintReadOnly) float Down = 0;
    UPROPERTY(Replicated, BlueprintReadOnly) float Charge = 0;
    UPROPERTY(Replicated, BlueprintReadOnly) float Swing = 0;
    UPROPERTY(Replicated) float StrideCycles = 0;
    // Remaining contact time, positive for the right foot and negative for the left.
    UPROPERTY(Replicated) float BallTap = 0;
    // Incremented on every sprint burst so clients can replay the push-off pose.
    UPROPERTY(Replicated, BlueprintReadOnly) uint8 BurstCount = 0;
    // Incremented on every chest trap so clients can replay the cushioning pose.
    UPROPERTY(Replicated, BlueprintReadOnly) uint8 ChestCount = 0;
    // Seconds the athlete has been celebrating a goal, 0 otherwise.
    UPROPERTY(Replicated, BlueprintReadOnly) float Celebrate = 0;
    UPROPERTY(Replicated, BlueprintReadOnly) FVector RunVelocity = FVector::ZeroVector;
    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite) TObjectPtr<USkeletalMesh> Manny;
    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite) TObjectPtr<USkeletalMesh> Quinn;
    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite) TArray<TObjectPtr<USkeletalMesh>> RosterMeshes;
    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite) TObjectPtr<USkeletalMesh> CustomMesh;
    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite) TArray<TObjectPtr<UStaticMesh>> CustomHairMeshes;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UStaticMeshComponent> CustomHairComp;
    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite) TSubclassOf<UAnimInstance> AnimationClass;
    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite) TObjectPtr<UMaterialInterface> SkinSSS;
    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite) TObjectPtr<UMaterialInterface> Hair;
    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite) TObjectPtr<UMaterialInterface> Eyes;
    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite) TObjectPtr<UMaterialInterface> Uniform;
private:
    FFutNetGlide Glide;
};
