#include "CoreMinimal.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Characters/FutCharacter.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "FutSessionSubsystem.h"
#include "GameFramework/PlayerInput.h"
#include "Gameplay/FutBall.h"
#include "Gameplay/FutMatch.h"
#include "HAL/IConsoleManager.h"
#include "InputKeyEventArgs.h"
#include "TimerManager.h"
#include "UI/FutHUD.h"

// Holds W into the kickoff ball, carries it, bursts into a sprint with Shift and stops, logging how far the
// ball gets from the carrier. Run it at the browser's frame rate too: -UseFixedTimeStep -FPS=30.
namespace FutDribble
{
struct FRun
{
    FTimerHandle Timer;
    double Start = -1, Contact = -1;
    int32 Phase = 0, Lost = 0, Samples = 0;
    float MaxGap[5] = {};

    static void Send(UGameViewportClient* Client, const FKey& Key, EInputEvent Event)
    {
        const auto Device = IPlatformInputDeviceMapper::Get().GetDefaultInputDevice();
        Client->InputKey(FInputKeyEventArgs(Client->GetGameViewport(), Device, Key, Event,
            Event == IE_Pressed ? 1.f : 0.f, false, FPlatformTime::Cycles64()));
    }

    void Finish(UWorld* World, bool bPass, const FString& Detail)
    {
        World->GetTimerManager().ClearTimer(Timer);
        UE_LOG(LogTemp, Display, TEXT("FutDribble %s %s"), bPass ? TEXT("PASS") : TEXT("FAIL"), *Detail);
        FPlatformMisc::RequestExit(false);
    }

    void Tick(UWorld* World)
    {
        TActorIterator<AFutMatch> Match(World);
        auto* Client = World->GetGameViewport();
        if (!Match || !Match->Ball || Match->Athletes.IsEmpty() || !Client) return;
        if (Match->Snapshot.Countdown > 0.f) return;
        const double Now = World->GetTimeSeconds();
        auto* Runner = Match->Athletes[0].Get();
        const FVector Ball = Match->Ball->GetActorLocation();
        const float Gap = (Ball - Runner->GetActorLocation()).Size2D();
        const float Speed = Runner->RunVelocity.Size2D();
        if (Start < 0)
        {
            Start = Now;
            Send(Client, EKeys::W, IE_Pressed);
        }
        const double T = Now - Start;
        if (Contact < 0 && Gap < 100) Contact = Now;
        const double Carried = Contact < 0 ? -1 : Now - Contact;
        // 0 jog straight, 1 curve right, 2 curve left, 3 sprint after a Shift burst, 4 stop and keep it.
        // Short enough to stay clear of the end wall, which would bounce the ball back.
        if (Phase == 0 && Carried > 1.0) { Send(Client, EKeys::D, IE_Pressed); Phase = 1; }
        else if (Phase == 1 && Carried > 2.0) { Send(Client, EKeys::D, IE_Released); Send(Client, EKeys::A, IE_Pressed); Phase = 2; }
        else if (Phase == 2 && Carried > 3.0) { Send(Client, EKeys::A, IE_Released); Send(Client, EKeys::LeftShift, IE_Pressed); Phase = 3; }
        else if (Phase == 3 && Carried > 4.2) { Send(Client, EKeys::W, IE_Released); Send(Client, EKeys::LeftShift, IE_Released); Phase = 4; }
        if (Carried > .3)
        {
            MaxGap[Phase] = FMath::Max(MaxGap[Phase], Gap);
            if (Gap > 170) ++Lost;
            ++Samples;
        }
        if (Contact >= 0 && (Samples % 2) == 0)
            UE_LOG(LogTemp, Display, TEXT("FutDribble trace t=%.2f phase=%d speed=%.0f gap=%.1f ahead=%.1f tap=%.2f runner=%.0f,%.0f ball=%.0f,%.0f yaw=%.0f"),
                float(Carried), Phase, Speed, Gap, float((Ball - Runner->GetActorLocation()) | Runner->GetActorForwardVector()), Runner->BallTap,
                Runner->GetActorLocation().X, Runner->GetActorLocation().Y, Ball.X, Ball.Y, Runner->GetActorRotation().Yaw);
        if (T > 3.0 && Contact < 0) return Finish(World, false, TEXT("never reached the ball"));
        if (Phase == 4 && Carried > 5.7)
        {
            const bool bPass = Lost == 0 && MaxGap[0] < 130 && MaxGap[1] < 150 && MaxGap[2] < 150 && MaxGap[3] < 170 && MaxGap[4] < 130;
            Finish(World, bPass, FString::Printf(TEXT("max gap: straight %.0f, right %.0f, left %.0f, sprint %.0f, stop %.0f; lost samples %d of %d"),
                MaxGap[0], MaxGap[1], MaxGap[2], MaxGap[3], MaxGap[4], Lost, Samples));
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
static FAutoConsoleCommandWithWorld Command(TEXT("Fut.Dribble"), TEXT("Carry the ball at jog, sprint and stop, then exit"), FConsoleCommandWithWorldDelegate::CreateStatic(&Run));
}
#endif
