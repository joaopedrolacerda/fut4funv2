#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

/** Carries an actor from one network update to the next on a guest's screen: updates arrive 30 times
 *  a second, screens draw more often. Athletes and ball share it so that they stay together. */
struct FFutNetGlide
{
    void Receive(AActor& Actor)
    {
        const FRepMovement& Update = Actor.GetReplicatedMovement();
        To = FRepMovement::RebaseOntoLocalOrigin(Update.Location, &Actor);
        ToRotation = Update.Rotation.Quaternion();
        From = Actor.GetActorLocation();
        FromRotation = Actor.GetActorQuat();
        const double Now = FPlatformTime::Seconds();
        const double Gap = Now - Received;
        // Nobody runs this far between two updates: it is a kick-off or a camera cut.
        const bool bJump = Received <= 0 || FVector::DistSquared(From, To) > FMath::Square(400.);
        Received = Now;
        if (Gap > .002 && Gap < .2) Span = FMath::Lerp(Span, Gap, .2);
        bGliding = !bJump;
        if (bJump) Actor.SetActorLocationAndRotation(To, ToRotation);
    }
    void Advance(AActor& Actor)
    {
        if (!bGliding) return;
        // A little longer than the usual wait, so that a late update does not cause a stop.
        const double Alpha = FMath::Min(1., (FPlatformTime::Seconds() - Received) / (Span * 1.2));
        Actor.SetActorLocationAndRotation(FMath::Lerp(From, To, Alpha), FQuat::Slerp(FromRotation, ToRotation, Alpha));
        bGliding = Alpha < 1.;
    }
private:
    FVector From = FVector::ZeroVector, To = FVector::ZeroVector;
    FQuat FromRotation = FQuat::Identity, ToRotation = FQuat::Identity;
    double Received = 0, Span = 1. / 30;
    bool bGliding = false;
};
