// Menu pages for controls (key rebinding), training drills and career statistics.
#include "UI/FutMenuWidget.h"
#include "UI/FutHUD.h"
#include "UI/FutMenuStyle.h"
#include "UI/FutKeyNames.h"
#include "FutSessionSubsystem.h"
#include "FutPlayerController.h"
#include "Gameplay/FutChallenge.h"
#include "Systems/FutAudioSubsystem.h"
#include "GameFramework/PlayerController.h"

void UFutMenuWidget::BuildControls()
{
    using namespace FutUI;
    const auto& Keys = Session->Keys;
    Label(TEXT("Controles"),32,FLinearColor::White);
    Button("ControlsSeat",bControlsSecond ? TEXT("Jogador 2   •   Coral") : TEXT("Jogador 1   •   Azul"));
    if (CapturingAction != INDEX_NONE)
        Label(FString::Printf(TEXT("Pressione a nova tecla para \"%s\". Esc cancela."),FutKeys::ActionName(EFutAction(CapturingAction))),14,Mint);
    else Label(TEXT("Escolha uma ação e pressione a nova tecla ou botão do mouse."),13,Light);
    for (int32 I = 0; I < int32(EFutAction::Count); ++I)
    {
        const EFutAction Action = EFutAction(I);
        // The camera belongs to the first seat; the second shares the screen.
        if (bControlsSecond && Action == EFutAction::Camera) continue;
        const FString Value = CapturingAction == I ? FString(TEXT("…")) : FutKeys::Name(Keys.Get(bControlsSecond, Action));
        Button(FName(*FString::Printf(TEXT("Key_%d"),I)),FString(FutKeys::ActionName(Action)) + TEXT("    /    ") + Value);
    }
    Label(TEXT("O controle (gamepad) usa botões fixos. Esc, F1, F2, M e R ficam reservados."),12,Muted);
    Button("ResetKeys",TEXT("Restaurar padrão"));
    if (CapturingAction != INDEX_NONE) RetainFocus = FName(*FString::Printf(TEXT("Key_%d"),CapturingAction));
}

bool UFutMenuWidget::CaptureKey(const FKey& Key)
{
    if (CapturingAction == INDEX_NONE) return false;
    auto* S = Session.Get();
    const int32 Action = CapturingAction;
    if (Key == EKeys::Escape || Key == EKeys::Gamepad_FaceButton_Right)
    {
        CapturingAction = INDEX_NONE;
        Refresh();
        return true;
    }
    if (Key.IsGamepadKey() || Key.IsAxis1D() || Key.IsAxis2D() || Key == EKeys::MouseWheelAxis
        || Key == EKeys::MouseScrollUp || Key == EKeys::MouseScrollDown)
    {
        S->Fail(TEXT("Use uma tecla ou um botão do mouse."));
        Refresh();
        return true;
    }
    if (FutKeys::IsReserved(Key))
    {
        S->Fail(FString::Printf(TEXT("%s é reservada pelo jogo."),*FutKeys::Name(Key)));
        Refresh();
        return true;
    }
    auto& Mine = bControlsSecond ? S->Keys.P2 : S->Keys.P1;
    const auto& Theirs = bControlsSecond ? S->Keys.P1 : S->Keys.P2;
    if (Theirs.Contains(Key))
    {
        S->Fail(FString::Printf(TEXT("%s já é usada pelo Jogador %d."),*FutKeys::Name(Key),bControlsSecond ? 1 : 2));
        Refresh();
        return true;
    }
    // Taking a key from another of my own actions swaps the two.
    const int32 Other = Mine.IndexOfByKey(Key);
    if (Other != INDEX_NONE && Other != Action) Mine[Other] = Mine[Action];
    Mine[Action] = Key;
    CapturingAction = INDEX_NONE;
    S->LastError.Reset();
    if (auto* HUD = Cast<AFutHUD>(GetOwningPlayer()->GetHUD())) HUD->Save();
    if (auto* PC = Cast<AFutPlayerController>(GetOwningPlayer())) PC->ApplyBindings();
    Audio->PlayUI(true, ClickSound);
    RetainFocus = FName(*FString::Printf(TEXT("Key_%d"),Action));
    Refresh();
    return true;
}

void UFutMenuWidget::BuildChallenges()
{
    using namespace FutUI;
    const auto& Best = Session->Career.BestTimes;
    Label(TEXT("Desafios"),32,FLinearColor::White);
    Label(TEXT("Treinos contra o relógio. O tempo começa no primeiro toque na bola."),14,Light);
    for (int32 I = 0; I < int32(EFutChallenge::Count); ++I)
    {
        const EFutChallenge Kind = EFutChallenge(I);
        const float Record = Best.IsValidIndex(I) ? Best[I] : 0.f;
        Button(FName(*FString::Printf(TEXT("Challenge_%d"),I)),AFutChallenge::Title(Kind) + TEXT("    /    ")
            + (Record > 0.f ? TEXT("Recorde ") + FutKeys::Clock(Record,true) : FString(TEXT("Sem recorde"))), I == 0);
        Label(AFutChallenge::Description(Kind),12,Muted);
    }
}

void UFutMenuWidget::BuildStats()
{
    using namespace FutUI;
    const auto& C = Session->Career;
    Label(TEXT("Estatísticas"),32,FLinearColor::White);
    if (C.Matches == 0) Label(TEXT("Jogue uma partida para começar sua carreira."),15,Light);
    const int32 Percent = C.Matches > 0 ? FMath::RoundToInt(100.f * C.Wins / C.Matches) : 0;
    Label(FString::Printf(TEXT("Partidas    %d"),C.Matches),18,FLinearColor::White);
    Label(FString::Printf(TEXT("Vitórias    %d    •    %d%%"),C.Wins,Percent),18,FLinearColor::White);
    Label(FString::Printf(TEXT("Gols    %d    •    %.1f por partida"),C.Goals,C.Matches > 0 ? float(C.Goals) / C.Matches : 0.f),18,FLinearColor::White);
    Label(FString::Printf(TEXT("Chutes    %d        Defesas    %d"),C.Shots,C.Saves),18,FLinearColor::White);
    Label(FString::Printf(TEXT("Melhor da partida    %d"),C.Mvps),18,Mint);
    Label(TEXT("RECORDES DOS DESAFIOS"),13,Muted);
    for (int32 I = 0; I < int32(EFutChallenge::Count); ++I)
    {
        const float Record = C.BestTimes.IsValidIndex(I) ? C.BestTimes[I] : 0.f;
        Label(AFutChallenge::Title(EFutChallenge(I)) + TEXT("    ") + (Record > 0.f ? FutKeys::Clock(Record,true) : FString(TEXT("—"))),15,Light);
    }
    Label(TEXT("Contam as partidas 1 × 1 e as salas online, sempre pelo Jogador 1 deste computador."),12,Muted);
}
