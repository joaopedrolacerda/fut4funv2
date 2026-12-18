// Menu pages: what each page shows (Refresh) and what each button does (Execute).
#include "UI/FutMenuWidget.h"
#include "UI/FutHUD.h"
#include "UI/FutMenuStyle.h"
#include "UI/FutKeyNames.h"
#include "Engine/GameInstance.h"
#include "FutSessionSubsystem.h"
#include "FutUpdateSubsystem.h"
#include "FutPlayerController.h"
#include "Gameplay/FutMatch.h"
#include "Gameplay/FutChallenge.h"
#include "Systems/FutAudioSubsystem.h"
#include "Animation/WidgetAnimation.h"
#include "Components/Border.h"
#include "Components/EditableTextBox.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "HAL/PlatformApplicationMisc.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"

FString UFutMenuWidget::ModeName(const FFutMatchSettings& Rules)
{
    if (Rules.bKnockout) return TEXT("Mata-mata");
    if (Rules.TimeLimit > 0) return FString::Printf(TEXT("Por tempo  •  %d min"), Rules.TimeLimit / 60);
    if (Rules.GoalLimit == 1) return TEXT("Gol de ouro");
    if (Rules.GoalLimit == 3) return TEXT("Rápida  •  3 gols");
    return TEXT("Clássico  •  5 gols");
}

void UFutMenuWidget::NextMode(FFutMatchSettings& Rules)
{
    // Clássico 5 → Rápida 3 → Gol de ouro → Mata-mata → 3 min → 5 min → Clássico 5.
    if (Rules.TimeLimit >= 300) { Rules.TimeLimit = 0; Rules.GoalLimit = 5; }
    else if (Rules.TimeLimit > 0) Rules.TimeLimit = 300;
    else if (Rules.bKnockout) { Rules.bKnockout = false; Rules.GoalLimit = 0; Rules.TimeLimit = 180; }
    else if (Rules.GoalLimit == 1) Rules.bKnockout = true;
    else Rules.GoalLimit = Rules.GoalLimit == 5 || Rules.GoalLimit <= 0 ? 3 : 1;
}

