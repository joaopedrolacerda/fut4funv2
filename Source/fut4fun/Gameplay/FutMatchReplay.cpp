// Goal celebration and instant replay for AFutMatch. The host records the last seconds of play
// and, after a goal, writes them back into the replicated actors, so every client sees the replay.
#include "Gameplay/FutMatch.h"
#include "Gameplay/FutBall.h"
#include "Characters/FutCharacter.h"
#include "Engine/World.h"
#include "Algo/BinarySearch.h"
#include "Kismet/GameplayStatics.h"

namespace
{
    // Replay timeline: real-time build-up, then the last moments before and after the goal at half speed.
    constexpr double Lead = 2.4, SlowFrom = .6, SlowRate = .5;
    constexpr double KeepSeconds = 7.0;
}

void AFutMatch::RecordFrame()
{
    const double Now = GetWorld()->GetTimeSeconds();
    if (!History.IsEmpty() && Now - History.Last().Time < 1. / 90) return;
    FReplayFrame& Frame = History.AddDefaulted_GetRef();
    Frame.Time = Now;
    Frame.Ball = Snapshot.Ball;
    Frame.BallRotation = Ball ? Ball->GetActorQuat() : FQuat::Identity;
    Frame.Poses.SetNum(Athletes.Num());
    for (int32 I = 0; I < Athletes.Num(); ++I)
    {
        const auto* A = Athletes[I].Get();
        if (!A) continue;
        auto& Pose = Frame.Poses[I];
        Pose.Position = A->GetActorLocation();
        Pose.Rotation = A->GetActorRotation();
        Pose.RunVelocity = A->RunVelocity;
        Pose.Swing = A->Swing;
        Pose.Slide = A->Slide;
        Pose.Down = A->Down;
        Pose.Charge = A->Charge;
        Pose.StrideCycles = A->StrideCycles;
        Pose.BallTap = A->BallTap;
        Pose.BurstCount = A->BurstCount;
        Pose.ChestCount = A->ChestCount;
    }
    int32 Old = 0;
    while (Old < History.Num() && Now - History[Old].Time > KeepSeconds) ++Old;
    if (Old > 60) History.RemoveAt(0, Old, EAllowShrinking::No);
}

void AFutMatch::Celebrate(float Dt)
{
    // The ball settles in the net and everyone eases to a stop while the scorer celebrates.
    AdvanceInNet(Dt);
    for (int32 I = 0; I < Runners.Num(); ++I)
    {
        auto* A = Athletes[I].Get();
        if (!A || A->bEliminated) continue;
        auto& R = Runners[I];
        R.Motion *= FMath::Exp(-3.2f * Dt);
        R.Position += R.Motion * Dt;
        R.Jump = FMath::Max(0.f, R.Jump - Dt);
        const float JumpT = FMath::Clamp((R.Jump-.32f)/.64f, 0.f, 1.f);
        R.Position.Z = 420*JumpT*(1-JumpT);
        A->Slide = FMath::Max(0.f, A->Slide - Dt);
        A->Down = FMath::Max(0.f, A->Down - Dt);
        A->Swing = A->Charge = 0;
        A->StrideCycles = FMath::Fmod(A->StrideCycles + Dt * AFutCharacter::Cadence(R.Motion.Size2D()), 6.f);
        A->Celebrate = I == Snapshot.Scorer ? A->Celebrate + Dt : 0.f;
    }
}

void AFutMatch::AdvanceInNet(float Dt)
{
    auto& P = Snapshot.Ball;
    constexpr double Rad = AFutBall::Radius;
    Velocity.Z -= 2600 * Dt;
    P += Velocity * Dt;
    if (P.Z <= Rad)
    {
        P.Z = Rad;
        Velocity.Z = Velocity.Z < -150 ? -Velocity.Z * .3 : 0;
        Velocity = FMath::VInterpConstantTo(Velocity, FVector::ZeroVector, Dt, 900);
    }
    // The net: back at |X| = 3800, sides at |Y| = 300 and roof at 240. Each catches the ball softly.
    if (FMath::Abs(P.X) > 3600)
    {
        if (FMath::Abs(P.X) > 3800 - Rad)
        {
            P.X = FMath::Sign(P.X) * (3800 - Rad);
            Velocity.X *= -.12;
            Velocity.Y *= .5;
        }
        if (FMath::Abs(P.Y) > 300 - Rad)
        {
            P.Y = FMath::Sign(P.Y) * (300 - Rad);
            Velocity.Y *= -.15;
        }
        if (P.Z > 240 - Rad)
        {
            P.Z = 240 - Rad;
            Velocity.Z = FMath::Min(Velocity.Z, 0.);
        }
    }
    const FVector Axis(-Velocity.Y, Velocity.X, 0);
    if (Ball && Axis.Size() > .01) Ball->AddActorWorldRotation(FQuat(Axis.GetSafeNormal(), Axis.Size() * Dt / Rad));
}

