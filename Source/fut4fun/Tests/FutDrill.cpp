#include "CoreMinimal.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "FutSessionSubsystem.h"
#include "Gameplay/FutBall.h"
#include "Gameplay/FutChallenge.h"
#include "Gameplay/FutMatch.h"
#include "HAL/IConsoleManager.h"
#include "TimerManager.h"

// Training drills: the aim drill counts only shots inside the lit target and ends after five;
// the chip drill blocks a low shot and counts a high one.
namespace FutDrill
{
struct FRun
{
    FTimerHandle Timer;
    int32 Phase = 0, Shots = 0;
    double PhaseStart = 0;
    TArray<FString> Failures;
    void Check(bool bOk, const FString& What) { if (!bOk) Failures.Add(What); }
    void Next(double Now) { ++Phase; PhaseStart = Now; }
    void Finish(UWorld* World)
    {
        // Clearing the timer frees this state, so it comes last.
        const FString Detail = Failures.IsEmpty() ? FString(TEXT("aim targets, miss, completion and chip barrier")) : FString::Join(Failures, TEXT("; "));
        UE_LOG(LogTemp, Display, TEXT("FutDrill %s %s"), Failures.IsEmpty() ? TEXT("PASS") : TEXT("FAIL"), *Detail);
        FPlatformMisc::RequestExit(false);
        World->GetTimerManager().ClearTimer(Timer);
    }
    void Tick(UWorld* World)
    {
        TActorIterator<AFutMatch> It(World);
        if (!It || !It->Challenge) return;
        AFutMatch* M = *It;
        AFutChallenge* C = M->Challenge;
        const double Now = World->GetRealTimeSeconds();
        const double Age = Now - PhaseStart;
        if (Now > 80) { Failures.Add(FString::Printf(TEXT("timed out in phase %d (progress %d, shots %d, attempts %d, resetting %d, ball %s)"), Phase, C->Progress, Shots, C->Attempts, C->IsResetting(), *M->Snapshot.Ball.ToString())); return Finish(World); }
        auto Shoot = [&](const FVector& Target) { M->DebugLaunchBall(FVector(3300, Target.Y, Target.Z), FVector(2400, 0, 0), 0); };
        switch (Phase)
        {
        case 0:
            if (M->Snapshot.Countdown <= 0 && Age > .3) Next(Now);
            break;
        case 1: // A goal outside the lit target does not count.
        {
            const FVector T = C->CurrentTarget();
            Shoot(FVector(0, -T.Y, T.Z > 120 ? 50 : 200));
            Next(Now);
            break;
        }
        case 2:
            if (Age < 1.2) break;
            Check(C->Progress == 0 && C->Attempts == 1, FString::Printf(TEXT("miss counted: progress %d attempts %d"), C->Progress, C->Attempts));
            Next(Now);
            break;
        case 3: // Five shots on target finish the drill.
            if (C->IsComplete() || Shots >= 5) { Next(Now); break; }
            if (C->IsResetting() || Age < .3) break;
            Shoot(C->CurrentTarget());
            ++Shots;
            PhaseStart = Now;
            break;
        case 4:
            if (Age < .5) break;
            Check(C->IsComplete() && M->Snapshot.bFinished, FString::Printf(TEXT("aim not complete: %d of %d"), C->Progress, C->Total));
            Check(C->Elapsed > 0, TEXT("aim clock never started"));
            // Switch to the chip drill in place.
            C->Setup(EFutChallenge::Chip);
            M->Rules.Challenge = EFutChallenge::Chip;
            M->RestartIfFinished();
            Next(Now);
            break;
        case 5:
            if (M->Snapshot.Countdown > 0 || Age < .3) break;
            Shoot(FVector(0, 0, 70));
            Next(Now);
            break;
        case 6:
            if (Age < 1.0) break;
            Check(C->Progress == 0, TEXT("low shot went through the barrier"));
            Shoot(FVector(0, 80, 200));
            Next(Now);
            break;
        case 7:
            if (Age < 1.0) break;
            Check(C->Progress == 1, FString::Printf(TEXT("high shot over the barrier: progress %d"), C->Progress));
            return Finish(World);
        default: break;
        }
    }
};

static void Run(UWorld* World)
{
    if (!World || World->WorldType != EWorldType::Game || World->GetNetMode() != NM_Standalone) return;
    auto* Session = World->GetGameInstance()->GetSubsystem<UFutSessionSubsystem>();
    if (Session->bPlaying) return;
    Session->StartChallenge(EFutChallenge::Aim);
    auto State = MakeShared<FRun>();
    State->PhaseStart = World->GetRealTimeSeconds();
    World->GetTimerManager().SetTimer(State->Timer, FTimerDelegate::CreateLambda([State, WeakWorld = TWeakObjectPtr<UWorld>(World)]()
    {
        if (WeakWorld.IsValid()) State->Tick(WeakWorld.Get());
    }), 1.f / 60.f, true);
}
static FAutoConsoleCommandWithWorld Command(TEXT("Fut.Drill"), TEXT("Play the aim and chip drills with scripted shots, then exit"), FConsoleCommandWithWorldDelegate::CreateStatic(&Run));
}
#endif
