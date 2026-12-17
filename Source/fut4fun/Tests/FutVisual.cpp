#include "CoreMinimal.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Camera/CameraComponent.h"
#include "Camera/CameraActor.h"
#include "Camera/OrbitalFocusCameraRig.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "FutPlayerController.h"
#include "FutSessionSubsystem.h"
#include "Gameplay/FutBall.h"
#include "Gameplay/FutMatch.h"
#include "Characters/FutCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "HAL/IConsoleManager.h"
#include "HAL/FileManager.h"
#include "InputKeyEventArgs.h"
#include "Slate/SceneViewport.h"
#include "TimerManager.h"
#include "UnrealClient.h"

namespace FutVisual
{
struct FRun
{
    FString Directory;
    FString Pending;
    double Next = 0;
    double Timeout = 0;
    float Wide = 0;
    float Mid = 0;
    float Narrow = 0;
    FVector WidePosition = FVector::ZeroVector;
    int32 Stage = 0;
    uint8 BurstsBefore = 0;
    bool bMovedWhileCharging = false;
    TWeakObjectPtr<ACameraActor> SideView;
    int32 Samples = 0;
    int32 TouchCount = 0;
    float PreviousTap = 0;
    double RunStart = 0;
    double LastSupport = -1.;
    bool bWasPlanted = false;
    FTimerHandle Timer;

    static void Send(UGameViewportClient* Client, const FKey& Key, EInputEvent Event)
    {
        const auto Device = IPlatformInputDeviceMapper::Get().GetDefaultInputDevice();
        Client->InputKey(FInputKeyEventArgs(Client->GetGameViewport(), Device, Key, Event,
            Event == IE_Pressed ? 1.f : 0.f, false, FPlatformTime::Cycles64()));
    }

    void Finish(UWorld* World, bool bPass, const TCHAR* Detail)
    {
        World->GetTimerManager().ClearTimer(Timer);
        UE_LOG(LogTemp, Display, TEXT("FutVisual %s stage=%d %s"), bPass ? TEXT("PASS") : TEXT("FAIL"), Stage, Detail);
        FPlatformMisc::RequestExit(false);
    }