void AFutMatch::ApplyReplay()
{
    if (History.Num() < 2) return;
    // Real seconds into the replay, mapped onto the recorded timeline.
    const double Elapsed = FMath::Clamp(double(ReplayTime - FMath::Max(0.f, Snapshot.GoalPause)), 0., double(ReplayTime));
    const double RealPart = Lead - SlowFrom;
    const double Content = Elapsed < RealPart ? GoalTime - Lead + Elapsed : GoalTime - SlowFrom + (Elapsed - RealPart) * SlowRate;
    const double At = FMath::Clamp(Content, History[0].Time, History.Last().Time);
    int32 Hi = Algo::LowerBoundBy(History, At, [](const FReplayFrame& F) { return F.Time; });
    Hi = FMath::Clamp(Hi, 1, History.Num() - 1);
    const auto& A = History[Hi - 1];
    const auto& B = History[Hi];
    const float T = B.Time > A.Time ? float((At - A.Time) / (B.Time - A.Time)) : 1.f;
    Snapshot.Ball = FMath::Lerp(A.Ball, B.Ball, T);
    if (Ball) Ball->SetActorLocationAndRotation(Snapshot.Ball, FQuat::Slerp(A.BallRotation, B.BallRotation, T));
    for (int32 I = 0; I < Athletes.Num(); ++I)
    {
        auto* Athlete = Athletes[I].Get();
        if (!Athlete || Athlete->bEliminated || !A.Poses.IsValidIndex(I) || !B.Poses.IsValidIndex(I)) continue;
        const auto& PA = A.Poses[I];
        const auto& PB = B.Poses[I];
        Athlete->SetActorLocationAndRotation(FMath::Lerp(PA.Position, PB.Position, T),
            FQuat::Slerp(PA.Rotation.Quaternion(), PB.Rotation.Quaternion(), T));
        Athlete->RunVelocity = FMath::Lerp(PA.RunVelocity, PB.RunVelocity, T);
        Athlete->Swing = FMath::Lerp(PA.Swing, PB.Swing, T);
        Athlete->Slide = FMath::Lerp(PA.Slide, PB.Slide, T);
        Athlete->Down = FMath::Lerp(PA.Down, PB.Down, T);
        Athlete->Charge = FMath::Lerp(PA.Charge, PB.Charge, T);
        Athlete->BallTap = FMath::Lerp(PA.BallTap, PB.BallTap, T);
        // Stride cycles wrap at 6; step across the wrap instead of running the legs backwards.
        float Stride = PB.StrideCycles;
        if (PB.StrideCycles < PA.StrideCycles - 3.f) Stride += 6.f;
        Athlete->StrideCycles = FMath::Fmod(FMath::Lerp(PA.StrideCycles, Stride, T), 6.f);
        Athlete->BurstCount = T < .5f ? PA.BurstCount : PB.BurstCount;
        Athlete->ChestCount = T < .5f ? PA.ChestCount : PB.ChestCount;
        Athlete->Celebrate = 0;
    }
}

void AFutMatch::EndGoalPause()
{
    Snapshot.GoalPause = 0;
    Snapshot.bReplay = false;
    if (SlowMotionUntil > 0)
    {
        UGameplayStatics::SetGlobalTimeDilation(this, 1.f);
        SlowMotionUntil = 0;
    }
    for (const auto& A : Athletes)
        if (A) A->Celebrate = 0;
    if (PendingElimination != INDEX_NONE)
    {
        EliminateOpponent(PendingElimination);
        PendingElimination = INDEX_NONE;
    }
    ForceNetUpdate();
    if (bFinishAfterGoal)
    {
        bFinishAfterGoal = false;
        PlaceActors();
        return Finish();
    }
    Kickoff();
    CueReliable(EFutCue::Whistle, .8f);
}
