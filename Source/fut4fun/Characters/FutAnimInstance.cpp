#include "Characters/FutAnimInstance.h"
#include "Characters/FutCharacter.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimNodeBase.h"
#include "Animation/AnimationPoseData.h"
#include "Animation/AnimSequence.h"
#include "Animation/BlendSpace.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Gameplay/FutBall.h"
#include "UObject/ConstructorHelpers.h"

namespace FutAnimation
{
    void Rotate(FCompactPose& Pose, FName Name, double Flex, double Abduct = 0, double Twist = 0)
    {
        const auto& Bones = Pose.GetBoneContainer();
        const int32 MeshIndex = Bones.GetPoseBoneIndexForBoneName(Name);
        if (MeshIndex == INDEX_NONE) return;
        const auto Bone = Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(MeshIndex));
        if (Bone.GetInt() == INDEX_NONE) return;
        FQuat Parent = FQuat::Identity;
        for (auto P = Pose.GetParentBoneIndex(Bone); P.GetInt() != INDEX_NONE; P = Pose.GetParentBoneIndex(P))
            Parent = Pose[P].GetRotation() * Parent;
        const FQuat Offset = FQuat(FVector::UpVector, FMath::DegreesToRadians(Twist)) *
            FQuat(FVector::RightVector, FMath::DegreesToRadians(Abduct)) *
            FQuat(FVector::ForwardVector, FMath::DegreesToRadians(Flex));
        Pose[Bone].SetRotation((Parent.Inverse() * Offset * Parent * Pose[Bone].GetRotation()).GetNormalized());
    }

    FTransform ComponentPose(const FCompactPose& Pose, FCompactPoseBoneIndex Index)
    {
        FTransform Result = FTransform::Identity;
        for (auto Bone = Index; Bone.GetInt() != INDEX_NONE; Bone = Pose.GetParentBoneIndex(Bone))
            Result = Result * Pose[Bone];
        return Result;
    }

    // Fit the downed pose to the turf in mesh space. The capsule stays at its gameplay height.
    void GroundFall(FCompactPose& Pose, float Weight)
    {
        if (Weight <= .001f) return;
        const auto& Bones = Pose.GetBoneContainer();
        auto Index = [&](FName Name)
        {
            const int32 Id = Bones.GetPoseBoneIndexForBoneName(Name);
            return Id == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Id));
        };
        const auto Hip = Index(TEXT("pelvis"));
        if (Hip.GetInt() == INDEX_NONE) return;
        const auto Parent = Pose.GetParentBoneIndex(Hip);
        const FTransform Base = ComponentPose(Pose, Parent);
        const double Height = ComponentPose(Pose, Hip).GetLocation().Z;
        Pose[Hip].AddToTranslation(Base.InverseTransformVector(FVector(0, 0, (11.0 - Height) * Weight)));

        // Leave the legs slightly apart so the knees do not cross on impact.
        auto SetHeight = [&](FCompactPoseBoneIndex Pivot, FCompactPoseBoneIndex End, double TargetZ, double Spread = 0.)
        {
            if (Pivot.GetInt() == INDEX_NONE || End.GetInt() == INDEX_NONE) return;
            const FVector Start = ComponentPose(Pose, Pivot).GetLocation();
            const FVector Delta = ComponentPose(Pose, End).GetLocation() - Start;
            if (Delta.SizeSquared2D() < 1.) return;
            const double Z = FMath::Clamp(TargetZ - Start.Z, -Delta.Size(), Delta.Size());
            FVector Direction = Delta.GetSafeNormal2D();
            if (Spread > 0.)
            {
                const double Side = Start.X - ComponentPose(Pose, Hip).GetLocation().X;
                Direction = FVector(FMath::Sign(Side) * Spread, FMath::Sign(Delta.Y), 0.).GetSafeNormal();
            }
            const FVector Goal = Direction * FMath::Sqrt(FMath::Max(0., Delta.SizeSquared() - Z*Z)) + FVector(0,0,Z);
            const FQuat Change = FQuat::FindBetweenNormals(Delta.GetSafeNormal(), Goal.GetSafeNormal());
            const FQuat Frame = ComponentPose(Pose, Pose.GetParentBoneIndex(Pivot)).GetRotation();
            const FQuat Local = Frame.Inverse() * FQuat::Slerp(FQuat::Identity, Change, Weight) * Frame;
            Pose[Pivot].SetRotation((Local * Pose[Pivot].GetRotation()).GetNormalized());
        };
        SetHeight(Hip, Index(TEXT("spine_05")), 12.);
        SetHeight(Index(TEXT("thigh_l")), Index(TEXT("foot_l")), 8., .16);
        SetHeight(Index(TEXT("thigh_r")), Index(TEXT("foot_r")), 8., .09);
        SetHeight(Index(TEXT("upperarm_l")), Index(TEXT("hand_l")), 5.);
        SetHeight(Index(TEXT("upperarm_r")), Index(TEXT("hand_r")), 5.);
    }

    void ReachBoot(FCompactPose& Pose, bool bRight, const FVector& Target, float Alpha)
    {
        if (Alpha <= .001f) return;
        const auto& Bones = Pose.GetBoneContainer();
        const int32 MeshIndex = Bones.GetPoseBoneIndexForBoneName(bRight ? TEXT("foot_r") : TEXT("foot_l"));
        if (MeshIndex == INDEX_NONE) return;
        const auto Foot = Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(MeshIndex));
        if (Foot.GetInt() == INDEX_NONE) return;
        const auto Knee = Pose.GetParentBoneIndex(Foot);
        if (Knee.GetInt() == INDEX_NONE) return;
        const auto Hip = Pose.GetParentBoneIndex(Knee);
        if (Hip.GetInt() == INDEX_NONE) return;
        const int32 CalfIndex = Bones.GetPoseBoneIndexForBoneName(bRight ? TEXT("calf_r") : TEXT("calf_l"));
        const int32 ThighIndex = Bones.GetPoseBoneIndexForBoneName(bRight ? TEXT("thigh_r") : TEXT("thigh_l"));
        if (Bones.MakeMeshPoseIndex(Knee).GetInt() != CalfIndex || Bones.MakeMeshPoseIndex(Hip).GetInt() != ThighIndex) return;
        const FTransform Parent = ComponentPose(Pose, Pose.GetParentBoneIndex(Hip));
        const FTransform Thigh = Pose[Hip] * Parent;
        const FTransform Shin = Pose[Knee] * Thigh;
        const FTransform Boot = Pose[Foot] * Shin;
        const FVector Upper = Shin.GetLocation() - Thigh.GetLocation();
        const FVector Lower = Boot.GetLocation() - Shin.GetLocation();
        const FVector Delta = Target - Thigh.GetLocation();
        const double A = Upper.Size(), B = Lower.Size();
        if (A < 1 || B < 1 || Delta.IsNearlyZero()) return;
        const double D = FMath::Clamp(Delta.Size(), FMath::Abs(A - B) + 1., A + B - .7);
        const FVector Axis = Delta.GetSafeNormal();
        const FVector ForwardPole(bRight ? -.22 : .22, 1, 0);
        const FVector Bend = FVector::VectorPlaneProject(ForwardPole, Axis).GetSafeNormal();
        if (Bend.IsNearlyZero()) return;
        const double Along = (A * A - B * B + D * D) / (2 * D);
        const FVector NewUpper = Along * Axis + FMath::Sqrt(FMath::Max(0., A * A - Along * Along)) * Bend;
        const FVector NewLower = Axis * D - NewUpper;
        const FQuat HipCS = FQuat::FindBetweenNormals(Upper / A, NewUpper.GetSafeNormal()) * Thigh.GetRotation();
        const FQuat KneeCS = FQuat::FindBetweenNormals(Lower / B, NewLower.GetSafeNormal()) * Shin.GetRotation();
        auto Blend = [&](FCompactPoseBoneIndex Bone, const FQuat& Goal)
        {
            Pose[Bone].SetRotation(FQuat::Slerp(Pose[Bone].GetRotation(), Goal, Alpha).GetNormalized());
        };
        Blend(Hip, Parent.GetRotation().Inverse() * HipCS);
        Blend(Knee, HipCS.Inverse() * KneeCS);
        Blend(Foot, KneeCS.Inverse() * Boot.GetRotation());
    }

    void ExtendStride(FCompactPose& Pose, bool bRight, float Weight)
    {
        if (Weight <= .001f) return;
        const auto& Bones = Pose.GetBoneContainer();
        const int32 Id = Bones.GetPoseBoneIndexForBoneName(bRight ? TEXT("foot_r") : TEXT("foot_l"));
        if (Id == INDEX_NONE) return;
        const auto Foot = Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Id));
        if (Foot.GetInt() == INDEX_NONE) return;
        FVector Target = ComponentPose(Pose, Foot).GetLocation();
        // Reach ahead during the swing, releasing the extra reach as the hip
        // passes over the boot. Leave the trailing leg free for toe-off.
        const double Reach = FMath::SmoothStep(-65., 5., Target.Y);
        if (Reach < .001) return;
        Target.Y += 15. * Reach;
        ReachBoot(Pose, bRight, Target, Weight * float(FMath::SmoothStep(0., .12, Reach)));
    }

    struct FFutPoseProxy final : FAnimInstanceProxy
    {
        explicit FFutPoseProxy(UAnimInstance* OwnerInstance) : FAnimInstanceProxy(OwnerInstance) {}
        TWeakObjectPtr<UAnimSequence> Idle, Walk, Run, JogBwd, JogLeft, JogRight, Dribble;
        TWeakObjectPtr<UAnimSequence> Jump, KickCharge, KickStrike, VolleyClip, SlideClip, FallClip, GuardClip;
        float IdleTime = 0, RunPhase = 0, AirTime = 0, Stride = 0, Air = 0, SpeedVal = 0, DirDeg = 0;
        float Lift = 0, LeftStep = 0, RightStep = 0, SlidePose = 0, SlideFrac = 0, FallPose = 0, FallFrac = 0;
        float Load = 0, ChargeFrac = 0, Swing = 0, Follow = 0, StrikeFrac = 0, PreviousSwing = 0, PreviousHeight = 0;
        float Plant = 0, Carry = 0, Control = 0, Guard = 0, Block = 0, Landing = 0, Contact = 0;
        float LookYaw = 0, LookPitch = 0, Side = 0, TapR = 0, TapL = 0, IK = 0, SlideBrake = 0, Volley = 0;
        float ForwardLean = 0, SideLean = 0, ExtraReach = 0;
        // Sprint push-off: crouch before the drive, then the drive itself.
        float BurstCrouch = 0, BurstDrive = 0, BurstLean = 14, BurstDip = 7, BurstArmSwing = 22;
        // Chest trap: weight of the cushioning pose and its tuning.
        float Chest = 0, ChestLean = 14, ChestDip = 6, ChestArms = 32;
        FVector BootTarget = FVector::ZeroVector;
        bool bNative = false;
        bool bHasFutClips = false;

        static void Sample(FPoseContext& Context, UAnimSequence* Sequence, double Seconds, bool bRepeat)
        {
            const double Length = FMath::Max(.001, double(Sequence->GetPlayLength()));
            const double At = bRepeat ? FMath::Fmod(Seconds, Length) : FMath::Clamp(Seconds, 0., Length);
            FAnimationPoseData Data(Context);
            Sequence->GetAnimationPose(Data, FAnimExtractContext(At, false, {}, bRepeat));
        }

        static void SampleNormalized(FPoseContext& Context, UAnimSequence* Sequence, float Phase01, bool bRepeat)
        {
            const float Length = Sequence ? FMath::Max(.001f, Sequence->GetPlayLength()) : 1.f;
            Sample(Context, Sequence, Phase01 * Length, bRepeat);
        }

        static void Mix(FPoseContext& Output, UAnimSequence* Clip, float Seconds, float Weight, bool bRepeat)
        {
            if (!Clip || Weight < .001f) return;
            FPoseContext Layer(Output);
            Layer.ResetToRefPose();
            Sample(Layer, Clip, Seconds, bRepeat);
            for (const auto Bone : Output.Pose.ForEachBoneIndex())
                Output.Pose[Bone].BlendWith(Layer.Pose[Bone], FMath::Clamp(Weight, 0.f, 1.f));
        }

        static void MixNormalized(FPoseContext& Output, UAnimSequence* Clip, float Phase01, float Weight, bool bRepeat)
        {
            if (!Clip || Weight < .001f) return;
            Mix(Output, Clip, Phase01 * FMath::Max(.001f, Clip->GetPlayLength()), Weight, bRepeat);
        }

        virtual bool Evaluate(FPoseContext& Output) override
        {
            if (!bNative || !Idle.IsValid()) return false;
            Sample(Output, Idle.Get(), IdleTime, true);

            if (bHasFutClips)
            {
                if (Stride > .005f && Run.IsValid())
                {
                    FPoseContext LocoPose(Output);
                    LocoPose.ResetToRefPose();

                    const float Rad = FMath::DegreesToRadians(DirDeg);
                    const float FwdW = FMath::Max(0.f, FMath::Cos(Rad));
                    const float BwdW = FMath::Max(0.f, -FMath::Cos(Rad));
                    const float RightW = FMath::Max(0.f, FMath::Sin(Rad));
                    const float LeftW = FMath::Max(0.f, -FMath::Sin(Rad));
                    const float SumW = FMath::Max(.001f, FwdW + BwdW + RightW + LeftW);

                    // MF_Unarmed_Jog_Fwd has three full left/right cycles. Keep all
                    // three so the small differences between steps survive the loop.
                    const float JogTime = RunPhase / 3.f;
                    const float WalkTime = RunPhase / 2.f;
                    SampleNormalized(LocoPose, BwdW > 0.f && JogBwd.IsValid() ? JogBwd.Get() : Run.Get(), JogTime, true);

                    const float WalkW = 1.f - FMath::SmoothStep(180.f, 430.f, SpeedVal);
                    if (Walk.IsValid() && FwdW > .01f && WalkW > .01f)
                        MixNormalized(LocoPose, Walk.Get(), WalkTime, WalkW, true);

                    if (JogLeft.IsValid() && LeftW > .01f)
                        MixNormalized(LocoPose, JogLeft.Get(), JogTime, LeftW / SumW, true);
                    if (JogRight.IsValid() && RightW > .01f)
                        MixNormalized(LocoPose, JogRight.Get(), JogTime, RightW / SumW, true);

                    const float Reach = FMath::Min(1.f, ExtraReach + .7f * BurstDrive);
                    ExtendStride(LocoPose.Pose, false, Reach * FwdW);
                    ExtendStride(LocoPose.Pose, true, Reach * FwdW);

                    for (const auto Bone : Output.Pose.ForEachBoneIndex())
                        Output.Pose[Bone].BlendWith(LocoPose.Pose[Bone], FMath::Clamp(Stride, 0.f, 1.f));
                }

                const float Standing = FMath::Clamp(1.f - FallPose - SlidePose, 0.f, 1.f);
                if (GuardClip.IsValid() && Guard * Standing * (1.f - Air) > .01f)
                    MixNormalized(Output, GuardClip.Get(), FMath::Fmod(IdleTime * .5f, 1.f), Guard * Standing * (1.f - Air) * .88f, true);
                if (Jump.IsValid() && Air > .01f)
                    Mix(Output, Jump.Get(), AirTime, Air, false);
                if (KickCharge.IsValid() && Load > .01f)
                    MixNormalized(Output, KickCharge.Get(), FMath::Clamp(ChargeFrac, 0.f, 1.f), Load * .95f, false);
                if (Follow > .01f)
                {
                    UAnimSequence* StrikeAsset = (Volley > .28f && VolleyClip.IsValid()) ? VolleyClip.Get() : KickStrike.Get();
                    if (StrikeAsset)
                        MixNormalized(Output, StrikeAsset, FMath::Clamp(StrikeFrac, 0.f, 1.f), Follow, false);
                }
                if (SlideClip.IsValid() && SlidePose > .01f)
                    MixNormalized(Output, SlideClip.Get(), FMath::Clamp(SlideFrac, 0.f, 1.f), SlidePose, false);
                if (FallClip.IsValid() && FallPose > .01f)
                    MixNormalized(Output, FallClip.Get(), FMath::Clamp(FallFrac, 0.f, 1.f), FallPose, false);

                auto& Pose = Output.Pose;
                if (Pose.GetNumBones() > 0) Pose[FCompactPoseBoneIndex(0)].SetTranslation(FVector::ZeroVector);

                const int32 Pelvis = Pose.GetBoneContainer().GetPoseBoneIndexForBoneName(TEXT("pelvis"));
                if (Pelvis != INDEX_NONE)
                {
                    const auto Hip = Pose.GetBoneContainer().MakeCompactPoseIndex(FMeshPoseBoneIndex(Pelvis));
                    if (Hip.GetInt() != INDEX_NONE)
                        Pose[Hip].AddToTranslation(FVector(0.f, 4.f * BurstDrive - 3.f * Chest,
                            Lift - 5.f * Landing - BurstDip * (BurstCrouch + .4f * BurstDrive) - ChestDip * Chest));
                }
                // Negative flex tips the torso forward. Keep the eyes on the play. On a chest
                // trap the trunk leans back, the chest pushes out and the head watches the ball down.
                Rotate(Pose, TEXT("spine_01"), ForwardLean - 7.f * Landing - BurstLean * (.35f * BurstCrouch + BurstDrive)
                    + ChestLean * Chest, SideLean);
                Rotate(Pose, TEXT("spine_03"), -.3f * BurstLean * BurstDrive + .7f * ChestLean * Chest, 0., LookYaw * .22);
                Rotate(Pose, TEXT("neck_01"), LookPitch + .75f * BurstLean * BurstDrive - 1.4f * ChestLean * Chest, 0., LookYaw * .55);
                // Drive the arms in opposition, like a sprinter leaving the blocks; spread them for a chest trap.
                Rotate(Pose, TEXT("upperarm_l"), BurstArmSwing * BurstDrive, -ChestArms * Chest);
                Rotate(Pose, TEXT("upperarm_r"), -BurstArmSwing * BurstDrive, ChestArms * Chest);
                Rotate(Pose, TEXT("lowerarm_l"), .5f * BurstArmSwing * BurstDrive);
                Rotate(Pose, TEXT("lowerarm_r"), .5f * BurstArmSwing * BurstDrive);
                ReachBoot(Pose, false, FVector(15, 7, 13 + LeftStep), IK * Plant * (1.f - Air) * .65f);
                const float RightReach = FMath::Max3(Contact, TapR, Block * FMath::Max(0.f, Side) * .78f);
                const float LeftReach = FMath::Max(TapL, Block * FMath::Max(0.f, -Side) * .78f);
                ReachBoot(Pose, true, BootTarget, IK * RightReach);
                ReachBoot(Pose, false, BootTarget, IK * LeftReach);
                if (FallClip.IsValid())
                    GroundFall(Pose, FallPose * FMath::SmoothStep(.12f, .26f, FallFrac)
                        * (1.f - FMath::SmoothStep(.64f, .79f, FallFrac)));
                return true;
            }

            // Procedural fallback when football clips have not been imported yet
            MixNormalized(Output, Run.Get(), RunPhase / 3.f, Stride, true);
            Mix(Output, Jump.Get(), AirTime, Air, false);
            auto& Pose = Output.Pose;
            if (Pose.GetNumBones() > 0) Pose[FCompactPoseBoneIndex(0)].SetTranslation(FVector::ZeroVector);

            const float Ground = FallPose + SlidePose;
            const float Open = FMath::Min(1.f, Load + Follow);
            const float Settle = Guard + Landing * .68f;
            const float Shift = 5 * Plant + 2 * Control + 2 * (TapR - TapL) - 6 * Side * Block;
            const int32 Pelvis = Pose.GetBoneContainer().GetPoseBoneIndexForBoneName(TEXT("pelvis"));
            if (Pelvis != INDEX_NONE)
            {
                const auto Hip = Pose.GetBoneContainer().MakeCompactPoseIndex(FMeshPoseBoneIndex(Pelvis));
                if (Hip.GetInt() != INDEX_NONE)
                {
                    const float Sink = 67 * Ground + 5 * Plant + 8 * Settle + 3 * Control + 5 * SlideBrake
                        + BurstDip * (BurstCrouch + .4f * BurstDrive) + ChestDip * Chest;
                    Pose[Hip].AddToTranslation(FVector(Shift, 5 * Follow - 5 * SlidePose + 4 * BurstDrive, Lift - Sink));
                }
            }
            Rotate(Pose, TEXT("pelvis"), 76 * SlidePose + 77 * FallPose, 3 * Load + 5 * SlidePose, 10 * Load - 12 * Follow - 8 * SlidePose);
            Rotate(Pose, TEXT("spine_01"), ForwardLean - 6 * Carry - 6 * Guard - 9 * Landing - 11 * SlideBrake
                - BurstLean * (.35f * BurstCrouch + BurstDrive) + ChestLean * Chest, SideLean - 3 * Side * Block, 5 * Load - 6 * Follow);
            Rotate(Pose, TEXT("spine_03"), -42 * SlidePose - 8 * FallPose - 9 * Follow + 11 * Volley - 4 * Control, 7 * Open - 8 * Side * Block, 12 * Load - 17 * Follow + LookYaw * .24);
            Rotate(Pose, TEXT("neck_01"), -17 * SlidePose - 19 * FallPose + LookPitch, 0, -10 * Load + 15 * Follow + LookYaw * .56);
            Rotate(Pose, TEXT("thigh_r"), Swing + 6 * SlidePose + 18 * Settle + 10 * TapR + 8 * Control, 5 * Open + 6 * Guard + 6 * SlidePose, 9 * Control);
            Rotate(Pose, TEXT("calf_r"), -44 * Load - 7 * Follow - 9 * SlidePose - 34 * Settle - RightStep - 9 * Control);
            Rotate(Pose, TEXT("foot_r"), -10 * Follow - 9 * Load + 16 * Settle + 4 * TapR, 0, 12 * Control);
            Rotate(Pose, TEXT("thigh_l"), 8 * Plant + 55 * SlidePose + 12 * FallPose + 19 * Settle + 10 * TapL, -11 * SlidePose - 6 * Guard);
            Rotate(Pose, TEXT("calf_l"), -14 * Plant - 91 * SlidePose - 24 * FallPose - 36 * Settle - LeftStep);
            Rotate(Pose, TEXT("foot_l"), 17 * Settle + 4 * TapL + 7 * Plant);
            Rotate(Pose, TEXT("upperarm_l"), 23 * Load - 34 * Follow - 44 * Ground + 13 * Guard, -42 * Open - 25 * Ground - 23 * Guard - 12 * Carry);
            Rotate(Pose, TEXT("upperarm_r"), -33 * Load + 24 * Follow - 68 * Ground + 13 * Guard, 28 * Open + 31 * Ground + 23 * Guard + 12 * Carry);
            Rotate(Pose, TEXT("lowerarm_l"), 15 * Open + 21 * Guard + 12 * SlidePose);
            Rotate(Pose, TEXT("lowerarm_r"), 17 * Open + 21 * Guard + 23 * SlidePose);
            ReachBoot(Pose, false, FVector(15, 7, 13 + LeftStep), IK * Plant * (1 - Air));
            const float RightReach = FMath::Max3(Contact, TapR * .57f, Block * FMath::Max(0.f, Side));
            const float LeftReach = FMath::Max(TapL * .57f, Block * FMath::Max(0.f, -Side));
            ReachBoot(Pose, true, BootTarget, IK * RightReach);
            ReachBoot(Pose, false, BootTarget, IK * LeftReach);
            return true;
        }
    };
}