void UFutMenuWidget::Refresh()
{
    using namespace FutUI;
    auto* S = Session.Get();
    auto& Rules = S->Settings;
    const bool bHost = Rules.Mode == EFutMode::Host;
    if (S->bPlaying) Page = EFutMenuPage::Pause;
    else if (bHost || Rules.Mode == EFutMode::Client) Page = EFutMenuPage::Lobby;
    else if (Page == EFutMenuPage::Lobby || Page == EFutMenuPage::Pause) Page = EFutMenuPage::Main;
    if (Field) Field->OnTextChanged.RemoveAll(this);
    if (NumberField) NumberField->OnTextChanged.RemoveAll(this);
    MenuBody->ClearChildren();
    Buttons.Reset();
    Field = nullptr;
    InviteField = nullptr;
    NumberField = nullptr;
    VolumeSlider = nullptr;
    VolumeValue = nullptr;
    PendingFocus = nullptr;
    Transition = bShowPage ? 0.f : 1.f;
    if (EntryAnim && bShowPage) PlayAnimation(EntryAnim);
    bShowPage = false;
    if (BackdropFrame) BackdropFrame->SetHorizontalAlignment(Page == EFutMenuPage::Pause ? HAlign_Center : HAlign_Left);
    Brand();
    if (!S->LastError.IsEmpty()) Label(S->LastError,15,Warning);
    const FString Mode = ModeName(Rules);
    const TCHAR* KnockoutRule = TEXT("Cada gol elimina um adversário. Vence a equipe que ficar em campo.");
    const TCHAR* TimeRule = TEXT("Vence quem tiver mais gols no fim do tempo. Empate vai para o gol de ouro.");
    const FString Arena = Rules.bNeon ? TEXT("Noite neon") : TEXT("Clássico");
    const FString Bump = Rules.BumpMode == EFutBumpMode::All ? TEXT("Todos") : Rules.BumpMode == EFutBumpMode::Opponents ? TEXT("Adversários") : TEXT("Sem queda");
    switch (Page)
    {
    case EFutMenuPage::Main:
        Label(TEXT("JOGAR"),13,Muted);
        Button("Local",TEXT("1 × 1    /    Mesmo teclado"),true);
        Button("Training",TEXT("Treino livre"));
        Button("Challenges",TEXT("Desafios    /    3 treinos"));
        Button("Mode",TEXT("Partida    /    ")+Mode);
        if (Rules.bKnockout) Label(KnockoutRule,13,Light);
        else if (Rules.TimeLimit > 0) Label(TimeRule,13,Light);
        Label(TEXT("REDE LOCAL"),13,Muted);
#if FUT_WEB
        Label(TEXT("Salas online ainda não funcionam no navegador. Use a versão para Windows."),13,Light);
#else
        Button("Create",TEXT("Criar sala    /    Até 8 jogadores"));
        Button("Join",TEXT("Entrar com convite"));
#endif
        Label(TEXT("MEU JOGO"),13,Muted);
        Button("Locker",TEXT("Vestiário    /    ")+(S->P1.bCustom ? S->P1.DisplayName.Left(12) : Athlete(S->P1.RosterIndex)));
        Button("Stats",FString::Printf(TEXT("Estatísticas    /    %d partidas"),S->Career.Matches));
        Button("Settings",TEXT("Configurações"));
#if FUT_WEB
        // In the browser there is nothing to update or quit to: offer the full game instead.
        Button("Release",TEXT("Versão para Windows    /    Com salas online"));
#else
        Button("Updates",TEXT("Atualizações"));
        Button("Quit",TEXT("Sair"));
#endif
        break;
    case EFutMenuPage::Locker:
    {
        const auto& Player = bSecond ? S->P2 : S->P1;
        if (bEditing)
        {
            PlayerEditor(Player);
            break;
        }
        Label(TEXT("Vestiário"),32,FLinearColor::White);
        Button("Switch",bSecond ? TEXT("Jogador 2   •   Coral") : TEXT("Jogador 1   •   Azul"));
        const int32 Index = Player.RosterIndex;
        FLinearColor Accent = Mint;
        if (Roster)
            if (const auto* Row = Roster->FindRow<FFutRosterRow>(FName(*FString::FromInt(Index)),TEXT("Locker"),false)) Accent = Row->Accent;
        if (Player.bCustom) Label(FString::Printf(TEXT("%02d    /    %s"),Player.ShirtNumber,*Player.DisplayName),24,Mint);
        else Label(FString::Printf(TEXT("%02d    /    %s"),Index+1,*Athlete(Index)),30,Accent);
        Button("Customize",Player.bCustom ? TEXT("Editar meu jogador") : TEXT("Criar meu jogador"));
        Button("Prev",TEXT("Anterior    /    ")+Athlete((Index+11)%12));
        Button("Next",TEXT("Próximo    /    ")+Athlete((Index+1)%12));
        Button("Confirm",TEXT("Confirmar escalação"),true);
        break;
    }
    case EFutMenuPage::Settings:
    {
        Label(TEXT("Configurações"),32,FLinearColor::White);
        VolumeBar();
        Button("Controls",TEXT("Controles    /    Teclado e mouse"));
        Button("Crowd",S->bCrowd ? TEXT("Torcida    /    Ligada") : TEXT("Torcida    /    Desligada"));
        Button("Cursor",S->bLockCursor ? TEXT("Cursor    /    Preso") : TEXT("Cursor    /    Livre"));
        Button("Arena",TEXT("Campo    /    ")+Arena);
        Button("Bump",TEXT("Contato    /    ")+Bump);
        const auto& K = S->Keys;
        auto Key = [&](bool bTwo, EFutAction A) { return FutKeys::Name(K.Get(bTwo, A)); };
        Label(FString::Printf(TEXT("P1    %s %s %s %s para mover, %s para correr, %s para saltar, %s dá carrinho. Segure %s e solte para chutar. %s eleva a bola."),
            *Key(false,EFutAction::Up),*Key(false,EFutAction::Left),*Key(false,EFutAction::Down),*Key(false,EFutAction::Right),
            *Key(false,EFutAction::Sprint),*Key(false,EFutAction::Jump),*Key(false,EFutAction::Slide),*Key(false,EFutAction::Shoot),*Key(false,EFutAction::Lob)),13,Light);
        Label(FString::Printf(TEXT("P2    %s %s %s %s para mover, %s para chutar, %s corre, %s salta, %s dá carrinho, %s eleva."),
            *Key(true,EFutAction::Up),*Key(true,EFutAction::Left),*Key(true,EFutAction::Down),*Key(true,EFutAction::Right),
            *Key(true,EFutAction::Shoot),*Key(true,EFutAction::Sprint),*Key(true,EFutAction::Jump),*Key(true,EFutAction::Slide),*Key(true,EFutAction::Lob)),13,Light);
        break;
    }
    case EFutMenuPage::Controls: BuildControls(); break;
    case EFutMenuPage::Challenges: BuildChallenges(); break;
    case EFutMenuPage::Stats: BuildStats(); break;
    case EFutMenuPage::Updates:
        Label(TEXT("Atualizações"),32,FLinearColor::White);
        Label(GetGameInstance()->GetSubsystem<UFutUpdateSubsystem>()->Status,16,Light);
        Button("Check",TEXT("Verificar versão"),true);
        Button("Release",TEXT("Abrir página de versões"));
        break;
    case EFutMenuPage::Create:
    case EFutMenuPage::Join:
        Label(Page == EFutMenuPage::Create ? TEXT("Criar sala") : TEXT("Entrar na sala"),32,FLinearColor::White);
        Label(Page == EFutMenuPage::Create ? TEXT("Jogue com até 8 pessoas pela internet. O convite é criado pela Cloudflare.") : TEXT("Cole o convite que o anfitrião copiou na sala."),15,Light);
        Label(TEXT("NOME DO JOGADOR"),12,Muted);
        Input(TEXT("Seu nome"),S->P1.DisplayName);
        if (Page == EFutMenuPage::Create) Button("Host",TEXT("Abrir sala"),true);
        else
        {
            auto* NameField = Field.Get();
            Label(TEXT("CONVITE"),12,Muted);
            Input(TEXT("algo.trycloudflare.com#código  (vazio = colar)"),TEXT(""));
            InviteField = Field;
            Field = NameField;
            Button("Connect",TEXT("Entrar na sala"),true);
        }
        break;
    case EFutMenuPage::Lobby:
        Label(FString::Printf(TEXT("Sala    /    %d de 8"),S->Players.Num()),28,FLinearColor::White);
        if (S->Players.IsEmpty())
        {
            Label(S->TunnelStatus.IsEmpty() ? FString(TEXT("Conectando…")) : S->TunnelStatus,16,Light);
            Button("Leave",TEXT("Cancelar"));
            break;
        }
        for (const auto& P : S->Players)
            Label(FString::Printf(TEXT("%s    •    %s    /    %s"), P.Team ? TEXT("Coral") : TEXT("Azul"), *P.DisplayName, *(P.bCustom ? FString::Printf(TEXT("#%02d"),P.ShirtNumber) : Athlete(P.RosterIndex))),15,P.Team ? FLinearColor(1,.4f,.34f) : FLinearColor(.3f,.7f,1));
        if (bHost && !S->TunnelStatus.IsEmpty())
            Label(S->TunnelStatus,14,S->Invite.IsEmpty() ? Light : S->Invite == S->LanInvite ? FLinearColor(1,.6f,.25f) : FutUI::Mint);
        if (!bHost)
            if (const auto* State = GetOwningPlayer() ? GetOwningPlayer()->PlayerState.Get() : nullptr)
                Label(FString::Printf(TEXT("Sua conexão    /    %d ms"),FMath::RoundToInt(State->GetPingInMilliseconds())),13,Muted);
        Button("Copy",S->Invite.IsEmpty() ? TEXT("Copiar convite    /    aguarde…") : TEXT("Copiar convite"));
        Button("Team",TEXT("Trocar equipe"));
        Button("Visual",TEXT("Trocar atleta    /    ")+(S->P1.bCustom ? FString(TEXT("Personalizado")) : Athlete(S->P1.RosterIndex)));
        if (bHost)
        {
            Button("Mode",TEXT("Partida    /    ")+Mode);
            Button("Arena",TEXT("Campo    /    ")+Arena);
            Button("Bump",TEXT("Contato    /    ")+Bump);
            Button("Start",TEXT("Começar partida"),true);
        }
        else Label(Mode+TEXT("  •  ")+Arena+TEXT("  •  ")+Bump,15,Light);
        if (Rules.bKnockout) Label(KnockoutRule,13,Light);
        else if (Rules.TimeLimit > 0) Label(TimeRule,13,Light);
        Button("Leave",TEXT("Sair da sala"));
        break;
    case EFutMenuPage::Pause:
        Label(TEXT("Pausa"),32,FLinearColor::White);
        Button("Resume",TEXT("Continuar"),true);
        if (GetWorld()->GetNetMode() == NM_Standalone)
            Button("Restart",Rules.Mode == EFutMode::Challenge ? TEXT("Recomeçar desafio") : Rules.Mode == EFutMode::Training ? TEXT("Recomeçar treino") : TEXT("Recomeçar partida"));
        Button("Leave",TEXT("Voltar ao menu"));
        break;
    default: break;
    }
    if (Page != EFutMenuPage::Main && Page != EFutMenuPage::Lobby && Page != EFutMenuPage::Pause)
        Button("Back",bEditing ? TEXT("Cancelar alterações") : TEXT("Voltar"));
    TArray<UWidget*> NavigationOrder;
    if (Field) NavigationOrder.Add(Field);
    if (NumberField) NavigationOrder.Add(NumberField);
    if (InviteField) NavigationOrder.Add(InviteField);
    if (VolumeSlider) NavigationOrder.Add(VolumeSlider);
    for (const auto& Item : Buttons) NavigationOrder.Add(Item);
    const int32 Count = NavigationOrder.Num();
    for (int32 I=0; I<Count; ++I)
    {
        NavigationOrder[I]->SetNavigationRuleExplicit(EUINavigation::Up, NavigationOrder[(I+Count-1)%Count]);
        NavigationOrder[I]->SetNavigationRuleExplicit(EUINavigation::Down, NavigationOrder[(I+1)%Count]);
    }
    RetainFocus = NAME_None;
}

