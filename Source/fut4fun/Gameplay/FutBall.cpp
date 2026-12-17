#include "Gameplay/FutBall.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

AFutBall::AFutBall()
{
    bReplicates = true;
    bAlwaysRelevant = true;
    SetNetUpdateFrequency(30);
    SetReplicateMovement(true);
    HitSphere = CreateDefaultSubobject<USphereComponent>(TEXT("BallTrace"));
    SetRootComponent(HitSphere);
    HitSphere->InitSphereRadius(Radius);
    HitSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    HitSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
    HitSphere->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
    Shell = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Ball"));
    Shell->SetupAttachment(HitSphere);
    Shell->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    Shell->SetStaticMesh(Sphere.Object);
    // The engine sphere is 100 cm across.
    Shell->SetRelativeScale3D(FVector(Radius / 50.f));
}

// Directional Voronoi cells of a truncated icosahedron on the sphere UVs.
static UTexture2D* MakePanelMap()
{
    constexpr int32 W = 512, H = 256;
    TArray<FVector3f> Normals;
    constexpr float Phi = 1.618034f;
    for (float A : {-1.f,1.f})
    for (float B : {-Phi,Phi})
    {
        Normals.Emplace(0,A,B);
        Normals.Emplace(A,B,0);
        Normals.Emplace(B,0,A);
    }
    for (int32 I=0; I<12; ++I)
    for (int32 J=I+1; J<12; ++J)
    for (int32 K=J+1; K<12; ++K)
    {
        if ((Normals[I]-Normals[J]).SizeSquared()<4.01f &&
            (Normals[J]-Normals[K]).SizeSquared()<4.01f &&
            (Normals[K]-Normals[I]).SizeSquared()<4.01f)
        {
            const auto Face = (Normals[I]+Normals[J]+Normals[K]).GetSafeNormal();
            Normals.Add(Face);
        }
    }
    for (int32 I=0; I<12; ++I) Normals[I] = Normals[I].GetSafeNormal()*.975f;
    UTexture2D* Tex = UTexture2D::CreateTransient(W,H,PF_B8G8R8A8);
    auto& Mip = Tex->GetPlatformData()->Mips[0];
    auto* Pixels = static_cast<FColor*>(Mip.BulkData.Lock(LOCK_READ_WRITE));
    for (int32 Y=0; Y<H; ++Y)
    for (int32 X=0; X<W; ++X)
    {
        const float Lat = UE_PI*((Y+.5f)/H-.5f), Lon = 2*UE_PI*(X+.5f)/W;
        const FVector3f N(FMath::Cos(Lon)*FMath::Cos(Lat),FMath::Sin(Lon)*FMath::Cos(Lat),FMath::Sin(Lat));
        float Best=-2.f, Second=-2.f;
        int32 Cell=0;
        for (int32 I=0; I<Normals.Num(); ++I)
        {
            const float D = N | Normals[I];
            if (D>Best) { Second=Best; Best=D; Cell=I; }
            else Second=FMath::Max(Second,D);
        }
        Pixels[Y*W+X] = Cell<12 ? FColor(17,28,49) :
            Best-Second<.005f ? FColor(116,129,143) : FColor::White;
    }
    Mip.BulkData.Unlock();
    Tex->UpdateResource();
    return Tex;
}

void AFutBall::BeginPlay()
{
    Super::BeginPlay();
    if (auto* Mat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Fut4Fun/Materials/MI_Ball.MI_Ball"), nullptr, LOAD_NoWarn))
    {
        auto* Leather = Shell->CreateDynamicMaterialInstance(0,Mat);
        Leather->SetTextureParameterValue(TEXT("Albedo"),MakePanelMap());
    }
}
