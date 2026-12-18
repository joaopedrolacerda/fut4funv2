#pragma once
#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "FutTypes.h"
#include "FutPlayerController.generated.h"

class AOrbitalFocusCameraRig;
class UInputMappingContext;
class UInputAction;

UCLASS()
class FUT4FUN_API AFutPlayerController : public APlayerController
{
    GENERATED_BODY()
public:
    AFutPlayerController();
    virtual void BeginPlay() override;
    virtual void PlayerTick(float DeltaTime) override;
    virtual void SetupInputComponent() override;
    virtual bool InputKey(const FInputKeyEventArgs& Args) override;
    virtual void FlushPressedKeys() override;
    UPROPERTY(BlueprintReadOnly) TObjectPtr<AOrbitalFocusCameraRig> Rig;
    UPROPERTY(BlueprintReadOnly) int32 Seat = 0;
    UPROPERTY(BlueprintReadOnly) bool bCharging = false;
    UPROPERTY(BlueprintReadOnly) float Power = 0.f;
    UPROPERTY(BlueprintReadOnly) bool bPlayerCamera = false;
    UPROPERTY(BlueprintReadOnly) bool bUsingGamepad = false;
    FVector2D GetGamepadStick(bool bRight) const;
    bool IsChargingShot(bool bSecond) const { return bSecond ? bSecondCharge : bCharging; }
    float GetShotPower(bool bSecond) const { return bSecond ? SecondPower : Power; }
    UPROPERTY(BlueprintAssignable) FFutRoomChanged OnPreferencesChanged;
    UPROPERTY(BlueprintAssignable) FFutRoomChanged OnPauseChanged;
    UFUNCTION(BlueprintCallable) void ApplyCursor();
    UFUNCTION(BlueprintCallable) void CancelFocus();
    /** Re-read the session's key bindings into the input mapping. */
    void ApplyBindings();
    UFUNCTION(Client, Reliable) void ClientNotice(const FString& Message);
    UFUNCTION(Client, Reliable) void ClientFarewell(const FString& Message);
    UFUNCTION(Client, Reliable) void ClientRoom(const FFutMatchSettings& Rules, const TArray<FFutPlayerProfile>& Profiles, int32 MySeat, bool bMatch);
    UFUNCTION(Server, Reliable) void ServerProfile(const FFutPlayerProfile& Profile);
    UFUNCTION(Server, Unreliable) void ServerMove(FFutPlayerInput Frame);
    UFUNCTION(Server, Reliable) void ServerAction(FFutPlayerInput Frame);
    UFUNCTION(Client, Reliable) void ClientShotEffect(class AFutMatch* Match, FVector_NetQuantize Origin, float Strength);
    TWeakObjectPtr<class AFutMatch> ShotMatch;
    FVector ShotOrigin = FVector::ZeroVector;
    float ShotStrength = 0;
    double ShotStarted = -10;
private:
    UPROPERTY() TObjectPtr<UInputMappingContext> Context;
    UPROPERTY() TArray<TObjectPtr<UInputAction>> Actions;
    UPROPERTY() TObjectPtr<UInputAction> ShootAction;
    UPROPERTY() TObjectPtr<UInputAction> CancelAction;
    UPROPERTY() TObjectPtr<AActor> Focused;
    TOptional<FVector2D> PressPixel;
    bool bSecondCharge = false;
    bool bSyncedInitialProfile = false;
    float SecondPower = 0.f;
    float SendTimer = 0.f;
    void ShootStart();
    void ShootEnd();
    void Cancel();
    void Deliver(int32 Index, FFutPlayerInput Frame);
    FFutPlayerInput ReadInput(bool bSecond) const;
    bool Down(bool bSecond, EFutAction Action) const;
    bool Pressed(bool bSecond, EFutAction Action) const;
    bool Released(bool bSecond, EFutAction Action) const;
};
