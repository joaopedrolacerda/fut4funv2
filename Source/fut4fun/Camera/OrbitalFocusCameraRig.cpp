#include "Camera/OrbitalFocusCameraRig.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Gameplay/FutMatch.h"
#include "Gameplay/FutArena.h"
#include "Gameplay/FutBall.h"
#include "Characters/FutCharacter.h"
#include "FutFocusable.h"
#include "FutPlayerController.h"
#include "FutSessionSubsystem.h"
#include "Curves/CurveFloat.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"

AOrbitalFocusCameraRig::AOrbitalFocusCameraRig()
{
    PrimaryActorTick.bCanEverTick = true;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Pivot")));
    Arm = CreateDefaultSubobject<USpringArmComponent>(TEXT("Damper"));
    Arm->SetupAttachment(RootComponent);
    Arm->TargetArmLength = 0;
    Arm->bDoCollisionTest = false;
    Arm->bEnableCameraLag = true;
    Arm->bEnableCameraRotationLag = true;
    Arm->CameraLagSpeed = 14;
    Arm->CameraRotationLagSpeed = 16;
    Arm->AddTickPrerequisiteActor(this);
    Lens = CreateDefaultSubobject<UCameraComponent>(TEXT("Lens"));
    Lens->SetupAttachment(Arm, USpringArmComponent::SocketName);
    Lens->bConstrainAspectRatio = false;
    Lens->SetFieldOfView(MenuFov);
    auto& PP = Lens->PostProcessSettings;
    PP.bOverride_DepthOfFieldFstop = true;
    PP.bOverride_DepthOfFieldFocalDistance = true;
    PP.DepthOfFieldFstop = 4;
    PP.DepthOfFieldFocalDistance = 730;
}

void AOrbitalFocusCameraRig::FocusOn(AActor* Target)
{
    if (!IsValid(Target) || !Target->Implements<UFutFocusable>()) Target = nullptr;
    if (bFocusing == (Target != nullptr) && Subject.Get() == Target) return;
    // Capture the current filtered POV, even halfway through a prior blend.
    FromLocation = Lens->GetComponentLocation();
    FromRotation = Lens->GetComponentQuat();
    FromFov = Lens->FieldOfView;
    FromStop = Lens->PostProcessSettings.DepthOfFieldFstop;
    FromDistance = Lens->PostProcessSettings.DepthOfFieldFocalDistance;
    Subject = Target;
    bFocusing = Target != nullptr;
    Time = 0;
}

