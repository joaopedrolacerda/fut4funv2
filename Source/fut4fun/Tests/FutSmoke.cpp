#include "CoreMinimal.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Camera/CameraComponent.h"
#include "Camera/OrbitalFocusCameraRig.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "FutSessionSubsystem.h"
#include "Gameplay/FutBall.h"
#include "Gameplay/FutMatch.h"
#include "HAL/IConsoleManager.h"
#include "TimerManager.h"
#include "UI/FutHUD.h"

namespace FutSmoke
{
static void Run(UWorld* World)
{
    if (!World || World->WorldType != EWorldType::Game || World->GetNetMode() != NM_Standalone) return;
    auto* Session = World->GetGameInstance()->GetSubsystem<UFutSessionSubsystem>();
    TActorIterator<AFutHUD> HUD(World);
    if (Session->bPlaying || !HUD) return;
    Session->StartMatch(EFutMode::Local);
    TActorIterator<AFutMatch> Match(World);
    TActorIterator<AOrbitalFocusCameraRig> Camera(World);
    if (!Match || !Camera || !Match->Ball || Match->Athletes.Num() != 2)
    {
        UE_LOG(LogTemp, Error, TEXT("FutSmoke missing match actors"));
        FPlatformMisc::RequestExit(false);
        return;
    }
    auto* Rig = *Camera;
    auto* Ball = Match->Ball.Get();
    FTimerHandle Timer;
    World->GetTimerManager().SetTimer(Timer, FTimerDelegate::CreateWeakLambda(Rig,[Rig,Ball]()
    {
        const float Wide = Rig->Lens->FieldOfView;
        Rig->FocusOn(Ball);
        FTimerHandle Cancel;
        Rig->GetWorldTimerManager().SetTimer(Cancel, FTimerDelegate::CreateWeakLambda(Rig,[Rig,Wide]()
        {
            const float Mid = Rig->Lens->FieldOfView;
            const FVector Position = Rig->Lens->GetComponentLocation();
            Rig->FocusOn(nullptr);
            const bool Continuous = Position.Equals(Rig->Lens->GetComponentLocation()) && Mid == Rig->Lens->FieldOfView;
            FTimerHandle Finish;
            Rig->GetWorldTimerManager().SetTimer(Finish, FTimerDelegate::CreateWeakLambda(Rig,[Rig,Wide,Mid,Continuous]()
            {
                const float End = Rig->Lens->FieldOfView;
                const bool Ok = Continuous && Mid < Wide && Mid > Wide - Rig->FovReduction && FMath::Abs(End-Wide)<.1f;
                UE_LOG(LogTemp, Display, TEXT("FutSmoke %s local 2 players, FOV %.2f -> %.2f -> %.2f"), Ok ? TEXT("PASS") : TEXT("FAIL"), Wide, Mid, End);
                FPlatformMisc::RequestExit(false);
            }), 1.3f, false);
        }), .34f, false);
    }), 1.5f, false);
}
static FAutoConsoleCommandWithWorld Command(TEXT("Fut.Smoke"), TEXT("Test a fresh standalone local match and exit"), FConsoleCommandWithWorldDelegate::CreateStatic(&Run));
}
#endif
