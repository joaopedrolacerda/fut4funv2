#pragma once
#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "FutFocusable.generated.h"

UINTERFACE(BlueprintType)
class FUT4FUN_API UFutFocusable : public UInterface
{
    GENERATED_BODY()
};

class FUT4FUN_API IFutFocusable
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable)
    FVector GetFocusPoint() const;
};