UFutAnimInstance::UFutAnimInstance()
{
    static ConstructorHelpers::FObjectFinder<UAnimSequence> MIdle(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle.MM_Idle"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> MRun(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jog/MF_Unarmed_Jog_Fwd.MF_Unarmed_Jog_Fwd"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> MAir(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jump/MM_Jump.MM_Jump"));
    static ConstructorHelpers::FObjectFinder<UBlendSpace> MBS(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/BS_Idle_Walk_Run.BS_Idle_Walk_Run"));

    auto FindSeq = [](const TCHAR* Path) -> UAnimSequence*
    {
        return LoadObject<UAnimSequence>(nullptr, Path, nullptr, LOAD_NoWarn);
    };

    IdleClip = MIdle.Object;
    WalkClip = FindSeq(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Walk/MF_Unarmed_Walk_Fwd.MF_Unarmed_Walk_Fwd"));
    RunClip = MRun.Object;
    JogBwdClip = FindSeq(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jog/MF_Unarmed_Jog_Bwd.MF_Unarmed_Jog_Bwd"));
    JogLeftClip = FindSeq(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jog/MF_Unarmed_Jog_Left.MF_Unarmed_Jog_Left"));
    JogRightClip = FindSeq(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jog/MF_Unarmed_Jog_Right.MF_Unarmed_Jog_Right"));
    SprintClip = FindSeq(TEXT("/Game/Fut4Fun/Animations/AS_Fut_Sprint_Fwd.AS_Fut_Sprint_Fwd"));
    DribbleClip = FindSeq(TEXT("/Game/Fut4Fun/Animations/AS_Fut_Dribble_Fwd.AS_Fut_Dribble_Fwd"));
    JumpClip = FindSeq(TEXT("/Game/Fut4Fun/Animations/AS_Fut_Jump.AS_Fut_Jump"));
    if (!JumpClip) JumpClip = MAir.Object;
    KickChargeClip = FindSeq(TEXT("/Game/Fut4Fun/Animations/AS_Fut_Kick_Charge.AS_Fut_Kick_Charge"));
    KickStrikeClip = FindSeq(TEXT("/Game/Fut4Fun/Animations/AS_Fut_Kick_Strike.AS_Fut_Kick_Strike"));
    VolleyClip = FindSeq(TEXT("/Game/Fut4Fun/Animations/AS_Fut_Volley.AS_Fut_Volley"));
    SlideClip = FindSeq(TEXT("/Game/Fut4Fun/Animations/AS_Fut_Slide.AS_Fut_Slide"));
    FallClip = FindSeq(TEXT("/Game/Fut4Fun/Animations/AS_Fut_Fall.AS_Fut_Fall"));
    GuardClip = FindSeq(TEXT("/Game/Fut4Fun/Animations/AS_Fut_Guard.AS_Fut_Guard"));

    Locomotion = LoadObject<UBlendSpace>(nullptr, TEXT("/Game/Fut4Fun/Animations/BS_Fut_Locomotion.BS_Fut_Locomotion"), nullptr, LOAD_NoWarn);
    if (!Locomotion) Locomotion = MBS.Object;
}

FAnimInstanceProxy* UFutAnimInstance::CreateAnimInstanceProxy()
{
    return new FutAnimation::FFutPoseProxy(this);
}

void UFutAnimInstance::NativeUpdateAnimation(float Dt)
{
    Super::NativeUpdateAnimation(Dt);
    auto* Athlete = Cast<AFutCharacter>(TryGetPawnOwner());
    if (!Athlete) return;
    const FVector LocalVelocity = Athlete->GetActorTransform().InverseTransformVectorNoScale(Athlete->RunVelocity);
    const float PrevSpeed = Speed;
    Speed = FMath::Lerp(Speed, float(LocalVelocity.Size2D()), 1.f - FMath::Exp(-21.f * Dt));
    if (LocalVelocity.SizeSquared2D() > FMath::Square(25.f))
    {
        const float Turn = FMath::FindDeltaAngleDegrees(Direction, float(LocalVelocity.Rotation().Yaw));
        Direction = FRotator::NormalizeAxis(Direction + Turn * (1.f - FMath::Exp(-16.f * Dt)));
    }
    JumpHeight = FMath::Max(0., Athlete->GetActorLocation().Z - 92.);
    SlideRemaining = Athlete->Slide;
    FallRemaining = Athlete->Down;
    ChargeWeight = Athlete->Charge;
    SwingPhase = Athlete->Swing;

    auto TraceFoot = [&](FName Bone, float Current)
    {
        float Desired = 0;
        if (bFootIK && JumpHeight < 1 && SlideRemaining <= 0 && FallRemaining <= 0)
        {
            FVector Center = Athlete->GetMesh()->GetSocketLocation(Bone);
            Center.Z = Athlete->GetActorLocation().Z - 92;
            FHitResult Hit;
            FCollisionQueryParams Params(SCENE_QUERY_STAT(FutIK), false, Athlete);
            if (Athlete->GetWorld()->LineTraceSingleByChannel(Hit, Center + FVector(0, 0, 40), Center - FVector(0, 0, 50), ECC_Camera, Params))
                Desired = FMath::Clamp(Hit.ImpactPoint.Z - Center.Z, -30., 30.);
        }
        return FMath::FInterpTo(Current, Desired, Dt, FootIKRate);
    };
    FootLeftZ = TraceFoot(TEXT("foot_l"), FootLeftZ);
    FootRightZ = TraceFoot(TEXT("foot_r"), FootRightZ);
    PelvisZ = FMath::Min3(0.f, FootLeftZ, FootRightZ);

    auto& Proxy = GetProxyOnGameThread<FutAnimation::FFutPoseProxy>();
    Proxy.bNative = GetClass() == UFutAnimInstance::StaticClass();
    Proxy.Idle = IdleClip.Get();
    Proxy.Walk = WalkClip.Get();
    Proxy.Run = RunClip.Get();
    Proxy.JogBwd = JogBwdClip.Get();
    Proxy.JogLeft = JogLeftClip.Get();
    Proxy.JogRight = JogRightClip.Get();
    Proxy.Dribble = DribbleClip.Get();
    Proxy.Jump = JumpClip.Get();
    Proxy.KickCharge = KickChargeClip.Get();
    Proxy.KickStrike = KickStrikeClip.Get();
    Proxy.VolleyClip = VolleyClip.Get();
    Proxy.SlideClip = SlideClip.Get();
    Proxy.FallClip = FallClip.Get();
    Proxy.GuardClip = GuardClip.Get();
    Proxy.bHasFutClips = Proxy.Walk.IsValid() && Proxy.KickStrike.IsValid() && Proxy.SlideClip.IsValid();

    Proxy.IdleTime += Dt;
    Proxy.SpeedVal = Speed;
    Proxy.DirDeg = Direction;

    const float Smoothing = 1 - FMath::Exp(-3 * Dt / FMath::Max(InertialSeconds, .02f));
    const bool bInAir = JumpHeight > 1;
    if (bInAir && Proxy.PreviousHeight <= 1) Proxy.AirTime = 0;
    if (!bInAir && Proxy.PreviousHeight > 1) LandingAge = 0;
    Proxy.PreviousHeight = JumpHeight;
    Proxy.AirTime += Dt;
    LandingAge += Dt;
    AirWeight = FMath::Lerp(AirWeight, FMath::SmoothStep(0.f, 32.f, JumpHeight), Smoothing);

    Proxy.SlidePose = SlideWeight = FMath::SmoothStep(0.f, .14f, .6f - SlideRemaining) * FMath::SmoothStep(0.f, .22f, SlideRemaining);
    Proxy.SlideFrac = SlideRemaining > 0.f ? FMath::Clamp((.6f - SlideRemaining) / .6f, 0.f, 1.f) : 1.f;
    Proxy.SlideBrake = SlideWeight * (1 - FMath::SmoothStep(.08f, .35f, SlideRemaining));
    Proxy.FallPose = FMath::SmoothStep(0.f, .16f, 1.12f - FallRemaining) * FMath::SmoothStep(0.f, .30f, FallRemaining);
    Proxy.FallFrac = FallRemaining > 0.f ? FMath::Clamp((1.12f - FallRemaining) / 1.12f, 0.f, 1.f) : 1.f;

    const float Standing = FMath::Clamp(1 - Proxy.FallPose - Proxy.SlidePose, 0.f, 1.f);
    const float OnFeet = Standing * (1 - AirWeight);
    Proxy.Landing = LandingWeight = OnFeet * FMath::SmoothStep(0.f, .05f, LandingAge) * (1 - FMath::SmoothStep(.05f, .23f, LandingAge));

    if (!TrackedBall.IsValid())
    {
        for (TActorIterator<AFutBall> It(Athlete->GetWorld()); It; ++It)
        {
            TrackedBall = *It;
            PreviousBall = It->GetActorLocation();
            BallMotion = FVector::ZeroVector;
            break;
        }
    }
    float Near = 0, Front = 0, Incoming = 0, Bearing = 0, Pitch = 0, Range = 0, Side = 0;
    if (const auto* Football = TrackedBall.Get())
    {
        const FVector Position = Football->GetActorLocation();
        const FVector Delta = Position - PreviousBall;
        PreviousBall = Position;
        if (Dt > UE_SMALL_NUMBER)
        {
            const FVector Instant = Delta.Size() > 400 ? FVector::ZeroVector : (Delta / Dt).GetClampedToMaxSize(3400.);
            BallMotion = FMath::Lerp(BallMotion, Instant, 1 - FMath::Exp(-28.f * Dt));
        }
        BallLocal = Athlete->GetMesh()->GetComponentTransform().InverseTransformPosition(Position);
        Range = BallLocal.Size2D();
        Front = FMath::SmoothStep(-12.f, 50.f, float(BallLocal.Y));
        Side = FMath::Clamp(float(-BallLocal.X / 55.), -1.f, 1.f);
        const float Radius = FMath::Max(100.f, DribbleRadius);
        Near = (1 - FMath::SmoothStep(Radius * .7f, Radius, Range)) * Front * (1 - FMath::SmoothStep(60.f, 105.f, float(BallLocal.Z)));
        const FVector TowardPlayer = (Athlete->GetActorLocation() - Position).GetSafeNormal2D();
        const float Approach = FVector::DotProduct(BallMotion, TowardPlayer);
        const float Closing = FMath::SmoothStep(BlockApproachSpeed, BlockApproachSpeed + 440, Approach);
        Incoming = Front * Closing * (1 - FMath::SmoothStep(170.f, 610.f, Range)) * (1 - FMath::SmoothStep(145.f, 215.f, float(BallLocal.Z)));
        Bearing = FMath::Clamp(float(FMath::RadiansToDegrees(FMath::Atan2(-BallLocal.X, BallLocal.Y))), -46.f, 46.f);
        Pitch = FMath::Clamp(float(FMath::RadiansToDegrees(FMath::Atan2(BallLocal.Z - 155., double(FMath::Max(15.f, Range))))), -20.f, 14.f);
        if (Range <= 165 && BallLocal.Y > 0 && (StrikeAge > .19f || StrikeAge < .055f))
        {
            // Target the ankle, accounting for the ball radius and the length of the boot.
            const FVector Surface = BallLocal - BallLocal.GetSafeNormal2D() * (AFutBall::Radius + 10.f);
            Proxy.BootTarget = FVector(FMath::Clamp(Surface.X, -43., 43.), FMath::Clamp(Surface.Y, 18., 80.), FMath::Clamp(Surface.Z + 2., 12., 117.));
        }
    }
    else BallLocal = FVector::ZeroVector;
    Proxy.LookYaw = FMath::Lerp(Proxy.LookYaw, Bearing * Standing, Smoothing);
    const float TrackDown = 1.f - .65f * FMath::SmoothStep(200.f, 500.f, Speed) * (1.f - Near);
    Proxy.LookPitch = FMath::Lerp(Proxy.LookPitch, Pitch * Standing * TrackDown, Smoothing);
    Proxy.Side = FMath::Lerp(Proxy.Side, Side, Smoothing);

    if (ChargeWeight > 0) LastPower = ChargeWeight;
    if (SwingPhase > 0 && Proxy.PreviousSwing <= 0 && StrikeAge > .3f)
        StrikeAge = AFutCharacter::StrikeTime * SwingPhase;
    else StrikeAge += Dt;
    Proxy.PreviousSwing = SwingPhase;
    if (SlideRemaining > 0 || FallRemaining > 0) StrikeAge = 10;
    const float Recovery = FMath::Max(.16f, RecoverySeconds);
    const float Extend = FMath::SmoothStep(0.f, AFutCharacter::StrikeTime, StrikeAge);
    const float Recover = 1 - FMath::SmoothStep(.108f, .075f + Recovery, StrikeAge);
    KickWeight = Standing * Extend * Recover;
    Proxy.Follow = KickWeight;
    // The contact frame of AS_Fut_Kick_Strike is at 22% of the sequence.
    Proxy.StrikeFrac = StrikeAge < AFutCharacter::StrikeTime
        ? .22f * StrikeAge / AFutCharacter::StrikeTime
        : .22f + .78f * FMath::Clamp((StrikeAge - AFutCharacter::StrikeTime) / Recovery, 0.f, 1.f);
    const float Moving = FMath::SmoothStep(45.f, 270.f, Speed);
    const float Prep = ChargeWeight > 0 ? FMath::Lerp(.32f, 1.f, ChargeWeight) * (1.f - .86f * Moving) : 0.f;
    if (StrikeAge > .075f + Recovery && ChargeWeight <= 0) LastPower = 0;
    const float Backswing = (1 - Extend) * (.45f + .55f * LastPower);
    Proxy.Load = Standing * FMath::Lerp(Proxy.Load, FMath::Max(Prep, Backswing), Smoothing) * (1 - Proxy.Follow);
    Proxy.ChargeFrac = FMath::FInterpTo(Proxy.ChargeFrac, FMath::Clamp(LastPower, 0.f, 1.f), Dt, 17.f);
    Proxy.Volley = Proxy.Follow * FMath::SmoothStep(52.f, 106.f, float(Proxy.BootTarget.Z));
    Proxy.Swing = KickAngle * (.78f + .22f * LastPower) * Proxy.Follow + 18 * Proxy.Volley - 26 * Proxy.Load;
    PlantWeight = Proxy.Plant = FMath::Min(1.f, Proxy.Load + Proxy.Follow);
    StrikeContact = Proxy.Contact = Standing * FMath::SmoothStep(.03f, .069f, StrikeAge)
        * (1 - FMath::SmoothStep(.08f, .15f, StrikeAge)) * (Proxy.BootTarget.Y > 0 ? 1.f : 0.f);
    Proxy.Air = AirWeight * (1 - .76f * KickWeight);
    if (Athlete->Saves > LastSaves) SaveAge = 0;
    LastSaves = Athlete->Saves;
    SaveAge += Dt;
    const float Saved = 1 - FMath::SmoothStep(.07f, .36f, SaveAge);
    const float Available = OnFeet * (1 - PlantWeight);
    const float Sprint = FMath::SmoothStep(AFutCharacter::RunSpeed, AFutCharacter::SprintSpeed, Speed);
    Proxy.ExtraReach = Sprint * Available * (1.f - .65f * Near);
    const float LeanWeight = Available * FMath::SmoothStep(150.f, 470.f, Speed);
    // The recorded jog already leans forward. Relax the torso at cruising speed,
    // and shift the weight forward on push-off and back when braking.
    const float Accel = FMath::Clamp((Speed - PrevSpeed) / FMath::Max(.001f, Dt) / 2200.f, -1.f, 1.f);
    const float Posture = (10.f - 7.f * Sprint - 9.f * Accel) * LeanWeight;
    Proxy.ForwardLean = FMath::Lerp(Proxy.ForwardLean, Posture, 1.f - FMath::Exp(-11.f * Dt));
    // Each new burst on the athlete restarts the push-off: a brief crouch,
    // then a forward drive that fades as the runner reaches top speed.
    if (!bBurstSeeded || SlideRemaining > 0 || FallRemaining > 0) BurstAge = 10;
    else if (Athlete->BurstCount != LastBurstCount) BurstAge = 0;
    else BurstAge += Dt;
    LastBurstCount = Athlete->BurstCount;
    bBurstSeeded = true;
    const float Burst = Available * (1.f - AirWeight);
    Proxy.BurstCrouch = Burst * FMath::SmoothStep(0.f, .05f, BurstAge) * (1.f - FMath::SmoothStep(.06f, .15f, BurstAge));
    Proxy.BurstDrive = Burst * FMath::SmoothStep(.04f, .12f, BurstAge) * (1.f - FMath::SmoothStep(.2f, .55f, BurstAge));
    BurstWeight = FMath::Max(Proxy.BurstCrouch, Proxy.BurstDrive);
    // Each new chest trap: lean back to meet the ball, hold while it drops, then recover.
    if (!bChestSeeded || SlideRemaining > 0 || FallRemaining > 0) ChestAge = 10;
    else if (Athlete->ChestCount != LastChestCount) ChestAge = 0;
    else ChestAge += Dt;
    LastChestCount = Athlete->ChestCount;
    bChestSeeded = true;
    ChestWeight = Standing * FMath::SmoothStep(0.f, .07f, ChestAge) * (1.f - FMath::SmoothStep(.22f, .5f, ChestAge));
    Proxy.Chest = ChestWeight;
    Proxy.ChestLean = ChestLean;
    Proxy.ChestDip = ChestDip;
    Proxy.ChestArms = ChestArms;
    Proxy.BurstLean = BurstLean;
    Proxy.BurstDip = BurstDip;
    Proxy.BurstArmSwing = BurstArmSwing;
    Proxy.SideLean = FMath::Lerp(Proxy.SideLean,
        -8.f * LeanWeight * FMath::Clamp(float(LocalVelocity.Y / 450.), -1.f, 1.f), Smoothing);
    const float Crouch = FMath::Max(Incoming, Saved);
    GuardWeight = FMath::Lerp(GuardWeight, Available * Crouch, Smoothing);
    BlockWeight = FMath::Lerp(BlockWeight, Available * FMath::Max(Saved, Incoming * (1 - FMath::SmoothStep(120.f, 230.f, Range))), Smoothing);
    Proxy.Guard = GuardWeight;
    Proxy.Block = BlockWeight;

    const float Desired = FMath::SmoothStep(5.f, 155.f, Speed);
    StrideWeight = FMath::Lerp(StrideWeight, Desired, Smoothing);
    ControlWeight = FMath::Lerp(ControlWeight, Near * Available * (1 - Crouch), Smoothing);
    DribbleWeight = ControlWeight * StrideWeight;
    Proxy.Control = ControlWeight;
    Proxy.Carry = DribbleWeight;
    Proxy.Stride = FMath::Clamp(StrideWeight * Standing * (1 - .95f * Proxy.Follow - .54f * Proxy.Load - .05f * DribbleWeight - .32f * GuardWeight), 0.f, 1.f);
    // Share the simulation's footfall clock. Interpolate between network updates.
    Proxy.RunPhase = Athlete->StrideCycles;
    if (!Athlete->HasAuthority())
    {
        const float Error = FMath::Fmod(Athlete->StrideCycles - ClientPhase + 9.f, 6.f) - 3.f;
        if (FMath::Abs(Error) > .35f) ClientPhase = Athlete->StrideCycles;
        else ClientPhase = FMath::Fmod(ClientPhase + Dt * AFutCharacter::Cadence(Speed)
            + Error * Smoothing + 6.f, 6.f);
        Proxy.RunPhase = ClientPhase;
    }
    const float Phase = FMath::Frac(Proxy.RunPhase + 1.f - AFutCharacter::LeftContact);
    const float Tap = Athlete->BallTap;
    const float Active = Near * Available * FMath::SmoothStep(70.f, 230.f, Speed)
        * (1.f - FMath::SmoothStep(80.f, 105.f, Range));
    auto TouchWeight = [&](bool bRight)
    {
        const float Until = FMath::Frac(1.f + (bRight ? .5f : 0.f) - Phase);
        const float Approach = 1.f - FMath::SmoothStep(0.f, .16f, FMath::Min(Until, (1.f - Until) * 2.f));
        const float Release = (bRight ? Tap : -Tap) / AFutCharacter::TapDuration;
        return Active * FMath::Max(Approach, FMath::SmoothStep(.22f, .86f, Release));
    };
    Proxy.TapR = TouchWeight(true);
    Proxy.TapL = TouchWeight(false);
    Proxy.IK = bFootIK ? FMath::Clamp(BootIKWeight, 0.f, 1.f) : 0.f;
    Proxy.Lift = PelvisZ;
    Proxy.LeftStep = FMath::Clamp(FootLeftZ - PelvisZ, 0.f, 24.f);
    Proxy.RightStep = FMath::Clamp(FootRightZ - PelvisZ, 0.f, 24.f);
}
