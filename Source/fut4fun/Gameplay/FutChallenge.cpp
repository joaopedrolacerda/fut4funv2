#include "Gameplay/FutChallenge.h"
#include "Gameplay/FutBall.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    // The attacked goal: line at X = 3600, posts at |Y| = 300, bar at 240 cm.
    constexpr double GoalX = 3600, PostY = 300, BarZ = 240;
    void Bar(UInstancedStaticMeshComponent* Group, FVector Center, FVector Size)
    {
        Group->AddInstance(FTransform(FRotator::ZeroRotator, Center, Size / 100));
    }
}

AFutChallenge::AFutChallenge()
{
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Course")));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Block(TEXT("/Engine/BasicShapes/Cube.Cube"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Mat(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    Cube = Block.Object;
    BaseMaterial = Mat.Object;
}

FString AFutChallenge::Title(EFutChallenge Kind)
{
    switch (Kind)
    {
    case EFutChallenge::Aim: return TEXT("Pontaria");
    case EFutChallenge::Chip: return TEXT("Por cima da barreira");
    case EFutChallenge::Slalom: return TEXT("Slalom");
    default: return FString();
    }
}

FString AFutChallenge::Description(EFutChallenge Kind)
{
    switch (Kind)
    {
    case EFutChallenge::Aim: return TEXT("Acerte os 5 alvos no gol, na ordem em que acendem.");
    case EFutChallenge::Chip: return TEXT("Faça 5 gols por cima da barreira. Segure Ctrl para levantar a bola.");
    case EFutChallenge::Slalom: return TEXT("Conduza a bola pelas 6 portas, na ordem, e termine com gol.");
    default: return FString();
    }
}

UInstancedStaticMeshComponent* AFutChallenge::Group(FLinearColor Color)
{
    auto* C = NewObject<UInstancedStaticMeshComponent>(this);
    C->SetupAttachment(RootComponent);
    C->SetStaticMesh(Cube);
    C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    C->SetCastShadow(false);
    auto* Material = UMaterialInstanceDynamic::Create(BaseMaterial, C);
    Material->SetVectorParameterValue(TEXT("Color"), Color);
    C->SetMaterial(0, Material);
    C->RegisterComponent();
    return C;
}

void AFutChallenge::Setup(EFutChallenge InKind)
{
    Kind = InKind;
    for (auto* Old : {Active.Get(), Pending.Get(), Solid.Get()})
        if (Old) Old->DestroyComponent();
    Active = Group(FLinearColor(.2f, 1.f, .45f));
    Pending = Group(FLinearColor(.75f, .8f, .85f));
    Solid = Group(FLinearColor(1.f, .42f, .08f));
    Targets.Reset();
    switch (Kind)
    {
    case EFutChallenge::Aim:
        // Corners first, then the hardest spot under the bar.
        for (const FVector2D& YZ : {FVector2D(-215, 180), FVector2D(215, 60), FVector2D(215, 180), FVector2D(-215, 60), FVector2D(0, 190)})
            Targets.Add({FVector(GoalX - 12, YZ.X, YZ.Y), FVector2D(75, 48)});
        Total = Targets.Num();
        break;
    case EFutChallenge::Chip:
        Total = 5;
        break;
    case EFutChallenge::Slalom:
        for (int32 I = 0; I < 6; ++I)
            Targets.Add({FVector(-2300 + I * 820, I % 2 ? 520 : -520, 0), FVector2D(70, 140)});
        Total = Targets.Num();
        break;
    default: break;
    }
    Restart();
}

void AFutChallenge::Restart()
{
    Progress = Attempts = 0;
    Elapsed = 0;
    bStarted = bComplete = false;
    bRunning = true;
    ResetDelay = Idle = 0;
    Feedback.Reset();
    FeedbackAge = 10;
    Redraw();
}

void AFutChallenge::Spots(FVector& Runner, FVector& BallSpot) const
{
    if (Kind == EFutChallenge::Slalom)
    {
        Runner = FVector(-3150, 0, 0);
        BallSpot = FVector(-2950, 0, 0);
        return;
    }
    BallSpot = FVector(Kind == EFutChallenge::Chip ? 2250 : 2050, 0, 0);
    Runner = BallSpot - FVector(160, 0, 0);
}

bool AFutChallenge::IsGoalOpen(const FVector& Ball) const
{
    if (!bRunning || bComplete) return false;
    if (Kind == EFutChallenge::Chip) return Ball.Z > ChipHeight + AFutBall::Radius;
    if (Kind == EFutChallenge::Slalom) return Progress >= Total;
    return true;
}

void AFutChallenge::Say(const FString& Text)
{
    Feedback = Text;
    FeedbackAge = 0;
}

