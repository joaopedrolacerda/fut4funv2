#include "CoreMinimal.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Characters/FutCharacter.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "FutSessionSubsystem.h"
#include "Gameplay/FutChallenge.h"
#include "Gameplay/FutMatch.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "Misc/Paths.h"
#include "TimerManager.h"
#include "UI/FutMenuWidget.h"
#include "UnrealClient.h"
#include "UObject/UObjectIterator.h"

// Rendered captures of the new screens for a human to look at: menu pages, a goal celebration,
// the replay and the final table (Fut.Showcase), or the three drills (Fut.Showcase drill).
// Images go to Saved/FutShowcase. Run with rendering (-RenderOffscreen), not -nullrhi.
namespace FutShowcase
{
struct FStep { double At; TFunction<void(UWorld*)> Do; FString Shot; };

struct FRun
{
    FTimerHandle Timer;
    TArray<FStep> Steps;
    int32 Next = 0;
    double Start = 0;
    FString Dir;

    void Tick(UWorld* World)
    {
        if (FScreenshotRequest::IsScreenshotRequested()) return;
        const double Now = World->GetRealTimeSeconds() - Start;
        while (Steps.IsValidIndex(Next) && Now >= Steps[Next].At)
        {
            auto& Step = Steps[Next++];
            if (Step.Do) Step.Do(World);
            if (!Step.Shot.IsEmpty())
            {
                FScreenshotRequest::RequestScreenshot(Dir / Step.Shot + TEXT(".png"), true, false);
                UE_LOG(LogTemp, Display, TEXT("FutShowcase capture %s at %.1f s"), *Step.Shot, Now);
                return;
            }
        }
        if (!Steps.IsValidIndex(Next))
        {
            UE_LOG(LogTemp, Display, TEXT("FutShowcase PASS %d captures in %s"), Steps.FilterByPredicate([](const FStep& S){ return !S.Shot.IsEmpty(); }).Num(), *Dir);
            FPlatformMisc::RequestExit(false);
            World->GetTimerManager().ClearTimer(Timer);
        }
    }
};

static UFutMenuWidget* Menu()
{
    for (TObjectIterator<UFutMenuWidget> It; It; ++It)
        if (It->GetWorld() && It->IsInViewport()) return *It;
    return nullptr;
}
static AFutMatch* Match(UWorld* World)
{
    TActorIterator<AFutMatch> It(World);
    return It ? *It : nullptr;
}

static void Run(const TArray<FString>& Args, UWorld* World)
{
    if (!World || World->WorldType != EWorldType::Game || World->GetNetMode() != NM_Standalone) return;
    auto* Session = World->GetGameInstance()->GetSubsystem<UFutSessionSubsystem>();
    if (Session->bPlaying) return;
    auto State = MakeShared<FRun>();
    State->Start = World->GetRealTimeSeconds();
    State->Dir = FPaths::ProjectSavedDir() / TEXT("FutShowcase");
    IFileManager::Get().MakeDirectory(*State->Dir, true);
    auto& S = State->Steps;
    auto Press = [](FName Action) { return [Action](UWorld*) { if (auto* M = Menu()) M->SelectAction(Action); }; };
    if (Args.Num() > 0 && Args[0] == TEXT("drill"))
    {
        S.Add({.5, [Session](UWorld*) { Session->StartChallenge(EFutChallenge::Aim); }, FString()});
        S.Add({6.0, nullptr, TEXT("Drill_Aim")});
        S.Add({6.5, [](UWorld* W)
        {
            auto* M = Match(W);
            if (!M || !M->Challenge) return;
            M->Challenge->Setup(EFutChallenge::Chip);
            M->Rules.Challenge = EFutChallenge::Chip;
            M->RestartIfFinished();
        }, FString()});
        S.Add({11.0, nullptr, TEXT("Drill_Chip")});
        S.Add({11.5, [](UWorld* W)
        {
            auto* M = Match(W);
            if (!M || !M->Challenge) return;
            M->Challenge->Setup(EFutChallenge::Slalom);
            M->Rules.Challenge = EFutChallenge::Slalom;
            M->RestartIfFinished();
        }, FString()});
        S.Add({16.5, nullptr, TEXT("Drill_Slalom")});
    }
    else
    {
        S.Add({1.5, nullptr, TEXT("Menu_Main")});
        S.Add({2.0, Press("Challenges"), FString()});
        S.Add({3.0, nullptr, TEXT("Menu_Challenges")});
        S.Add({3.5, Press("Back"), FString()});
        S.Add({4.5, Press("Stats"), FString()});
        S.Add({5.5, nullptr, TEXT("Menu_Stats")});
        S.Add({6.0, Press("Back"), FString()});
        S.Add({7.0, Press("Settings"), FString()});
        S.Add({8.0, Press("Controls"), FString()});
        S.Add({9.0, nullptr, TEXT("Menu_Controls")});
        S.Add({9.5, Press("Key_5"), FString()});
        S.Add({10.2, nullptr, TEXT("Menu_Controls_Capture")});
        S.Add({10.6, Press("Back"), FString()});
        S.Add({11.0, [Session](UWorld*)
        {
            Session->Settings.TimeLimit = 180;
            Session->Settings.GoalLimit = 0;
            Session->Settings.bKnockout = false;
            Session->StartMatch(EFutMode::Local);
        }, FString()});
        S.Add({17.0, nullptr, TEXT("Match_Clock")});
        S.Add({17.5, [](UWorld* W) { if (auto* M = Match(W)) M->DebugLaunchBall(FVector(2600, 150, 40), FVector(2200, -60, 120), 0); }, FString()});
        S.Add({18.9, nullptr, TEXT("Goal_Celebration")});
        S.Add({21.0, nullptr, TEXT("Goal_Replay")});
        S.Add({24.0, [](UWorld* W) { if (auto* M = Match(W)) { M->SkipReplay(); } }, FString()});
        S.Add({25.0, [](UWorld* W) { if (auto* M = Match(W)) M->Snapshot.Clock = .5f; }, FString()});
        S.Add({28.0, nullptr, TEXT("Match_Final")});
    }
    World->GetTimerManager().SetTimer(State->Timer, FTimerDelegate::CreateLambda([State, WeakWorld = TWeakObjectPtr<UWorld>(World)]()
    {
        if (WeakWorld.IsValid()) State->Tick(WeakWorld.Get());
    }), 1.f / 30.f, true);
}
static FAutoConsoleCommandWithWorldAndArgs Command(TEXT("Fut.Showcase"), TEXT("Capture menus, a goal celebration, the replay and the final table (or 'drill' for the drills), then exit"),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World) { Run(Args, World); }));
}
#endif
