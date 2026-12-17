#include "Gameplay/FutMatch.h"
#include "Gameplay/FutArena.h"
#include "Gameplay/FutBall.h"
#include "Characters/FutCharacter.h"
#include "FutSessionSubsystem.h"
#include "FutPlayerController.h"
#include "Systems/FutAudioSubsystem.h"
#include "Engine/GameInstance.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"

AFutMatch::AFutMatch()
{
    bReplicates = true;
    bAlwaysRelevant = true;
    SetNetUpdateFrequency(30);
    PrimaryActorTick.bCanEverTick = true;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

void AFutMatch::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AFutMatch, Snapshot);
    DOREPLIFETIME(AFutMatch, LastEliminated);
    DOREPLIFETIME(AFutMatch, Rules);
    DOREPLIFETIME(AFutMatch, Athletes);
    DOREPLIFETIME(AFutMatch, Ball);
}

void AFutMatch::BeginPlay()
{
    Super::BeginPlay();
    if (GetNetMode() != NM_DedicatedServer)
    {
        SpawnedArena = GetWorld()->SpawnActor<AFutArena>();
        const bool bUseNeon = GetGameInstance()->GetSubsystem<UFutSessionSubsystem>()->Settings.bNeon;
        if (SpawnedArena) SpawnedArena->Build(HasAuthority() ? bUseNeon : (Rules.bNeon || bUseNeon));
    }
    if (!HasAuthority()) return;
    auto* Session = GetGameInstance()->GetSubsystem<UFutSessionSubsystem>();
    Rules = Session->Settings;
    Ball = GetWorld()->SpawnActor<AFutBall>();
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    for (const auto& Profile : Session->Players)
    {
        auto* Athlete = GetWorld()->SpawnActor<AFutCharacter>(FVector(0,0,92), FRotator::ZeroRotator, Params);
        if (!ensure(Athlete)) return;
        Athlete->Profile = Profile;
        Athlete->Profile.Team = FMath::Clamp(Profile.Team, 0, 1);
        Athlete->ApplyProfile();
        Athlete->GetMesh()->AddTickPrerequisiteActor(this);
        Athletes.Add(Athlete);
    }
    Runners.SetNum(Athletes.Num());
    Kickoff();
}

void AFutMatch::OnRep_Rules()
{
    if (GetNetMode() != NM_DedicatedServer && SpawnedArena)
        SpawnedArena->Build(Rules.bNeon);
}

void AFutMatch::RestartIfFinished()
{
    if (!HasAuthority() || (!Snapshot.bFinished && Rules.Mode == EFutMode::Host)) return;
    Snapshot = {};
    LastEliminated = INDEX_NONE;
    for (const auto& Athlete : Athletes)
    {
        Athlete->Shots = Athlete->Saves = Athlete->Goals = 0;
        Athlete->bEliminated = false;
        Athlete->SetActorHiddenInGame(false);
        Athlete->ForceNetUpdate();
    }
    Kickoff();
}

void AFutMatch::Kickoff()
{
    Snapshot.GoalPause = 0;
    Snapshot.Ball = FVector(0,0,AFutBall::Radius);
    if (Ball) Ball->SetActorLocation(Snapshot.Ball);
    Velocity = FVector::ZeroVector;
    Locks.Reset();
    LastTouch[0] = LastTouch[1] = -1;
    DangerTime = 0;
    int32 Count[2] = {}, Slot[2] = {};
    for (const auto& A : Athletes)
        if (!A->bEliminated) ++Count[A->Profile.Team];
    for (int32 I = 0; I < Athletes.Num(); ++I)
    {
        auto* A = Athletes[I].Get();
        if (A->bEliminated) continue;
        const int32 Team = A->Profile.Team;
        auto& R = Runners[I];
        R = FRunner();
        R.Facing = FVector(Team ? -1 : 1,0,0);
        R.Position = R.Facing*(-900.) + FVector(0,(Slot[Team]++ - (Count[Team]-1)*.5)*550,0);
        A->SetActorLocationAndRotation(R.Position + FVector(0,0,92), R.Facing.Rotation());
        A->Slide = A->Down = A->SlideCooldown = A->Charge = A->Swing = 0;
        A->Energy = 1;
        A->StrideCycles = A->BallTap = 0;
        A->RunVelocity = FVector::ZeroVector;
    }
}