void UFutMenuWidget::Execute(FName Action)
{
    auto* S = Session.Get();
    auto& Rules = S->Settings;
    S->LastError.Reset();
    const auto OldPage = Page;
    RetainFocus = Action;
    auto* HUD = Cast<AFutHUD>(GetOwningPlayer()->GetHUD());
    if (Action == "Local" || Action == "Training" || Action == "Start")
    {
        S->StartMatch(Action == "Local" ? EFutMode::Local : Action == "Training" ? EFutMode::Training : EFutMode::Host);
        return;
    }
    const FString ActionText = Action.ToString();
    if (ActionText.StartsWith(TEXT("Challenge_")))
    {
        S->StartChallenge(EFutChallenge(FMath::Clamp(FCString::Atoi(*ActionText.RightChop(10)), 0, int32(EFutChallenge::Count) - 1)));
        return;
    }
    if (ActionText.StartsWith(TEXT("Key_")))
    {
        CapturingAction = FCString::Atoi(*ActionText.RightChop(4));
        Refresh();
        return;
    }
    if (Action == "Quit") { UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit,false); return; }
    if (Action == "Leave") { S->Leave(); return; }
    if (Action == "Resume" || Action == "Restart")
    {
        if (Action == "Restart")
            for (TActorIterator<AFutMatch> It(GetWorld()); It; ++It) It->RestartIfFinished();
        UGameplayStatics::SetGamePaused(this,false);
        if (HUD) HUD->Refresh();
        return;
    }
    if (Action == "Back")
    {
        if (Page == EFutMenuPage::Locker)
        {
            if (bEditing)
            {
                (bSecond ? S->P2 : S->P1) = BeforeEditing;
                bEditing = false;
                bShowPage = true;
                RetainFocus = "Customize";
                Refresh();
                return;
            }
            S->P1 = SavedPlayers[0];
            S->P2 = SavedPlayers[1];
        }
        CapturingAction = INDEX_NONE;
        Page = Page == EFutMenuPage::Controls ? EFutMenuPage::Settings : EFutMenuPage::Main;
    }
    else if (Action == "Locker")
    {
        Page = EFutMenuPage::Locker;
        bSecond = false;
        SavedPlayers[0] = S->P1;
        SavedPlayers[1] = S->P2;
        bEditing = false;
    }
    else if (Action == "Customize")
    {
        auto& Player = bSecond ? S->P2 : S->P1;
        BeforeEditing = Player;
        bEditing = true;
        Player.bCustom = true;
        DraftName = Player.DisplayName;
        DraftNumber = FString::FromInt(Player.ShirtNumber);
        bShowPage = true;
    }
    else if (bEditing && (Action=="Skin" || Action=="Hair" || Action=="HairColor"))
    {
        ChangeAppearance(Action,1);
        return;
    }
    else if (Action == "SavePlayer" && bEditing)
    {
        const auto& Player = bSecond ? S->P2 : S->P1;
        if (Player.DisplayName.IsEmpty() || DraftName.TrimStartAndEnd().Len()>24)
        {
            S->Fail(TEXT("Digite um nome com 1 a 24 caracteres."));
            PendingFocus = Field;
            return;
        }
        if (DraftNumber != FString::FromInt(Player.ShirtNumber) && DraftNumber != FString::Printf(TEXT("%02d"),Player.ShirtNumber))
        {
            S->Fail(TEXT("Digite um número de camisa entre 1 e 99."));
            PendingFocus = NumberField;
            return;
        }
        // Persist only the current player. The other roster preview may still be canceled.
        if (!HUD || !HUD->SavePlayers(bSecond ? SavedPlayers[0] : Player,bSecond ? Player : SavedPlayers[1])) return;
        SavedPlayers[bSecond ? 1 : 0] = Player;
        bEditing = false;
        bShowPage = true;
        RetainFocus = "Customize";
    }
    else if (Action == "Switch") bSecond = !bSecond;
    else if (Action == "ControlsSeat") { bControlsSecond = !bControlsSecond; CapturingAction = INDEX_NONE; }
    else if (Action == "ResetKeys")
    {
        const FFutKeyBindings Defaults = FFutKeyBindings::Defaults();
        (bControlsSecond ? S->Keys.P2 : S->Keys.P1) = bControlsSecond ? Defaults.P2 : Defaults.P1;
        CapturingAction = INDEX_NONE;
        if (HUD) HUD->Save();
        if (auto* PC = Cast<AFutPlayerController>(GetOwningPlayer())) PC->ApplyBindings();
    }
    else if (Action == "Prev" || Action == "Next")
    {
        auto& Player = bSecond ? S->P2 : S->P1;
        Player.bCustom = false;
        Player.RosterIndex = (Player.RosterIndex + (Action == "Next" ? 1 : 11)) % 12;
    }
    else if (Action == "Confirm")
    {
        if (!HUD || !HUD->SavePlayers(S->P1,S->P2)) return;
        Page = EFutMenuPage::Main;
    }
    else if (Action == "Settings") Page = EFutMenuPage::Settings;
    else if (Action == "Controls") { Page = EFutMenuPage::Controls; bControlsSecond = false; CapturingAction = INDEX_NONE; }
    else if (Action == "Challenges") Page = EFutMenuPage::Challenges;
    else if (Action == "Stats") Page = EFutMenuPage::Stats;
    else if (Action == "Updates") Page = EFutMenuPage::Updates;
    else if (Action == "Check") GetGameInstance()->GetSubsystem<UFutUpdateSubsystem>()->Check();
    else if (Action == "Release") GetGameInstance()->GetSubsystem<UFutUpdateSubsystem>()->OpenRelease();
    else if (Action == "Create") Page = EFutMenuPage::Create;
    else if (Action == "Join") Page = EFutMenuPage::Join;
    else if (Action == "Copy")
    {
        if (!S->Invite.IsEmpty()) FPlatformApplicationMisc::ClipboardCopy(*S->Invite);
        Refresh();
        Label(S->Invite.IsEmpty() ? TEXT("O convite online ainda está sendo criado.") : TEXT("Convite copiado"),14,S->Invite.IsEmpty() ? FutUI::Light : FutUI::Mint);
        return;
    }
    else if (Action == "Host" || Action == "Connect")
    {
        if (Field) S->P1.DisplayName = Field->GetText().ToString().TrimStartAndEnd().Left(24);
        if (S->P1.DisplayName.IsEmpty()) S->P1.DisplayName = TEXT("Jogador");
        if (HUD) HUD->Save();
        if (Action == "Host") S->Host();
        else
        {
            FString Invite;
            if (InviteField) Invite = InviteField->GetText().ToString();
            if (Invite.IsEmpty()) FPlatformApplicationMisc::ClipboardPaste(Invite);
            S->Join(Invite.TrimStartAndEnd());
        }
    }
    else
    {
        if (Action == "Mode") NextMode(Rules);
        if (Action == "Cursor") S->bLockCursor = !S->bLockCursor;
        if (Action == "Crowd") S->bCrowd = !S->bCrowd;
        if (Action == "Arena") Rules.bNeon = !Rules.bNeon;
        if (Action == "Bump") Rules.BumpMode = static_cast<EFutBumpMode>((int32(Rules.BumpMode)+1)%3);
        if (Action == "Team" && S->Players.IsValidIndex(S->LocalSeat)) S->P1.Team = 1 - S->Players[S->LocalSeat].Team;
        if (Action == "Visual")
        {
            S->P1.bCustom = false;
            S->P1.RosterIndex = (S->P1.RosterIndex+1)%12;
        }
        if (HUD) HUD->Save();
        if (Page == EFutMenuPage::Lobby) S->UpdateProfile();
    }
    if (OldPage != Page)
    {
        bShowPage = true;
        if (OldPage == EFutMenuPage::Main) ReturnFocus = Action;
        RetainFocus = Page == EFutMenuPage::Main ? ReturnFocus : OldPage == EFutMenuPage::Controls ? FName("Controls") : NAME_None;
    }
    Refresh();
}
