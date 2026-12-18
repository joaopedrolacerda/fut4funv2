#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "FutTypes.h"
#include "FutMenuWidget.generated.h"

class USoundBase;
class UFutMenuWidget;

UCLASS()
class FUT4FUN_API UFutMenuButton : public UButton
{
    GENERATED_BODY()
public:
    UPROPERTY() TObjectPtr<UFutMenuWidget> Menu;
    FName Action;
    float Highlight = 0.f;
    bool bActive = false;
    bool bPrimaryAction = false;
    UFUNCTION() void SelectAction();
};

UCLASS(Blueprintable)
class FUT4FUN_API UFutMenuWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    void Refresh();
    void SelectAction(FName Action);
    virtual void NativeOnInitialized() override;
    virtual void NativeTick(const FGeometry& Geometry, float Delta) override;
    virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
    virtual FReply NativeOnPreviewMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
    static FString ModeName(const FFutMatchSettings& Rules);
    static void NextMode(FFutMatchSettings& Rules);
protected:
    UPROPERTY(meta=(BindWidget)) TObjectPtr<class UBackgroundBlur> Blur;
    UPROPERTY(meta=(BindWidget)) TObjectPtr<class UVerticalBox> MenuBody;
    UPROPERTY(Transient, meta=(BindWidgetAnimOptional)) TObjectPtr<UWidgetAnimation> EntryAnim;
    UPROPERTY(Transient, meta=(BindWidgetAnimOptional)) TObjectPtr<UWidgetAnimation> ExitAnim;
    UPROPERTY(Transient, meta=(BindWidgetAnimOptional)) TObjectPtr<UWidgetAnimation> HoverAnim;
    UPROPERTY(Transient, meta=(BindWidgetAnimOptional)) TObjectPtr<UWidgetAnimation> SelectAnim;
    UPROPERTY(EditDefaultsOnly, Category="Audio") TObjectPtr<USoundBase> HoverSound;
    UPROPERTY(EditDefaultsOnly, Category="Audio") TObjectPtr<USoundBase> ClickSound;
    UPROPERTY(BlueprintReadOnly, Category="Menu") EFutMenuPage Page = EFutMenuPage::Main;
private:
    UPROPERTY() TObjectPtr<class UFutSessionSubsystem> Session;
    UPROPERTY() TObjectPtr<class UFutAudioSubsystem> Audio;
    UPROPERTY() TObjectPtr<class UEditableTextBox> Field;
    UPROPERTY() TObjectPtr<class UEditableTextBox> InviteField;
    UPROPERTY() TObjectPtr<class UScrollBox> Scroll;
    UPROPERTY() TObjectPtr<class UBorder> BackdropFrame;
    UPROPERTY() TObjectPtr<class USizeBox> PanelSize;
    UPROPERTY() TArray<TObjectPtr<UFutMenuButton>> Buttons;
    UPROPERTY() TObjectPtr<class UWidget> PendingFocus;
    UPROPERTY() TObjectPtr<class UDataTable> Roster;
    FName PendingAction;
    FName RetainFocus;
    FName ReturnFocus;
    float Transition = 0.f;
    bool bPageTransition = true;
    bool bShowPage = true;
    FVector2D LastViewport = FVector2D::ZeroVector;
    bool bSecond = false;
    FFutPlayerProfile SavedPlayers[2];
    FFutPlayerProfile BeforeEditing;
    bool bEditing = false;
    FString DraftName;
    FString DraftNumber;
    UPROPERTY() TObjectPtr<class UEditableTextBox> NumberField;
    UPROPERTY() TObjectPtr<class USlider> VolumeSlider;
    UPROPERTY() TObjectPtr<class UTextBlock> VolumeValue;
    UFUNCTION() void ChangeVolume(float Value);
    UFUNCTION() void CommitVolume();
    void VolumeBar();
    UFUNCTION() void UpdateName(const FText& Text);
    UFUNCTION() void UpdateNumber(const FText& Text);
    void PlayerEditor(const FFutPlayerProfile& Player);
    void ChangeAppearance(FName Action, int32 Direction);
    void Execute(FName Action);
    // Pages in FutMenuControls.cpp.
    void BuildControls();
    void BuildChallenges();
    void BuildStats();
    /** Assign a key to the action being rebound. Returns true when the key was consumed. */
    bool CaptureKey(const FKey& Key);
    bool bControlsSecond = false;
    int32 CapturingAction = INDEX_NONE;
    void Label(const FString& String, int32 Size, FLinearColor Tint);
    void Brand();
    void Button(FName Id, const FString& Caption, bool bPrimary = false);
    void Input(const FString& Hint, const FString& Value);
    FString Athlete(int32 Index) const;
};