void AFutMatch::SubmitInput(int32 Index, const FFutPlayerInput& Frame)
{
    if (!HasAuthority() || !Runners.IsValidIndex(Index) || Snapshot.Countdown > 0 || Snapshot.GoalPause > 0 || Snapshot.bFinished) return;
    if (!FMath::IsFinite(Frame.Power) || Frame.Move.ContainsNaN() || Frame.Aim.ContainsNaN()) return;
    auto& R = Runners[Index];
    if (Athletes[Index]->bEliminated || Athletes[Index]->Down > 0 || Athletes[Index]->Slide > 0) return;
    R.Idle = 0;
    auto& F = R.Input;
    F.Move = Frame.Move.GetClampedToMaxSize(1.);
    F.bSprint = Frame.bSprint;
    F.bJump |= Frame.bJump;
    F.bSlide |= Frame.bSlide;
    if (!F.bShoot)
    {
        F.bCharging = Frame.bCharging;
        F.bShoot = Frame.bShoot;
        F.Aim = Frame.Aim.GetSafeNormal();
        F.Power = FMath::Clamp(Frame.Power, 0.f, 1.f);
        F.bLob = Frame.bLob;
    }
}

void AFutMatch::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!HasAuthority() || !IsValid(Ball) || Runners.Num() != Athletes.Num()) return;
    constexpr float Dt = 1.f / 120;
    Accumulator = FMath::Min(Accumulator + DeltaSeconds, .25f);
    while (Accumulator >= Dt)
    {
        if (!Snapshot.bFinished) Step(Dt);
        Accumulator -= Dt;
    }
    Ball->SetActorLocation(Snapshot.Ball);
    for (int32 I = 0; I < Runners.Num(); ++I)
    {
        auto& R = Runners[I];
        auto* A = Athletes[I].Get();
        if (A->bEliminated) continue;
        A->RunVelocity = Snapshot.GoalPause > 0 ? FVector::ZeroVector : R.Motion;
        A->SetActorLocationAndRotation(R.Position + FVector(0,0,92), R.Facing.Rotation());
    }
}

void AFutMatch::Step(float Dt)
{
    if (Snapshot.Countdown > 0.f)
    {
        Snapshot.Countdown = FMath::Max(0.f, Snapshot.Countdown - Dt);
        if (Snapshot.Countdown == 0.f) ForceNetUpdate();
        return;
    }
    if (Snapshot.GoalPause > 0)
    {
        Snapshot.GoalPause -= Dt;
        if (Snapshot.GoalPause <= 0) Kickoff();
        return;
    }
    DangerTime -= Dt;
    for (auto& Lock : Locks) Lock.Value -= Dt;
    for (int32 I = 0; I < Runners.Num(); ++I)
        if (!Athletes[I]->bEliminated) Move(I, Dt);
    for (int32 I = 0; I < Runners.Num(); ++I)
    {
        if (Athletes[I]->bEliminated) continue;
        for (int32 J = I+1; J < Runners.Num(); ++J)
            if (!Athletes[J]->bEliminated) Collide(I, J);
    }
    for (int32 I = 0; I < Runners.Num(); ++I)
    {
        if (Athletes[I]->bEliminated) continue;
        auto& P = Runners[I].Position;
        P.X = FMath::Clamp(P.X, -3550., 3550.);
        P.Y = FMath::Clamp(P.Y, -2150., 2150.);
        Touch(I, Dt);
        auto& F = Runners[I].Input;
        F.bJump = F.bSlide = F.bShoot = false;
    }
    Advance(Dt);
}

