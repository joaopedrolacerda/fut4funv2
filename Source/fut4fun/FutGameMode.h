#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "FutGameMode.generated.h"

UCLASS()
class FUT4FUN_API AFutGameMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    AFutGameMode();
    virtual void PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage) override;
    virtual void PostLogin(APlayerController* NewPlayer) override;
    virtual void Logout(AController* Exiting) override;
};
