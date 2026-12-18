#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FutTypes.h"
#include "FutArena.generated.h"

UCLASS()
class FUT4FUN_API AFutArena : public AActor
{
    GENERATED_BODY()
public:
    AFutArena();
    void Build(bool bNeon);
    void Preview(int32 PlayerOne, int32 PlayerTwo);
    void Preview(const FFutPlayerProfile& PlayerOne, const FFutPlayerProfile& PlayerTwo);
    void HidePreview();
    UPROPERTY() TObjectPtr<class AFutCrowd> Audience;
private:
    FFutPlayerProfile PreviewProfiles[2];
    bool bPreviewInit[2] = {false, false};
    UPROPERTY() TObjectPtr<UStaticMesh> Cube;
    UPROPERTY() TObjectPtr<UStaticMesh> Sphere;
    UPROPERTY() TObjectPtr<UMaterialInterface> BaseMaterial;
    UPROPERTY() TObjectPtr<class USkeletalMesh> Manny;
    UPROPERTY() TObjectPtr<class USkeletalMesh> Quinn;
    UPROPERTY() TObjectPtr<class UAnimSequence> IdleClip;
    UPROPERTY() TArray<TObjectPtr<class USkeletalMeshComponent>> Models;
    UPROPERTY() TArray<TObjectPtr<class UStaticMeshComponent>> HairModels;
};

UCLASS()
class FUT4FUN_API AFutCrowd : public AActor
{
    GENERATED_BODY()
public:
    AFutCrowd();
    void Populate(UStaticMesh* Shape, UMaterialInterface* Base);
    /** Fans bounce in their seats: 0 calm, 1 celebrating a goal. */
    void Cheer(float Amount, float Time);
private:
    float Level = 0;
    float LastTime = 0;
};


