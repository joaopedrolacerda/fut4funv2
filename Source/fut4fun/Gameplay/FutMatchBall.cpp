// Ball contact and flight for AFutMatch: touches, kicks, chest traps, walls, posts and goals.
#include "Gameplay/FutMatch.h"
#include "Gameplay/FutBall.h"
#include "Gameplay/FutChallenge.h"
#include "Characters/FutCharacter.h"
#include "FutPlayerController.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

void AFutMatch::Record(int32 I)
{
    if (TrailSeat != I && TrailOwner.IsValid())
    {
        TrailOwner->ClientShotEffect(this, Snapshot.Ball, 0.f);
        TrailOwner.Reset();
        TrailSeat = INDEX_NONE;
    }
    // Any touch takes the ball away from whoever was carrying it.
    for (int32 J = 0; J < Runners.Num(); ++J)
        if (J != I) Runners[J].Possess = 0;
    const int32 Team = Athletes[I]->Profile.Team;
    LastTouch[Team] = I;
    Holder = I;
    if (DangerTime > 0 && DangerTeam != Team && FMath::Abs(Snapshot.Ball.X-(Team ? 3600 : -3600)) < 1400)
    {
        ++Athletes[I]->Saves;
        DangerTime = 0;
    }
}

void AFutMatch::Received(int32 I, const FVector& Incoming, bool bCarrying)
{
    auto& R = Runners[I];
    if (R.ReceiveQuiet > 0) return;
    if (bCarrying)
    {
        // A soft touch on every footfall while dribbling.
        Cue(EFutCue::Tap, FMath::Clamp(R.Motion.Size2D() / AFutCharacter::SprintSpeed, .2f, 1.f));
        R.ReceiveQuiet = .16f;
        return;
    }
    // Nudging a ball you already had, at walking pace, is not a reception.
    const float Arrival = (Incoming - R.Motion).Size();
    if (Holder == I && Arrival < 260) return;
    Cue(EFutCue::Receive, FMath::Clamp(Arrival / 1400.f, .2f, 1.f));
    R.ReceiveQuiet = .3f;
}

