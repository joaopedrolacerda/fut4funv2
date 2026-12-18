#include "Characters/FutAnimPose.h"
#include "Animation/AnimNodeBase.h"
#include "Animation/AnimationPoseData.h"
#include "Animation/AnimSequence.h"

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

    /** Arms thrown up, chest out, a bounce on the toes and fists pumping. */
    void FFutPoseProxy::Celebrate(FCompactPose& Pose) const
    {
        const float Pump = FMath::Sin(CheerTime * 9.f);
        const float Bounce = FMath::Abs(FMath::Sin(CheerTime * 6.f));
        const int32 Pelvis = Pose.GetBoneContainer().GetPoseBoneIndexForBoneName(TEXT("pelvis"));
        if (Pelvis != INDEX_NONE)
        {
            const auto Hip = Pose.GetBoneContainer().MakeCompactPoseIndex(FMeshPoseBoneIndex(Pelvis));
            if (Hip.GetInt() != INDEX_NONE) Pose[Hip].AddToTranslation(FVector(0.f, 0.f, Cheer * (7.f * Bounce - 2.f)));
        }
        Rotate(Pose, TEXT("spine_01"), 9.f * Cheer);
        Rotate(Pose, TEXT("spine_03"), 8.f * Cheer);
        Rotate(Pose, TEXT("neck_01"), -14.f * Cheer);
        Rotate(Pose, TEXT("upperarm_l"), 20.f * Cheer, -(125.f + 12.f * Pump) * Cheer);
        Rotate(Pose, TEXT("upperarm_r"), 20.f * Cheer, (125.f - 12.f * Pump) * Cheer);
        Rotate(Pose, TEXT("lowerarm_l"), (35.f + 25.f * Pump) * Cheer);
        Rotate(Pose, TEXT("lowerarm_r"), (35.f - 25.f * Pump) * Cheer);
    }

    void FFutPoseProxy::Sample(FPoseContext& Context, UAnimSequence* Sequence, double Seconds, bool bRepeat)
    {
        const double Length = FMath::Max(.001, double(Sequence->GetPlayLength()));
        const double At = bRepeat ? FMath::Fmod(Seconds, Length) : FMath::Clamp(Seconds, 0., Length);
        FAnimationPoseData Data(Context);
        Sequence->GetAnimationPose(Data, FAnimExtractContext(At, false, {}, bRepeat));
    }

    void FFutPoseProxy::SampleNormalized(FPoseContext& Context, UAnimSequence* Sequence, float Phase01, bool bRepeat)
    {
        const float Length = Sequence ? FMath::Max(.001f, Sequence->GetPlayLength()) : 1.f;
        Sample(Context, Sequence, Phase01 * Length, bRepeat);
    }

    void FFutPoseProxy::Mix(FPoseContext& Output, UAnimSequence* Clip, float Seconds, float Weight, bool bRepeat)
    {
        if (!Clip || Weight < .001f) return;
        FPoseContext Layer(Output);
        Layer.ResetToRefPose();
        Sample(Layer, Clip, Seconds, bRepeat);
        for (const auto Bone : Output.Pose.ForEachBoneIndex())
            Output.Pose[Bone].BlendWith(Layer.Pose[Bone], FMath::Clamp(Weight, 0.f, 1.f));
    }

    void FFutPoseProxy::MixNormalized(FPoseContext& Output, UAnimSequence* Clip, float Phase01, float Weight, bool bRepeat)
    {
        if (!Clip || Weight < .001f) return;
        Mix(Output, Clip, Phase01 * FMath::Max(.001f, Clip->GetPlayLength()), Weight, bRepeat);
    }

    bool FFutPoseProxy::Evaluate(FPoseContext& Output)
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
            if (Cheer > .01f) Celebrate(Pose);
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
}
