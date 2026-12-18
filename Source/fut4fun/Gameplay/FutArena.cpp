#include "Gameplay/FutArena.h"
#include "Characters/FutCharacter.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/BoxComponent.h"
#include "Animation/AnimSequence.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace FutScene
{
    UInstancedStaticMeshComponent* Batch(AActor* Parent, UStaticMesh* Mesh, UMaterialInterface* Base, FColor Color, const TCHAR* Optional = nullptr)
    {
        auto* C = NewObject<UInstancedStaticMeshComponent>(Parent);
        C->SetupAttachment(Parent->GetRootComponent());
        C->SetStaticMesh(Mesh);
        // The wide floor, painted markings, stands and spectators receive shadows.
        // Reserve dynamic shadow work for the players and ball.
        C->SetCastShadow(false);
        C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        if (Optional)
        {
            if (auto* Mat = LoadObject<UMaterialInterface>(nullptr, Optional, nullptr, LOAD_NoWarn)) Base = Mat;
        }
        auto* MID = UMaterialInstanceDynamic::Create(Base,C);
        MID->SetVectorParameterValue(TEXT("Color"),FLinearColor::FromSRGBColor(Color));
        MID->SetVectorParameterValue(TEXT("Tint"),FLinearColor::FromSRGBColor(Color));
        C->SetMaterial(0,MID);
        C->RegisterComponent();
        return C;
    }

    void Put(UInstancedStaticMeshComponent* Group, FVector P, FVector Dimensions, double Yaw = 0)
    {
        Group->AddInstance(FTransform(FRotator(0,Yaw,0),P,Dimensions/100));
    }
}

