#include "Systems/FutAudioSubsystem.h"
#include "FutSessionSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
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
USoundBase* UFutAudioSubsystem::Take(const FString& Key)
{
    TArray<USoundBase*, TInlineAllocator<4>> Takes;
    for (int32 N = 1; N <= 4; ++N)
    {
        USoundBase* Sound = Sample(N == 1 ? Key : Key + FString::FromInt(N));
        if (!Sound) break;
        Takes.Add(Sound);
    }
    if (Takes.Num() < 2) return Takes.Num() ? Takes[0] : nullptr;
    int32& Last = LastTake.FindOrAdd(Key, INDEX_NONE);
    int32 Pick = FMath::RandRange(0, Takes.Num() - 2);
    if (Pick >= Last && Last != INDEX_NONE) ++Pick;
    Last = Pick;
    return Takes[Pick];
}
void UFutAudioSubsystem::Play(const FString& Key, float Gain, float Hz, USoundBase* Override, float Pitch)
{
    Gain *= GetGameInstance()->GetSubsystem<UFutSessionSubsystem>()->Volume;
    if (Gain <= 0.f) return;
    if (USoundBase* Sound = Override ? Override : Take(Key))
    {
        UGameplayStatics::PlaySound2D(this, Sound, Gain, Pitch);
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
void UFutAudioSubsystem::PlayCue(EFutCue Cue, float Strength)
{
    const bool bCrowd = GetGameInstance()->GetSubsystem<UFutSessionSubsystem>()->bCrowd;
    // A little pitch spread keeps repeated touches from sounding mechanical.
    const float Spread = FMath::FRandRange(.94f, 1.06f);
    switch (Cue)
    {
    case EFutCue::Kick:
        // Soft passes, ordinary shots and full-power strikes each get their own sound.
        if (Strength < 1200.f) Play(TEXT("Kick"), FMath::Lerp(.25f, .45f, Strength / 1200.f), 130.f, nullptr, 1.18f * Spread);
        else if (Strength < 2300.f) Play(TEXT("Kick"), FMath::Lerp(.5f, .85f, (Strength - 1200.f) / 1100.f), 110.f, nullptr, Spread);
        else Play(TEXT("KickHard"), 1.f, 90.f, nullptr, Spread);
        break;
    case EFutCue::Receive: Play(TEXT("Receive"), .3f + .5f * FMath::Clamp(Strength, 0.f, 1.f), 150.f, nullptr, Spread); break;
    case EFutCue::Tap: Play(TEXT("Tap"), .1f + .12f * FMath::Clamp(Strength, 0.f, 1.f), 220.f, nullptr, Spread); break;
    case EFutCue::Post: PlayImpact(Strength, true); break;
    case EFutCue::Goal:
        Play(TEXT("Net"), .7f + .3f * FMath::Clamp(Strength / 2500.f, 0.f, 1.f), 300.f);
        PlayGoal();
        break;
    case EFutCue::Ooh: if (bCrowd) Play(TEXT("Ooh"), .8f, 260.f); break;
    case EFutCue::Whistle: Play(TEXT("Whistle"), .55f * FMath::Clamp(Strength, .3f, 1.f), 2900.f); break;
    case EFutCue::WhistleEnd: Play(TEXT("WhistleEnd"), .6f, 2900.f); break;
    default: break;
    }
}
float UFutAudioSubsystem::CrowdGain() const
{
    return .45f * (1.f + .9f * Excitement) * GetGameInstance()->GetSubsystem<UFutSessionSubsystem>()->Volume;
}
void UFutAudioSubsystem::SetCrowdExcitement(float Amount)
{
    const UWorld* World = GetGameInstance()->GetWorld();
    const double Now = World ? World->GetRealTimeSeconds() : 0.;
    const float Dt = float(FMath::Clamp(Now - ExcitementTime, 0., .1));
    ExcitementTime = Now;
    TargetExcitement = FMath::Clamp(Amount, 0.f, 1.f);
    // Rise quickly with an attack, settle slowly afterwards.
    Excitement = FMath::FInterpTo(Excitement, TargetExcitement, Dt, TargetExcitement > Excitement ? 4.f : 1.2f);
    if (IsValid(Crowd)) Crowd->SetVolumeMultiplier(CrowdGain());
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
        if (auto* Sound = Sample(TEXT("Crowd"))) Crowd = UGameplayStatics::SpawnSound2D(this, Sound, CrowdGain());
    }
    else Crowd->SetVolumeMultiplier(CrowdGain());
}
void UFutAudioSubsystem::Deinitialize()
{
    if (IsValid(Crowd)) Crowd->Stop();
    Crowd = nullptr;
    Samples.Reset();
    Super::Deinitialize();
}