void AFutChallenge::Shot(const FVector& Ball)
{
    if (ResetDelay > 0 || !bRunning) return;
    ++Attempts;
    ResetDelay = .8f;
    switch (Kind)
    {
    case EFutChallenge::Aim:
    {
        const auto& T = Targets[FMath::Clamp(Progress, 0, Targets.Num() - 1)];
        const double Slack = AFutBall::Radius * .6;
        if (FMath::Abs(Ball.Y - T.Center.Y) <= T.Half.X + Slack && FMath::Abs(Ball.Z - T.Center.Z) <= T.Half.Y + Slack)
        {
            ++Progress;
            Say(Progress >= Total ? TEXT("Todos os alvos!") : FString::Printf(TEXT("Alvo %d de %d"), Progress, Total));
        }
        else Say(TEXT("Gol, mas fora do alvo"));
        break;
    }
    case EFutChallenge::Chip:
        ++Progress;
        Say(Progress >= Total ? TEXT("Cinco gols!") : FString::Printf(TEXT("Gol %d de %d"), Progress, Total));
        break;
    case EFutChallenge::Slalom:
        Progress = Total;
        Say(TEXT("Percurso completo!"));
        bComplete = true;
        break;
    default: break;
    }
    if (Kind != EFutChallenge::Slalom && Progress >= Total) bComplete = true;
    Redraw();
}

bool AFutChallenge::Update(float Dt, const FVector& Ball, const FVector& Runner, bool bCarrying, bool bTouched)
{
    FeedbackAge += Dt;
    const float BallSpeed = Dt > 0 ? (Ball - LastBall).Size() / Dt : 0.f;
    LastBall = Ball;
    if (!bRunning) return false;
    if (!bStarted && bTouched) bStarted = true;
    if (bStarted && !bComplete) Elapsed += Dt;
    if (ResetDelay > 0)
    {
        ResetDelay -= Dt;
        return ResetDelay <= 0 && !bComplete;
    }
    if (Kind == EFutChallenge::Slalom && Progress < Total && bCarrying)
    {
        const auto& Gate = Targets[Progress];
        if (FMath::Abs(Ball.X - Gate.Center.X) < Gate.Half.X && FMath::Abs(Ball.Y - Gate.Center.Y) < Gate.Half.Y)
        {
            ++Progress;
            Say(Progress >= Total ? TEXT("Agora faça o gol!") : FString::Printf(TEXT("Porta %d de %d"), Progress, Total));
            Redraw();
        }
    }
    // A shot that went wide and stopped far away comes back to the spot on its own.
    if (Kind != EFutChallenge::Slalom && bStarted)
    {
        const bool bAway = BallSpeed < 40.f && FVector::Dist2D(Ball, Runner) > 450.;
        Idle = bAway ? Idle + Dt : 0.f;
        if (Idle > 1.2f)
        {
            Idle = 0;
            ++Attempts;
            Say(TEXT("Tente de novo"));
            return true;
        }
    }
    return false;
}

void AFutChallenge::Redraw()
{
    if (!Active) return;
    Active->ClearInstances();
    Pending->ClearInstances();
    Solid->ClearInstances();
    const double X = GoalX - 12;
    switch (Kind)
    {
    case EFutChallenge::Aim:
        for (int32 I = Progress; I < Targets.Num(); ++I)
        {
            auto* G = I == Progress ? Active.Get() : Pending.Get();
            const auto& T = Targets[I];
            // A thick bright frame for the live target, thin grey ones for the rest.
            const double W = I == Progress ? 16 : 6;
            Bar(G, T.Center + FVector(0, 0, T.Half.Y), FVector(4, T.Half.X * 2 + W, W));
            Bar(G, T.Center - FVector(0, 0, T.Half.Y), FVector(4, T.Half.X * 2 + W, W));
            Bar(G, T.Center + FVector(0, T.Half.X, 0), FVector(4, W, T.Half.Y * 2));
            Bar(G, T.Center - FVector(0, T.Half.X, 0), FVector(4, W, T.Half.Y * 2));
            // The live target is also a solid plate just inside the goal, readable from midfield.
            if (I == Progress) Bar(G, T.Center + FVector(30, 0, 0), FVector(2, T.Half.X * 2, T.Half.Y * 2));
        }
        break;
    case EFutChallenge::Chip:
        // The barrier: a solid board across the goal mouth with a bright top edge.
        Bar(Solid, FVector(GoalX - 6, 0, ChipHeight * .5), FVector(10, PostY * 2 - 20, ChipHeight));
        Bar(Active, FVector(GoalX - 6, 0, ChipHeight + 3), FVector(12, PostY * 2 - 20, 6));
        break;
    case EFutChallenge::Slalom:
        for (int32 I = Progress; I < Targets.Num(); ++I)
        {
            auto* G = I == Progress ? Active.Get() : Pending.Get();
            const auto& Gate = Targets[I];
            for (double Side : {-1., 1.})
                Bar(G, Gate.Center + FVector(0, Side * Gate.Half.Y, 75), FVector(14, 14, 150));
            if (I == Progress) Bar(G, Gate.Center + FVector(0, 0, 150), FVector(8, Gate.Half.Y * 2, 8));
        }
        // The goal lights up once every gate is done.
        if (Progress >= Total)
            for (double Side : {-1., 1.})
                Bar(Active, FVector(X, Side * PostY, BarZ * .5), FVector(8, 8, BarZ));
        break;
    default: break;
    }
}
