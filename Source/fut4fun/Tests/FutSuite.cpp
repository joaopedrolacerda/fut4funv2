#include "CoreMinimal.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "AudioDevice.h"
#include "Containers/Ticker.h"
#include "UObject/UObjectIterator.h"
#include "Camera/CameraComponent.h"
#include "Camera/OrbitalFocusCameraRig.h"
#include "Characters/FutCharacter.h"
#include "Components/AudioComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "FutPlayerController.h"
#include "FutSessionSubsystem.h"
#include "Gameplay/FutBall.h"
#include "Gameplay/FutMatch.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "InputKeyEventArgs.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Slate/SceneViewport.h"
#include "Sound/SoundWave.h"
#include "Systems/FutAudioSubsystem.h"
#include "TimerManager.h"
#include "UnrealClient.h"

namespace FutTestSuite
{
static void SendKey(UGameViewportClient* Client, const FKey& Key, EInputEvent Event, float Value = 1.f)
{
    if (!Client || !Client->GetGameViewport()) return;
    const auto Device = IPlatformInputDeviceMapper::Get().GetDefaultInputDevice();
    Client->InputKey(FInputKeyEventArgs(Client->GetGameViewport(), Device, Key, Event, Value, false, FPlatformTime::Cycles64()));
}

static void SendAxis(UGameViewportClient* Client, const FKey& Key, float Value)
{
    if (!Client || !Client->GetGameViewport()) return;
    const auto Device = IPlatformInputDeviceMapper::Get().GetDefaultInputDevice();
    Client->InputKey(FInputKeyEventArgs(Client->GetGameViewport(), Device, Key, IE_Axis, Value, false, FPlatformTime::Cycles64()));
}

static void RunAudio(UWorld* World)
{
    if (!World || World->WorldType != EWorldType::Game) return;
    auto* Session = World->GetGameInstance()->GetSubsystem<UFutSessionSubsystem>();
    auto* Audio = World->GetGameInstance()->GetSubsystem<UFutAudioSubsystem>();
    FAudioDeviceHandle Device = World->GetAudioDevice();
    if (!Session || !Audio || !Device.IsValid())
    {
        UE_LOG(LogTemp, Error, TEXT("FutAudio FAIL audio device or subsystem missing (did you pass -nosound?)"));
        FPlatformMisc::RequestExit(false);
        return;
    }

    static const TCHAR* SoundNames[] = {TEXT("Click"), TEXT("Hover"), TEXT("Kick"), TEXT("Post"), TEXT("Goal"), TEXT("Crowd"),
        TEXT("KickHard"), TEXT("Receive"), TEXT("Tap"), TEXT("Net"), TEXT("Whistle"), TEXT("WhistleEnd"), TEXT("Ooh"),
        TEXT("Kick2"), TEXT("Kick3"), TEXT("KickHard2"), TEXT("KickHard3"), TEXT("Receive2"), TEXT("Receive3"),
        TEXT("Tap2"), TEXT("Tap3"), TEXT("Tap4"), TEXT("Ooh2")};
    constexpr int32 SoundCount = UE_ARRAY_COUNT(SoundNames);
    int32 LoadedCount = 0;
    bool bCrowdLoops = false;
    for (const TCHAR* Name : SoundNames)
    {
        const FString Path = FString::Printf(TEXT("/Game/Fut4Fun/Audio/S_%s.S_%s"), Name, Name);
        if (auto* Wave = LoadObject<USoundBase>(nullptr, *Path, nullptr, LOAD_NoWarn))
        {
            ++LoadedCount;
            if (FCString::Strcmp(Name, TEXT("Crowd")) == 0)
            {
                if (const auto* SW = Cast<USoundWave>(Wave)) bCrowdLoops = SW->IsLooping();
            }
        }
    }

    Session->Volume = 0.85f;
    Session->bCrowd = true;
    Session->bPlaying = true;
    const double ClockBefore = Device->GetAudioClock();
    const bool bMuted = Device->IsAudioDeviceMuted();
    Audio->PlayUI(true, nullptr);
    Audio->PlayUI(false, nullptr);
    Audio->PlayImpact(2100.f, false);
    Audio->PlayImpact(1900.f, true);
    Audio->PlayGoal();
    for (EFutCue Cue : {EFutCue::Receive, EFutCue::Tap, EFutCue::Ooh, EFutCue::Whistle})
        Audio->PlayCue(Cue, .8f);
    Audio->PlayCue(EFutCue::Kick, 2800.f);
    Audio->RefreshCrowd();

    FTimerHandle CheckTimer;
    World->GetTimerManager().SetTimer(CheckTimer, FTimerDelegate::CreateWeakLambda(World, [World, Session, Audio, LoadedCount, bCrowdLoops, ClockBefore, bMuted, SoundCount]()
    {
        FAudioDeviceHandle Handle = World->GetAudioDevice();
        const double ClockAfter = Handle.IsValid() ? Handle->GetAudioClock() : 0.0;
        const FString MixerName = Handle.IsValid() ? (Handle->IsAudioDeviceMuted() ? TEXT("Muted") : TEXT("Active")) : TEXT("None");
        int32 PlayingComponents = 0;
        for (TObjectIterator<UAudioComponent> It; It; ++It)
            if (It->GetWorld() == World && It->IsPlaying()) ++PlayingComponents;

        Session->bPlaying = false;
        Audio->RefreshCrowd();

        const bool bOk = LoadedCount == SoundCount && bCrowdLoops && Handle.IsValid() && !bMuted && (ClockAfter > ClockBefore) && PlayingComponents > 0;
        UE_LOG(LogTemp, Display, TEXT("FutAudio %s sounds=%d/%d crowdLoop=%d muted=%d mixerClock=%.3f->%.3f activeComponents=%d class=%s"),
            bOk ? TEXT("PASS") : TEXT("FAIL"), LoadedCount, SoundCount, bCrowdLoops ? 1 : 0, bMuted ? 1 : 0, ClockBefore, ClockAfter, PlayingComponents, *MixerName);
        FPlatformMisc::RequestExit(false);
    }), 0.45f, false);
}

static void RunGamepad(UWorld* World)
{
    if (!World || World->WorldType != EWorldType::Game || World->GetNetMode() != NM_Standalone) return;
    auto* Session = World->GetGameInstance()->GetSubsystem<UFutSessionSubsystem>();
    Session->StartMatch(EFutMode::Local);

    const bool bHardwarePad = FSlateApplication::IsInitialized() && FSlateApplication::Get().IsGamepadAttached();
    UE_LOG(LogTemp, Display, TEXT("FutGamepad hardwareAttached=%d (testing input pipeline via simulated controller events)"),
        bHardwarePad ? 1 : 0);

    struct FPadState { int32 Step = 0; double Next = 0; double Timeout = 0; bool bDeadzoneOk = false; bool bStickMoveOk = false; bool bTriggerOk = false; bool bCamOk = false; bool bPauseOk = false; bool bMouseReturnOk = false; };
    auto State = MakeShared<FPadState>();
    State->Next = FPlatformTime::Seconds() + 0.5;
    State->Timeout = FPlatformTime::Seconds() + 12.0;
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(World, [World, State](float) -> bool
    {
        const double Now = FPlatformTime::Seconds();
        if (Now > State->Timeout)
        {
            UE_LOG(LogTemp, Error, TEXT("FutGamepad FAIL timeout at step %d"), State->Step);
            FPlatformMisc::RequestExit(false);
            return false;
        }
        if (Now < State->Next) return true;
        State->Next = Now + 0.16;

        auto* PC = Cast<AFutPlayerController>(World->GetFirstPlayerController());
        auto* Client = World->GetGameViewport();
        if (!PC || !PC->Rig || !Client || !Client->GetGameViewport()) return true;

        switch (State->Step)
        {
        case 0:
            // Below 0.18 deadzone should NOT hijack or move
            SendAxis(Client, EKeys::Gamepad_LeftX, 0.08f);
            SendAxis(Client, EKeys::Gamepad_LeftY, 0.09f);
            SendAxis(Client, EKeys::Gamepad_RightX, 0.07f);
            SendAxis(Client, EKeys::Gamepad_RightY, 0.05f);
            break;
        case 1:
            State->bDeadzoneOk = PC->GetGamepadStick(false).IsNearlyZero() && PC->GetGamepadStick(true).IsNearlyZero() && !PC->bUsingGamepad;
            // Drive real stick + RightTrigger charge + Y camera toggle
            SendAxis(Client, EKeys::Gamepad_LeftX, 0.85f);
            SendAxis(Client, EKeys::Gamepad_LeftY, 0.65f);
            SendAxis(Client, EKeys::Gamepad_RightX, 0.90f);
            SendKey(Client, EKeys::Gamepad_RightTrigger, IE_Pressed, 1.f);
            SendKey(Client, EKeys::Gamepad_FaceButton_Top, IE_Pressed, 1.f);
            break;
        case 2:
            State->bStickMoveOk = PC->GetGamepadStick(false).Size() > 0.7f && PC->bUsingGamepad;
            // Ensure pulling RT on gamepad did NOT accidentally trace idle mouse cursor for focus!
            State->bTriggerOk = PC->bCharging && (PC->Rig->GetFocusTarget() == nullptr);
            State->bCamOk = PC->bPlayerCamera;
            SendKey(Client, EKeys::Gamepad_RightTrigger, IE_Released, 0.f);
            SendKey(Client, EKeys::Gamepad_FaceButton_Top, IE_Released, 0.f);
            SendKey(Client, EKeys::Gamepad_FaceButton_Bottom, IE_Pressed, 1.f);
            SendKey(Client, EKeys::Gamepad_Special_Right, IE_Pressed, 1.f);
            break;
        case 3:
            State->bPauseOk = UGameplayStatics::IsGamePaused(PC);
            SendKey(Client, EKeys::Gamepad_FaceButton_Bottom, IE_Released, 0.f);
            SendKey(Client, EKeys::Gamepad_Special_Right, IE_Released, 0.f);
            SendKey(Client, EKeys::Gamepad_Special_Right, IE_Pressed, 1.f); // unpause while paused
            SendAxis(Client, EKeys::Gamepad_LeftX, 0.f);
            SendAxis(Client, EKeys::Gamepad_LeftY, 0.f);
            SendAxis(Client, EKeys::Gamepad_RightX, 0.f);
            break;
        case 4:
            SendKey(Client, EKeys::Gamepad_Special_Right, IE_Released, 0.f);
            SendKey(Client, EKeys::W, IE_Pressed, 1.f);
            break;
        case 5:
            State->bMouseReturnOk = !PC->bUsingGamepad && !UGameplayStatics::IsGamePaused(PC);
            SendKey(Client, EKeys::W, IE_Released, 0.f);
            {
                const bool bPass = State->bDeadzoneOk && State->bStickMoveOk && State->bTriggerOk
                    && State->bCamOk && State->bPauseOk && State->bMouseReturnOk;
                UE_LOG(LogTemp, Display, TEXT("FutGamepad %s deadzone=%d stick=%d triggerNoCursorHijack=%d camY=%d pauseStart=%d kbReturn=%d"),
                    bPass ? TEXT("PASS") : TEXT("FAIL"),
                    State->bDeadzoneOk, State->bStickMoveOk, State->bTriggerOk, State->bCamOk, State->bPauseOk, State->bMouseReturnOk);
                FPlatformMisc::RequestExit(false);
                return false;
            }
        }
        ++State->Step;
        return true;
    }));
}

