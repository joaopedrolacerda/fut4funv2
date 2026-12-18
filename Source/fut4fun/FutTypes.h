#pragma once
#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "InputCoreTypes.h"
#include "FutTypes.generated.h"

UENUM(BlueprintType)
enum class EFutMode : uint8 { Training, Local, Host, Client, Challenge };

/** Match sounds the simulation asks every client to play. */
UENUM(BlueprintType)
enum class EFutCue : uint8 { Kick, Receive, Tap, Post, Goal, Ooh, Whistle, WhistleEnd };

/** Rebindable keyboard and mouse actions. Gamepad buttons stay fixed. */
UENUM(BlueprintType)
enum class EFutAction : uint8 { Up, Down, Left, Right, Sprint, Jump, Slide, Lob, Shoot, Camera, Count UMETA(Hidden) };

/** Training drills, each with its own targets and best time. */
UENUM(BlueprintType)
enum class EFutChallenge : uint8 { Aim, Chip, Slalom, Count UMETA(Hidden) };

UENUM(BlueprintType)
enum class EFutBumpMode : uint8 { All, Opponents, None };

UENUM(BlueprintType)
enum class EFutMenuPage : uint8 { Main, Locker, Settings, Updates, Create, Join, Lobby, Closing, Match, Pause, Controls, Challenges, Stats };

USTRUCT(BlueprintType)
struct FUT4FUN_API FFutMatchSettings
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite) EFutMode Mode = EFutMode::Training;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 GoalLimit = 5;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bKnockout = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) EFutBumpMode BumpMode = EFutBumpMode::All;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bNeon = false;
    /** Match length in seconds. 0 plays to the goal limit instead. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 TimeLimit = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) EFutChallenge Challenge = EFutChallenge::Aim;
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
    /** Seconds left on a timed match, 0 otherwise. */
    UPROPERTY(BlueprintReadOnly) float Clock = 0.f;
    /** A timed match ended level: the next goal wins. */
    UPROPERTY(BlueprintReadOnly) bool bOvertime = false;
    /** Seat of the athlete who scored the last goal. */
    UPROPERTY(BlueprintReadOnly) int32 Scorer = INDEX_NONE;
    /** The goal replay is playing. */
    UPROPERTY(BlueprintReadOnly) bool bReplay = false;
    /** Player of the match, set when it ends. */
    UPROPERTY(BlueprintReadOnly) int32 Mvp = INDEX_NONE;
};

USTRUCT(BlueprintType)
struct FUT4FUN_API FFutKeyBindings
{
    GENERATED_BODY()
    /** One key per EFutAction for each keyboard seat. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<FKey> P1;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<FKey> P2;

    static FFutKeyBindings Defaults()
    {
        FFutKeyBindings B;
        B.P1 = {EKeys::W, EKeys::S, EKeys::A, EKeys::D, EKeys::LeftShift, EKeys::SpaceBar,
            EKeys::RightMouseButton, EKeys::LeftControl, EKeys::LeftMouseButton, EKeys::Q};
        B.P2 = {EKeys::Up, EKeys::Down, EKeys::Left, EKeys::Right, EKeys::NumPadZero, EKeys::NumPadOne,
            EKeys::Decimal, EKeys::RightControl, EKeys::Enter, FKey()};
        return B;
    }
    FKey Get(bool bSecond, EFutAction Action) const
    {
        const auto& Keys = bSecond ? P2 : P1;
        return Keys.IsValidIndex(int32(Action)) ? Keys[int32(Action)] : FKey();
    }
    /** Fill missing or invalid entries from the defaults, e.g. after loading an older save. */
    void Sanitize()
    {
        const FFutKeyBindings D = Defaults();
        for (int32 Seat = 0; Seat < 2; ++Seat)
        {
            auto& Keys = Seat ? P2 : P1;
            const auto& Fallback = Seat ? D.P2 : D.P1;
            Keys.SetNum(int32(EFutAction::Count));
            for (int32 I = 0; I < Keys.Num(); ++I)
                if ((!Keys[I].IsValid() && Fallback[I].IsValid()) || Keys[I].IsGamepadKey()) Keys[I] = Fallback[I];
        }
    }
};

/** Career numbers kept between sessions for the local player. */
USTRUCT(BlueprintType)
struct FUT4FUN_API FFutCareer
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 Matches = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 Wins = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 Goals = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 Shots = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 Saves = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 Mvps = 0;
    /** Best time in seconds per EFutChallenge, 0 while never completed. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<float> BestTimes;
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
