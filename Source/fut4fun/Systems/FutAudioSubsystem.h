#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "FutAudioSubsystem.generated.h"

class USoundBase;
class UAudioComponent;

UCLASS()
class FUT4FUN_API UFutAudioSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintCallable) void PlayImpact(float Speed, bool bPost);
    UFUNCTION(BlueprintCallable) void PlayGoal();
    void PlayUI(bool bClick, USoundBase* Override);
    void RefreshCrowd();
    virtual void Deinitialize() override;
private:
    UPROPERTY() TMap<FString,TObjectPtr<USoundBase>> Samples;
    UPROPERTY() TObjectPtr<UAudioComponent> Crowd;
    USoundBase* Sample(const FString& Key);
    void Play(const FString& Key, float Gain, float Hz, USoundBase* Override = nullptr);
};