static FString DefaultInviteFile()
{
    return FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("FutNet") / TEXT("invite.txt"));
}

static void RunNetHost(UWorld* World, const TArray<FString>& Args)
{
    if (!World || World->WorldType != EWorldType::Game || World->GetNetMode() != NM_Standalone) return;
    const FString InviteFile = Args.Num() > 0 ? Args[0] : DefaultInviteFile();
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(InviteFile), true);
    IFileManager::Get().Delete(*InviteFile);

    auto* Session = World->GetGameInstance()->GetSubsystem<UFutSessionSubsystem>();
    Session->P1.DisplayName = TEXT("Host10");
    Session->P1.bCustom = true;
    Session->P1.ShirtNumber = 10;
    Session->P1.SkinIndex = 2;
    Session->P1.HairStyle = 3;
    Session->P1.HairColor = 1;
    Session->Settings.bNeon = true;
    Session->Host();

    struct FHostState { bool bWritten = false; int32 Phase = 0; double Start = 0; FVector InitialBall = FVector::ZeroVector; bool bPass = false; };
    auto State = MakeShared<FHostState>();
    State->Start = World->GetRealTimeSeconds();
    auto TimerPtr = MakeShared<FTimerHandle>();
    World->GetTimerManager().SetTimer(*TimerPtr, FTimerDelegate::CreateWeakLambda(World, [World, Session, State, TimerPtr, InviteFile]() mutable
    {
        if (!State->bWritten && !Session->Invite.IsEmpty())
        {
            State->bWritten = true;
            FFileHelper::SaveStringToFile(Session->Invite, *InviteFile);
            UE_LOG(LogTemp, Display, TEXT("FutNetHost listening invite=%s status=%s file=%s"), *Session->Invite, *Session->TunnelStatus, *InviteFile);
        }
        const double Elapsed = World->GetRealTimeSeconds() - State->Start;
        if (Elapsed > 240.0)
        {
            UE_LOG(LogTemp, Error, TEXT("FutNetHost FAIL timeout phase=%d players=%d"), State->Phase, Session->Players.Num());
            World->GetTimerManager().ClearTimer(*TimerPtr);
            FPlatformMisc::RequestExit(false);
            return;
        }
        if (State->Phase == 0)
        {
            if (Session->Players.Num() >= 2 && Session->Players[1].bCustom && Session->Players[1].ShirtNumber == 7)
            {
                Session->StartMatch(EFutMode::Host);
                if (Session->bPlaying)
                {
                    State->Phase = 1;
                    State->Start = World->GetRealTimeSeconds();
                }
            }
        }
        else if (State->Phase == 1)
        {
            if (Elapsed < 1.2) return;
            TActorIterator<AFutMatch> Match(World);
            if (Match && Match->Athletes.Num() >= 2 && Match->Ball)
            {
                const auto& P0 = Match->Athletes[0]->Profile;
                const auto& P1 = Match->Athletes[1]->Profile;
                const bool bMovedOrValid = Match->Athletes[1]->RunVelocity.Size() > 1.f
                    || (Match->Athletes[1]->GetActorLocation() - FVector(1200, 0, 92)).Size2D() > 10.f
                    || Elapsed > 2.2;
                if (!bMovedOrValid) return;
                const bool bProfilesOk = P0.bCustom && P0.ShirtNumber == 10 && P1.bCustom && P1.ShirtNumber == 7 && P1.HairStyle == 2;
                FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("FutNet") / TEXT("Host.png"), true, false);
                State->bPass = bProfilesOk;
                State->Phase = 2;
                State->Start = World->GetRealTimeSeconds();
                UE_LOG(LogTemp, Display, TEXT("FutNetHost %s p0=#%02d p1=#%02d p1Vel=%.1f ball=%s"),
                    bProfilesOk ? TEXT("PASS") : TEXT("FAIL"),
                    P0.ShirtNumber, P1.ShirtNumber, Match->Athletes[1]->RunVelocity.Size(), *Match->Ball->GetActorLocation().ToString());
            }
        }
        else if (State->Phase == 2)
        {
            // Score for the host so the guest can check the goal, the celebration and the replay.
            // The guest runs to the ball first, once the countdown is over.
            if (Elapsed < 5.5) return;
            TActorIterator<AFutMatch> Match(World);
            if (Match) Match->DebugLaunchBall(FVector(3200, 0, 60), FVector(2600, 0, 0), 0);
            State->Phase = 3;
            State->Start = World->GetRealTimeSeconds();
        }
        else if (State->Phase == 3)
        {
            TActorIterator<AFutMatch> Match(World);
            // Close the room once the replay is on, so the guest sees the farewell.
            if ((Match && Match->Snapshot.bReplay && Match->Snapshot.GoalPause < AFutMatch::ReplayTime - 1.5f) || Elapsed > 12.0)
            {
                Session->Leave();
                // Leaving loads another map, which drops this world's timers: exit from the core ticker.
                const double Quit = FPlatformTime::Seconds() + 2.0;
                FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Quit](float)
                {
                    if (FPlatformTime::Seconds() < Quit) return true;
                    FPlatformMisc::RequestExit(false);
                    return false;
                }));
                State->Phase = 4;
                State->Start = World->GetRealTimeSeconds();
            }
        }
        else if (Elapsed > 1.5)
        {
            World->GetTimerManager().ClearTimer(*TimerPtr);
            FPlatformMisc::RequestExit(false);
        }
    }), 0.1f, true);
}

