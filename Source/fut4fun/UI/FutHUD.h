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
    virtual void DrawHUD() override;
    // Speed streaks behind sprinting athletes.
    UPROPERTY(EditDefaultsOnly, Category="UI") int32 StreakCount = 8;
    UPROPERTY(EditDefaultsOnly, Category="UI") float StreakLength = 140.f;
    UPROPERTY(EditDefaultsOnly, Category="UI") float StreakThickness = 1.2f;
    // How far to each side of the body, in cm, the streaks may run.
    UPROPERTY(EditDefaultsOnly, Category="UI") float StreakSpread = 60.f;
    // Height band above the turf, in cm. The default keeps them below the waist.
    UPROPERTY(EditDefaultsOnly, Category="UI") float StreakMinHeight = 8.f;
    UPROPERTY(EditDefaultsOnly, Category="UI") float StreakMaxHeight = 80.f;
    UPROPERTY(EditDefaultsOnly, Category="UI") FLinearColor StreakColor = FLinearColor(1.f, 1.f, 1.f, .75f);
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
    UPROPERTY() TWeakObjectPtr<class AFutMatch> Game;
    /** The finished match has been added to the career. */
    bool bRecorded = false;
    void RecordResult(const AFutMatch& Finished);
};