    void Tick(UWorld* World)
    {
        const double Now = World->GetRealTimeSeconds();
        if (Now > Timeout) return Finish(World, false, TEXT("timeout"));
        if (Now < Next || FScreenshotRequest::IsScreenshotRequested()) return;
        if (!Pending.IsEmpty() && IFileManager::Get().FileSize(*Pending) < 100) return;
        Pending.Reset();
        auto* PC = Cast<AFutPlayerController>(World->GetFirstPlayerController());
        auto* Client = World->GetGameViewport();
        auto* Viewport = Client ? Client->GetGameViewport() : nullptr;
        if (!PC || !PC->Rig || !Viewport || Viewport->GetSizeXY().GetMin() <= 0) return;
        auto* Rig = PC->Rig.Get();
        const float Fov = Rig->Lens->FieldOfView;
        const FVector Position = Rig->Lens->GetComponentLocation();
        auto Capture = [&](const TCHAR* Name)
        {
            Pending = Directory / FString(Name);
            UE_LOG(LogTemp, Display, TEXT("FutVisual %s FOV=%.3f DOF=%.1f location=%s"), *Pending, Fov,
                Rig->Lens->PostProcessSettings.DepthOfFieldFocalDistance, *Position.ToString());
            FScreenshotRequest::RequestScreenshot(Pending, true, false);
        };
        auto* Session = World->GetGameInstance()->GetSubsystem<UFutSessionSubsystem>();
        const bool bKnockoutTest = FParse::Param(FCommandLine::Get(), TEXT("KnockoutTest"));
        if (Stage == 0)
        {
            Capture(TEXT("00_Menu.png"));
            Next = Now + .2;
        }
        else if (Stage == 1)
        {
            if (bKnockoutTest)
            {
                Session->Settings.bKnockout = true;
                Session->Settings.GoalLimit = 1;
                Session->Players.SetNum(4);
                for (int32 I = 0; I < 4; ++I)
                {
                    auto& P = Session->Players[I];
                    P.Seat = I;
                    P.Team = I % 2;
                    P.DisplayName = FString::Printf(TEXT("Atleta %d"),I+1);
                }
                Session->StartMatch(EFutMode::Host);
            }
            else Session->StartMatch(EFutMode::Local);
            Next = Now + .65;
        }
        else
        {
            TActorIterator<AFutMatch> Match(World);
            if (!Match || !Match->Ball || Match->Athletes.Num() != (bKnockoutTest ? 4 : 2))
                return Finish(World, false, TEXT("missing local match"));
            auto* Ball = Match->Ball.Get();
            if (bKnockoutTest)
            {
                auto& Score = Match->Snapshot;
                if (Stage == 5)
                {
                    Match->RestartIfFinished();
                    ++Stage;
                    return;
                }
                if (Score.Countdown > 0 && Stage == 2) return;
                int32 Active[2] = {};
                for (const auto& A : Match->Athletes)
                {
                    if (A->IsHidden() != A->bEliminated) return Finish(World,false,TEXT("visibility"));
                    if (!A->bEliminated) ++Active[A->Profile.Team];
                }
                if (Stage == 6)
                    return Finish(World, Active[0]==2 && Active[1]==2 && Score.Countdown>0 &&
                        Match->LastEliminated==INDEX_NONE && !Score.bFinished, TEXT("knockout rematch"));
                const int32 Goals = Stage - 2;
                if (Active[0]!=2 || Active[1]!=2-Goals || Score.Blue!=Goals || Score.bFinished!=(Goals==2))
                    return Finish(World,false,TEXT("wrong elimination or winner"));
                if (Goals==2)
                {
                    Capture(TEXT("Winner.png"));
                    Stage = 5;
                    Next = Now + .5;
                    return;
                }
                if (Score.GoalPause>0)
                {
                    Capture(TEXT("Elimination.png"));
                    Next = Now + 1.5;
                    return;
                }
                Score.Ball = FVector(3650,0,AFutBall::Radius);
                ++Stage;
                Next = Now + .35;
                return;
            }
            if (Match->Snapshot.Countdown > 0.f)
            {
                if (!Ball->GetActorLocation().Equals(FVector(0,0,AFutBall::Radius), .1))
                    return Finish(World, false, TEXT("ball moved before kickoff"));
                Capture(*FString::Printf(TEXT("Countdown%d.png"), FMath::CeilToInt(Match->Snapshot.Countdown / FFutMatchSnapshot::CountdownBeat)));
                Next = Now + FFutMatchSnapshot::CountdownBeat;
                return;
            }
            if (FParse::Param(FCommandLine::Get(), TEXT("BallRun")))
            {
                auto* Runner = Match->Athletes[0].Get();
                if (!SideView.IsValid())
                {
                    SideView = World->SpawnActor<ACameraActor>();
                    SideView->SetActorRotation(FRotator(0,-90,0));
                    SideView->GetCameraComponent()->SetFieldOfView(52.f);
                    PC->SetViewTarget(SideView.Get());
                    Send(Client,EKeys::D,IE_Pressed);
                    Send(Client,EKeys::Right,IE_Pressed);
                    if (FParse::Param(FCommandLine::Get(), TEXT("SprintRun")))
                        Send(Client,EKeys::LeftShift,IE_Pressed);
                    RunStart = Now;
                }
                SideView->SetActorLocation(Runner->GetActorLocation()+FVector(60,500,0));
                const double Elapsed = Now-RunStart;
                if (Stage == 2 && Elapsed > 2.45)
                {
                    Send(Client,EKeys::LeftMouseButton,IE_Pressed);
                    ++Stage;
                }
                if (Stage == 3 && Elapsed > 3.06)
                {
                    const FIntPoint Size = Viewport->GetSizeXY();
                    const FVector2D Target(Size.X*.90,Size.Y*.80);
                    const TSet<FKey> Held{EKeys::LeftMouseButton};
                    const FPointerEvent Move(IPlatformInputDeviceMapper::Get().GetDefaultInputDevice(), 0,
                        Target, Target, Held, EKeys::Invalid, 0.f, FModifierKeysState());
                    Viewport->OnMouseMove(FGeometry::MakeRoot(FVector2D(Size), FSlateLayoutTransform()), Move);
                    Send(Client,EKeys::LeftMouseButton,IE_Released);
                    ++Stage;
                }
                const auto* Mesh = Runner->GetMesh();
                const FVector P = Ball->GetActorLocation();
                const double Gap = (P-Runner->GetActorLocation()).Size2D();
                const float Tap = FMath::Abs(Runner->BallTap);
                if (Tap > PreviousTap)
                {
                    ++TouchCount;
                    Capture(*FString::Printf(TEXT("Tap%02d.png"),TouchCount));
                }
                else if (Elapsed > 2.85 && Elapsed < 3.34)
                    Capture(*FString::Printf(TEXT("Kick%02d.png"),++Samples));
                PreviousTap = Tap;
                if (Elapsed > 1.38)
                    UE_LOG(LogTemp,Display,TEXT("Carry %.2f phase %.2f gap %.1f tap %.2f swing %.2f left %.1f right %.1f"),Elapsed,
                        Runner->StrideCycles, Gap, Runner->BallTap, Runner->Swing,
                        Mesh->GetSocketLocation(TEXT("ball_l")).X-Runner->GetActorLocation().X,
                        Mesh->GetSocketLocation(TEXT("ball_r")).X-Runner->GetActorLocation().X);
                if (Elapsed > 3.48)
                    return Finish(World, TouchCount >= 3 && Gap > 220 && PC->ShotMatch.Get() == *Match &&
                        PC->ShotStrength > 0 && Now-PC->ShotStarted < .5, TEXT("running touches, shot and local effect"));
                Next = Now + .02;
                return;
            }
            switch (Stage)
            {
            case 2:
                Wide = Fov;
                WidePosition = Position;
                Capture(TEXT("01_Wide.png"));
                Next = Now + .2;
                break;
            case 3:
            {
                const FIntPoint Size = Viewport->GetSizeXY();
                FVector2D Pixel;
                if (!PC->ProjectWorldLocationToScreen(Ball->GetActorLocation(), Pixel) ||
                    Pixel.X < 0 || Pixel.Y < 0 || Pixel.X >= Size.X || Pixel.Y >= Size.Y)
                    return Finish(World, false, TEXT("ball outside viewport"));
                // Move the scene viewport cursor only. The system mouse remains untouched.
                const TSet<FKey> Empty;
                const FPointerEvent Move(IPlatformInputDeviceMapper::Get().GetDefaultInputDevice(), 0, Pixel,
                    Pixel, Empty, EKeys::Invalid, 0.f, FModifierKeysState());
                Viewport->OnMouseMove(FGeometry::MakeRoot(FVector2D(Size), FSlateLayoutTransform()), Move);
                FIntPoint Actual;
                Viewport->GetMousePos(Actual);
                UE_LOG(LogTemp, Display, TEXT("FutVisual projected=%s viewport=%s"), *Pixel.ToString(), *Actual.ToString());
                if (!Pixel.Equals(FVector2D(Actual), 1.)) return Finish(World, false, TEXT("cursor mismatch"));
                Send(Client, EKeys::LeftMouseButton, IE_Pressed);
                Next = Now + Rig->FocusSeconds * .5;
                break;
            }
            case 4:
                if (!bMovedWhileCharging)
                {
                    Mid = Fov;
                    if (!PC->bCharging || Rig->GetFocusTarget() != Ball || Mid >= Wide || Mid <= Wide-Rig->FovReduction)
                        return Finish(World, false, TEXT("click did not trigger charge and intermediate focus"));
                    const FIntPoint Size = Viewport->GetSizeXY();
                    const FVector2D Target(Size.X * .7, Size.Y * .4);
                    const TSet<FKey> Held{EKeys::LeftMouseButton};
                    const FPointerEvent Move(IPlatformInputDeviceMapper::Get().GetDefaultInputDevice(), 0,
                        Target, Target, Held, EKeys::Invalid, 0.f, FModifierKeysState());
                    Viewport->OnMouseMove(FGeometry::MakeRoot(FVector2D(Size), FSlateLayoutTransform()), Move);
                    bMovedWhileCharging = true;
                    Capture(TEXT("02_Transition.png"));
                    Next = Now + .08;
                    return;
                }
                Send(Client, EKeys::LeftMouseButton, IE_Released);
                Next = Now + Rig->FocusSeconds + .3;
                break;
            case 5:
            {
                Narrow = Fov;
                FVector2D Center;
                if (PC->bCharging || Rig->GetFocusTarget() != Ball || !FMath::IsNearlyEqual(Narrow, Wide-Rig->FovReduction, .1f)
                    || !PC->ProjectWorldLocationToScreen(Ball->GetActorLocation(), Center)
                    || !Center.Equals(FVector2D(Viewport->GetSizeXY())*.5, 8.))
                    return Finish(World, false, TEXT("focus not centered after release"));
                Capture(TEXT("03_Focus.png"));
                Next = Now + .2;
                break;
            }
            case 6:
                Send(Client, EKeys::Escape, IE_Pressed);
                Next = Now + Rig->ReturnSeconds * .5;
                break;
            case 7:
                Send(Client, EKeys::Escape, IE_Released);
                if (Rig->GetFocusTarget() || Fov <= Narrow || Fov >= Wide)
                    return Finish(World, false, TEXT("Escape did not blend back"));
                Capture(TEXT("04_Return.png"));
                Next = Now + Rig->ReturnSeconds + .6;
                break;
            case 8:
                if (!FMath::IsNearlyEqual(Fov, Wide, .1f) || !Position.Equals(WidePosition, 3.))
                    return Finish(World, false, TEXT("initial view not restored"));
                Capture(TEXT("05_Restored.png"));
                Next = Now + .3;
                break;
            case 9:
                Send(Client,EKeys::W,IE_Pressed);
                Next = Now+.36;
                break;
            case 10:
                if (!FMath::IsNearlyEqual(float(Match->Athletes[0]->RunVelocity.Size2D()), AFutCharacter::RunSpeed, 25.f))
                    return Finish(World, false, TEXT("unexpected running speed"));
                Capture(TEXT("06_Run.png"));
                Send(Client,EKeys::W,IE_Released);
                Send(Client,EKeys::SpaceBar,IE_Pressed);
                Next = Now+.26;
                break;
            case 11:
                Send(Client,EKeys::SpaceBar,IE_Released);
                Capture(TEXT("07_Jump.png"));
                Next=Now+.95;
                break;
            case 12:
                Send(Client,EKeys::RightMouseButton,IE_Pressed);
                Next=Now+.24;
                break;
            case 13:
                Send(Client,EKeys::RightMouseButton,IE_Released);
                Capture(TEXT("08_Slide.png"));
                Next=Now+.45;
                break;
            case 14:
                Match->Athletes[0]->Down = 1.12f;
                Next = Now + .48;
                break;
            case 15:
            {
                const auto* Mesh = Match->Athletes[0]->GetMesh();
                const double Hip = Mesh->GetSocketLocation(TEXT("pelvis")).Z;
                const double Chest = Mesh->GetSocketLocation(TEXT("spine_05")).Z;
                UE_LOG(LogTemp, Display, TEXT("FutVisual fall hip=%.1f chest=%.1f head=%.1f knees=%.1f/%.1f feet=%.1f/%.1f"), Hip, Chest,
                    Mesh->GetSocketLocation(TEXT("head")).Z, Mesh->GetSocketLocation(TEXT("calf_l")).Z,
                    Mesh->GetSocketLocation(TEXT("calf_r")).Z, Mesh->GetSocketLocation(TEXT("foot_l")).Z, Mesh->GetSocketLocation(TEXT("foot_r")).Z);
                Capture(TEXT("09_Fall.png"));
                if (Hip < 7 || Hip > 15 || Chest < 7 || Chest > 16)
                    return Finish(World, false, TEXT("fall above or below turf"));
                Next = Now + .8;
                break;
            }
            case 16:
                if (Match->Athletes[0]->GetMesh()->GetSocketLocation(TEXT("pelvis")).Z < 70)
                    return Finish(World, false, TEXT("failed to stand up"));
                BurstsBefore = Match->Athletes[0]->BurstCount;
                Send(Client,EKeys::LeftShift,IE_Pressed);
                Send(Client,EKeys::W,IE_Pressed);
                // Let the push-off surge settle back to the steady sprint pace.
                Next = Now + .9;
                break;
            case 17:
                if (Match->Athletes[0]->BurstCount == BurstsBefore)
                    return Finish(World, false, TEXT("sprint did not push off"));
                if (!FMath::IsNearlyEqual(float(Match->Athletes[0]->RunVelocity.Size2D()), AFutCharacter::SprintSpeed, 25.f))
                    return Finish(World, false, TEXT("unexpected sprint speed"));
                Send(Client,EKeys::W,IE_Released);
                Send(Client,EKeys::LeftShift,IE_Released);
                Send(Client,EKeys::D,IE_Pressed);
                // The stride check below is for running without the ball: carrying it now keeps it
                // at the boots, and the touches would read as extra footfalls.
                Match->Snapshot.Ball = Match->Athletes[0]->GetActorLocation() * FVector(1,1,0) + FVector(0,-1500,AFutBall::Radius);
                SideView = World->SpawnActor<ACameraActor>();
                SideView->GetCameraComponent()->SetFieldOfView(47.f);
                PC->SetViewTarget(SideView.Get());
                Next = Now;
                break;
            default:
            {
                const auto* Player = Match->Athletes[0].Get();
                SideView->SetActorLocation(Player->GetActorLocation() + FVector(-525,0,0));
                if (++Samples == 39) Send(Client,EKeys::LeftShift,IE_Pressed);
                if ((Samples >= 15 && Samples < 39) || (Samples >= 55 && Samples < 75))
                {
                    const auto* Mesh = Player->GetMesh();
                    const FVector Foot = Mesh->GetSocketLocation(TEXT("foot_l"));
                    const FVector Toe = Mesh->GetSocketLocation(TEXT("ball_l"));
                    // Catch a multi-cycle clip accidentally played once per stride.
                    if (Samples == 55) LastSupport = -1.;
                    if (Toe.Z > 10.) bWasPlanted = false;
                    if (!bWasPlanted && Toe.Z < 4.)
                    {
                        if (LastSupport >= 0. && Now - LastSupport < .4)
                            return Finish(World, false, *FString::Printf(TEXT("left boot planted twice in under 400 ms (ball %.0f cm away)"),
                                (Ball->GetActorLocation() - Player->GetActorLocation()).Size2D()));
                        LastSupport = Now;
                        bWasPlanted = true;
                    }
                    UE_LOG(LogTemp, Display, TEXT("Stride %d speed %.0f hip %.1f foot %.1f %.1f toe %.1f %.1f"),
                        Samples, Player->RunVelocity.Size2D(), Mesh->GetSocketLocation(TEXT("pelvis")).Z,
                        Foot.Y - Player->GetActorLocation().Y, Foot.Z, Toe.Y, Toe.Z);
                    if (Samples % 3 == 0) Capture(*FString::Printf(TEXT("Stride_%02d.png"), Samples));
                }
                Next = Now + .02;
                if (Samples < 75) return;
                return Finish(World, true, TEXT("mouse, camera, run, fall, recovery and sprint"));
            }
            }
        }
        ++Stage;
    }
};

static void Run(UWorld* World)
{
    if (!World || World->WorldType != EWorldType::Game || World->GetNetMode() != NM_Standalone) return;
    auto State = MakeShared<FRun>();
    State->Directory = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("FutVisual") /
        FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
    IFileManager::Get().MakeDirectory(*State->Directory, true);
    UE_LOG(LogTemp, Display, TEXT("FutVisual start %s"), *State->Directory);
    State->Next = World->GetRealTimeSeconds() + 2.;
    State->Timeout = State->Next + 25.;
    World->GetTimerManager().SetTimer(State->Timer,
        FTimerDelegate::CreateWeakLambda(World, [State,World]() { State->Tick(World); }), .025f, true);
}
static FAutoConsoleCommandWithWorld Command(TEXT("Fut.Visual"), TEXT("Rendered mouse and camera test. Fresh standalone only. Exits after capture."), FConsoleCommandWithWorldDelegate::CreateStatic(&Run));
}
#endif

