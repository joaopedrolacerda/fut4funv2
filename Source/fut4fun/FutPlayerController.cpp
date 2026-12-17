#include "FutPlayerController.h"
#include "FutFocusable.h"
#include "FutSessionSubsystem.h"
#include "Gameplay/FutMatch.h"
#include "Characters/FutCharacter.h"
#include "Gameplay/FutBall.h"
#include "Camera/OrbitalFocusCameraRig.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "EngineUtils.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputKeyEventArgs.h"
#include "UnrealClient.h"
#include "Kismet/GameplayStatics.h"

void AFutPlayerController::ClientShotEffect_Implementation(AFutMatch* Match, FVector_NetQuantize Origin, float Strength)
{
    ShotMatch = Match;
    ShotOrigin = Origin;
    ShotStrength = Strength;
    ShotStarted = GetWorld()->GetTimeSeconds();
}

AFutPlayerController::AFutPlayerController()
{
    bAutoManageActiveCameraTarget = false;
    bShowMouseCursor = true;
}
void AFutPlayerController::BeginPlay()
{
    Super::BeginPlay();
    if (!IsLocalController()) return;
    ApplyCursor();
    Rig = GetWorld()->SpawnActor<AOrbitalFocusCameraRig>();
    if (Rig)
    {
        Rig->SetOwner(this);
        SetViewTargetWithBlend(Rig, 0.6f, VTBlend_EaseInOut, 2.f);
    }
}
void AFutPlayerController::ApplyCursor()
{
    auto* S = GetGameInstance()->GetSubsystem<UFutSessionSubsystem>();
    FInputModeGameAndUI Mode;
    Mode.SetHideCursorDuringCapture(false);
    Mode.SetLockMouseToViewportBehavior(S->bLockCursor && S->bPlaying ? EMouseLockMode::LockAlways : EMouseLockMode::DoNotLock);
    SetInputMode(Mode);
    bShowMouseCursor = true;
}
void AFutPlayerController::SetupInputComponent()
{
    Super::SetupInputComponent();
    auto* Input = CastChecked<UEnhancedInputComponent>(InputComponent);
    auto* Sub = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer());
    if (!Sub) return;
    if (Context) Sub->RemoveMappingContext(Context);
    Actions.Reset();
    Context = NewObject<UInputMappingContext>(this);
    auto Bind = [this](FKey Key, FKey Alternative)
    {
        auto* Action = NewObject<UInputAction>(this);
        Action->ValueType = EInputActionValueType::Boolean;
        Action->bTriggerWhenPaused = true;
        Actions.Add(Action);
        Context->MapKey(Action, Key);
        Context->MapKey(Action, Alternative);
        return Action;
    };
    auto* Shoot = Bind(EKeys::LeftMouseButton, EKeys::Gamepad_RightTrigger);
    Input->BindAction(Shoot, ETriggerEvent::Started, this, &ThisClass::ShootStart);
    Input->BindAction(Shoot, ETriggerEvent::Completed, this, &ThisClass::ShootEnd);
    auto* CancelAction = Bind(EKeys::Escape, EKeys::Gamepad_FaceButton_Right);
    Context->MapKey(CancelAction, EKeys::Gamepad_Special_Right);
    Input->BindAction(CancelAction, ETriggerEvent::Started, this, &ThisClass::Cancel);
    Sub->AddMappingContext(Context, 0);
}
bool AFutPlayerController::InputKey(const FInputKeyEventArgs& Args)
{
    // Preserve the viewport pixel at button-down, before capture or subsequent cursor motion.
    if (Args.Key == EKeys::LeftMouseButton && (Args.Event == IE_Pressed || Args.Event == IE_DoubleClick))
    {
        PressPixel.Reset();
        if (Args.Viewport)
        {
            FIntPoint Pixel;
            Args.Viewport->GetMousePos(Pixel);
            const FIntPoint Extent = Args.Viewport->GetSizeXY();
            if (Pixel.X >= 0 && Pixel.Y >= 0 && Pixel.X < Extent.X && Pixel.Y < Extent.Y)
                PressPixel = FVector2D(Pixel);
        }
    }
    if (Args.Key.IsGamepadKey())
    {
        if (Args.Event == IE_Pressed || (Args.Key.IsAnalog() && FMath::Abs(Args.AmountDepressed) >= .22f))
        {
            bUsingGamepad = true;
            PressPixel.Reset();
        }
    }
    else if (Args.Event == IE_Pressed || ((Args.Key == EKeys::MouseX || Args.Key == EKeys::MouseY) && FMath::Abs(Args.AmountDepressed) > 1.5f))
    {
        bUsingGamepad = false;
    }
    if (Args.Key == EKeys::Gamepad_RightTrigger && Args.Event == IE_Pressed) PressPixel.Reset();
    return Super::InputKey(Args);
}

