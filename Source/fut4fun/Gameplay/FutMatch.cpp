#include "Gameplay/FutMatch.h"
#include "Gameplay/FutArena.h"
#include "Gameplay/FutBall.h"
#include "Gameplay/FutChallenge.h"
#include "Characters/FutCharacter.h"
#include "FutSessionSubsystem.h"
#include "FutPlayerController.h"
#include "Systems/FutAudioSubsystem.h"
#include "Engine/GameInstance.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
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
    // Practice has no score to reach; the menu keeps its own match preferences.
    if (Rules.Mode == EFutMode::Training || Rules.Mode == EFutMode::Challenge)
    {
        Rules.GoalLimit = Rules.TimeLimit = 0;
        Rules.bKnockout = false;
    }
    if (Rules.bKnockout) Rules.TimeLimit = 0;
    Snapshot.Clock = float(Rules.TimeLimit);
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
    if (Rules.Mode == EFutMode::Challenge)
    {
        Challenge = GetWorld()->SpawnActor<AFutChallenge>();
        if (Challenge) Challenge->Setup(Rules.Challenge);
    }
    Kickoff();
}

void AFutMatch::EndPlay(const EEndPlayReason::Type Reason)
{
    if (SlowMotionUntil > 0) UGameplayStatics::SetGlobalTimeDilation(this, 1.f);
    SlowMotionUntil = 0;
    if (IsValid(Challenge)) Challenge->Destroy();
    Super::EndPlay(Reason);
}

void AFutMatch::OnRep_Rules()
{
    if (GetNetMode() != NM_DedicatedServer && SpawnedArena)
        SpawnedArena->Build(Rules.bNeon);
}

void AFutMatch::RestartIfFinished()
{
    if (!HasAuthority() || (!Snapshot.bFinished && Rules.Mode == EFutMode::Host)) return;
    if (SlowMotionUntil > 0) UGameplayStatics::SetGlobalTimeDilation(this, 1.f);
    SlowMotionUntil = 0;
    Snapshot = {};
    Snapshot.Clock = float(Rules.TimeLimit);
    LastEliminated = PendingElimination = INDEX_NONE;
    bFinishAfterGoal = false;
    for (const auto& Athlete : Athletes)
    {
        Athlete->Shots = Athlete->Saves = Athlete->Goals = 0;
        Athlete->bEliminated = false;
        Athlete->SetActorHiddenInGame(false);
        Athlete->ForceNetUpdate();
    }
    if (Challenge) Challenge->Restart();
    Kickoff();
}

void AFutMatch::SkipReplay()
{
    if (!HasAuthority() || Snapshot.GoalPause <= 0 || Snapshot.bFinished) return;
    Snapshot.GoalPause = FMath::Min(Snapshot.GoalPause, .02f);
}