void AFutMatch::Move(int32 I, float Dt)
{
    auto& R = Runners[I];
    auto* A = Athletes[I].Get();
    auto& F = R.Input;
    R.Idle += Dt;
    if (R.Idle > .45f) F = {};
    R.Jump = FMath::Max(0.f, R.Jump-Dt);
    if (F.bJump && R.Jump <= 0 && A->Down <= 0 && A->Slide <= 0) R.Jump = .96f-Dt;
    const float JumpT = FMath::Clamp((R.Jump-.32f)/.64f, 0.f, 1.f);
    R.Position.Z = 420*JumpT*(1-JumpT);
    A->SlideCooldown = FMath::Max(0.f, A->SlideCooldown-Dt);
    const FVector Wish(F.Move,0);
    if (F.bSlide && A->Down <= 0 && A->SlideCooldown <= 0 && A->Energy >= .2f && !R.bTired
        && R.Position.Z <= 0 && R.Recovery <= 0 && R.Windup <= 0)
    {
        if (Wish.SizeSquared() > .01) R.Facing = Wish.GetSafeNormal();
        A->Slide = .6f;
        A->SlideCooldown = 4.5f;
        A->Energy -= .2f;
        R.Rest = 1.2f;
        R.bConnected = false;
        F = {};
    }
    const bool bFast = F.bSprint && !Wish.IsNearlyZero() && !R.bTired && A->Energy > 0 && A->Down <= 0 && A->Slide <= 0;
    R.Burst = bFast ? FMath::Max(0.f, R.Burst - Dt) : 0.f;
    R.BurstCooldown = FMath::Max(0.f, R.BurstCooldown - Dt);
    // Pressing sprint pushes off: a short surge of acceleration above sprint pace.
    if (bFast && !R.bWasFast && R.BurstCooldown <= 0 && R.Position.Z <= 0 && A->Energy >= .1f)
    {
        R.Burst = AFutCharacter::BurstTime;
        R.BurstCooldown = AFutCharacter::BurstCooldown;
        A->Energy = FMath::Max(0.f, A->Energy - .05f);
        ++A->BurstCount;
    }
    R.bWasFast = bFast;
    const float Surge = FMath::SmoothStep(0.f, AFutCharacter::BurstTime, R.Burst);
    R.Pace = bFast ? AFutCharacter::SprintSpeed * (1.f + AFutCharacter::BurstBoost * Surge) : AFutCharacter::RunSpeed;
    if (bFast)
    {
        R.Rest = 1.2f;
        A->Energy -= Dt/6;
        if (A->Energy <= .0001f) { A->Energy = 0; R.bTired = true; }
    }
    else if (R.Rest > 0) R.Rest -= Dt;
    else
    {
        A->Energy = FMath::Min(1.f, A->Energy + Dt/5);
        if (A->Energy >= .3f) R.bTired = false;
    }
    if (A->Down > 0)
    {
        A->Down = FMath::Max(0.f, A->Down-Dt);
        R.Motion *= FMath::Exp(-5.5f*Dt);
    }
    else if (A->Slide > 0)
    {
        A->Slide = FMath::Max(0.f, A->Slide-Dt);
        R.Motion = R.Facing * (1600*(1-FMath::SmoothStep(0.f,.49f,.6f-A->Slide)));
    }
    else
    {
        const bool bMoving = !Wish.IsNearlyZero();
        const float Response = bMoving ? 12.f + 16.f * Surge : 21.f;
        R.Motion = FMath::Lerp(R.Motion, Wish * R.Pace, 1.f - FMath::Exp(-Response * Dt));
        if (!bMoving && R.Motion.IsNearlyZero(1.f)) R.Motion = FVector::ZeroVector;
        if (bMoving)
        {
            const float Yaw = FMath::FixedTurn(R.Facing.Rotation().Yaw, Wish.Rotation().Yaw, 1080.f * Dt);
            R.Facing = FRotator(0, Yaw, 0).Vector();
        }
        R.Recovery = FMath::Max(0.f, R.Recovery-Dt);
    }
    R.Position += R.Motion*Dt;
    R.TapDelay = FMath::Max(0.f, R.TapDelay - Dt);
    R.Possess = FMath::Max(0.f, R.Possess - Dt);
    R.ChestCooldown = FMath::Max(0.f, R.ChestCooldown - Dt);
    A->BallTap = FMath::FInterpConstantTo(A->BallTap, 0.f, Dt, 1.f);
    if (A->Slide <= 0 && A->Down <= 0)
        A->StrideCycles = FMath::Fmod(A->StrideCycles + Dt * AFutCharacter::Cadence(R.Motion.Size2D()), 6.f);
    else R.TapDelay = A->BallTap = R.Possess = 0;
}

void AFutMatch::Fall(int32 I, FVector Away, float Hit)
{
    auto* A = Athletes[I].Get();
    auto& R = Runners[I];
    R.Jump = R.Recovery = R.Windup = A->Slide = A->Swing = A->Charge = 0;
    R.Position.Z = 0;
    R.Motion = Away*FMath::Clamp(.52f*Hit,300.f,700.f);
    R.Facing = -Away;
    R.Input = {};
    A->Down = 1.12f;
    R.TapDelay = A->BallTap = R.Possess = R.Burst = 0;
}