FVector2D AFutPlayerController::GetGamepadStick(bool bRight) const
{
    const FVector2D Raw(
        GetInputAnalogKeyState(bRight ? EKeys::Gamepad_RightX : EKeys::Gamepad_LeftX),
        GetInputAnalogKeyState(bRight ? EKeys::Gamepad_RightY : EKeys::Gamepad_LeftY));
    const float Mag = Raw.Size();
    constexpr float Deadzone = .18f;
    if (Mag <= Deadzone) return FVector2D::ZeroVector;
    const float Scaled = FMath::Clamp((Mag - Deadzone) / (1.f - Deadzone), 0.f, 1.f);
    return (Raw / Mag) * Scaled;
}
void AFutPlayerController::FlushPressedKeys()
{
    PressPixel.Reset();
    bCharging = bSecondCharge = false;
    Power = SecondPower = 0.f;
    Super::FlushPressedKeys();
}
static bool FutCanCharge(UWorld* World, int32 Index)
{
    for (TActorIterator<AFutMatch> It(World); It; ++It)
    {
        if (It->Snapshot.bFinished || It->Snapshot.Countdown > 0 || It->Snapshot.GoalPause > 0 || !It->Athletes.IsValidIndex(Index)) continue;
        const auto* Athlete = It->Athletes[Index].Get();
        if (IsValid(Athlete) && !Athlete->bEliminated && Athlete->Down <= 0 && Athlete->Slide <= 0) return true;
    }
    return false;
}
void AFutPlayerController::ShootStart()
{
    const TOptional<FVector2D> Click = PressPixel;
    PressPixel.Reset();
    if (!GetGameInstance()->GetSubsystem<UFutSessionSubsystem>()->bPlaying || UGameplayStatics::IsGamePaused(this)) return;
    bCharging = FutCanCharge(GetWorld(), Seat);
    Power = 0.f;
    FHitResult Hit;
    if (Rig && !bUsingGamepad && (Click.IsSet() ? GetHitResultAtScreenPosition(Click.GetValue(), ECC_Visibility, false, Hit)
        : GetHitResultUnderCursorByChannel(UEngineTypes::ConvertToTraceType(ECC_Visibility), false, Hit))
        && Hit.GetActor() && Hit.GetActor()->Implements<UFutFocusable>())
    {
        Focused = Hit.GetActor();
        Rig->FocusOn(Focused);
    }
}
void AFutPlayerController::ShootEnd()
{
    if (bCharging && GetGameInstance()->GetSubsystem<UFutSessionSubsystem>()->bPlaying && !UGameplayStatics::IsGamePaused(this))
    {
        FFutPlayerInput Frame = ReadInput(false);
        Frame.bShoot = true;
        Frame.bCharging = false;
        ServerAction(Frame);
    }
    Power = 0.f;
    bCharging = false;
}
void AFutPlayerController::CancelFocus()
{
    Focused = nullptr;
    if (Rig) Rig->FocusOn(nullptr);
}
void AFutPlayerController::Cancel()
{
    auto* S = GetGameInstance()->GetSubsystem<UFutSessionSubsystem>();
    if (!S->bPlaying) return;
    if (IsValid(Focused)) { CancelFocus(); return; }
    if (GetNetMode() == NM_Standalone)
    {
        FlushPressedKeys();
        UGameplayStatics::SetGamePaused(this, !UGameplayStatics::IsGamePaused(this));
        OnPauseChanged.Broadcast();
    }
}
FFutPlayerInput AFutPlayerController::ReadInput(bool bSecond) const
{
    FFutPlayerInput F;
    F.Power = bSecond ? SecondPower : Power;
    F.bCharging = bSecond ? bSecondCharge : bCharging;
    if (bSecond)
    {
        F.Move = FVector2D(IsInputKeyDown(EKeys::Up) - IsInputKeyDown(EKeys::Down),
                           IsInputKeyDown(EKeys::Right) - IsInputKeyDown(EKeys::Left)).GetSafeNormal();
        F.Aim = FVector2D::ZeroVector;
        F.bSprint = IsInputKeyDown(EKeys::NumPadZero);
        F.bLob = IsInputKeyDown(EKeys::LeftControl) || IsInputKeyDown(EKeys::RightControl);
        F.bSlide = WasInputKeyJustPressed(EKeys::Decimal);
        F.bJump = WasInputKeyJustPressed(EKeys::NumPadOne);
        return F;
    }
    F.bLob = IsInputKeyDown(EKeys::LeftControl) || IsInputKeyDown(EKeys::RightControl) || IsInputKeyDown(EKeys::Gamepad_LeftTrigger);
    F.bSprint = IsInputKeyDown(EKeys::LeftShift) || IsInputKeyDown(EKeys::Gamepad_LeftShoulder);
    F.bSlide = WasInputKeyJustPressed(EKeys::RightMouseButton) || WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Left);
    F.bJump = WasInputKeyJustPressed(EKeys::SpaceBar) || WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Bottom);
    FVector View;
    FRotator Rot;
    GetPlayerViewPoint(View, Rot);
    const FVector2D Forward = FVector2D(Rot.Vector()).GetSafeNormal();
    const FVector2D Right(-Forward.Y, Forward.X);
    const FVector2D LeftStick = GetGamepadStick(false);
    const FVector2D RightStick = GetGamepadStick(true);
    F.Move = (Forward * (IsInputKeyDown(EKeys::W) - IsInputKeyDown(EKeys::S) + LeftStick.Y)
        + Right * (IsInputKeyDown(EKeys::D) - IsInputKeyDown(EKeys::A) + LeftStick.X)).GetClampedToMaxSize(1.);
    F.Aim = Forward;
    if (bUsingGamepad)
    {
        if (RightStick.SizeSquared() > .02f)
            F.Aim = (Forward * RightStick.Y + Right * RightStick.X).GetSafeNormal();
        else if (F.Move.SizeSquared() > .02f)
            F.Aim = F.Move.GetSafeNormal();
    }
    else
    {
        FVector Origin, Ray;
        if (DeprojectMousePositionToWorld(Origin, Ray) && Ray.Z < -0.001)
        {
            for (TActorIterator<AFutBall> It(GetWorld()); It; ++It)
            {
                const FVector Ball = It->GetActorLocation();
                const FVector2D Aim(Origin + Ray * ((Ball.Z - Origin.Z) / Ray.Z) - Ball);
                if (Aim.Size() > 5.) F.Aim = Aim.GetSafeNormal();
                break;
            }
        }
    }
    return F;
}
void AFutPlayerController::PlayerTick(float DeltaTime)
{
    Super::PlayerTick(DeltaTime);
    auto* S = GetGameInstance()->GetSubsystem<UFutSessionSubsystem>();
    if (!S->bPlaying) return;
    if (WasInputKeyJustPressed(EKeys::F1)) return S->Leave();
    if (UGameplayStatics::IsGamePaused(this)) return;
    bool bMatchFinished = false;
    for (TActorIterator<AFutMatch> It(GetWorld()); It; ++It) { bMatchFinished = It->Snapshot.bFinished; break; }
    if (WasInputKeyJustPressed(EKeys::Q) || (!bMatchFinished && WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Top)))
        bPlayerCamera = !bPlayerCamera;
    if (HasAuthority() && bMatchFinished && (WasInputKeyJustPressed(EKeys::R) || WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Top)))
        for (TActorIterator<AFutMatch> It(GetWorld()); It; ++It) It->RestartIfFinished();
    if (bCharging && !FutCanCharge(GetWorld(), Seat)) { bCharging = false; Power = 0.f; }
    if (WasInputKeyJustPressed(EKeys::F2))
    {
        S->bLockCursor = !S->bLockCursor;
        ApplyCursor();
        OnPreferencesChanged.Broadcast();
    }
    if (WasInputKeyJustPressed(EKeys::M))
    {
        S->bCrowd = !S->bCrowd;
        OnPreferencesChanged.Broadcast();
    }
    if (bCharging) Power = FMath::Min(1.f, Power + DeltaTime / .78f);
    auto Frame = ReadInput(false);
    SendTimer -= DeltaTime;
    if (Frame.bJump || Frame.bSlide) ServerAction(Frame);
    else if (HasAuthority() || SendTimer <= 0.f)
    {
        ServerMove(Frame);
        SendTimer = 1.f/60.f;
    }
    if (S->Settings.Mode == EFutMode::Local)
    {
        if (bSecondCharge && !FutCanCharge(GetWorld(), 1)) { bSecondCharge = false; SecondPower = 0.f; }
        if (WasInputKeyJustPressed(EKeys::Enter)) bSecondCharge = FutCanCharge(GetWorld(), 1);
        if (bSecondCharge) SecondPower = FMath::Min(1.f, SecondPower + DeltaTime / .78f);
        auto Other = ReadInput(true);
        if (bSecondCharge && WasInputKeyJustReleased(EKeys::Enter))
        {
            Other.bShoot = true;
            Other.bCharging = bSecondCharge = false;
            SecondPower = 0.f;
        }
        Deliver(1, Other);
    }
}
void AFutPlayerController::Deliver(int32 Index, FFutPlayerInput Frame)
{
    if (Frame.Aim.ContainsNaN() || Frame.Move.ContainsNaN() || !FMath::IsFinite(Frame.Power)) return;
    Frame.Power = FMath::Clamp(Frame.Power, 0.f, 1.f);
    Frame.Move = Frame.Move.GetClampedToMaxSize(1.);
    Frame.Aim = Frame.Aim.GetSafeNormal();
    for (TActorIterator<AFutMatch> It(GetWorld()); It; ++It) It->SubmitInput(Index, Frame);
}
void AFutPlayerController::ServerMove_Implementation(FFutPlayerInput Frame)
{
    Frame.bShoot = Frame.bJump = Frame.bSlide = false;
    Deliver(Seat, Frame);
}
void AFutPlayerController::ServerAction_Implementation(FFutPlayerInput Frame)
{
    Deliver(Seat, Frame);
}
void AFutPlayerController::ClientRoom_Implementation(const FFutMatchSettings& Rules, const TArray<FFutPlayerProfile>& Profiles, int32 MySeat, bool bMatch)
{
    auto* S = GetGameInstance()->GetSubsystem<UFutSessionSubsystem>();
    S->Settings = Rules;
    S->Settings.Mode = EFutMode::Client;
    S->Players = Profiles;
    S->LocalSeat = Seat = MySeat;
    S->bPlaying = bMatch;
    if (!bSyncedInitialProfile && !bMatch && Profiles.IsValidIndex(MySeat))
    {
        bSyncedInitialProfile = true;
        S->P1.Seat = MySeat;
        S->P1.Team = Profiles[MySeat].Team;
        ServerProfile(S->P1);
    }
    S->OnRoomChanged.Broadcast();
    if (bMatch) S->OnMatchStarted.Broadcast(Profiles.Num(), MySeat, Rules.GoalLimit);
}
void AFutPlayerController::ServerProfile_Implementation(const FFutPlayerProfile& Profile)
{
    auto* S = GetGameInstance()->GetSubsystem<UFutSessionSubsystem>();
    if (S->bPlaying || !S->Players.IsValidIndex(Seat)) return;
    auto& P = S->Players[Seat];
    P.DisplayName = Profile.DisplayName.Left(24).TrimStartAndEnd();
    P.RosterIndex = FMath::Clamp(Profile.RosterIndex, 0, 11);
    P.bCustom = Profile.bCustom;
    P.ShirtNumber = FMath::Clamp(Profile.ShirtNumber, 1, 99);
    P.SkinIndex = FMath::Clamp(Profile.SkinIndex, 0, 5);
    P.HairStyle = FMath::Clamp(Profile.HairStyle, 0, 4);
    P.HairColor = FMath::Clamp(Profile.HairColor, 0, 4);
    const int32 Team = FMath::Clamp(Profile.Team, 0, 1);
    int32 Count = 0;
    for (const auto& Other : S->Players) Count += Other.Team == Team;
    if (Count < 4) P.Team = Team;
    S->SyncRoom();
}