AFutArena::AFutArena()
{
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Stadium")));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Block(TEXT("/Engine/BasicShapes/Cube.Cube"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Round(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Mat(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    Cube = Block.Object;
    Sphere = Round.Object;
    BaseMaterial = Mat.Object;
    static ConstructorHelpers::FObjectFinder<USkeletalMesh> M(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
    static ConstructorHelpers::FObjectFinder<USkeletalMesh> Q(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Quinn_Simple.SKM_Quinn_Simple"));
    Manny = M.Object;
    Quinn = Q.Object;
    static ConstructorHelpers::FObjectFinder<UAnimSequence> Idle(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle.MM_Idle"));
    IdleClip = Idle.Object;

    auto* Floor = CreateDefaultSubobject<UBoxComponent>(TEXT("FootIKGround"));
    Floor->SetupAttachment(RootComponent);
    Floor->SetBoxExtent(FVector(4000,2600,20));
    Floor->SetRelativeLocation(FVector(0,0,-20));
    Floor->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Floor->SetCollisionResponseToAllChannels(ECR_Ignore);
    Floor->SetCollisionResponseToChannel(ECC_Camera,ECR_Block);
}

void AFutArena::Build(bool bNeon)
{
    using namespace FutScene;
    auto* Key = NewObject<UDirectionalLightComponent>(this);
    Key->SetupAttachment(RootComponent);
    Key->SetForwardShadingPriority(1);
    Key->SetRelativeRotation(FRotator(-49,35,0));
    Key->SetIntensity(bNeon ? 3.5f : 6.5f);
    Key->SetLightColor(bNeon ? FLinearColor(.46f,.69f,1) : FLinearColor(1,.91f,.8f));
    Key->RegisterComponent();
    auto* Fill = NewObject<UDirectionalLightComponent>(this);
    Fill->SetupAttachment(RootComponent);
    Fill->SetRelativeRotation(FRotator(-28,-145,0));
    Fill->SetCastShadows(false);
    Fill->SetIntensity(bNeon ? 1.2f : 2.2f);
    Fill->SetLightColor(bNeon ? FLinearColor(.95f,.25f,.68f) : FLinearColor(.65f,.8f,1));
    Fill->RegisterComponent();
    auto* Sky = NewObject<USkyAtmosphereComponent>(this);
    Sky->SetupAttachment(RootComponent);
    Sky->RegisterComponent();
    auto* Grade = NewObject<UPostProcessComponent>(this);
    Grade->SetupAttachment(RootComponent);
    Grade->bUnbound = true;
    auto& PP = Grade->Settings;
    PP.bOverride_AutoExposureMinBrightness = PP.bOverride_AutoExposureMaxBrightness = true;
    PP.AutoExposureMinBrightness = -1;
    PP.AutoExposureMaxBrightness = 4;
    PP.bOverride_FilmSlope = PP.bOverride_FilmShoulder = true;
    PP.FilmSlope = .88f;
    PP.FilmShoulder = .26f;
    PP.bOverride_BloomIntensity = true;
    PP.BloomIntensity = bNeon ? .65f : .2f;
    PP.bOverride_MotionBlurAmount = true;
    PP.MotionBlurAmount = .09f;
    Grade->RegisterComponent();

    auto* Turf = Batch(this,Cube,BaseMaterial,bNeon ? FColor(15,68,78) : FColor(55,111,51),TEXT("/Game/Fut4Fun/Materials/MI_Grass.MI_Grass"));
    auto* Stripe = Batch(this,Cube,BaseMaterial,bNeon ? FColor(19,78,87) : FColor(65,124,58),TEXT("/Game/Fut4Fun/Materials/MI_Grass.MI_Grass"));
    // One strip spans 4.5 by 44 m. Share the same fine grain across all the stripes.
    constexpr int32 W=256, TexHeight=2048;
    auto* Grass = UTexture2D::CreateTransient(W,TexHeight,PF_B8G8R8A8);
    auto& Mip = Grass->GetPlatformData()->Mips[0];
    auto* Pixels = static_cast<FColor*>(Mip.BulkData.Lock(LOCK_READ_WRITE));
    FRandomStream Noise(1729);
    for (int32 Y=0; Y<TexHeight; ++Y)
    for (int32 X=0; X<W; ++X)
    {
        const float Patch = FMath::PerlinNoise2D(FVector2D(X*.044,Y*.044));
        const int32 Shade = FMath::Clamp(Noise.RandRange(152,226) + FMath::RoundToInt(38*Patch),110,245);
        Pixels[Y*W+X] = FColor(Shade,Shade,Shade);
    }
    Mip.BulkData.Unlock();
    Grass->UpdateResource();
    for (auto* Group : {Turf, Stripe})
        if (auto* MID=Cast<UMaterialInstanceDynamic>(Group->GetMaterial(0)))
            MID->SetTextureParameterValue(TEXT("Albedo"),Grass);
    auto* White = Batch(this,Cube,BaseMaterial,FColor(237,251,255));
    auto* Lines = bNeon ? Batch(this,Cube,BaseMaterial,FColor(80,255,236),TEXT("/Game/Fut4Fun/Materials/MI_Neon.MI_Neon")) : White;
    auto* Stands = Batch(this,Cube,BaseMaterial,FColor(23,36,55));
    auto* Blue = Batch(this,Cube,BaseMaterial,FColor(32,134,255));
    auto* Coral = Batch(this,Cube,BaseMaterial,FColor(255,73,56));
    Put(Turf,{0,0,-26},{8400,5600,50});
    for (int32 I=0; I<16; ++I) Put(I%2 ? Stripe : Turf,{-3375.+450*I,0,-5},{450,4400,10});
    Put(Lines,{0,0,1},{11,4400,2});
    for (int32 I=0; I<80; ++I)
    {
        const double Angle = 4.5*I;
        Put(Lines,FVector(650,0,1).RotateAngleAxis(Angle,FVector::UpVector),{11,53,2},Angle);
    }
    for (double S : {-1.,1.})
    {
        Put(Lines,{0,2195*S,1},{7200,10,2});
        Put(Lines,{3595*S,0,1},{10,4400,2});
        Put(Lines,{2700*S,0,1},{10,2000,2});
        Put(White,{3600*S,0,240},{16,616,16});
        Put(Stands,{0,2340*S,50},{7900,22,100});
        Put(Stands,{3950*S,0,50},{22,4700,100});
        Put(S < 0 ? Blue : Coral,{0,2340*S,102},{7900,26,9});
        for (double Side : {-1.,1.})
        {
            Put(Lines,{3150*S,1000*Side,1},{900,10,2});
            Put(White,{3600*S,300*Side,120},{16,16,240});
            Put(White,{3700*S,300*Side,240},{200,7,7});
            for (int32 H=20; H<=240; H+=20) Put(White,{3700*S,300*Side,double(H)},{200,1,1});
        }
        for (int32 Y=-300; Y<=300; Y+=20)
        {
            Put(White,{3800*S,double(Y),120},{1,1,240});
            Put(White,{3700*S,double(Y),240},{200,1,1});
        }
        for (int32 H=20; H<=240; H+=20) Put(White,{3800*S,0,double(H)},{1,600,1});
        for (int32 Row=0; Row<8; ++Row)
        {
            const double Height = 140+Row*64;
            Put(Stands,{0,S*(2540+Row*100),Height*.5},{7900,100,Height});
            Put(Stands,{S*(4100+Row*100),0,Height*.5},{100,6300,Height});
            Put(S < 0 ? Blue : Coral,{0,S*(2490+Row*100),Height-8},{7900,9,12});
        }
    }
    if (auto* Crowd = GetWorld()->SpawnActor<AFutCrowd>())
    {
        Audience = Crowd;
        Crowd->SetOwner(this);
        Crowd->Populate(Sphere, BaseMaterial);
    }
}

AFutCrowd::AFutCrowd()
{
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Fans")));
}

void AFutCrowd::Populate(UStaticMesh* Shape, UMaterialInterface* Base)
{
    using namespace FutScene;
    auto* Blue = Batch(this,Shape,Base,FColor(36,134,240));
    auto* Red = Batch(this,Shape,Base,FColor(255,95,74));
    auto* Faces = Batch(this,Shape,Base,FColor(188,132,92));
    auto* Navy = Batch(this,Shape,Base,FColor(20,34,60));
    auto* Pearl = Batch(this,Shape,Base,FColor(212,222,225));
    auto* Dark = Batch(this,Shape,Base,FColor(87,53,39));
    auto* Hair = Batch(this,Shape,Base,FColor(33,24,23));
    FRandomStream Rand(417);
    for (bool bEnd : {false,true})
    for (double S : {-1.,1.})
    for (int32 Row=0; Row<8; ++Row)
    for (int32 Seat=-48; Seat<=48; ++Seat)
    {
        if ((bEnd && FMath::Abs(Seat)>38) || Seat%12 == 0 || Rand.FRand() < .09f) continue;
        const double H = 178+Row*64+Rand.FRandRange(-8,8);
        const FVector P = bEnd ? FVector(S*(4100+Row*100),80*Seat,H) : FVector(80*Seat,S*(2540+Row*100),H);
        const float Kit = Rand.FRand();
        auto* Team = (bEnd ? S<0 : Seat<0) ? Blue : Red;
        Put(Kit<.34f ? Navy : Kit<.53f ? Pearl : Team,P,bEnd ? FVector(41,53,84) : FVector(53,41,84));
        Put(Rand.FRand()<.5f ? Faces : Dark,P+FVector(0,0,50),{25,25,31});
        if (Rand.FRand()<.8f) Put(Hair,P+FVector(0,0,60),{26,26,16});
    }
}

void AFutArena::Preview(int32 PlayerOne, int32 PlayerTwo)
{
    FFutPlayerProfile P1, P2;
    P1.RosterIndex = PlayerOne;
    P1.Team = 0;
    P2.RosterIndex = PlayerTwo;
    P2.Team = 1;
    Preview(P1, P2);
}

void AFutArena::Preview(const FFutPlayerProfile& PlayerOne, const FFutPlayerProfile& PlayerTwo)
{
    while (Models.Num() < 2)
    {
        const int32 I = Models.Num();
        auto* Model = NewObject<USkeletalMeshComponent>(this);
        Model->SetupAttachment(RootComponent);
        Model->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Model->SetRelativeLocationAndRotation(FVector(0, I ? 111 : -111, 0), FRotator(0, I ? 120 : 60, 0));
        Model->RegisterComponent();
        Models.Add(Model);

        auto* HairComp = NewObject<UStaticMeshComponent>(this);
        HairComp->SetupAttachment(Model);
        HairComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        HairComp->SetVisibility(false);
        HairComp->RegisterComponent();
        HairModels.Add(HairComp);
    }
    const FFutPlayerProfile Profiles[2] = {PlayerOne, PlayerTwo};
    for (int32 I = 0; I < 2; ++I)
    {
        FFutPlayerProfile Profile = Profiles[I];
        Profile.Team = I;
        if (bPreviewInit[I] && PreviewProfiles[I].SameAppearance(Profile) && PreviewProfiles[I].Team == Profile.Team) continue;
        PreviewProfiles[I] = Profile;
        bPreviewInit[I] = true;

        USkeletalMesh* Desired = nullptr;
        if (Profile.bCustom)
            Desired = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Fut4Fun/Characters/SKM_Fut_Custom.SKM_Fut_Custom"), nullptr, LOAD_NoWarn);
        else
        {
            static const TCHAR* RosterNames[12] = {
                TEXT("00_Davi"), TEXT("01_Theo"), TEXT("02_Luna"), TEXT("03_Bento"),
                TEXT("04_Yumi"), TEXT("05_Ravi"), TEXT("06_Mel"), TEXT("07_Nico"),
                TEXT("08_Lia"), TEXT("09_Caio"), TEXT("10_Sol"), TEXT("11_Ivo"),
            };
            const int32 Clamped = FMath::Clamp(Profile.RosterIndex, 0, 11);
            const FString MeshPath = FString::Printf(TEXT("/Game/Fut4Fun/Characters/SKM_Fut_%s.SKM_Fut_%s"), RosterNames[Clamped], RosterNames[Clamped]);
            Desired = LoadObject<USkeletalMesh>(nullptr, *MeshPath, nullptr, LOAD_NoWarn);
        }
        if (!Desired)
        {
            const int32 Index = Profile.RosterIndex;
            Desired = (Index == 2 || Index == 4 || Index == 6 || Index == 8 || Index == 10) ? Quinn.Get() : Manny.Get();
        }
        auto* Model = Models[I].Get();
        Model->SetSkeletalMeshAsset(Desired);
        if (!IdleClip) IdleClip = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Fut4Fun/Animations/AS_Fut_Idle.AS_Fut_Idle"), nullptr, LOAD_NoWarn);
        if (IdleClip) Model->PlayAnimation(IdleClip, true);
        AFutCharacter::ApplyAppearance(Model, Profile, HairModels.IsValidIndex(I) ? HairModels[I].Get() : nullptr, 1.f);
    }
}

void AFutArena::HidePreview()
{
    for (const auto& HairComp : HairModels) if (HairComp) HairComp->DestroyComponent();
    for (const auto& Model : Models) if (Model) Model->DestroyComponent();
    HairModels.Reset();
    Models.Reset();
    bPreviewInit[0] = bPreviewInit[1] = false;
    if (Audience) Audience->Destroy();
}






void AFutCrowd::Cheer(float Amount, float Time)
{
    const float Dt = FMath::Clamp(Time - LastTime, 0.f, .1f);
    LastTime = Time;
    Level = FMath::FInterpTo(Level, FMath::Clamp(Amount, 0.f, 1.f), Dt, Amount > Level ? 6.f : 1.5f);
    // A quick hop for the celebration, a restless sway while the ball is near a goal.
    const float Hop = FMath::Abs(FMath::Sin(Time * 8.5f)) * 16.f;
    RootComponent->SetRelativeLocation(FVector(0, 0, Level * Hop));
}
