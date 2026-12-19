#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FutFocusable.h"
#include "Gameplay/FutNetGlide.h"
#include "FutBall.generated.h"

UCLASS()
class FUT4FUN_API AFutBall : public AActor, public IFutFocusable
{
    GENERATED_BODY()
public:
    AFutBall();
    // Ball radius in cm. The match simulation and the boot IK size everything from it.
    static constexpr float Radius = 18.f;
    virtual void BeginPlay() override;
    virtual void PostNetReceiveLocationAndRotation() override { Glide.Receive(*this); }
    void AdvanceNet() { Glide.Advance(*this); }
    virtual FVector GetFocusPoint_Implementation() const override { return GetActorLocation(); }
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<class USphereComponent> HitSphere;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<class UStaticMeshComponent> Shell;
private:
    FFutNetGlide Glide;
};
