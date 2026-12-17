#pragma once
#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "FutTypes.generated.h"

UENUM(BlueprintType)
enum class EFutMode : uint8 { Training, Local, Host, Client };

UENUM(BlueprintType)
enum class EFutBumpMode : uint8 { All, Opponents, None };

UENUM(BlueprintType)
enum class EFutMenuPage : uint8 { Main, Locker, Settings, Updates, Create, Join, Lobby, Closing, Match, Pause };

USTRUCT(BlueprintType)
struct FUT4FUN_API FFutMatchSettings
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite) EFutMode Mode = EFutMode::Training;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 GoalLimit = 5;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bKnockout = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) EFutBumpMode BumpMode = EFutBumpMode::All;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bNeon = false;
};

USTRUCT(BlueprintType)
struct FUT4FUN_API FFutPlayerProfile
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FString DisplayName;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 RosterIndex = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 Team = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 Seat = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bCustom = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 ShirtNumber = 10;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 SkinIndex = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 HairStyle = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 HairColor = 0;

    bool SameAppearance(const FFutPlayerProfile& Other) const
    {
        return RosterIndex == Other.RosterIndex && Team == Other.Team && bCustom == Other.bCustom
            && ShirtNumber == Other.ShirtNumber && SkinIndex == Other.SkinIndex
            && HairStyle == Other.HairStyle && HairColor == Other.HairColor;
    }
};

USTRUCT(BlueprintType)
struct FUT4FUN_API FFutPlayerInput
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FVector2D Move = FVector2D::ZeroVector;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FVector2D Aim = FVector2D(1,0);
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float Power = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bCharging = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bShoot = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bLob = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bSprint = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bSlide = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bJump = false;
};

USTRUCT(BlueprintType)
struct FUT4FUN_API FFutMatchSnapshot
{
    GENERATED_BODY()
    static constexpr float CountdownBeat = 1.3f;
    UPROPERTY(BlueprintReadOnly) float Countdown = 3.f * CountdownBeat;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FVector Ball = FVector::ZeroVector;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 Blue = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 Coral = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float GoalPause = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bFinished = false;
};

USTRUCT(BlueprintType)
struct FUT4FUN_API FFutRosterRow : public FTableRowBase
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FString DisplayName;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FLinearColor Skin = FLinearColor::White;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FLinearColor Hair = FLinearColor::White;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FLinearColor Accent = FLinearColor::White;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FFutRoomChanged);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFutRoomFailed, FString, Reason);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FFutMatchStarted, int32, Total, int32, Seat, int32, Limit);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FFutPacketReceived, int32, Seat, TArray<float>, Values);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FFutInterrupted);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFutRedirected, FString, Code);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FFutUpdateChanged);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FFutLeaveMatch);