void AFutMatch::Touch(int32 I, float Dt)
{
    auto* A = Athletes[I].Get();
    if (A->Down > 0) return;
    auto& R = Runners[I];
    const auto& F = R.Input;
    FVector& P = Snapshot.Ball;
    const FVector Gap = P-R.Position;
    const double D = Gap.Size2D();
    const FVector Incoming = Velocity;
    const bool bCarrying = R.Possess > 0 && Holder == I;
    A->Charge = F.bCharging ? F.Power : 0;
    if (A->Slide > 0)
    {
        if (!R.bConnected && A->Slide > .16f && A->Slide < .56f && P.Z <= 85 && D <= 140 && (Gap|R.Facing) >= 0)
        {
            Velocity = R.Facing*1600 + FVector(0,0,200);
            R.bConnected = true;
            Record(I);
            Cue(EFutCue::Kick, 1600);
        }
        return;
    }
    if (F.bShoot && R.Recovery <= 0 && R.Windup <= 0)
    {
        R.Windup = AFutCharacter::StrikeTime;
        R.TapDelay = A->BallTap = 0;
        R.Charge = F.Power;
        R.bHigh = F.bLob;
        R.KickAim = FVector(F.Aim,0);
    }
    const bool bKicking = R.Windup > 0;
    R.Windup = FMath::Max(0.f, R.Windup-Dt);
    A->Swing = bKicking ? 1-R.Windup/AFutCharacter::StrikeTime : R.Recovery/.36f;
    if (Gap.Z > 165 || Gap.Z < -28) return;
    const FVector Normal = D > .1 ? Gap.GetSafeNormal2D() : R.Facing;
    // A ball close to the boots can be taken from a wider angle, and a carrier
    // keeps it while turning instead of bumping it away with the body.
    const double Cone = R.Possess > 0 ? (D < 100 ? -.1 : .35) : (D < 90 ? .25 : .66);
    const FVector Right(-R.Facing.Y,R.Facing.X,0);
    const float Lateral = Gap | Right;
    const float Ahead = Gap | R.Facing;
    // Between touches, steer the rolling ball back onto the carrier's line so
    // turns and changes of pace do not leave it behind, and trap it on a stop.
    auto Carry = [&]()
    {
        // A ball rolling in front of a moving carrier is left to the footfall touches.
        const bool bRunning = R.Motion.Size2D() > 160;
        if (bRunning && Ahead > 30 && Ahead < 115 && FMath::Abs(Lateral) < .6f * Ahead) return;
        // Otherwise (a turn, a stop, a ball beside or behind the boots) bring it to the
        // pocket in front of the feet at the carrier's own speed, keeping its momentum.
        const FVector Pocket = R.Position + R.Facing * (bRunning ? 62. : 58.) + FVector(0,0,P.Z);
        FVector Desired = R.Motion + ((Pocket - P) * 7.).GetClampedToMaxSize(700.);
        Desired.Z = FMath::Min(Velocity.Z, 0.);
        Velocity = FMath::Lerp(Velocity, Desired, double(1.f - FMath::Exp(-10.f * Dt)));
        // Keep counting as the carrier while the ball is at the feet, even between touches.
        if (D < 110) R.Possess = FMath::Max(R.Possess, .3f);
    };
    if (bKicking && R.Windup <= 0 && D < 158)
    {
        // Aim the shot independently of the planted foot. Snapping the whole
        // runner to mouse yaw here would move the boot away at contact.
        const FVector ShotDirection = R.KickAim.IsNearlyZero() ? R.Facing : R.KickAim;
        Record(I);
        const int32 Team = A->Profile.Team;
        if (ShotDirection.X*(Team ? -1 : 1) > .15)
        {
            ++A->Shots;
            DangerTeam = Team;
            DangerTime = 2.2f;
            bGroanPlayed = false;
        }
        Velocity = ShotDirection * (700+(R.bHigh ? 1300 : 2300)*R.Charge);
        Velocity.Z = R.bHigh ? 650+900*R.Charge : 70+230*R.Charge;
        // Only the shooter's connection receives the effect. Both keyboard
        // seats use the same local viewport in a shared-screen duel.
        for (auto It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
        {
            auto* PC = Cast<AFutPlayerController>(It->Get());
            if (!PC || (PC->Seat != I && !(Rules.Mode == EFutMode::Local && PC->IsLocalController()))) continue;
            TrailOwner = PC;
            TrailSeat = I;
            PC->ClientShotEffect(this, P, .34f + .66f*R.Charge);
            break;
        }
        Cue(EFutCue::Kick, Velocity.Size());
        R.Recovery = .36f;
        R.ReceiveQuiet = .3f;
    }
    else if (!bKicking && R.Position.Z <= 0 && R.Recovery <= 0 && R.ChestCooldown <= 0
        && Gap.Z > 85 && Gap.Z < 160 && D < 55 && (Normal | R.Facing) > .2 && Velocity.Size() < 1800)
    {
        // Chest trap: kill the ball's pace and drop it just ahead of the boots. A shot faster
        // than this is still blocked by the body below.
        // The chest's surface sits about 20 cm ahead of the body's centre.
        if (Ahead < 38) P += R.Facing * (38 - Ahead);
        const FVector Drop = R.Motion + R.Facing * 90.;
        Velocity = FVector(Drop.X, Drop.Y, FMath::Min(Velocity.Z, 0.) * .2 - 60.);
        R.ChestCooldown = .5f;
        R.Possess = FMath::Max(R.Possess, .8f);
        R.TapDelay = .2f;
        ++A->ChestCount;
        Received(I, Incoming, false);
        Record(I);
    }
    else if (R.Position.Z <= 0 && R.Recovery <= 0 && P.Z < 48 && D < 125 &&
        (Normal | R.Facing) > Cone && Velocity.Size() < 1250 && (Velocity | R.Facing) > -350 &&
        ((R.Motion | R.Facing) > 100 || F.bCharging || bKicking))
    {
        const float Speed = R.Motion.Size2D();
        if (bKicking || (F.bCharging && Speed <= 100))
        {
            // Set the ball up just outside the plant foot, without moving it on release.
            const FVector Pocket = R.Position + R.Facing*61 + Right*12 + FVector(0,0,AFutBall::Radius);
            const FVector Desired = R.Motion + ((Pocket-P)*9.).GetClampedToMaxSize(320.);
            Velocity = FMath::VInterpConstantTo(Velocity, Desired, Dt, 4200.f);
            if (Holder != I) Received(I, Incoming, false);
            Record(I);
        }
        else if ((R.TapDelay <= 0 && D <= 70) || D < 52)
        {
            // Roll freely between footfalls. With constant turf friction, the
            // surplus speed needed to meet the next step is half the speed lost.
            const float Rate = AFutCharacter::Cadence(Speed);
            const float Phase = FMath::Frac(A->StrideCycles + 1.f - AFutCharacter::LeftContact);
            const float Step = FMath::RoundToFloat(Phase * 2.f);
            const bool bRight = Step == 1.f;
            const bool bLong = !F.bCharging && Speed > 625;
            const float Cycles = (bLong ? 1.f : .5f) + .5f * Step - Phase;
            const float Interval = FMath::Clamp(Cycles / Rate, .23f, .62f);
            const float Side = F.bCharging ? 10.f : (bRight != bLong ? -8.f : 8.f);
            const float Lead = F.bCharging ? 57.f : 62.f;
            const float Push = 310.f * Interval + (Lead - Ahead) / Interval;
            Velocity = R.Motion + R.Facing * Push + Right * ((Side - Lateral) / Interval);
            Velocity.Z = 0;
            R.TapDelay = Interval;
            R.Possess = Interval + .4f;
            A->BallTap = bRight ? AFutCharacter::TapDuration : -AFutCharacter::TapDuration;
            Received(I, Incoming, bCarrying);
            Record(I);
        }
        else if (R.Possess > 0 && !F.bCharging) Carry();
    }
    else if (R.Possess > 0 && !F.bCharging && R.Position.Z <= 0 && R.Recovery <= 0 && P.Z < 48
        && D < 150 && Velocity.Size() < 1250)
    {
        // Still carrying while slowing down or turning hard, whichever side the ball is on.
        Carry();
    }
    // A ball dropping off this runner's chest slides down the body instead of bouncing off it.
    else if (D < 82 && R.Recovery <= .08f && !(R.ChestCooldown > 0 && Gap.Z > 30))
    {
        P += Normal*(82-D);
        const double Impact = (R.Motion-Velocity)|Normal;
        if (Impact > 200 && R.ReceiveQuiet <= 0)
        {
            // Off the body: a dull thud, louder for a harder hit.
            Cue(EFutCue::Receive, FMath::Clamp(float(Impact) / 2200.f, .15f, .8f));
            R.ReceiveQuiet = .25f;
        }
        Record(I);
        if (Impact > 0)
        {
            Velocity += Normal*Impact*1.22;
            if ((FVector(F.Move,0)|Normal) > .55 && Impact < 1200)
                Velocity = FVector(F.Move,0)*(R.Pace+65) + FVector(0,0,Velocity.Z);
        }
    }
}

void AFutMatch::Advance(float Dt)
{
    auto& P = Snapshot.Ball;
    constexpr double Rad = AFutBall::Radius;
    // Field walls sit at |Y| = 2200 and the goal lines at |X| = 3600.
    constexpr double WallY = 2200 - Rad, LineX = 3600 - Rad, ScoredX = 3600 + Rad, Post = Rad + 4;
    Velocity.Z -= 2600*Dt;
    P += Velocity*Dt;
    if (P.Z <= Rad)
    {
        P.Z = Rad;
        Velocity.Z = Velocity.Z < -150 ? -Velocity.Z*.46 : 0;
        Velocity = FMath::VInterpConstantTo(Velocity, FVector::ZeroVector, Dt, 620);
    }
    const FVector Axis(-Velocity.Y,Velocity.X,0);
    if (Axis.Size() > .01) Ball->AddActorWorldRotation(FQuat(Axis.GetSafeNormal(),Axis.Size()*Dt/Rad));
    if (FMath::Abs(P.Y) > WallY)
    {
        P.Y = FMath::Sign(P.Y)*WallY;
        Velocity.Y = -FMath::Sign(P.Y)*FMath::Abs(Velocity.Y)*.78;
    }
    if (FMath::Abs(P.X) <= LineX) return;
    const double Side = FMath::Abs(P.Y)-300, Top = P.Z-240;
    // In a drill only the attacked goal is open, and only on the drill's terms.
    const bool bOpen = !Challenge || (P.X > 0 && Challenge->IsGoalOpen(P));
    if (bOpen && Side < -Post && Top < -Post)
    {
        if (FMath::Abs(P.X) < ScoredX) return;
        if (Challenge)
        {
            Challenge->Shot(P);
            Cue(EFutCue::Goal, Velocity.Size());
            return;
        }
        return Scored(P.X > 0 ? 0 : 1);
    }
    // Wide or over by a little after a shot: the crowd groans.
    const bool bAttackedGoal = DangerTime > 0 && (P.X > 0) == (DangerTeam == 0);
    const bool bClose = Side < 260 && Top < 170;
    if (Side <= Post && Top <= Post && Velocity.X*P.X > 0) Cue(EFutCue::Post, FMath::Abs(Velocity.X));
    if (bAttackedGoal && bClose && !bGroanPlayed && Velocity.X*P.X > 0)
    {
        bGroanPlayed = true;
        Cue(EFutCue::Ooh, 1.f);
    }
    P.X = FMath::Sign(P.X)*LineX;
    Velocity.X = -FMath::Sign(P.X)*FMath::Abs(Velocity.X)*.78;
}

void AFutMatch::Scored(int32 Team)
{
    if (Athletes.IsValidIndex(LastTouch[Team]))
    {
        ++Athletes[LastTouch[Team]]->Goals;
        Snapshot.Scorer = LastTouch[Team];
    }
    int32& Score = Team ? Snapshot.Coral : Snapshot.Blue;
    ++Score;
    if (Rules.bKnockout)
    {
        // Choose who leaves now for the banner, but keep them on the pitch for the replay.
        TArray<int32, TInlineAllocator<8>> Opponents;
        for (int32 I = 0; I < Athletes.Num(); ++I)
            if (!Athletes[I]->bEliminated && Athletes[I]->Profile.Team != Team) Opponents.Add(I);
        if (!Opponents.IsEmpty())
        {
            PendingElimination = LastEliminated = Opponents[FMath::RandHelper(Opponents.Num())];
            bFinishAfterGoal = Opponents.Num() == 1;
        }
    }
    else bFinishAfterGoal = Snapshot.bOvertime || (Rules.GoalLimit > 0 && Score >= Rules.GoalLimit);
    Snapshot.GoalPause = GoalPauseTime;
    Snapshot.bReplay = false;
    GoalTime = GetWorld()->GetTimeSeconds();
    DangerTime = 0;
    ForceNetUpdate();
    CueReliable(EFutCue::Goal, Velocity.Size());
    // Brief slow motion on a shared screen. Online the host's clock drives everyone, so skip it.
    if (GetNetMode() == NM_Standalone)
    {
        UGameplayStatics::SetGlobalTimeDilation(this, .35f);
        SlowMotionUntil = FPlatformTime::Seconds() + .6;
    }
}

#if WITH_DEV_AUTOMATION_TESTS
void AFutMatch::DebugLaunchBall(const FVector& Position, const FVector& NewVelocity, int32 Toucher)
{
    Snapshot.Ball = Position;
    Velocity = NewVelocity;
    if (!Athletes.IsValidIndex(Toucher)) return;
    Record(Toucher);
    DangerTeam = Athletes[Toucher]->Profile.Team;
    DangerTime = 2.f;
    bGroanPlayed = false;
}
#endif
