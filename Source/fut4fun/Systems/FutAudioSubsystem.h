#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "FutTypes.h"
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
    /** Play a match sound. Strength is a ball speed in cm/s for kicks and posts, otherwise 0-1. */
    UFUNCTION(BlueprintCallable) void PlayCue(EFutCue Cue, float Strength);
    /** Crowd swell, 0 calm to 1 goal. Smoothed over time; call every frame during a match. */
    void SetCrowdExcitement(float Amount);
    void PlayUI(bool bClick, USoundBase* Override);
    void RefreshCrowd();
    virtual void Deinitialize() override;
private:
    UPROPERTY() TMap<FString,TObjectPtr<USoundBase>> Samples;
    /** Last take played per sound, so the same recording never plays twice in a row. */
    TMap<FString,int32> LastTake;
    UPROPERTY() TObjectPtr<UAudioComponent> Crowd;
    float Excitement = 0, TargetExcitement = 0;
    double ExcitementTime = 0;
    float CrowdGain() const;
    USoundBase* Sample(const FString& Key);
    /** One of the takes S_Key, S_Key2, S_Key3... at random. */
    USoundBase* Take(const FString& Key);
    void Play(const FString& Key, float Gain, float Hz, USoundBase* Override = nullptr, float Pitch = 1.f);
};
