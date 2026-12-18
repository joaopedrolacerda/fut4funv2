#pragma once
#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "FutTypes.h"
#include "FutSaveGame.generated.h"

UCLASS()
class FUT4FUN_API UFutSaveGame : public USaveGame
{
    GENERATED_BODY()
public:
    UPROPERTY(SaveGame) FFutMatchSettings Settings;
    UPROPERTY(SaveGame) FFutPlayerProfile P1;
    UPROPERTY(SaveGame) FFutPlayerProfile P2;
    UPROPERTY(SaveGame) bool bLockCursor = false;
    UPROPERTY(SaveGame) bool bCrowd = true;
    UPROPERTY(SaveGame) float Volume = 1.f;
    UPROPERTY(SaveGame) FFutKeyBindings Keys = FFutKeyBindings::Defaults();
    UPROPERTY(SaveGame) FFutCareer Career;

    /** Save slot. Automated test runs (-ExecCmds=Fut.*) use their own, so they never touch the player's. */
    static FString SlotName();
    void LoadInto(class UFutSessionSubsystem* S);
    bool SaveFrom(class UFutSessionSubsystem* S, const FFutPlayerProfile* First = nullptr, const FFutPlayerProfile* Second = nullptr);
};
