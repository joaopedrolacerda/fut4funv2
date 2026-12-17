#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "FutTypes.h"
#include "FutUpdateSubsystem.generated.h"

UCLASS()
class FUT4FUN_API UFutUpdateSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()
public:
    UPROPERTY(BlueprintReadOnly) FString Status = TEXT("Verifique as versões publicadas.");
    UPROPERTY(BlueprintReadOnly) bool bChecking = false;
    UFUNCTION(BlueprintCallable) void Check();
    UFUNCTION(BlueprintCallable) void OpenRelease();
    UPROPERTY(BlueprintAssignable) FFutUpdateChanged OnChanged;
};