void AFutMatch::Kickoff()
{
    Snapshot.GoalPause = 0;
    Snapshot.bReplay = false;
    Snapshot.Scorer = INDEX_NONE;
    Snapshot.Ball = FVector(0,0,AFutBall::Radius);
    Velocity = FVector::ZeroVector;
    Locks.Reset();
    History.Reset();
    LastTouch[0] = LastTouch[1] = -1;
    Holder = INDEX_NONE;
    DangerTime = 0;
    bGroanPlayed = false;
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
        A->Slide = A->Down = A->SlideCooldown = A->Charge = A->Swing = A->Celebrate = 0;
        A->Energy = 1;
        A->StrideCycles = A->BallTap = 0;
        A->RunVelocity = FVector::ZeroVector;
    }
    if (Challenge && Runners.Num() > 0)
    {
        FVector Spot;
        Challenge->Spots(Runners[0].Position, Spot);
        Snapshot.Ball = Spot + FVector(0,0,AFutBall::Radius);
    }
    PlaceActors();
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
    // Crowd noise and movement follow the play on every screen.
    if (GetNetMode() != NM_DedicatedServer)
    {
        const FVector& B = Snapshot.Ball;
        const float Threat = FMath::SmoothStep(2300.f, 3500.f, float(FMath::Abs(B.X))) * (FMath::Abs(B.Y) < 1100 ? 1.f : .45f);
        const bool bCheer = Snapshot.GoalPause > ReplayTime && !Snapshot.bFinished;
        if (auto* Audio = GetGameInstance()->GetSubsystem<UFutAudioSubsystem>())
            Audio->SetCrowdExcitement(bCheer ? 1.f : Snapshot.Countdown > 0 ? 0.f : Threat);
        if (SpawnedArena && SpawnedArena->Audience)
            SpawnedArena->Audience->Cheer(bCheer ? 1.f : .25f * Threat, GetWorld()->GetTimeSeconds());
    }
    if (!HasAuthority())
    {
        for (const auto& A : Athletes) if (A) A->AdvanceNet();
        if (Ball) Ball->AdvanceNet();
        return;
    }
    if (!IsValid(Ball) || Runners.Num() != Athletes.Num()) return;
    if (SlowMotionUntil > 0 && FPlatformTime::Seconds() >= SlowMotionUntil)
    {
        UGameplayStatics::SetGlobalTimeDilation(this, 1.f);
        SlowMotionUntil = 0;
    }
    constexpr float Dt = 1.f / 120;
    Accumulator = FMath::Min(Accumulator + DeltaSeconds, .25f);
    while (Accumulator >= Dt)
    {
        SavePrevious();
        if (!Snapshot.bFinished) Step(Dt);
        Accumulator -= Dt;
    }
    if (Snapshot.bReplay) ApplyReplay();
    else
    {
        PlaceActors(Snapshot.bFinished ? 1.f : Accumulator / Dt);
        if (Snapshot.Countdown <= 0 && !Snapshot.bFinished && (Snapshot.GoalPause <= 0 || Snapshot.GoalPause > ReplayTime))
            RecordFrame();
    }
}

void AFutMatch::SavePrevious()
{
    PrevBall = Snapshot.Ball;
    PrevPositions.SetNum(Runners.Num());
    PrevFacings.SetNum(Runners.Num());
    for (int32 I = 0; I < Runners.Num(); ++I)
    {
        PrevPositions[I] = Runners[I].Position;
        PrevFacings[I] = Runners[I].Facing;
    }
}

void AFutMatch::PlaceActors(float Alpha)
{
    const bool bBlend = Alpha < 1.f && PrevPositions.Num() == Runners.Num();
    Alpha = FMath::Clamp(Alpha, 0.f, 1.f);
    if (Ball) Ball->SetActorLocation(bBlend ? FMath::Lerp(PrevBall, Snapshot.Ball, Alpha) : Snapshot.Ball);
    for (int32 I = 0; I < Runners.Num(); ++I)
    {
        auto& R = Runners[I];
        auto* A = Athletes[I].Get();
        if (!A || A->bEliminated) continue;
        A->RunVelocity = Snapshot.GoalPause > 0 && Snapshot.GoalPause <= ReplayTime ? FVector::ZeroVector : R.Motion;
        const FVector Position = bBlend ? FMath::Lerp(PrevPositions[I], R.Position, Alpha) : R.Position;
        const FQuat Facing = bBlend ? FQuat::Slerp(PrevFacings[I].ToOrientationQuat(), R.Facing.ToOrientationQuat(), Alpha)
                                    : R.Facing.ToOrientationQuat();
        A->SetActorLocationAndRotation(Position + FVector(0,0,92), Facing);
    }
    if (!bBlend) SavePrevious();
}

