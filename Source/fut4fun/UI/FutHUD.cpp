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
#include "Characters/FutCharacter.h"
#include "Gameplay/FutMatch.h"
#include "Gameplay/FutChallenge.h"
#include "Engine/Canvas.h"
#include "EngineUtils.h"

void AFutHUD::BeginPlay()
{
    Super::BeginPlay();
    auto* PC = Cast<AFutPlayerController>(GetOwningPlayerController());
    if (!PC || !PC->IsLocalController()) return;
    auto* S = GetGameInstance()->GetSubsystem<UFutSessionSubsystem>();
    Preferences = Cast<UFutSaveGame>(UGameplayStatics::LoadGameFromSlot(UFutSaveGame::SlotName(), 0));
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
void AFutHUD::DrawHUD()
{
    Super::DrawHUD();
    if (!Game.IsValid())
        for (TActorIterator<AFutMatch> It(GetWorld()); It; ++It) { Game = *It; break; }
    if (Game.IsValid())
    {
        if (Game->Snapshot.bFinished && !bRecorded) RecordResult(*Game);
        bRecorded = Game->Snapshot.bFinished;
    }
    if (!Canvas || UGameplayStatics::IsGamePaused(this)) return;
    if (!Game.IsValid() || Game->Snapshot.GoalPause > 0) return;
    const float Time = GetWorld()->GetTimeSeconds();
    for (const auto& Athlete : Game->Athletes)
    {
        if (!IsValid(Athlete) || Athlete->bEliminated) continue;
        const FVector Velocity = Athlete->RunVelocity * FVector(1, 1, 0);
        const float Speed = Velocity.Size();
        // Faint at a steady sprint, strongest during the push-off surge.
        const float Strength = FMath::SmoothStep(AFutCharacter::RunSpeed + 60.f, AFutCharacter::SprintSpeed * 1.15f, Speed);
        if (Strength < .02f) continue;
        const FVector Back = -Velocity / Speed;
        const FVector Side(-Back.Y, Back.X, 0);
        const FVector Ground = Athlete->GetActorLocation() - FVector(0, 0, 92);
        const float Seed = float(Athlete->GetUniqueID() % 97);
        for (int32 Line = 0; Line < StreakCount; ++Line)
        {
            // Fixed pseudo-random lane per streak, each sliding back and fading out.
            const float Lane = FMath::Frac(FMath::Sin((Line + 1) * 12.9898f + Seed) * 43758.55f);
            const float Lift = FMath::Frac(FMath::Sin((Line + 1) * 78.233f + Seed) * 12345.67f);
            const float Phase = FMath::Frac(Time * 2.8f + Line * .618f + Seed * .1f);
            const float Fade = FMath::Sin(UE_PI * Phase) * Strength;
            if (Fade < .03f) continue;
            // Alternate sides and keep clear of the body, so the streaks frame the runner.
            const float Offset = (Line % 2 ? 1.f : -1.f) * FMath::Lerp(18.f, StreakSpread, Lane);
            const FVector Start = Ground + Side * Offset
                + FVector(0, 0, FMath::Lerp(StreakMinHeight, StreakMaxHeight, Lift)) + Back * (FMath::Lerp(-20.f, 15.f, Lane) + 80.f * Phase);
            const FVector End = Start + Back * (StreakLength * (.5f + .5f * Strength));
            const FVector A = Project(Start, false), B = Project(End, false);
            if (A.Z <= 0 || B.Z <= 0) continue;
            FLinearColor Tint = StreakColor;
            Tint.A *= Fade;
            DrawLine(A.X, A.Y, B.X, B.Y, Tint, StreakThickness);
        }
    }
}
void AFutHUD::RecordResult(const AFutMatch& Finished)
{
    auto* S = GetGameInstance()->GetSubsystem<UFutSessionSubsystem>();
    auto& Career = S->Career;
    Career.BestTimes.SetNum(int32(EFutChallenge::Count));
    if (const auto* Drill = Finished.Challenge.Get())
    {
        float& Best = Career.BestTimes[int32(Drill->Kind)];
        if (Drill->IsComplete() && (Best <= 0.f || Drill->Elapsed < Best)) Best = Drill->Elapsed;
        Save();
        return;
    }
    // Practice does not count; a duel on one keyboard counts for the first player.
    if (Finished.Rules.Mode == EFutMode::Training || !Finished.Athletes.IsValidIndex(S->LocalSeat)) return;
    const auto* Mine = Finished.Athletes[S->LocalSeat].Get();
    if (!IsValid(Mine)) return;
    const auto& Score = Finished.Snapshot;
    int32 Alive[2] = {};
    for (const auto& A : Finished.Athletes)
        if (IsValid(A) && !A->bEliminated) ++Alive[A->Profile.Team];
    const int32 Winner = Finished.Rules.bKnockout ? (Alive[0] > 0 ? 0 : 1) : Score.Blue == Score.Coral ? -1 : (Score.Blue > Score.Coral ? 0 : 1);
    ++Career.Matches;
    Career.Wins += Mine->Profile.Team == Winner;
    Career.Goals += Mine->Goals;
    Career.Shots += Mine->Shots;
    Career.Saves += Mine->Saves;
    Career.Mvps += Score.Mvp == S->LocalSeat;
    Save();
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

