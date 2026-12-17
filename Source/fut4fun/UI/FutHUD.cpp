#include "UI/FutHUD.h"
#include "UI/FutMenuWidget.h"
#include "Engine/GameInstance.h"
#include "UI/FutMatchWidget.h"
#include "FutPlayerController.h"
#include "FutSessionSubsystem.h"
#include "FutUpdateSubsystem.h"
#include "Systems/FutSaveGame.h"
#include "Systems/FutAudioSubsystem.h"
#include "Kismet/GameplayStatics.h"
#include "Blueprint/WidgetBlueprintLibrary.h"

void AFutHUD::BeginPlay()
{
    Super::BeginPlay();
    auto* PC = Cast<AFutPlayerController>(GetOwningPlayerController());
    if (!PC || !PC->IsLocalController()) return;
    auto* S = GetGameInstance()->GetSubsystem<UFutSessionSubsystem>();
    Preferences = Cast<UFutSaveGame>(UGameplayStatics::LoadGameFromSlot(TEXT("FutPreferences"), 0));
    if (Preferences) Preferences->LoadInto(S);
    else Preferences = NewObject<UFutSaveGame>(this);
    PC->OnPreferencesChanged.AddDynamic(this, &ThisClass::Save);
    PC->OnPauseChanged.AddDynamic(this, &ThisClass::Refresh);
    S->OnRoomChanged.AddDynamic(this, &ThisClass::Refresh);
    S->OnRoomFailed.AddDynamic(this, &ThisClass::Error);
    GetGameInstance()->GetSubsystem<UFutUpdateSubsystem>()->OnChanged.AddDynamic(this, &ThisClass::Refresh);
    if (!MenuClass) MenuClass = UFutMenuWidget::StaticClass();
    if (!MatchClass) MatchClass = UFutMatchWidget::StaticClass();
    Menu = CreateWidget<UFutMenuWidget>(PC, MenuClass);
    Match = CreateWidget<UFutMatchWidget>(PC, MatchClass);
    Match->AddToViewport();
    Menu->AddToViewport(5);
    Refresh();
}
void AFutHUD::Save()
{
    Preferences->SaveFrom(GetGameInstance()->GetSubsystem<UFutSessionSubsystem>());
    GetGameInstance()->GetSubsystem<UFutAudioSubsystem>()->RefreshCrowd();
}
bool AFutHUD::SavePlayers(const FFutPlayerProfile& First, const FFutPlayerProfile& Second)
{
    return Preferences->SaveFrom(GetGameInstance()->GetSubsystem<UFutSessionSubsystem>(), &First, &Second);
}
void AFutHUD::Refresh()
{
    if (!Menu || !Match) return;
    auto* S = GetGameInstance()->GetSubsystem<UFutSessionSubsystem>();
    const bool bGameplay = S->bPlaying && !UGameplayStatics::IsGamePaused(this);
    Match->SetVisibility(S->bPlaying ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    Menu->SetVisibility(bGameplay ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
    GetGameInstance()->GetSubsystem<UFutAudioSubsystem>()->RefreshCrowd();
    if (auto* PC = Cast<AFutPlayerController>(GetOwningPlayerController())) PC->ApplyCursor();
    if (bGameplay) UWidgetBlueprintLibrary::SetFocusToGameViewport();
    else Menu->Refresh();
}
void AFutHUD::Error(FString Reason)
{
    Refresh();
}
void AFutHUD::EndPlay(const EEndPlayReason::Type Reason)
{
    if (Menu) Menu->RemoveFromParent();
    if (Match) Match->RemoveFromParent();
    if (auto* GI = GetGameInstance())
    {
        if (auto* S = GI->GetSubsystem<UFutSessionSubsystem>())
        {
            S->OnRoomChanged.RemoveAll(this);
            S->OnRoomFailed.RemoveAll(this);
        }
        if (auto* Updates = GI->GetSubsystem<UFutUpdateSubsystem>()) Updates->OnChanged.RemoveAll(this);
    }
    Super::EndPlay(Reason);
}