void AFutMatch::Step(float Dt)
{
    if (Snapshot.Countdown > 0.f)
    {
        Snapshot.Countdown = FMath::Max(0.f, Snapshot.Countdown - Dt);
        if (Snapshot.Countdown == 0.f)
        {
            ForceNetUpdate();
            CueReliable(EFutCue::Whistle, 1.f);
        }
        return;
    }
    if (Snapshot.GoalPause > 0)
    {
        Snapshot.GoalPause -= Dt;
        // Free practice keeps going after the celebration; replays are for matches.
        if (Rules.Mode == EFutMode::Training && Snapshot.GoalPause <= ReplayTime) Snapshot.GoalPause = 0;
        else if (Snapshot.GoalPause > ReplayTime) Celebrate(Dt);
        else if (!Snapshot.bReplay && History.Num() > 1)
        {
            Snapshot.bReplay = true;
            ForceNetUpdate();
        }
        if (Snapshot.GoalPause <= 0) EndGoalPause();
        return;
    }
    if (Rules.TimeLimit > 0 && !Snapshot.bOvertime)
    {
        Snapshot.Clock = FMath::Max(0.f, Snapshot.Clock - Dt);
        if (Snapshot.Clock <= 0.f)
        {
            ForceNetUpdate();
            if (Snapshot.Blue != Snapshot.Coral) return Finish();
            // Level at full time: golden goal decides it.
            Snapshot.bOvertime = true;
            CueReliable(EFutCue::Whistle, 1.f);
        }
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
    const bool bResetting = Challenge && Challenge->IsResetting();
    for (int32 I = 0; I < Runners.Num(); ++I)
    {
        if (Athletes[I]->bEliminated) continue;
        auto& P = Runners[I].Position;
        P.X = FMath::Clamp(P.X, -3550., 3550.);
        P.Y = FMath::Clamp(P.Y, -2150., 2150.);
        if (!bResetting) Touch(I, Dt);
        auto& F = Runners[I].Input;
        F.bJump = F.bSlide = F.bShoot = false;
    }
    if (!Challenge) return Advance(Dt);
    // Drills: the ball rests in the net for a moment after each attempt, then returns to the spot.
    if (bResetting) AdvanceInNet(Dt);
    else Advance(Dt);
    const bool bCarrying = Runners.Num() > 0 && Runners[0].Possess > 0 && Holder == 0;
    if (Challenge->Update(Dt, Snapshot.Ball, Runners.Num() > 0 ? Runners[0].Position : FVector::ZeroVector, bCarrying, Holder == 0))
    {
        // The attempt is over: back to the spot.
        FVector Spot;
        Challenge->Spots(Runners[0].Position, Spot);
        Runners[0].Motion = FVector::ZeroVector;
        Runners[0].Facing = FVector::ForwardVector;
        Runners[0].Possess = 0;
        Snapshot.Ball = Spot + FVector(0,0,AFutBall::Radius);
        Velocity = FVector::ZeroVector;
        Holder = INDEX_NONE;
    }
    if (Challenge->IsComplete()) Finish();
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
    R.ReceiveQuiet = FMath::Max(0.f, R.ReceiveQuiet - Dt);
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

void AFutMatch::EliminateOpponent(int32 Index)
{
    if (!Athletes.IsValidIndex(Index)) return;
    auto* Athlete = Athletes[Index].Get();
    Athlete->bEliminated = true;
    Athlete->SetActorHiddenInGame(true);
    Athlete->Charge = 0.f;
    Athlete->RunVelocity = FVector::ZeroVector;
    Athlete->ForceNetUpdate();
    Runners[Index] = FRunner();
}

void AFutMatch::Finish()
{
    if (Snapshot.bFinished) return;
    Snapshot.bFinished = true;
    Snapshot.GoalPause = 0;
    Snapshot.bReplay = false;
    if (Challenge) Challenge->Stop();
    else ComputeMvp();
    ForceNetUpdate();
    CueReliable(EFutCue::WhistleEnd, 1.f);
}

void AFutMatch::ComputeMvp()
{
    int32 Alive[2] = {};
    for (const auto& A : Athletes)
        if (IsValid(A) && !A->bEliminated) ++Alive[A->Profile.Team];
    const int32 Winner = Rules.bKnockout ? (Alive[0] > 0 ? 0 : 1)
        : Snapshot.Blue == Snapshot.Coral ? -1 : (Snapshot.Blue > Snapshot.Coral ? 0 : 1);
    float Best = -1;
    Snapshot.Mvp = INDEX_NONE;
    for (int32 I = 0; I < Athletes.Num(); ++I)
    {
        const auto* A = Athletes[I].Get();
        if (!IsValid(A)) continue;
        const float Score = A->Goals * 3.f + A->Saves * 2.f + A->Shots * .5f + (A->Profile.Team == Winner ? 1.5f : 0.f);
        if (Score > Best) { Best = Score; Snapshot.Mvp = I; }
    }
}

void AFutMatch::Cue_Implementation(EFutCue Sound, float Strength)
{
    if (GetNetMode() == NM_DedicatedServer) return;
    if (auto* Audio = GetGameInstance()->GetSubsystem<UFutAudioSubsystem>()) Audio->PlayCue(Sound, Strength);
}

void AFutMatch::CueReliable_Implementation(EFutCue Sound, float Strength)
{
    Cue_Implementation(Sound, Strength);
}
