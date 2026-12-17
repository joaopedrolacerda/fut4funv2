#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FutFocusable.h"
#include "FutBall.generated.h"

UCLASS()
class FUT4FUN_API AFutBall : public AActor, public IFutFocusable
{
    GENERATED_BODY()
public:
    AFutBall();
    virtual void BeginPlay() override;
    virtual FVector GetFocusPoint_Implementation() const override { return GetActorLocation(); }
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<class USphereComponent> HitSphere;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<class UStaticMeshComponent> Shell;
};