void AFutMatch::Collide(int32 I, int32 J)
{
    auto* A = Athletes[I].Get();
    auto* B = Athletes[J].Get();
    const bool bAllies = A->Profile.Team == B->Profile.Team;
    if (Rules.BumpMode == EFutBumpMode::Opponents && bAllies) return;
    auto& L = Runners[I];
    auto& R = Runners[J];
    FVector Gap = R.Position-L.Position;
    if (FMath::Abs(Gap.Z) > 65) return;
    Gap.Z = 0;
    const double Distance = Gap.Size();
    if (Distance >= 118) return;
    const FVector N = Distance > .1 ? Gap/Distance : FVector::ForwardVector;
    if (Rules.BumpMode != EFutBumpMode::None || !bAllies)
    {
        L.Position -= N*((118-Distance)*.5);
        R.Position += N*((118-Distance)*.5);
    }
    float& Lock = Locks.FindOrAdd(FIntPoint(I,J));
    if (Lock > 0 || A->Down > 0 || B->Down > 0) return;
    const bool bTackle = !bAllies || Rules.BumpMode == EFutBumpMode::All;
    const bool bLeft = bTackle && A->Slide > .16f && A->Slide < .56f && (L.Facing|N) > .45;
    const bool bRight = bTackle && B->Slide > .16f && B->Slide < .56f && (R.Facing|N) < -.45;
    if (bLeft || bRight)
    {
        if (bLeft) Fall(J,N,900);
        if (bRight) Fall(I,-N,900);
    }
    else
    {
        const float FromL = A->Slide > 0 ? 0 : (L.Motion|N);
        const float FromR = B->Slide > 0 ? 0 : -(R.Motion|N);
        const float Hit = FromL+FromR;
        // Preserve the relative impact needed to knock over one or both runners.
        if (Rules.BumpMode == EFutBumpMode::None || Hit < .74f * AFutCharacter::RunSpeed) return;
        const bool bBoth = Hit >= 1.35f * AFutCharacter::RunSpeed;
        if (bBoth || FromL <= FromR) Fall(I,-N,Hit);
        if (bBoth || FromL > FromR) Fall(J,N,Hit);
    }
    Lock = 1.67f;
}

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
    if (DangerTime > 0 && DangerTeam != Team && FMath::Abs(Snapshot.Ball.X-(Team ? 3600 : -3600)) < 1400)
    {
        ++Athletes[I]->Saves;
        DangerTime = 0;
    }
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
    A->Charge = F.bCharging ? F.Power : 0;
    if (A->Slide > 0)
    {
        if (!R.bConnected && A->Slide > .16f && A->Slide < .56f && P.Z <= 85 && D <= 140 && (Gap|R.Facing) >= 0)
        {
            Velocity = R.Facing*1600 + FVector(0,0,200);
            R.bConnected = true;
            Record(I);
            Sound(1600,false,false);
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
        Sound(Velocity.Size(), false, false);
        R.Recovery = .36f;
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
        Record(I);
        Sound(300, false, false);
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
        Record(I);
        P += Normal*(82-D);
        const double Impact = (R.Motion-Velocity)|Normal;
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
    if (Side < -Post && Top < -Post)
    {
        if (FMath::Abs(P.X) < ScoredX) return;
        const int32 Team = P.X > 0 ? 0 : 1;
        if (Athletes.IsValidIndex(LastTouch[Team])) ++Athletes[LastTouch[Team]]->Goals;
        int32& Score = Team ? Snapshot.Coral : Snapshot.Blue;
        ++Score;
        if (Rules.bKnockout) EliminateOpponent(Team);
        else Snapshot.bFinished = Rules.GoalLimit > 0 && Score >= Rules.GoalLimit;
        Snapshot.GoalPause = 1.35f;
        ForceNetUpdate();
        Sound(0,false,true);
        return;
    }
    if (Side <= Post && Top <= Post && Velocity.X*P.X > 0) Sound(FMath::Abs(Velocity.X), true, false);
    P.X = FMath::Sign(P.X)*LineX;
    Velocity.X = -FMath::Sign(P.X)*FMath::Abs(Velocity.X)*.78;
}

void AFutMatch::EliminateOpponent(int32 ScoringTeam)
{
    TArray<int32, TInlineAllocator<8>> Opponents;
    for (int32 I = 0; I < Athletes.Num(); ++I)
    {
        if (!Athletes[I]->bEliminated && Athletes[I]->Profile.Team != ScoringTeam)
            Opponents.Add(I);
    }
    if (Opponents.IsEmpty()) return;

    LastEliminated = Opponents[FMath::RandHelper(Opponents.Num())];
    auto* Athlete = Athletes[LastEliminated].Get();
    Athlete->bEliminated = true;
    Athlete->SetActorHiddenInGame(true);
    Athlete->Charge = 0.f;
    Athlete->RunVelocity = FVector::ZeroVector;
    Athlete->ForceNetUpdate();
    Runners[LastEliminated] = FRunner();
    Snapshot.bFinished = Opponents.Num() == 1;
}

void AFutMatch::Sound_Implementation(float Speed, bool bFrame, bool bGoal)
{
    if (GetNetMode() == NM_DedicatedServer) return;
    if (auto* Audio = GetGameInstance()->GetSubsystem<UFutAudioSubsystem>())
    {
        if (bGoal) Audio->PlayGoal();
        else Audio->PlayImpact(Speed,bFrame);
    }
}

