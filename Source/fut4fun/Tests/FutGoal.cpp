#include "CoreMinimal.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Characters/FutCharacter.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "FutSessionSubsystem.h"
#include "Gameplay/FutBall.h"
#include "Gameplay/FutMatch.h"
#include "HAL/IConsoleManager.h"
#include "TimerManager.h"

// Goal flow in a local duel: celebration, replay, kickoff, the winning goal, player of the
// match, then a timed match that ends level, goes to golden goal and is won by the other side.
namespace FutGoal
{
struct FRun
{
    FTimerHandle Timer;
    int32 Phase = 0;
    double PhaseStart = 0;
    bool bSawCelebrate = false, bSawReplay = false, bSawOvertime = false;
    TArray<FString> Failures;

    void Check(bool bOk, const FString& What) { if (!bOk) Failures.Add(What); }
    void Next(double Now) { ++Phase; PhaseStart = Now; }
    void Finish(UWorld* World)
    {
        // Clearing the timer frees this state, so it comes last.
        const FString Detail = Failures.IsEmpty() ? FString(TEXT("celebration, replay, kickoff, winner, MVP, timed match and golden goal")) : FString::Join(Failures, TEXT("; "));
        UE_LOG(LogTemp, Display, TEXT("FutGoal %s %s"), Failures.IsEmpty() ? TEXT("PASS") : TEXT("FAIL"), *Detail);
        FPlatformMisc::RequestExit(false);
        World->GetTimerManager().ClearTimer(Timer);
    }

    void Tick(UWorld* World)
    {
        TActorIterator<AFutMatch> It(World);
        if (!It) return;
        AFutMatch* M = *It;
        const auto& S = M->Snapshot;
        const double Now = World->GetRealTimeSeconds();
        const double Age = Now - PhaseStart;
        if (Now > 90) { Failures.Add(FString::Printf(TEXT("timed out in phase %d"), Phase)); return Finish(World); }
        switch (Phase)
        {
        case 0: // Countdown, then a second of play so the replay has footage.
            if (S.Countdown <= 0) Next(Now);
            break;
        case 1:
            if (Age < 1.2) break;
            M->DebugLaunchBall(FVector(3200, 40, 60), FVector(2600, 0, 0), 0);
            Next(Now);
            break;
        case 2: // First goal: celebrate, replay, kickoff.
            if (S.GoalPause > AFutMatch::ReplayTime && M->Athletes[0]->Celebrate > 0) bSawCelebrate = true;
            if (S.bReplay) bSawReplay = true;
            if (Age > .5 && S.GoalPause <= 0)
            {
                Check(S.Blue == 1, FString::Printf(TEXT("blue %d after first goal"), S.Blue));
                Check(bSawCelebrate, TEXT("no celebration"));
                Check(bSawReplay, TEXT("no replay"));
                Check(!S.bFinished, TEXT("finished after one goal of two"));
                Check(S.Ball.Size2D() < 1, TEXT("ball not back on the spot"));
                Next(Now);
            }
            break;
        case 3: // Winning goal; skip the replay this time.
            if (Age < 1.0) break;
            M->DebugLaunchBall(FVector(3200, -60, 80), FVector(2600, 0, 0), 0);
            Next(Now);
            break;
        case 4:
            if (S.GoalPause > 0 && S.GoalPause < AFutMatch::ReplayTime) M->SkipReplay();
            if (S.bFinished)
            {
                Check(S.Blue == 2, FString::Printf(TEXT("blue %d at the end"), S.Blue));
                Check(S.Mvp == 0, FString::Printf(TEXT("mvp %d"), S.Mvp));
                // Now a two-second timed match.
                M->Rules.GoalLimit = 0;
                M->Rules.TimeLimit = 2;
                M->RestartIfFinished();
                Next(Now);
            }
            break;
        case 5:
            if (S.bOvertime) { bSawOvertime = true; Next(Now); }
            else if (Age > 12) { Check(false, TEXT("no golden goal after a level timed match")); Next(Now); }
            break;
        case 6:
            M->DebugLaunchBall(FVector(-3200, 0, 60), FVector(-2600, 0, 0), 1);
            Next(Now);
            break;
        case 7:
            if (S.GoalPause > 0) M->SkipReplay();
            if (S.bFinished)
            {
                Check(bSawOvertime, TEXT("overtime missing"));
                Check(S.Coral == 1 && S.Blue == 0, FString::Printf(TEXT("score %d-%d after golden goal"), S.Blue, S.Coral));
                Check(S.Mvp == 1, FString::Printf(TEXT("golden goal mvp %d"), S.Mvp));
                return Finish(World);
            }
            break;
        default: break;
        }
    }
};

static void Run(UWorld* World)
{
    if (!World || World->WorldType != EWorldType::Game || World->GetNetMode() != NM_Standalone) return;
    auto* Session = World->GetGameInstance()->GetSubsystem<UFutSessionSubsystem>();
    if (Session->bPlaying) return;
    Session->Settings.GoalLimit = 2;
    Session->Settings.TimeLimit = 0;
    Session->Settings.bKnockout = false;
    Session->StartMatch(EFutMode::Local);
    auto State = MakeShared<FRun>();
    State->PhaseStart = World->GetRealTimeSeconds();
    World->GetTimerManager().SetTimer(State->Timer, FTimerDelegate::CreateLambda([State, WeakWorld = TWeakObjectPtr<UWorld>(World)]()
    {
        if (WeakWorld.IsValid()) State->Tick(WeakWorld.Get());
    }), 1.f / 60.f, true);
}
static FAutoConsoleCommandWithWorld Command(TEXT("Fut.Goal"), TEXT("Score goals in a local duel and a timed match, check celebration, replay and results, then exit"), FConsoleCommandWithWorldDelegate::CreateStatic(&Run));
}
#endif
