#include "CoreMinimal.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Characters/FutCharacter.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "FutSessionSubsystem.h"
#include "Gameplay/FutBall.h"
#include "Gameplay/FutMatch.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "Misc/Paths.h"
#include "TimerManager.h"
#include "UnrealClient.h"

// Drops the ball onto a standing athlete's chest and checks that it is cushioned to the boots,
// not bounced away. Side-view captures go to Saved/FutChest.
namespace FutChest
{
struct FRun
{
    FTimerHandle Timer;
    double Dropped = -1;
    uint8 ChestBefore = 0;
    int32 Shots = 0;
    float MaxGap = 0;
    TWeakObjectPtr<ACameraActor> Side;

    void Finish(UWorld* World, bool bPass, const FString& Detail)
    {
        World->GetTimerManager().ClearTimer(Timer);
        UE_LOG(LogTemp, Display, TEXT("FutChest %s %s"), bPass ? TEXT("PASS") : TEXT("FAIL"), *Detail);
        FPlatformMisc::RequestExit(false);
    }

    void Tick(UWorld* World)
    {
        TActorIterator<AFutMatch> Match(World);
        if (!Match || !Match->Ball || Match->Athletes.IsEmpty() || Match->Snapshot.Countdown > 0.f) return;
        if (FScreenshotRequest::IsScreenshotRequested()) return;
        auto* Runner = Match->Athletes[0].Get();
        const double Now = World->GetTimeSeconds();
        const FVector Feet = Runner->GetActorLocation() - FVector(0, 0, 92);
        if (Dropped < 0)
        {
            ChestBefore = Runner->ChestCount;
            Match->Snapshot.Ball = Feet + Runner->GetActorForwardVector() * 42 + FVector(0, 0, 150);
            Dropped = Now;
            if (auto* PC = World->GetFirstPlayerController())
            {
                Side = World->SpawnActor<ACameraActor>(Feet + FVector(60, 420, 110), FRotator(-4, -90, 0));
                Side->GetCameraComponent()->SetFieldOfView(50.f);
                PC->SetViewTarget(Side.Get());
            }
            return;
        }
        const double T = Now - Dropped;
        const FVector Ball = Match->Ball->GetActorLocation();
        const float Gap = (Ball - Feet).Size2D();
        if (T > .05) MaxGap = FMath::Max(MaxGap, Gap);
        static const double Marks[] = {.04, .12, .22, .4};
        if (Shots < 4 && T >= Marks[Shots])
        {
            const FString Dir = FPaths::ProjectSavedDir() / TEXT("FutChest");
            IFileManager::Get().MakeDirectory(*Dir, true);
            FScreenshotRequest::RequestScreenshot(Dir / FString::Printf(TEXT("Chest_%d.png"), Shots), false, false);
            UE_LOG(LogTemp, Display, TEXT("FutChest frame %d t=%.2f ballZ=%.1f gap=%.1f trapped=%d"), Shots, float(T), Ball.Z, Gap,
                Runner->ChestCount != ChestBefore);
            ++Shots;
        }
        if (T > 1.4)
        {
            const bool bTrapped = Runner->ChestCount != ChestBefore;
            const bool bAtFeet = Ball.Z < AFutBall::Radius + 3 && Gap < 110;
            Finish(World, bTrapped && bAtFeet && MaxGap < 140,
                FString::Printf(TEXT("trapped=%d ball %.0f cm from the feet at height %.0f, max gap %.0f"),
                    bTrapped, Gap, Ball.Z, MaxGap));
        }
    }
};

static void Run(UWorld* World)
{
    if (!World || World->WorldType != EWorldType::Game || World->GetNetMode() != NM_Standalone) return;
    auto* Session = World->GetGameInstance()->GetSubsystem<UFutSessionSubsystem>();
    if (Session->bPlaying) return;
    Session->StartMatch(EFutMode::Training);
    auto State = MakeShared<FRun>();
    World->GetTimerManager().SetTimer(State->Timer, FTimerDelegate::CreateLambda([State, WeakWorld = TWeakObjectPtr<UWorld>(World)]()
    {
        if (WeakWorld.IsValid()) State->Tick(WeakWorld.Get());
    }), 1.f / 60.f, true);
}
static FAutoConsoleCommandWithWorld Command(TEXT("Fut.Chest"), TEXT("Drop the ball on the chest and check the trap, then exit"), FConsoleCommandWithWorldDelegate::CreateStatic(&Run));
}
#endif