/** The guest runs to the ball and must see their own body, not just the hidden capsule, move on every frame. */
static void WatchGuestRun(UFutSessionSubsystem* Session)
{
    struct FRun { double Pressed = 0; FVector Actor, Mesh, LastMesh, Ball; int32 Moving = 0, Moved = 0; double MaxGap = 0; };
    auto Run = MakeShared<FRun>();
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(Session, [Session, Run](float) -> bool
    {
        UWorld* World = Session->GetWorld();
        TActorIterator<AFutMatch> Match(World);
        if (!Match || !Match->Ball || !Match->Athletes.IsValidIndex(Session->LocalSeat) || !Match->Athletes[Session->LocalSeat]) return true;
        if (Match->Snapshot.Countdown > 0) return true;
        auto* Me = Match->Athletes[Session->LocalSeat].Get();
        const FVector Mesh = Me->GetMesh()->GetComponentLocation();
        const double Now = FPlatformTime::Seconds();
        if (Run->Pressed <= 0)
        {
            Run->Pressed = Now;
            Run->Actor = Me->GetActorLocation();
            Run->Mesh = Run->LastMesh = Mesh;
            Run->Ball = Match->Ball->GetActorLocation();
            SendKey(World->GetGameViewport(), EKeys::W, IE_Pressed, 1.f);
            return true;
        }
        if (Me->RunVelocity.Size2D() > 400.)
        {
            ++Run->Moving;
            if (!Mesh.Equals(Run->LastMesh, .01)) ++Run->Moved;
        }
        Run->LastMesh = Mesh;
        Run->MaxGap = FMath::Max(Run->MaxGap, FVector::Dist2D(Mesh, Me->GetActorLocation()));
        if (Now - Run->Pressed < 2.2) return true;
        SendKey(World->GetGameViewport(), EKeys::W, IE_Released, 0.f);
        const double ActorRan = FVector::Dist2D(Run->Actor, Me->GetActorLocation()), BodyRan = FVector::Dist2D(Run->Mesh, Mesh);
        const double BallRan = FVector::Dist2D(Run->Ball, Match->Ball->GetActorLocation());
        const double Smooth = Run->Moving ? double(Run->Moved) / Run->Moving : 0.;
        const bool bOk = ActorRan > 300 && BodyRan > 300 && Run->MaxGap < 5 && BallRan > 20 && Smooth > .8;
        UE_LOG(LogTemp, Display, TEXT("FutNetMotion %s actor=%.0f body=%.0f gap=%.0f ball=%.0f frames=%d smooth=%.2f"),
            bOk ? TEXT("PASS") : TEXT("FAIL"), ActorRan, BodyRan, Run->MaxGap, BallRan, Run->Moving, Smooth);
        return false;
    }));
}

