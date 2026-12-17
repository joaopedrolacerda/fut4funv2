#include "Systems/FutAudioSubsystem.h"
#include "FutSessionSubsystem.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundWaveProcedural.h"

USoundBase* UFutAudioSubsystem::Sample(const FString& Key)
{
    if (auto* Cached = Samples.Find(Key)) return Cached->Get();
    const FString Path = FString::Printf(TEXT("/Game/Fut4Fun/Audio/S_%s.S_%s"), *Key, *Key);
    auto* Sound = Cast<USoundBase>(StaticLoadObject(USoundBase::StaticClass(), nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet));
    Samples.Add(Key, Sound);
    return Sound;
}
void UFutAudioSubsystem::Play(const FString& Key, float Gain, float Hz, USoundBase* Override)
{
    Gain *= GetGameInstance()->GetSubsystem<UFutSessionSubsystem>()->Volume;
    if (Gain <= 0.f) return;
    if (USoundBase* Sound = Override ? Override : Sample(Key))
    {
        UGameplayStatics::PlaySound2D(this, Sound, Gain);
        return;
    }
    // Short bounded fallback until the Editor imports the samples.
    constexpr int32 Rate = 24000;
    constexpr int32 N = 2400;
    auto* Tone = NewObject<USoundWaveProcedural>(this);
    Tone->SetSampleRate(Rate);
    Tone->NumChannels = 1;
    Tone->Duration = 0.1f;
    TArray<int16> Data;
    Data.Reserve(N);
    for (int32 i = 0; i < N; ++i)
        Data.Add(int16(14000.f * FMath::Sin(2.f * PI * Hz * i / Rate) * FMath::Exp(-6.f*i/N)));
    Tone->QueueAudio(reinterpret_cast<const uint8*>(Data.GetData()), N*sizeof(int16));
    if (auto* Audio = UGameplayStatics::SpawnSound2D(this, Tone, Gain)) Audio->FadeOut(.1f, 0.f);
}
void UFutAudioSubsystem::PlayUI(bool bClick, USoundBase* Override)
{
    Play(bClick ? TEXT("Click") : TEXT("Hover"), bClick ? .5f : .25f, bClick ? 740.f : 520.f, Override);
}
void UFutAudioSubsystem::PlayImpact(float Speed, bool bPost)
{
    Play(bPost ? TEXT("Post") : TEXT("Kick"), FMath::Clamp(Speed/3000.f,.15f,1.f), bPost ? 320.f : 110.f);
}
void UFutAudioSubsystem::PlayGoal()
{
    if (GetGameInstance()->GetSubsystem<UFutSessionSubsystem>()->bCrowd) Play(TEXT("Goal"), 1.f, 880.f);
}
void UFutAudioSubsystem::RefreshCrowd()
{
    auto* S = GetGameInstance()->GetSubsystem<UFutSessionSubsystem>();
    if (!S->bPlaying || !S->bCrowd || S->Volume <= 0.f)
    {
        if (IsValid(Crowd)) Crowd->FadeOut(.25f, 0.f);
        Crowd = nullptr;
        return;
    }
    if (!IsValid(Crowd))
    {
        if (auto* Sound = Sample(TEXT("Crowd"))) Crowd = UGameplayStatics::SpawnSound2D(this, Sound, .45f * S->Volume);
    }
    else Crowd->SetVolumeMultiplier(.45f * S->Volume);
}
void UFutAudioSubsystem::Deinitialize()
{
    if (IsValid(Crowd)) Crowd->Stop();
    Crowd = nullptr;
    Samples.Reset();
    Super::Deinitialize();
}