void AOrbitalFocusCameraRig::Tick(float Dt)
{
    Super::Tick(Dt);
    auto* PC = Cast<AFutPlayerController>(GetOwner());
    if (!PC) return;
    if (!IsValid(Match))
        for (TActorIterator<AFutMatch> It(GetWorld()); It; ++It) { Match = *It; AddTickPrerequisiteActor(Match); break; }
    auto* Session = GetGameInstance()->GetSubsystem<UFutSessionSubsystem>();
    if (!IsValid(Match) && !Session->bPlaying)
    {
        if (!Presentation)
        {
            Presentation = GetWorld()->SpawnActor<AFutArena>();
            if (Presentation) Presentation->Build(Session->Settings.bNeon);
        }
        if (Presentation) Presentation->Preview(Session->P1, Session->P2);
    }
    else if (Presentation)
    {
        Presentation->HidePreview();
        Presentation->Destroy();
        Presentation = nullptr;
    }
    const int32 Seat = Session->LocalSeat;
    auto* A = IsValid(Match) && Match->Athletes.IsValidIndex(Seat) ? Match->Athletes[Seat].Get() : nullptr;
    if (!IsValid(A) || !IsValid(Match->Ball))
    {
        if (bFocusing) FocusOn(nullptr);
        bFollowing = false;
        // Keep both preview models on the open side of the menu, even on the return arc.
        const float Arc = MenuArc * FMath::Sin(FMath::DegreesToRadians(GetWorld()->GetTimeSeconds()*MenuSpeed));
        const FVector Loc = MenuTarget + FVector(-MenuRadius,0,MenuHeight).RotateAngleAxis(Arc,FVector::UpVector);
        const FVector ToModels = MenuTarget - Loc;
        const double Shift = (2.0 * MenuScreenX - 1.0) * FMath::Tan(FMath::DegreesToRadians(MenuFov*.5f));
        const FQuat Framing = ToModels.Rotation().Quaternion() * FRotator(0,-FMath::RadiansToDegrees(FMath::Atan(Shift)),0).Quaternion();
        SetActorLocationAndRotation(Loc, Framing);
        Lens->SetFieldOfView(MenuFov);
        Lens->PostProcessSettings.DepthOfFieldFocalDistance = ToModels.Size();
        return;
    }
    const FVector Attack(A->Profile.Team ? -1 : 1,0,0);
    if (!bFollowing)
    {
        Yaw = Attack.Rotation().Yaw;
        bFollowing = true;
        FromLocation = Lens->GetComponentLocation();
        FromRotation = Lens->GetComponentQuat();
        FromFov = Lens->FieldOfView;
        FromStop = Lens->PostProcessSettings.DepthOfFieldFstop;
        FromDistance = Lens->PostProcessSettings.DepthOfFieldFocalDistance;
        Time = 0;
        LastBurstCount = A->BurstCount;
    }
    if (A->BurstCount != LastBurstCount) BurstAge = 0;
    else BurstAge += Dt;
    LastBurstCount = A->BurstCount;
    if (bFocusing && (!Subject.IsValid() || A->bEliminated)) FocusOn(nullptr);
    // After a goal: orbit the scorer, then cut to a broadcast angle for the replay, then cut back.
    const auto& Snap = Match->Snapshot;
    const bool bCelebrating = !Snap.bFinished && Snap.GoalPause > AFutMatch::ReplayTime && Match->Athletes.IsValidIndex(Snap.Scorer)
        && IsValid(Match->Athletes[Snap.Scorer]);
    const uint8 NextShot = Snap.bReplay && !Snap.bFinished ? 2 : bCelebrating ? 1 : 0;
    if (NextShot != Shot)
    {
        if (bFocusing) FocusOn(nullptr);
        FromLocation = Lens->GetComponentLocation();
        FromRotation = Lens->GetComponentQuat();
        FromFov = Lens->FieldOfView;
        FromStop = Lens->PostProcessSettings.DepthOfFieldFstop;
        FromDistance = Lens->PostProcessSettings.DepthOfFieldFocalDistance;
        // A replay starts and ends on a cut, like television; the celebration glides in.
        Time = (NextShot == 2 || Shot == 2) ? 100.f : 0.f;
        if (NextShot == 1)
        {
            // Swing around the scorer from wherever the camera is to a three-quarter front view,
            // along a circle so the camera never passes through them.
            const AActor* Hero = Match->Athletes[Snap.Scorer];
            const FVector ToCamera = Lens->GetComponentLocation() - Hero->GetActorLocation();
            OrbitStartYaw = ToCamera.Rotation().Yaw;
            OrbitEndYaw = OrbitStartYaw + FMath::FindDeltaAngleDegrees(OrbitStartYaw, Hero->GetActorRotation().Yaw + 35.f);
            OrbitStartDistance = ToCamera.Size2D();
            OrbitStartHeight = Lens->GetComponentLocation().Z;
            OrbitStartLook = Lens->GetComponentLocation() + Lens->GetForwardVector() * OrbitStartDistance;
        }
        Shot = NextShot;
    }
    FVector P = A->GetActorLocation();
    P.Z = 0;
    const FVector BallPos = Match->Ball->GetActorLocation();
    const FVector Gap = BallPos-P;
    const float D = Gap.Size2D();
    const float Zoom = FMath::SmoothStep(100.f,600.f,D);
    const bool bAiming = PC->bCharging || (A->Swing > 0 && A->Swing < 1);
    const float Approach = 1-FMath::Exp(-AimRate*Dt);
    Aim = FMath::Lerp(Aim,bAiming ? 1.f : 0.f,Approach);
    int32 W,H;
    PC->GetViewportSize(W,H);
    float X,Y;
    FVector2D Cursor = FVector2D::ZeroVector;
    if (PC->bCharging)
    {
        if (PC->bUsingGamepad)
        {
            const FVector2D Stick = PC->GetGamepadStick(true);
            Cursor = FVector2D(FMath::Clamp(Stick.X, -1.f, 1.f), FMath::Clamp(-Stick.Y, -1.f, 1.f));
        }
        else if (W > 0 && H > 0 && PC->GetMousePosition(X, Y))
            Cursor = FVector2D(FMath::Clamp(2 * X / W - 1, -1.f, 1.f), FMath::Clamp(2 * Y / H - 1, -1.f, 1.f));
    }
    Pointer = FMath::Lerp(Pointer,Cursor,Approach);
    FVector Direction = FRotator(0,Yaw,0).Vector();
    if (PC->bPlayerCamera || A->bEliminated) Direction = Attack;
    else if (bAiming && D < 450) Direction = (Attack*3600-P).GetSafeNormal();
    else if (D > 280) Direction = Gap.GetSafeNormal2D();
    const float Turn = FMath::FindDeltaAngleDegrees(Yaw,float(Direction.Rotation().Yaw))*(1-FMath::Exp(-YawRate*Dt));
    Yaw = FRotator::NormalizeAxis(Yaw+FMath::Clamp(Turn,-YawLimit*Dt,YawLimit*Dt));
    const FVector Forward = FRotator(0,Yaw+Pointer.X*PointerYaw,0).Vector();
    const FVector Right(-Forward.Y,Forward.X,0);
    const float CloseAim = Aim*(1-Zoom);
    FVector Offset = PC->bPlayerCamera ? PlayerOffset : FMath::Lerp(FMath::Lerp(NearOffset,FarOffset,Zoom), AimOffset,CloseAim);
    const float Ahead = PC->bPlayerCamera ? PlayerLook : FMath::Lerp(FMath::Lerp(NearLook,FarLook,Zoom), AimLook,CloseAim);
    FVector Look = P+Forward*(Ahead-Pointer.Y*PointerReach)+FVector(0,0,PC->bPlayerCamera ? PlayerViewHeight : BallViewHeight);
    FVector Anchor = P;
    if (A->bEliminated)
    {
        // A high, stable view keeps the play visible after losing control.
        Anchor = Look = FVector(BallPos.X, BallPos.Y, 50);
        Offset = FVector(-1050, 0, 1160);
    }
    if (bFocusing)
    {
        Anchor = Look = IFutFocusable::Execute_GetFocusPoint(Subject.Get());
        Offset = FocusOffset;
    }
    FVector Goal = Anchor+Forward*Offset.X+Right*Offset.Y+FVector(0,0,Offset.Z);
    float ShotZoom = 0.f;
    if (Shot == 1)
    {
        const float Swing = FMath::SmoothStep(0.f, 1.1f, Time + Dt);
        const FVector Hero = Match->Athletes[Snap.Scorer]->GetActorLocation() - FVector(0,0,92);
        const float OrbitYaw = FMath::Lerp(OrbitStartYaw, OrbitEndYaw, Swing) + CelebrateOrbit * Time * Swing;
        const float Radius = FMath::Lerp(OrbitStartDistance, CelebrateDistance, Swing);
        Goal = Hero + FRotator(0, OrbitYaw, 0).Vector() * Radius;
        Goal.Z = FMath::Lerp(OrbitStartHeight, CelebrateHeight, Swing);
        Look = FMath::Lerp(OrbitStartLook, Hero + FVector(0,0,115), Swing);
        ShotZoom = 18.f * Swing;
    }
    else if (Shot == 2)
    {
        // Watch from the touchline nearer the camera's side, trailing the ball like a TV camera.
        const double Sign = Lens->GetComponentLocation().Y >= 0 ? 1. : -1.;
        Goal = FVector(BallPos.X * .82, Sign * ReplaySide, ReplayHeight);
        Look = BallPos;
        ShotZoom = ReplayZoom;
    }
    const float Ratio = H > 0 ? float(W)/H : 16.f/9.f;
    const float Horizontal = 2*FMath::RadiansToDegrees(FMath::Atan(FMath::Tan(FMath::DegreesToRadians(VerticalFov*.5f))*Ratio));
    Time += Dt;
    const float T = FMath::Min(1.f,Time/FMath::Max(.05f,bFocusing || Shot == 1 ? FocusSeconds : ReturnSeconds));
    float Weight = Shot == 1 ? 1.f : FMath::InterpEaseInOut(0.f,1.f,T,FMath::Max(1.f,BlendExp));
    if (Ease && Shot != 1)
    {
        float Start, End;
        Ease->GetTimeRange(Start, End);
        const float Low = Ease->GetFloatValue(Start), High = Ease->GetFloatValue(End);
        if (!FMath::IsNearlyEqual(Low, High))
            Weight = FMath::Clamp((Ease->GetFloatValue(FMath::Lerp(Start, End, T))-Low)/(High-Low),0.f,1.f);
    }
    SetActorLocationAndRotation(FMath::Lerp(FromLocation,Goal,Weight),
        FQuat::Slerp(FromRotation,(Look-Goal).Rotation().Quaternion(),Weight));
    const float Kick = bFocusing ? 0.f : BurstFovKick * FMath::SmoothStep(0.f,.08f,BurstAge) * (1-FMath::SmoothStep(.12f,.6f,BurstAge));
    Lens->SetFieldOfView(Shot == 1 ? FMath::Lerp(FromFov, Horizontal - ShotZoom, FMath::SmoothStep(0.f, 1.1f, Time))
        : FMath::Lerp(FromFov,Horizontal-(bFocusing ? FovReduction : ShotZoom),Weight) + (Shot ? 0.f : Kick));
    auto& PP = Lens->PostProcessSettings;
    PP.DepthOfFieldFstop = FMath::Lerp(FromStop,bFocusing ? FocusAperture : WideAperture,Weight);
    const float FocusDistance = FVector::Distance(Lens->GetComponentLocation(),bFocusing || Shot == 1 ? Look : BallPos);
    PP.DepthOfFieldFocalDistance = FMath::FInterpTo(PP.DepthOfFieldFocalDistance,FMath::Lerp(FromDistance,FocusDistance,Weight),Dt,DofRate);
}