static void RunNetClient(UWorld* World, const TArray<FString>& Args)
{
    if (!World || World->WorldType != EWorldType::Game) return;
    const FString InviteFile = Args.Num() > 0 ? Args[0] : DefaultInviteFile();
    const FString OverrideIP = Args.Num() > 1 ? Args[1] : FString();
    auto* Session = World->GetGameInstance()->GetSubsystem<UFutSessionSubsystem>();

    struct FClientState { int32 Phase = 0; double Start = 0; double Next = 0; bool bProfileSent = false; bool bSawCelebrate = false, bSawReplay = false; int32 Blue = 0; };
    auto State = MakeShared<FClientState>();
    State->Start = FPlatformTime::Seconds();
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(Session, [Session, InviteFile, OverrideIP, State](float) -> bool
    {
        const double Now = FPlatformTime::Seconds();
        if (Now < State->Next) return true;
        State->Next = Now + 0.1;

        UWorld* CurrentWorld = Session ? Session->GetWorld() : nullptr;
        const double Elapsed = Now - State->Start;
        if (Elapsed > 240.0)
        {
            UE_LOG(LogTemp, Error, TEXT("FutNetClient FAIL timeout phase=%d netMode=%d"), State->Phase, CurrentWorld ? int32(CurrentWorld->GetNetMode()) : -1);
            FPlatformMisc::RequestExit(false);
            return false;
        }
        if (!CurrentWorld || !Session) return true;

        if (State->Phase == 0)
        {
            FString Invite;
            if (FFileHelper::LoadFileToString(Invite, *InviteFile))
            {
                Invite = Invite.TrimStartAndEnd();
                if (!OverrideIP.IsEmpty())
                {
                    FString Endpoint, Token, Addr, Port;
                    if (Invite.Split(TEXT("#"), &Endpoint, &Token) && Endpoint.Split(TEXT(":"), &Addr, &Port))
                        Invite = OverrideIP + TEXT(":") + Port + TEXT("#") + Token;
                }
                UE_LOG(LogTemp, Display, TEXT("FutNetClient joining %s"), *Invite);
                Session->Join(Invite);
                State->Phase = 1;
            }
        }
        else if (State->Phase == 1)
        {
            if (CurrentWorld->GetNetMode() == NM_Client && Session->Players.Num() >= 2 && !Session->bPlaying)
            {
                if (!State->bProfileSent)
                {
                    State->bProfileSent = true;
                    Session->P1.DisplayName = TEXT("Guest07");
                    Session->P1.Team = Session->Players.IsValidIndex(Session->LocalSeat) ? Session->Players[Session->LocalSeat].Team : 1;
                    Session->P1.bCustom = true;
                    Session->P1.ShirtNumber = 7;
                    Session->P1.SkinIndex = 4;
                    Session->P1.HairStyle = 2;
                    Session->P1.HairColor = 0;
                    Session->UpdateProfile();
                }
            }
            if (CurrentWorld->GetNetMode() == NM_Client && Session->bPlaying)
            {
                TActorIterator<AFutMatch> Match(CurrentWorld);
                static double LastNote = 0;
                if (Now - LastNote > 1.0)
                {
                    LastNote = Now;
                    UE_LOG(LogTemp, Display, TEXT("FutNetClient waiting: match=%d athletes=%d valid=%d%d chars=%d"), Match ? 1 : 0, Match ? Match->Athletes.Num() : -1, Match && Match->Athletes.Num() > 0 && Match->Athletes[0] ? 1 : 0, Match && Match->Athletes.Num() > 1 && Match->Athletes[1] ? 1 : 0, [&]{ int32 N = 0; for (TActorIterator<AFutCharacter> C(CurrentWorld); C; ++C) ++N; return N; }());
                }
                if (Match && Match->Athletes.Num() >= 2 && Match->Athletes[0] && Match->Athletes[1])
                {
                    State->Phase = 2;
                    State->Start = Now;
                    WatchGuestRun(Session);
                }
            }
        }
        else if (State->Phase == 2)
        {
            if (Elapsed < 0.9) return true;
            TActorIterator<AFutMatch> Match(CurrentWorld);
            if (Match && Match->Athletes.Num() >= 2 && Match->Ball)
            {
                const auto& HostProf = Match->Athletes[0]->Profile;
                const auto& MyProf = Match->Athletes[1]->Profile;
                const bool bOk = HostProf.bCustom && HostProf.ShirtNumber == 10 && MyProf.ShirtNumber == 7 && Match->Rules.bNeon;
                FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("FutNet") / TEXT("Client.png"), true, false);
                UE_LOG(LogTemp, Display, TEXT("FutNetClient %s host=#%02d client=#%02d neon=%d ball=%s"),
                    bOk ? TEXT("PASS") : TEXT("FAIL"),
                    HostProf.ShirtNumber, MyProf.ShirtNumber, Match->Rules.bNeon ? 1 : 0, *Match->Ball->GetActorLocation().ToString());
                State->Phase = 3;
                State->Start = Now;
            }
        }
        else if (State->Phase == 3)
        {
            // The host scores: the guest must see the scorer celebrate and the replay, then the farewell.
            if (CurrentWorld->GetNetMode() == NM_Client)
                for (TActorIterator<AFutMatch> Match(CurrentWorld); Match; ++Match)
                {
                    if (Match->Snapshot.Scorer == 0 && Match->Athletes.IsValidIndex(0) && Match->Athletes[0] && Match->Athletes[0]->Celebrate > 0)
                        State->bSawCelebrate = true;
                    if (Match->Snapshot.bReplay) State->bSawReplay = true;
                    State->Blue = Match->Snapshot.Blue;
                }
            const bool bFarewell = Session->LastError.Contains(TEXT("encerrou"));
            if (bFarewell || Elapsed > 45.0)
            {
                const bool bOk = State->bSawCelebrate && State->bSawReplay && State->Blue == 1 && bFarewell;
                UE_LOG(LogTemp, Display, TEXT("FutNetGoal %s blue=%d celebrate=%d replay=%d farewell=%d message=\"%s\""),
                    bOk ? TEXT("PASS") : TEXT("FAIL"), State->Blue, State->bSawCelebrate, State->bSawReplay, bFarewell, *Session->LastError);
                State->Phase = 4;
                State->Start = Now;
            }
        }
        else if (Elapsed > 0.6)
        {
            FPlatformMisc::RequestExit(false);
            return false;
        }
        return true;
    }));
}

