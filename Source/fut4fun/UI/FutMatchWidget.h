#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "FutMatchWidget.generated.h"

UCLASS(Blueprintable)
class FUT4FUN_API UFutMatchWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    virtual void NativeTick(const FGeometry& Geometry, float Delta) override;
    virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Clip,
        FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override;
private:
    UPROPERTY() TObjectPtr<class AFutMatch> Match;
    struct FSample { FVector Point; double Time; };
    TArray<FSample> Trail;
    double LastShot = -10;
};
