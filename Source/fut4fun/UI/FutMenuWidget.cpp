#include "UI/FutMenuWidget.h"
#include "UI/FutHUD.h"
#include "UI/FutMenuStyle.h"
#include "Engine/GameInstance.h"
#include "FutSessionSubsystem.h"
#include "FutUpdateSubsystem.h"
#include "Systems/FutAudioSubsystem.h"
#include "Animation/WidgetAnimation.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/BackgroundBlur.h"
#include "Components/Border.h"
#include "Components/ButtonSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/EditableTextBox.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformApplicationMisc.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Styling/CoreStyle.h"


void UFutMenuButton::SelectAction()
{
    if (Menu) Menu->SelectAction(Action);
}
void UFutMenuWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();
    Session = GetGameInstance()->GetSubsystem<UFutSessionSubsystem>();
    Audio = GetGameInstance()->GetSubsystem<UFutAudioSubsystem>();
    Roster = Cast<UDataTable>(StaticLoadObject(UDataTable::StaticClass(), nullptr, TEXT("/Game/Fut4Fun/Data/DT_Roster.DT_Roster"), nullptr, LOAD_NoWarn | LOAD_Quiet));
    if (MenuBody && Blur) return;
    BackdropFrame = WidgetTree->ConstructWidget<UBorder>();
    WidgetTree->RootWidget = BackdropFrame;
    BackdropFrame->SetBrushColor(FLinearColor::Transparent);
    BackdropFrame->SetHorizontalAlignment(HAlign_Left);
    BackdropFrame->SetVerticalAlignment(VAlign_Center);
    BackdropFrame->SetPadding(FMargin(54,28));
    PanelSize = WidgetTree->ConstructWidget<USizeBox>();
    PanelSize->SetWidthOverride(500.f);
    BackdropFrame->AddChild(PanelSize);
    Blur = WidgetTree->ConstructWidget<UBackgroundBlur>();
    PanelSize->AddChild(Blur);
    Blur->SetBlurStrength(9.f);
    Blur->SetCornerRadius(FVector4(24,24,24,24));
    auto* Panel = WidgetTree->ConstructWidget<UBorder>();
    Panel->SetBrush(FSlateRoundedBoxBrush(FutUI::Ink,24.f,FLinearColor(.36f,.55f,.73f,.34f),1.f));
    Panel->SetPadding(FMargin(30,24));
    Panel->SetVerticalAlignment(VAlign_Center);
    Blur->AddChild(Panel);
    Scroll = WidgetTree->ConstructWidget<UScrollBox>();
    Scroll->SetAnimateWheelScrolling(true);
    Scroll->SetScrollbarThickness(FVector2D(4,4));
    Panel->AddChild(Scroll);
    MenuBody = WidgetTree->ConstructWidget<UVerticalBox>();
    Scroll->AddChild(MenuBody);
}
void UFutMenuWidget::Brand()
{
    auto* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
    MenuBody->AddChildToVerticalBox(Row)->SetPadding(FMargin(4,0,4,10));
    for (int32 I=0; I<3; ++I)
    {
        auto* Part = WidgetTree->ConstructWidget<UTextBlock>();
        Part->SetText(FText::FromString(I==0 ? TEXT("FUT") : I==1 ? TEXT("4") : TEXT("FUN")));
        FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle("BoldItalic",Page==EFutMenuPage::Main ? 42 : 21);
        Font.LetterSpacing = -36;
        Part->SetFont(Font);
        Part->SetColorAndOpacity(I==1 ? FutUI::Mint : FLinearColor::White);
        Row->AddChildToHorizontalBox(Part);
    }
}
void UFutMenuWidget::Label(const FString& String, int32 Size, FLinearColor Tint)
{
    auto* Text = WidgetTree->ConstructWidget<UTextBlock>();
    Text->SetFont(FCoreStyle::GetDefaultFontStyle(Size >= 20 ? "Bold" : "Regular", Size));
    Text->SetText(FText::FromString(String));
    Text->SetColorAndOpacity(Tint);
    Text->SetAutoWrapText(true);
    MenuBody->AddChildToVerticalBox(Text)->SetPadding(FMargin(4,4,4,10));
}
void UFutMenuWidget::Button(FName Id, const FString& Caption, bool bPrimary)
{
    auto* Item = WidgetTree->ConstructWidget<UFutMenuButton>();
    Item->Menu = this;
    Item->Action = Id;
    Item->bPrimaryAction = bPrimary;
    Item->OnClicked.AddDynamic(Item, &UFutMenuButton::SelectAction);
    FButtonStyle Style = Item->GetStyle();
    const bool bSecondary = Id=="Quit" || Id=="Leave" || Id=="Back";
    Style.SetNormal(FSlateRoundedBoxBrush(bPrimary ? FutUI::Mint : bSecondary ? FLinearColor::Transparent : FLinearColor(.024f,.043f,.078f,.90f),11.f));
    Style.SetHovered(FSlateRoundedBoxBrush(bPrimary ? FLinearColor(.67f,1.f,.76f) : FLinearColor(.044f,.098f,.15f),11.f,FutUI::Mint,1.5f));
    Style.SetPressed(FSlateRoundedBoxBrush(bPrimary ? FutUI::Mint : FLinearColor(.034f,.075f,.12f),11.f));
    const float Pad = bPrimary ? 14.f : 10.f;
    Style.SetNormalPadding(FMargin(17,Pad));
    Style.SetPressedPadding(FMargin(17,Pad+1,17,Pad-1));
    Item->SetStyle(Style);
    auto* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
    CastChecked<UButtonSlot>(Item->AddChild(Row))->SetHorizontalAlignment(HAlign_Fill);
    FString NameText = Caption, ValueText;
    if (Caption.Contains(TEXT("    /    "))) Caption.Split(TEXT("    /    "),&NameText,&ValueText);
    auto* Text = WidgetTree->ConstructWidget<UTextBlock>();
    Text->SetText(FText::FromString(NameText));
    Text->SetColorAndOpacity(bPrimary ? FutUI::Ink : bSecondary ? FutUI::Light : FLinearColor::White);
    Text->SetFont(FCoreStyle::GetDefaultFontStyle("Bold",bPrimary ? 18 : 15));
    auto* MainSlot = Row->AddChildToHorizontalBox(Text);
    MainSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    MainSlot->SetVerticalAlignment(VAlign_Center);
    if (!ValueText.IsEmpty() || bPrimary)
    {
        auto* Value = WidgetTree->ConstructWidget<UTextBlock>();
        Value->SetText(FText::FromString(ValueText.IsEmpty() ? FString(TEXT("›")) : ValueText));
        Value->SetFont(FCoreStyle::GetDefaultFontStyle("Bold",bPrimary ? 16 : 13));
        Value->SetColorAndOpacity(bPrimary ? FutUI::Ink : FutUI::Mint);
        Row->AddChildToHorizontalBox(Value)->SetVerticalAlignment(VAlign_Center);
    }
    MenuBody->AddChildToVerticalBox(Item)->SetPadding(FMargin(4));
    Buttons.Add(Item);
    if (!PendingFocus || RetainFocus == Id) PendingFocus = Item;
}
void UFutMenuWidget::VolumeBar()
{
    // A card matching the menu buttons: caption and percentage over a draggable bar.
    auto* Card = WidgetTree->ConstructWidget<UBorder>();
    Card->SetBrush(FSlateRoundedBoxBrush(FLinearColor(.024f,.043f,.078f,.90f),11.f));
    Card->SetPadding(FMargin(17,10,17,12));
    auto* Column = WidgetTree->ConstructWidget<UVerticalBox>();
    Card->AddChild(Column);
    auto* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
    Column->AddChildToVerticalBox(Row);
    auto* Caption = WidgetTree->ConstructWidget<UTextBlock>();
    Caption->SetText(FText::FromString(TEXT("Volume")));
    Caption->SetFont(FCoreStyle::GetDefaultFontStyle("Bold",15));
    Caption->SetColorAndOpacity(FLinearColor::White);
    auto* CaptionSlot = Row->AddChildToHorizontalBox(Caption);
    CaptionSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    CaptionSlot->SetVerticalAlignment(VAlign_Center);
    VolumeValue = WidgetTree->ConstructWidget<UTextBlock>();
    VolumeValue->SetFont(FCoreStyle::GetDefaultFontStyle("Bold",13));
    VolumeValue->SetColorAndOpacity(FutUI::Mint);
    Row->AddChildToHorizontalBox(VolumeValue)->SetVerticalAlignment(VAlign_Center);

    VolumeSlider = WidgetTree->ConstructWidget<USlider>();
    VolumeSlider->SetMinValue(0.f);
    VolumeSlider->SetMaxValue(1.f);
    VolumeSlider->SetStepSize(.05f);
    VolumeSlider->SetValue(Session->Volume);
    VolumeSlider->SetSliderBarColor(FLinearColor(.16f,.24f,.34f));
    VolumeSlider->SetSliderHandleColor(FutUI::Mint);
    VolumeSlider->SetIndentHandle(false);
    FSliderStyle Look = VolumeSlider->GetWidgetStyle();
    Look.SetBarThickness(6.f);
    Look.SetNormalThumbImage(FSlateRoundedBoxBrush(FutUI::Mint,9.f,FVector2f(18.f,18.f)));
    Look.SetHoveredThumbImage(FSlateRoundedBoxBrush(FLinearColor(.67f,1.f,.76f),9.f,FVector2f(20.f,20.f)));
    VolumeSlider->SetWidgetStyle(Look);
    VolumeSlider->OnValueChanged.AddDynamic(this,&ThisClass::ChangeVolume);
    VolumeSlider->OnMouseCaptureEnd.AddDynamic(this,&ThisClass::CommitVolume);
    VolumeSlider->OnControllerCaptureEnd.AddDynamic(this,&ThisClass::CommitVolume);
    Column->AddChildToVerticalBox(VolumeSlider)->SetPadding(FMargin(0,8,0,0));
    MenuBody->AddChildToVerticalBox(Card)->SetPadding(FMargin(4));
    VolumeValue->SetText(FText::FromString(FString::Printf(TEXT("%d%%"),FMath::RoundToInt(Session->Volume*100))));
    if (RetainFocus == "Volume") PendingFocus = VolumeSlider;
}
void UFutMenuWidget::ChangeVolume(float Value)
{
    Session->Volume = FMath::Clamp(Value,0.f,1.f);
    if (VolumeValue) VolumeValue->SetText(FText::FromString(FString::Printf(TEXT("%d%%"),FMath::RoundToInt(Session->Volume*100))));
    Audio->RefreshCrowd();
    // Keyboard and gamepad steps have no capture to end, so save each one.
    if (VolumeSlider && !VolumeSlider->IsHovered()) CommitVolume();
}
void UFutMenuWidget::CommitVolume()
{
    if (auto* HUD = Cast<AFutHUD>(GetOwningPlayer()->GetHUD())) HUD->Save();
    Audio->PlayUI(true, ClickSound);
}
void UFutMenuWidget::Input(const FString& Hint, const FString& Value)
{
    Field = WidgetTree->ConstructWidget<UEditableTextBox>();
    auto EditStyle = Field->GetWidgetStyle();
    EditStyle.SetPadding(FMargin(14,10));
    EditStyle.TextStyle.SetFont(FCoreStyle::GetDefaultFontStyle("Regular",16));
    Field->SetWidgetStyle(EditStyle);
    Field->SetHintText(FText::FromString(Hint));
    Field->SetText(FText::FromString(Value));
    MenuBody->AddChildToVerticalBox(Field)->SetPadding(FMargin(4,8));
    PendingFocus = Field;
}
FString UFutMenuWidget::Athlete(int32 Index) const
{
    static const TCHAR* Names[] = {TEXT("Davi"),TEXT("Theo"),TEXT("Luna"),TEXT("Bento"),TEXT("Yumi"),TEXT("Ravi"),TEXT("Mel"),TEXT("Nico"),TEXT("Lia"),TEXT("Caio"),TEXT("Sol"),TEXT("Ivo")};
    if (Roster)
        if (const auto* Row = Roster->FindRow<FFutRosterRow>(FName(*FString::FromInt(Index)),TEXT("UI"),false)) return Row->DisplayName;
    return Names[FMath::Clamp(Index,0,11)];
}
void UFutMenuWidget::UpdateName(const FText& Text)
{
    if (!bEditing) return;
    DraftName = Text.ToString();
    auto& Player = bSecond ? Session->P2 : Session->P1;
    Player.DisplayName = DraftName.TrimStartAndEnd().Left(24);
}
void UFutMenuWidget::UpdateNumber(const FText& Text)
{
    if (!bEditing) return;
    DraftNumber = Text.ToString().TrimStartAndEnd();
    if (DraftNumber.IsEmpty() || DraftNumber.Len() > 2) return;
    for (TCHAR Digit : DraftNumber)
        if (Digit < TEXT('0') || Digit > TEXT('9')) return;
    const int32 Number = FCString::Atoi(*DraftNumber);
    if (Number > 0) (bSecond ? Session->P2 : Session->P1).ShirtNumber = Number;
}
void UFutMenuWidget::PlayerEditor(const FFutPlayerProfile& Player)
{
    using namespace FutUI;
    static const TCHAR* Styles[] = {TEXT("Raspado"), TEXT("Curto"), TEXT("Cacheado"), TEXT("Moicano"), TEXT("Coque")};
    static const TCHAR* Colors[] = {TEXT("Preto"), TEXT("Castanho"), TEXT("Loiro"), TEXT("Ruivo"), TEXT("Grisalho")};
    Label(TEXT("Meu jogador"),28,FLinearColor::White);
    Label(bSecond ? TEXT("JOGADOR 2   /   CORAL") : TEXT("JOGADOR 1   /   AZUL"),13,Mint);
    Label(TEXT("Nome • até 24 caracteres"),13,Light);
    Input(TEXT("Nome do jogador"),DraftName);
    Field->SetSelectAllTextWhenFocused(true);
    Field->OnTextChanged.AddDynamic(this,&ThisClass::UpdateName);
    auto* NameField = Field.Get();
    Label(TEXT("Número da camisa • 1 a 99"),13,Light);
    Input(TEXT("Número"),DraftNumber);
    NumberField = Field;
    NumberField->SetSelectAllTextWhenFocused(true);
    NumberField->OnTextChanged.AddDynamic(this,&ThisClass::UpdateNumber);
    Field = NameField;
    PendingFocus = Field;
    Button("Skin",FString::Printf(TEXT("Tom de pele    /    %d de 6"),Player.SkinIndex+1));
    Button("Hair",FString(TEXT("Cabelo    /    "))+Styles[FMath::Clamp(Player.HairStyle,0,4)]);
    Button("HairColor",FString(TEXT("Cor do cabelo    /    "))+Colors[FMath::Clamp(Player.HairColor,0,4)]);
    Label(TEXT("Clique para avançar ou use as setas laterais."),12,Muted);
    Button("SavePlayer",TEXT("Salvar jogador"),true);
}
void UFutMenuWidget::ChangeAppearance(FName Action, int32 Direction)
{
    auto& Player = bSecond ? Session->P2 : Session->P1;
    if (Action=="Skin") Player.SkinIndex = (Player.SkinIndex+Direction+6)%6;
    if (Action=="Hair") Player.HairStyle = (Player.HairStyle+Direction+5)%5;
    if (Action=="HairColor") Player.HairColor = (Player.HairColor+Direction+5)%5;
    RetainFocus = Action;
    Refresh();
}
void UFutMenuWidget::SelectAction(FName Action)
{
    if (!PendingAction.IsNone()) return;
    Audio->PlayUI(true, ClickSound);
    if (SelectAnim) PlayAnimation(SelectAnim);
    bPageTransition = Action=="Back" || Action=="Locker" || Action=="Create" || Action=="Join"
        || Action=="Settings" || Action=="Updates" || Action=="Confirm" || Action=="Local" || Action=="Training"
        || Action=="Start" || Action=="Resume" || Action=="Leave" || Action=="Quit" || Action=="Customize" || Action=="SavePlayer"
        || Action=="Challenges" || Action=="Stats" || Action=="Controls" || Action=="Restart" || Action.ToString().StartsWith(TEXT("Challenge_"));
    if (bPageTransition && ExitAnim) PlayAnimation(ExitAnim);
    PendingAction = Action;
    Transition = 0.f;
}
FReply UFutMenuWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
    const FKey Key = Event.GetKey();
    if (CapturingAction != INDEX_NONE && PendingAction.IsNone() && CaptureKey(Key)) return FReply::Handled();
    if (Key == EKeys::Escape || Key == EKeys::Gamepad_FaceButton_Right)
    {
        if (Page != EFutMenuPage::Main)
            SelectAction(Page == EFutMenuPage::Pause ? "Resume" : Page == EFutMenuPage::Lobby ? "Leave" : "Back");
        return FReply::Handled();
    }
    if (bEditing && PendingAction.IsNone())
    {
        const bool bLeft = Key == EKeys::Left || Key == EKeys::Gamepad_DPad_Left || Key == EKeys::Gamepad_LeftStick_Left;
        const bool bRight = Key == EKeys::Right || Key == EKeys::Gamepad_DPad_Right || Key == EKeys::Gamepad_LeftStick_Right;
        if (bLeft || bRight)
        {
            for (const auto& Item : Buttons)
            {
                const FName Id = Item->Action;
                if (Item->HasUserFocus(GetOwningPlayer()) && (Id=="Skin" || Id=="Hair" || Id=="HairColor"))
                {
                    Audio->PlayUI(true,ClickSound);
                    ChangeAppearance(Id,bLeft ? -1 : 1);
                    return FReply::Handled();
                }
            }
        }
    }
    if (Key == EKeys::Enter && Field && Buttons.Num() && (Field->HasKeyboardFocus() || (InviteField && InviteField->HasKeyboardFocus()) || (NumberField && NumberField->HasKeyboardFocus())))
    {
        if (NumberField && Field->HasKeyboardFocus()) NumberField->SetUserFocus(GetOwningPlayer());
        else if (InviteField && Field->HasKeyboardFocus()) InviteField->SetUserFocus(GetOwningPlayer());
        else Buttons[0]->SetUserFocus(GetOwningPlayer());
        return FReply::Handled();
    }
    return Super::NativeOnPreviewKeyDown(Geometry,Event);
}
FReply UFutMenuWidget::NativeOnPreviewMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
    // While rebinding, a mouse button is the new key rather than a click on the menu.
    if (CapturingAction != INDEX_NONE && PendingAction.IsNone() && CaptureKey(Event.GetEffectingButton())) return FReply::Handled();
    return Super::NativeOnPreviewMouseButtonDown(Geometry, Event);
}
void UFutMenuWidget::NativeTick(const FGeometry& Geometry,float Delta)
{
    Super::NativeTick(Geometry,Delta);
    const FVector2D Viewport(Geometry.GetLocalSize());
    if (BackdropFrame && !LastViewport.Equals(Viewport,1.f))
    {
        LastViewport = Viewport;
        const float Margin = FMath::Clamp(float(Viewport.X)*.038f,14.f,90.f);
        BackdropFrame->SetPadding(FMargin(Margin,24.f));
        PanelSize->SetWidthOverride(FMath::Clamp(float(Viewport.X)*.31f,460.f,540.f));
        PanelSize->SetMaxDesiredHeight(FMath::Max(180.f,float(Viewport.Y)-48.f));
    }
    if (PendingFocus)
    {
        PendingFocus->SetUserFocus(GetOwningPlayer());
        if (Scroll) Scroll->ScrollWidgetIntoView(PendingFocus,false);
        PendingFocus = nullptr;
    }
    const bool bLeaving = !PendingAction.IsNone();
    Transition = bLeaving && !bPageTransition ? 1.f : FMath::Min(1.f,Transition+Delta/(bLeaving ? .105f : .20f));
    const float Alpha = bLeaving ? (bPageTransition ? 1.f-Transition*Transition : 1.f) : FMath::InterpEaseOut(0.f,1.f,Transition,3.f);
    MenuBody->SetRenderOpacity(Alpha);
    MenuBody->SetRenderTranslation(FVector2D(0, (1.f-Alpha)*(bLeaving ? -9.f : 14.f)));
    if (bLeaving && Transition >= 1.f)
    {
        const FName Command = PendingAction;
        PendingAction = NAME_None;
        MenuBody->SetRenderOpacity(1.f);
        MenuBody->SetRenderTranslation(FVector2D::ZeroVector);
        Execute(Command);
        return;
    }
    for (auto& Item : Buttons)
    {
        const bool bFocused = Item->HasUserFocus(GetOwningPlayer());
        const bool bActive = bFocused || Item->IsHovered();
        if (bActive != Item->bActive)
        {
            auto ButtonStyle = Item->GetStyle();
            const FLinearColor Fill = Item->bPrimaryAction ? FutUI::Mint : FLinearColor(.024f,.043f,.078f,.90f);
            ButtonStyle.SetNormal(FSlateRoundedBoxBrush(Fill,11.f,Item->bPrimaryAction ? FLinearColor::White : FutUI::Mint,bActive ? 2.f : 0.f));
            Item->SetStyle(ButtonStyle);
        }
        if (bActive && !Item->bActive)
        {
            if (Transition > .1f) Audio->PlayUI(false,HoverSound);
            if (HoverAnim) PlayAnimation(HoverAnim);
            if (bFocused && Scroll) Scroll->ScrollWidgetIntoView(Item);
        }
        Item->bActive = bActive;
        Item->Highlight = FMath::FInterpTo(Item->Highlight,bActive ? 1.f : 0.f,Delta,17.f);
        const float Scale = 1.f + Item->Highlight * .022f;
        Item->SetRenderScale(FVector2D(Scale,Scale));
        Item->SetRenderOpacity(.84f+.16f*Item->Highlight);
    }
}

