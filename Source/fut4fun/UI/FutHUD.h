#pragma once
#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "FutHUD.generated.h"

UCLASS()
class FUT4FUN_API AFutHUD : public AHUD
{
    GENERATED_BODY()
public:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    UFUNCTION() void Save();
    bool SavePlayers(const struct FFutPlayerProfile& First, const struct FFutPlayerProfile& Second);
    UFUNCTION() void Refresh();
    UFUNCTION() void Error(FString Reason);
    UPROPERTY(EditDefaultsOnly, Category="UI") TSubclassOf<class UFutMenuWidget> MenuClass;
    UPROPERTY(EditDefaultsOnly, Category="UI") TSubclassOf<class UFutMatchWidget> MatchClass;
private:
    UPROPERTY() TObjectPtr<class UFutSaveGame> Preferences;
    UPROPERTY() TObjectPtr<UFutMenuWidget> Menu;
    UPROPERTY() TObjectPtr<UFutMatchWidget> Match;
};