/** A room that cannot be joined must end in an error message back in the menu, never in endless loading. */
static void RunNetRefused(UWorld* World, const TArray<FString>& Args)
{
    if (!World || World->WorldType != EWorldType::Game || Args.IsEmpty()) return;
    auto* Session = World->GetGameInstance()->GetSubsystem<UFutSessionSubsystem>();
    const double Limit = Args.Num() > 1 ? FCString::Atod(*Args[1]) : 80.0;
    const double Start = FPlatformTime::Seconds();
    Session->Join(Args[0]);
    // "cancel" presses the waiting screen's button instead of letting the attempt fail by itself.
    const bool bCancel = Args.Contains(TEXT("cancel"));
    if (bCancel)
        FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(Session, [Session](float) { Session->Leave(); return false; }), 3.f);
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(Session, [Session, Start, Limit, bCancel](float) -> bool
    {
        const double Elapsed = FPlatformTime::Seconds() - Start;
        const bool bOk = (bCancel ? Elapsed > 4.0 : !Session->LastError.IsEmpty()) && Session->Settings.Mode == EFutMode::Training
            && Session->Players.IsEmpty() && Session->GetWorld() && Session->GetWorld()->GetNetMode() == NM_Standalone;
        if (!bOk && Elapsed < Limit) return true;
        UE_LOG(LogTemp, Display, TEXT("FutNetRefused %s seconds=%.1f mode=%d players=%d status=\"%s\" message=\"%s\""),
            bOk ? TEXT("PASS") : TEXT("FAIL"), Elapsed, int32(Session->Settings.Mode), Session->Players.Num(), *Session->TunnelStatus, *Session->LastError);
        FPlatformMisc::RequestExit(false);
        return false;
    }), 0.1f);
}

