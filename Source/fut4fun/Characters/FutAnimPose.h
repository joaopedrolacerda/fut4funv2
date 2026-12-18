#pragma once
#include "CoreMinimal.h"
#include "Animation/AnimInstanceProxy.h"

class UAnimSequence;

// Pose evaluation for UFutAnimInstance, kept apart from the per-frame state it is fed with.
// The proxy blends the football clips and adds the procedural layers (lean, burst, chest
// trap, celebration, boot IK). Its definitions live in FutAnimPose.cpp.
namespace FutAnimation
{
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
        // Goal celebration: weight of the arms-up pose and its running time.
        float Cheer = 0, CheerTime = 0;
        FVector BootTarget = FVector::ZeroVector;
        bool bNative = false;
        bool bHasFutClips = false;

        void Celebrate(FCompactPose& Pose) const;
        static void Sample(FPoseContext& Context, UAnimSequence* Sequence, double Seconds, bool bRepeat);
        static void SampleNormalized(FPoseContext& Context, UAnimSequence* Sequence, float Phase01, bool bRepeat);
        static void Mix(FPoseContext& Output, UAnimSequence* Clip, float Seconds, float Weight, bool bRepeat);
        static void MixNormalized(FPoseContext& Output, UAnimSequence* Clip, float Phase01, float Weight, bool bRepeat);
        virtual bool Evaluate(FPoseContext& Output) override;
    };
}
