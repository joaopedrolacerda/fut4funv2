#include "Characters/FutCharacter.h"
#include "Characters/FutAnimInstance.h"
#include "Engine/DataTable.h"
#include "Animation/AnimInstance.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "ReferenceSkeleton.h"
#include "UObject/ConstructorHelpers.h"

namespace FutAppearance
{
static const TCHAR* RosterPaths[12] = {
    TEXT("/Game/Fut4Fun/Characters/SKM_Fut_00_Davi.SKM_Fut_00_Davi"),
    TEXT("/Game/Fut4Fun/Characters/SKM_Fut_01_Theo.SKM_Fut_01_Theo"),
    TEXT("/Game/Fut4Fun/Characters/SKM_Fut_02_Luna.SKM_Fut_02_Luna"),
    TEXT("/Game/Fut4Fun/Characters/SKM_Fut_03_Bento.SKM_Fut_03_Bento"),
    TEXT("/Game/Fut4Fun/Characters/SKM_Fut_04_Yumi.SKM_Fut_04_Yumi"),
    TEXT("/Game/Fut4Fun/Characters/SKM_Fut_05_Ravi.SKM_Fut_05_Ravi"),
    TEXT("/Game/Fut4Fun/Characters/SKM_Fut_06_Mel.SKM_Fut_06_Mel"),
    TEXT("/Game/Fut4Fun/Characters/SKM_Fut_07_Nico.SKM_Fut_07_Nico"),
    TEXT("/Game/Fut4Fun/Characters/SKM_Fut_08_Lia.SKM_Fut_08_Lia"),
    TEXT("/Game/Fut4Fun/Characters/SKM_Fut_09_Caio.SKM_Fut_09_Caio"),
    TEXT("/Game/Fut4Fun/Characters/SKM_Fut_10_Sol.SKM_Fut_10_Sol"),
    TEXT("/Game/Fut4Fun/Characters/SKM_Fut_11_Ivo.SKM_Fut_11_Ivo"),
};

static const float HeightScales[12] = {
    1.00f, 1.02f, 0.96f, 1.01f, 0.95f, 0.99f,
    0.97f, 1.01f, 0.96f, 1.03f, 0.96f, 1.02f
};

static const FColor CustomSkins[6] = {
    FColor(243, 205, 186),
    FColor(229, 178, 138),
    FColor(198, 139, 89),
    FColor(165, 107, 67),
    FColor(125, 76, 48),
    FColor(83, 50, 32),
};

static const FColor CustomHairs[5] = {
    FColor(24, 23, 28),
    FColor(74, 50, 34),
    FColor(200, 158, 84),
    FColor(154, 61, 34),
    FColor(156, 162, 172),
};

static const FColor RosterEyes[12] = {
    FColor(66, 42, 26), FColor(84, 58, 34), FColor(58, 36, 22), FColor(72, 102, 74),
    FColor(38, 28, 22), FColor(88, 60, 36), FColor(78, 128, 148), FColor(68, 118, 72),
    FColor(44, 30, 22), FColor(76, 52, 28), FColor(112, 86, 46), FColor(66, 98, 136),
};

static FTransform ComputeHeadRefCS(const USkeletalMesh* Mesh)
{
    if (!Mesh) return FTransform::Identity;
    const FReferenceSkeleton& Ref = Mesh->GetRefSkeleton();
    int32 Idx = Ref.FindBoneIndex(TEXT("head"));
    const TArray<FTransform>& Poses = Ref.GetRefBonePose();
    FTransform Out = FTransform::Identity;
    while (Idx != INDEX_NONE && Poses.IsValidIndex(Idx))
    {
        Out = Out * Poses[Idx];
        Idx = Ref.GetParentIndex(Idx);
    }
    return Out;
}

static USkeletalMesh* ResolveAthleteMesh(const FFutPlayerProfile& P, const AFutCharacter* Defaults = nullptr)
{
    if (P.bCustom)
    {
        if (Defaults && Defaults->CustomMesh) return Defaults->CustomMesh.Get();
        if (auto* Loaded = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Fut4Fun/Characters/SKM_Fut_Custom.SKM_Fut_Custom"), nullptr, LOAD_NoWarn))
            return Loaded;
    }
    const int32 Index = FMath::Clamp(P.RosterIndex, 0, 11);
    if (Defaults && Defaults->RosterMeshes.IsValidIndex(Index) && Defaults->RosterMeshes[Index])
        return Defaults->RosterMeshes[Index].Get();
    if (auto* Loaded = LoadObject<USkeletalMesh>(nullptr, RosterPaths[Index], nullptr, LOAD_NoWarn))
        return Loaded;
    const bool bQuinn = Index == 2 || Index == 4 || Index == 6 || Index == 8 || Index == 10;
    if (Defaults) return bQuinn ? Defaults->Quinn.Get() : Defaults->Manny.Get();
    return LoadObject<USkeletalMesh>(nullptr,
        bQuinn ? TEXT("/Game/Characters/Mannequins/Meshes/SKM_Quinn_Simple.SKM_Quinn_Simple")
               : TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"),
        nullptr, LOAD_NoWarn);
}
}

AFutCharacter::AFutCharacter()
{
    bAlwaysRelevant = true;
    bReplicates = true;
    SetNetUpdateFrequency(30);
    PrimaryActorTick.bCanEverTick = true;
    AnimationClass = UFutAnimInstance::StaticClass();
    GetCapsuleComponent()->InitCapsuleSize(42, 92);
    GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    GetMesh()->SetRelativeLocationAndRotation(FVector(0, 0, -92), FRotator(0, -90, 0));
    GetCharacterMovement()->MaxWalkSpeed = RunSpeed;
    GetCharacterMovement()->GravityScale = 0;
    // The authoritative 120 Hz match supplies capsule transforms, including ballistic jumps.
    GetCharacterMovement()->SetAutoActivate(false);
    GetCharacterMovement()->PrimaryComponentTick.bStartWithTickEnabled = false;

    CustomHairComp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CustomHair"));
    CustomHairComp->SetupAttachment(GetMesh(), TEXT("head"));
    CustomHairComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    CustomHairComp->SetCastShadow(true);
    CustomHairComp->SetVisibility(false);

    static ConstructorHelpers::FObjectFinder<USkeletalMesh> M(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
    static ConstructorHelpers::FObjectFinder<USkeletalMesh> Q(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Quinn_Simple.SKM_Quinn_Simple"));
    Manny = M.Object;
    Quinn = Q.Object;

    RosterMeshes.SetNum(12);
    for (int32 i = 0; i < 12; ++i)
    {
        if (auto* Found = LoadObject<USkeletalMesh>(nullptr, FutAppearance::RosterPaths[i], nullptr, LOAD_NoWarn))
            RosterMeshes[i] = Found;
    }
    CustomMesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Fut4Fun/Characters/SKM_Fut_Custom.SKM_Fut_Custom"), nullptr, LOAD_NoWarn);
    CustomHairMeshes.SetNum(5);
    for (int32 h = 0; h < 5; ++h)
    {
        const FString HairPath = FString::Printf(TEXT("/Game/Fut4Fun/Characters/Hair/SM_Fut_Hair_%d.SM_Fut_Hair_%d"), h, h);
        CustomHairMeshes[h] = LoadObject<UStaticMesh>(nullptr, *HairPath, nullptr, LOAD_NoWarn);
    }
}

float AFutCharacter::Cadence(float Speed)
{
    const float Jog = FMath::Clamp((Speed - 180.f) / (RunSpeed - 180.f), 0.f, 1.f);
    const float Sprint = FMath::SmoothStep(RunSpeed, SprintSpeed, Speed);
    return (FMath::Clamp(Speed / 155.f, .76f, 1.16f) + .44f * Jog + .36f * Sprint)
        * FMath::SmoothStep(0.f, 70.f, Speed);
}

void AFutCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AFutCharacter, Profile);
    DOREPLIFETIME(AFutCharacter, Energy);
    DOREPLIFETIME(AFutCharacter, SlideCooldown);
    DOREPLIFETIME(AFutCharacter, Goals);
    DOREPLIFETIME(AFutCharacter, bEliminated);
    DOREPLIFETIME(AFutCharacter, Shots);
    DOREPLIFETIME(AFutCharacter, Saves);
    DOREPLIFETIME(AFutCharacter, Slide);
    DOREPLIFETIME(AFutCharacter, Down);
    DOREPLIFETIME(AFutCharacter, Charge);
    DOREPLIFETIME(AFutCharacter, Swing);
    DOREPLIFETIME(AFutCharacter, StrideCycles);
    DOREPLIFETIME(AFutCharacter, BallTap);
    DOREPLIFETIME(AFutCharacter, BurstCount);
    DOREPLIFETIME(AFutCharacter, ChestCount);
    DOREPLIFETIME(AFutCharacter, Celebrate);
    DOREPLIFETIME(AFutCharacter, RunVelocity);
}

void AFutCharacter::BeginPlay()
{
    Super::BeginPlay();
    GetCharacterMovement()->DisableMovement();
    GetCharacterMovement()->SetComponentTickEnabled(false);
    ApplyProfile();
}

float AFutCharacter::AthleteScale(const FFutPlayerProfile& InProfile)
{
    if (InProfile.bCustom) return 1.0f;
    return FutAppearance::HeightScales[FMath::Clamp(InProfile.RosterIndex, 0, 11)];
}

void AFutCharacter::ApplyProfile()
{
    auto* MeshComp = GetMesh();
    if (USkeletalMesh* Desired = FutAppearance::ResolveAthleteMesh(Profile, this))
        MeshComp->SetSkeletalMeshAsset(Desired);
    MeshComp->SetAnimInstanceClass(AnimationClass ? AnimationClass.Get() : UFutAnimInstance::StaticClass());
    ApplyAppearance(MeshComp, Profile, CustomHairComp.Get(), 1.f);
    const auto Slots = MeshComp->GetMaterialSlotNames();
    for (int32 Slot = 0; Slot < Slots.Num(); ++Slot)
    {
        const FString Label = Slots[Slot].ToString();
        if (Label.Contains(TEXT("Skin")) && SkinSSS) MeshComp->SetMaterial(Slot, SkinSSS);
        else if (Label.Contains(TEXT("Hair")) && Hair) MeshComp->SetMaterial(Slot, Hair);
        else if (Label.Contains(TEXT("Eye")) && Eyes) MeshComp->SetMaterial(Slot, Eyes);
        else if (Uniform && (Slot == 0 || Label.Contains(TEXT("Kit")))) MeshComp->SetMaterial(Slot, Uniform);
    }
}

void AFutCharacter::ApplyKit(USkeletalMeshComponent* Model, int32 Index, int32 Team)
{
    FFutPlayerProfile Temp;
    Temp.RosterIndex = Index;
    Temp.Team = Team;
    ApplyAppearance(Model, Temp, nullptr, 1.f);
}

void AFutCharacter::ApplyAppearance(USkeletalMeshComponent* Model, const FFutPlayerProfile& InProfile,
    UStaticMeshComponent* HairAttachment, float BaseScale)
{
    if (!Model || !Model->GetSkeletalMeshAsset()) return;
    const USkeletalMesh* MeshAsset = Model->GetSkeletalMeshAsset();
    const int32 Index = FMath::Clamp(InProfile.RosterIndex, 0, 11);
    const int32 Team = FMath::Clamp(InProfile.Team, 0, 1);

    Model->SetRelativeScale3D(FVector(BaseScale * AthleteScale(InProfile)));

    const FLinearColor TeamTint = FLinearColor::FromSRGBColor(Team == 0 ? FColor(14, 85, 222) : FColor(216, 30, 44));
    const FLinearColor ShortsTint = FLinearColor::FromSRGBColor(Team == 0 ? FColor(16, 26, 48) : FColor(28, 22, 34));
    const FLinearColor SocksTint = FLinearColor::FromSRGBColor(FColor(236, 239, 244));

    auto* Data = LoadObject<UDataTable>(nullptr, TEXT("/Game/Fut4Fun/Data/DT_Roster.DT_Roster"), nullptr, LOAD_NoWarn);
    const auto* Row = Data ? Data->FindRow<FFutRosterRow>(FName(*FString::FromInt(Index)), TEXT("Roster kit"), false) : nullptr;
    const FLinearColor Accent = InProfile.bCustom
        ? (Team == 0 ? FLinearColor::FromSRGBColor(FColor(92, 235, 198)) : FLinearColor::FromSRGBColor(FColor(255, 206, 86)))
        : (Row ? Row->Accent : FLinearColor::White);
    const FLinearColor SkinTint = InProfile.bCustom
        ? FLinearColor::FromSRGBColor(FutAppearance::CustomSkins[FMath::Clamp(InProfile.SkinIndex, 0, 5)])
        : (Row ? Row->Skin : FLinearColor::FromSRGBColor(FutAppearance::CustomSkins[2]));
    const FLinearColor HairTint = InProfile.bCustom
        ? FLinearColor::FromSRGBColor(FutAppearance::CustomHairs[FMath::Clamp(InProfile.HairColor, 0, 4)])
        : (Row ? Row->Hair : FLinearColor::FromSRGBColor(FutAppearance::CustomHairs[0]));
    const FLinearColor EyeTint = FLinearColor::FromSRGBColor(FutAppearance::RosterEyes[InProfile.bCustom ? 0 : Index]);

    const int32 ShirtNum = InProfile.bCustom ? FMath::Clamp(InProfile.ShirtNumber, 1, 99) : (Index + 1);
    const float Tens = ShirtNum >= 10 ? float(ShirtNum / 10) : 10.f;
    const float Ones = float(ShirtNum % 10);

    const auto& Materials = MeshAsset->GetMaterials();
    for (int32 Slot = 0; Slot < Materials.Num(); ++Slot)
    {
        UMaterialInterface* Source = Materials[Slot].MaterialInterface;
        if (!Source) continue;
        const FString SlotName = Materials[Slot].MaterialSlotName.ToString();
        const FString MatName = Source->GetName();

        if (MatName.Contains(TEXT("MI_Manny")) || MatName.Contains(TEXT("MI_Quinn")))
        {
            if (auto* Paint = Model->CreateDynamicMaterialInstance(Slot, Source))
            {
                Paint->SetVectorParameterValue(TEXT("Paint Tint"), Slot == 0 ? TeamTint : FMath::Lerp(TeamTint, Accent, .58f));
                Paint->SetVectorParameterValue(TEXT("LogoTint"), Accent);
                Paint->SetScalarParameterValue(TEXT("MetalPaintMetallic"), 0.f);
                Paint->SetScalarParameterValue(TEXT("MetalPaintRoughness"), .72f);
            }
            continue;
        }

        if (auto* MID = Model->CreateDynamicMaterialInstance(Slot, Source))
        {
            if (SlotName.Contains(TEXT("Skin")))
            {
                MID->SetVectorParameterValue(TEXT("Tint"), SkinTint * FLinearColor(.76f, .84f, .9f, 1.f));
                MID->SetScalarParameterValue(TEXT("Roughness"), .76f);
                MID->SetScalarParameterValue(TEXT("Specular"), .24f);
            }
            else if (SlotName.Contains(TEXT("Eye")))
                MID->SetVectorParameterValue(TEXT("Tint"), EyeTint);
            else if (SlotName.Contains(TEXT("Hair")))
            {
                MID->SetVectorParameterValue(TEXT("Tint"), HairTint);
                MID->SetScalarParameterValue(TEXT("Roughness"), .68f);
                MID->SetScalarParameterValue(TEXT("Specular"), .26f);
            }
            else if (SlotName.Contains(TEXT("KitJersey")))
            {
                MID->SetScalarParameterValue(TEXT("Roughness"), .88f);
                MID->SetScalarParameterValue(TEXT("Specular"), .28f);
                MID->SetVectorParameterValue(TEXT("TeamColor"), TeamTint);
                MID->SetVectorParameterValue(TEXT("AccentColor"), Accent);
                MID->SetScalarParameterValue(TEXT("Tens"), Tens);
                MID->SetScalarParameterValue(TEXT("Ones"), Ones);
                MID->SetScalarParameterValue(TEXT("ShowNumber"), 1.f);
            }
            else if (SlotName.Contains(TEXT("KitShorts")))
            {
                MID->SetVectorParameterValue(TEXT("TeamColor"), ShortsTint);
                MID->SetVectorParameterValue(TEXT("AccentColor"), Accent);
                MID->SetScalarParameterValue(TEXT("ShowNumber"), 0.f);
            }
            else if (SlotName.Contains(TEXT("KitSocks")))
            {
                MID->SetVectorParameterValue(TEXT("TeamColor"), SocksTint);
                MID->SetVectorParameterValue(TEXT("AccentColor"), Accent);
                MID->SetScalarParameterValue(TEXT("ShowNumber"), 0.f);
            }
            else if (SlotName.Contains(TEXT("Boots")) || SlotName.Contains(TEXT("Accessory")))
            {
                MID->SetVectorParameterValue(TEXT("TeamColor"), SlotName.Contains(TEXT("Boots")) ? FLinearColor(0.04f, 0.05f, 0.07f, 1.f) : Accent);
                MID->SetVectorParameterValue(TEXT("AccentColor"), Accent);
                MID->SetScalarParameterValue(TEXT("ShowNumber"), 0.f);
            }
        }
    }

    if (HairAttachment)
    {
        if (InProfile.bCustom)
        {
            const int32 Style = FMath::Clamp(InProfile.HairStyle, 0, 4);
            const FString HairPath = FString::Printf(TEXT("/Game/Fut4Fun/Characters/Hair/SM_Fut_Hair_%d.SM_Fut_Hair_%d"), Style, Style);
            if (UStaticMesh* HairSM = LoadObject<UStaticMesh>(nullptr, *HairPath, nullptr, LOAD_NoWarn))
            {
                const FTransform HeadRef = FutAppearance::ComputeHeadRefCS(MeshAsset);
                HairAttachment->AttachToComponent(Model, FAttachmentTransformRules::KeepRelativeTransform, TEXT("head"));
                HairAttachment->SetRelativeLocationAndRotation(FVector::ZeroVector, HeadRef.GetRotation().Inverse().Rotator());
                HairAttachment->SetRelativeScale3D(FVector::OneVector);
                HairAttachment->SetStaticMesh(HairSM);
                HairAttachment->SetVisibility(true);
                if (UMaterialInterface* HairMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Fut4Fun/Materials/MI_Fut_Hair.MI_Fut_Hair"), nullptr, LOAD_NoWarn))
                {
                    if (auto* HairMID = HairAttachment->CreateDynamicMaterialInstance(0, HairMat))
                    {
                        HairMID->SetVectorParameterValue(TEXT("Tint"), HairTint);
                        HairMID->SetScalarParameterValue(TEXT("Roughness"), .68f);
                        HairMID->SetScalarParameterValue(TEXT("Specular"), .26f);
                    }
                }
            }
            else HairAttachment->SetVisibility(false);
        }
        else
        {
            HairAttachment->SetStaticMesh(nullptr);
            HairAttachment->SetVisibility(false);
        }
    }
}