static void RunCustomPreview(UWorld* World)
{
    if (!World || World->WorldType != EWorldType::Game || World->GetNetMode() != NM_Standalone) return;
    auto* Session = World->GetGameInstance()->GetSubsystem<UFutSessionSubsystem>();
    Session->P1.DisplayName = TEXT("Gui23");
    Session->P1.bCustom = true;
    Session->P1.ShirtNumber = 23;
    Session->P1.SkinIndex = 3;
    Session->P1.HairStyle = 3;
    Session->P1.HairColor = 2;
    Session->P2.RosterIndex = 5; // Ravi with visor!
    FTimerHandle T;
    World->GetTimerManager().SetTimer(T, FTimerDelegate::CreateWeakLambda(World, [World]()
    {
        const FString Shot = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("FutVisual") / TEXT("09_CustomAndRavi.png"));
        FScreenshotRequest::RequestScreenshot(Shot, true, false);
        FTimerHandle Done;
        World->GetTimerManager().SetTimer(Done, FTimerDelegate::CreateWeakLambda(World, [Shot]()
        {
            UE_LOG(LogTemp, Display, TEXT("FutCustomPreview saved=%s size=%lld"), *Shot, IFileManager::Get().FileSize(*Shot));
            FPlatformMisc::RequestExit(false);
        }), 0.6f, false);
    }), 1.4f, false);
}

static FAutoConsoleCommandWithWorld CmdAudio(TEXT("Fut.Audio"), TEXT("Verify live audio mixer and every sound asset"), FConsoleCommandWithWorldDelegate::CreateStatic(&RunAudio));
static FAutoConsoleCommandWithWorld CmdGamepad(TEXT("Fut.Gamepad"), TEXT("Verify gamepad input pipeline and aim/focus handling"), FConsoleCommandWithWorldDelegate::CreateStatic(&RunGamepad));
static FAutoConsoleCommandWithWorld CmdCustomPreview(TEXT("Fut.CustomPreview"), TEXT("Capture custom athlete and individualized roster preview"), FConsoleCommandWithWorldDelegate::CreateStatic(&RunCustomPreview));
static FAutoConsoleCommandWithWorldAndArgs CmdNetHost(TEXT("Fut.NetHost"), TEXT("Host a live UDP 7777 multiplayer verification match"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World){ RunNetHost(World, Args); }));
static FAutoConsoleCommandWithWorldAndArgs CmdNetClient(TEXT("Fut.NetClient"), TEXT("Join a live UDP 7777 multiplayer verification match"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World){ RunNetClient(World, Args); }));
static FAutoConsoleCommandWithWorldAndArgs CmdNetRefused(TEXT("Fut.NetRefused"), TEXT("Join a room that cannot be joined and expect an error: <invite> [seconds] [cancel]"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World){ RunNetRefused(World, Args); }));
}
#endif
