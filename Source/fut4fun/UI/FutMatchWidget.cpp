#include "UI/FutMatchWidget.h"
#include "Gameplay/FutMatch.h"
#include "Characters/FutCharacter.h"
#include "FutPlayerController.h"
#include "FutSessionSubsystem.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "Camera/PlayerCameraManager.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/SlateRenderer.h"
#include "Fonts/FontMeasure.h"

void UFutMatchWidget::NativeTick(const FGeometry& Geometry, float Delta)
{
    Super::NativeTick(Geometry, Delta);
    if (!IsValid(Match))
        for (TActorIterator<AFutMatch> It(GetWorld()); It; ++It) { Match = *It; break; }
    const auto* PC = GetOwningPlayer<AFutPlayerController>();
    const double Now = GetWorld()->GetTimeSeconds();
    if (PC && IsValid(Match) && PC->ShotMatch.Get() == Match && PC->ShotStrength > 0 &&
        Now - PC->ShotStarted < .95 && Match->Snapshot.GoalPause <= 0 && !Match->Snapshot.bFinished)
    {
        if (LastShot != PC->ShotStarted)
        {
            LastShot = PC->ShotStarted;
            Trail.Reset();
            Trail.Add(FSample{PC->ShotOrigin, LastShot});
        }
        const FVector Ball = Match->Snapshot.Ball;
        if (Trail.IsEmpty() || FVector::DistSquared(Trail.Last().Point,Ball) > 36.)
            Trail.Add(FSample{Ball,Now});
        while (!Trail.IsEmpty() && Now-Trail[0].Time > .19)
            Trail.RemoveAt(0,1,EAllowShrinking::No);
    }
    else Trail.Reset();
    Invalidate(EInvalidateWidgetReason::Paint);
}
int32 UFutMatchWidget::NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Clip,
    FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const
{
    Layer = Super::NativePaint(Args,Geometry,Clip,Out,Layer,Style,bEnabled);
    auto* PC = GetOwningPlayer<AFutPlayerController>();
    if (!PC || !IsValid(Match)) return Layer;
    const auto* S = GetGameInstance()->GetSubsystem<UFutSessionSubsystem>();
    const auto& Score = Match->Snapshot;
    const FVector2f Screen(Geometry.GetLocalSize());
    const float X = Screen.X/2.f, Y = Screen.Y;
    const FLinearColor Ink(.005f,.013f,.037f,.91f), Mint(.3f,1.f,.68f), Blue(.14f,.53f,1.f), Coral(1.f,.24f,.2f);
    auto Box = [&](float Left,float Top,float W,float H,FLinearColor Tint)
    {
        if (W <= 0 || H <= 0) return;
        static const FSlateRoundedBoxBrush Brush(FLinearColor::White,6.f);
        FSlateDrawElement::MakeBox(Out,++Layer,Geometry.ToPaintGeometry(FVector2f(W,H), FSlateLayoutTransform(FVector2f(Left,Top))),&Brush,ESlateDrawEffect::None,Tint);
    };
    auto Text = [&](float Left,float Top,int32 Size,const FString& Caption,FLinearColor Tint)
    {
        FSlateDrawElement::MakeText(Out,++Layer,Geometry.ToPaintGeometry(Screen, FSlateLayoutTransform(FVector2f(Left,Top))),
            Caption,FCoreStyle::GetDefaultFontStyle("Bold",Size),ESlateDrawEffect::None,Tint);
    };
    const auto Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
    auto Center = [&](float CX,float CY,int32 Size,const FString& Caption,FLinearColor Tint)
    {
        const FVector2f Extent(Measure->Measure(FStringView(Caption),FCoreStyle::GetDefaultFontStyle("Bold",Size)));
        Text(CX-Extent.X*.5f,CY-Extent.Y*.5f,Size,Caption,Tint);
    };
    const FLinearColor Muted(.61f,.72f,.83f), Track(.066f,.105f,.17f);
    const FLinearColor ShotColor(1.f,.68f,.12f);
    if (!Trail.IsEmpty() && PC->ShotMatch.Get() == Match && LastShot == PC->ShotStarted)
    {
        const double Now = GetWorld()->GetTimeSeconds();
        const float Age = Now - LastShot;
        const float Power = PC->ShotStrength;
        int32 W,H;
        PC->GetViewportSize(W,H);
        auto Project = [&](const FVector& World, FVector2f& Point)
        {
            FVector2D Pixel;
            if (W<=0 || H<=0 || !PC->ProjectWorldLocationToScreen(World,Pixel)) return false;
            Point = FVector2f(Pixel.X*Screen.X/W, Pixel.Y*Screen.Y/H);
            return true;
        };
        const auto Paint = Geometry.ToPaintGeometry();
        auto Line = [&](FVector2f A,FVector2f B,FLinearColor Color,float Width,float Alpha)
        {
            if (Alpha < .01f) return;
            Color.A = Alpha;
            TArray<FVector2f> Points{A,B};
            FSlateDrawElement::MakeLines(Out,++Layer,Paint,MoveTemp(Points),ESlateDrawEffect::None,Color,true,Width);
        };
        const FLinearColor Hot = FMath::Lerp(Mint, ShotColor, FMath::SmoothStep(.68f,.98f,Power));
        const float Fade = Power*(1-FMath::SmoothStep(.40f,.94f,Age));
        // Reproject the world path every frame so camera movement leaves no streak.
        FVector2f Prev;
        bool bPrev = false;
        for (const auto& Sample : Trail)
        {
            FVector2f Pos;
            if (!Project(Sample.Point,Pos)) { bPrev=false; continue; }
            const float T = FMath::Clamp(float(1-(Now-Sample.Time)/.19),0.f,1.f);
            if (bPrev && (Pos-Prev).Size() < Screen.X*.4f)
            {
                Line(Prev,Pos,Hot,31*T*Power,.26f*T*Fade);
                Line(Prev,Pos,Hot,14*T*Power,.85f*T*Fade);
                Line(Prev,Pos,FLinearColor::White,5*T*Power,.94f*T*Fade);
            }
            Prev=Pos;
            bPrev=true;
        }
        FVector2f CenterPoint;
        if (Age < .24f && Project(PC->ShotOrigin,CenterPoint))
        {
            const float T = FMath::Clamp(Age/.24f,0.f,1.f);
            const float Expansion = 1-(1-T)*(1-T);
            const float Radius = (15+55*Expansion)*Power;
            const float Flash = (1-T)*(1-T);
            TArray<FVector2f> Ring;
            for (int32 i=0;i<=48;++i)
            {
                const float Angle = PI*i/24.f;
                const FVector2f D(FMath::Cos(Angle),FMath::Sin(Angle));
                Ring.Add(CenterPoint+D*Radius);
                if (i<48 && i%4==0)
                {
                    const float End = Radius*(1.35f+.65f*FMath::Square(FMath::Sin(i*1.73f)));
                    Line(CenterPoint+D*(Radius*.78f),CenterPoint+D*End,Hot,7.f,Flash);
                    Line(CenterPoint+D*Radius,CenterPoint+D*End,FLinearColor::White,1.6f,Flash);
                }
            }
            FSlateDrawElement::MakeLines(Out,++Layer,Paint,MoveTemp(Ring),ESlateDrawEffect::None,
                FLinearColor(1,1,.88f,Flash*.92f),true,1.f+3.f*Flash);
        }
    }
    Box(X-195,22,390,60,Ink);
    Box(X-195,22,6,60,Blue);
    Box(X+189,22,6,60,Coral);
    Center(X-124,52,15,TEXT("AZUL"),Blue);
    Center(X-38,52,25,FString::FromInt(Score.Blue),FLinearColor::White);
    Box(X-2,42,4,20,Track);
    Center(X+38,52,25,FString::FromInt(Score.Coral),FLinearColor::White);
    Center(X+122,52,15,TEXT("CORAL"),Coral);
    const bool bKnockout = Match->Rules.bKnockout;
    int32 Remaining[2] = {};
    if (bKnockout)
    {
        for (const auto& Athlete : Match->Athletes)
            if (IsValid(Athlete) && !Athlete->bEliminated)
                ++Remaining[Athlete->Profile.Team == 1 ? 1 : 0];
        Box(X-195,86,390,30,Ink);
        Center(X-124,101,12,FString::Printf(TEXT("%d EM CAMPO"),Remaining[0]),Blue);
        Center(X,101,12,TEXT("MATA-MATA"),Mint);
        Center(X+122,101,12,FString::Printf(TEXT("%d EM CAMPO"),Remaining[1]),Coral);
    }
    else
    {
        const int32 Limit = S->Settings.GoalLimit;
        Box(X-96,86,192,28,Ink);
        Center(X,100,11,Limit == 0 ? FString(TEXT("TREINO LIVRE")) : Limit==1 ? FString(TEXT("GOL DE OURO")) :
            FString::Printf(TEXT("ATÉ %d GOLS"),Limit),Muted);
    }
    const auto* Eliminated = Match->Athletes.IsValidIndex(Match->LastEliminated)
        ? Match->Athletes[Match->LastEliminated].Get() : nullptr;
    const FString Elimination = bKnockout && IsValid(Eliminated)
        ? FString::Printf(TEXT("%s · ELIMINADO"),*Eliminated->Profile.DisplayName.Left(18)) : FString();
    auto Meter = [&](int32 I,float Left,bool bSecond)
    {
        if (!Match->Athletes.IsValidIndex(I) || !IsValid(Match->Athletes[I])) return;
        const auto* A = Match->Athletes[I].Get();
        if (bKnockout && A->bEliminated)
        {
            Box(Left,Y-76,298,52,Ink);
            Box(Left+15,Y-64,4,28,A->Profile.Team ? Coral : Blue);
            Center(Left+149,Y-58,12,A->Profile.DisplayName.Left(22),FLinearColor::White);
            Center(Left+149,Y-39,11,TEXT("ASSISTINDO À PARTIDA"),Muted);
            return;
        }
        const float Energy = FMath::Clamp(A->Energy,0.f,1.f);
        const float Power = FMath::Clamp(PC->GetShotPower(bSecond),0.f,1.f);
        Box(Left,Y-132,298,108,Ink);
        Box(Left+15,Y-116,5,21,A->Profile.Team ? Coral : Blue);
        const FString PlayerLabel = A->Profile.bCustom
            ? FString::Printf(TEXT("%02d  %s"),A->Profile.ShirtNumber,*A->Profile.DisplayName.Left(7))
            : A->Profile.DisplayName.Left(8);
        Text(Left+29,Y-117,12,PlayerLabel,FLinearColor::White);
        Center(Left+218,Y-105,11,A->SlideCooldown>0.f ? FString::Printf(TEXT("Carrinho %.1f s"),A->SlideCooldown) : FString(TEXT("Carrinho pronto")),A->SlideCooldown>0.f ? Muted : Mint);
        Text(Left+15,Y-84,11,TEXT("ENERGIA"),Muted);
        Text(Left+15,Y-58,11,TEXT("CHUTE"),Muted);
        Box(Left+102,Y-79,178,8,Track);
        Box(Left+102,Y-79,178*Energy,8,Energy<=.2f ? Coral : Mint);
        Box(Left+102,Y-53,178,8,Track);
        Box(Left+102,Y-53,178*Power,8,ShotColor);
    };
    const bool bLocalDuel = S->Settings.Mode == EFutMode::Local;
    if (!Score.bFinished) Meter(S->LocalSeat,26,false);
    if (!Score.bFinished && bLocalDuel) Meter(1,Screen.X-324,true);

    auto ShotRing = [&](int32 Index, bool bSecond)
    {
        if (!PC->IsChargingShot(bSecond) || !Match->Athletes.IsValidIndex(Index)) return;
        const auto* Athlete = Match->Athletes[Index].Get();
        if (!IsValid(Athlete) || (bKnockout && Athlete->bEliminated)) return;
        FVector2D Pixel;
        int32 Width, Height;
        PC->GetViewportSize(Width, Height);
        if (Width <= 0 || Height <= 0) return;
        float MX = 0.f, MY = 0.f;
        const bool bAtCursor = !bSecond && !PC->bUsingGamepad && PC->GetMousePosition(MX, MY);
        if (bAtCursor)
            Pixel = FVector2D(MX, MY);
        else if (!PC->ProjectWorldLocationToScreen(Athlete->GetActorLocation() + FVector(0,0,128), Pixel))
            return;
        constexpr float Radius = 18.f;
        const FVector2f Position(Pixel.X * Screen.X / Width, Pixel.Y * Screen.Y / Height);
        if (!bAtCursor && (Position.X < Radius || Position.X > Screen.X-Radius ||
            Position.Y < Radius || Position.Y > Screen.Y-Radius)) return;
        const auto Paint = Geometry.ToPaintGeometry();
        auto Arc = [&](float Progress, FLinearColor Color, float Thickness)
        {
            if (Progress <= 0.f) return;
            const int32 Segments = FMath::CeilToInt(48.f * Progress);
            TArray<FVector2f> Points;
            Points.Reserve(Segments + 1);
            for (int32 Point = 0; Point <= Segments; ++Point)
            {
                const float Angle = 2.f * PI * Progress * Point / Segments;
                Points.Add(Position + Radius * FVector2f(FMath::Sin(Angle), -FMath::Cos(Angle)));
            }
            FSlateDrawElement::MakeLines(Out, ++Layer, Paint, MoveTemp(Points), ESlateDrawEffect::None, Color, true, Thickness);
        };
        const float Power = FMath::Clamp(PC->GetShotPower(bSecond),0.f,1.f);
        if (bAtCursor)
        {
            Box(Position.X-3, Position.Y-3, 6, 6, Ink);
            Box(Position.X-1.5f, Position.Y-1.5f, 3, 3, Mint);
        }
        Arc(1.f, Ink, 7.f);
        Arc(1.f, Muted, 3.f);
        Arc(Power, Power >= 1.f ? Mint : ShotColor, 4.f);
    };
    if (Score.Countdown > 0.f)
    {
        const float Beats = Score.Countdown / FFutMatchSnapshot::CountdownBeat;
        const int32 Number = FMath::Clamp(FMath::CeilToInt(Beats), 1, 3);
        const float Phase = Number - Beats;
        const float CY = Y * .39f;
        const float Pulse = FMath::Square(FMath::Max(0.f, 1.f - Phase * 3.f));
        Box(0,0,Screen.X,Y,FLinearColor(.003f,.009f,.03f,.24f));
        const FString Digit = FString::FromInt(Number);
        const int32 FontSize = FMath::RoundToInt(88.f + 18.f * Pulse);
        Center(X,CY+5,FontSize,Digit,Ink);
        Center(X,CY,FontSize,Digit,Number == 1 ? Mint : FLinearColor::White);
        for (int32 I = 0; I < 3; ++I)
        {
            const float Left = X - 68 + I * 48;
            Box(Left,CY+85,40,6,Ink);
            Box(Left,CY+85,40 * FMath::Clamp(3.f - Beats - I,0.f,1.f),6,Mint);
        }
    }
    else if (!Score.bFinished && Score.GoalPause <= 0.f)
    {
        ShotRing(S->LocalSeat, false);
        if (bLocalDuel) ShotRing(1, true);
    }
    if (Screen.X > 1120 && !Score.bFinished)
    {
        Box(X-214,Y-66,428,42,Ink);
        Center(X,Y-45,12,TEXT("Q  Câmera     M  Torcida     F1  Menu     F2  Cursor"),FLinearColor::White);
    }
    if (Score.bFinished)
    {
        const float PanelHeight = 158+34*Match->Athletes.Num();
        const float Top = FMath::Max(126.f,(Y-PanelHeight)*.5f);
        const bool bBlue = bKnockout ? Remaining[0] > 0 : Score.Blue>Score.Coral;
        Box(X-300,Top,600,PanelHeight,Ink);
        Center(X,Top+(bKnockout ? 27 : 36),25,bBlue ? TEXT("Vitória do Azul") : TEXT("Vitória do Coral"),bBlue ? Blue : Coral);
        if (!Elimination.IsEmpty()) Center(X,Top+53,12,Elimination,Muted);
        Text(X-270,Top+72,12,TEXT("ATLETA"),Muted);
        Center(X+8,Top+81,12,TEXT("GOLS"),Muted);
        Center(X+110,Top+81,12,TEXT("CHUTES"),Muted);
        Center(X+220,Top+81,12,TEXT("DEFESAS"),Muted);
        int32 I=0;
        for (const auto& A : Match->Athletes)
        {
            if (!IsValid(A)) continue;
            const float RowY = Top+114+34*I++;
            if (I%2) Box(X-284,RowY-16,568,32,FLinearColor(.04f,.065f,.11f,.72f));
            Text(X-270,RowY-11,14,A->Profile.DisplayName.Left(11),bKnockout && A->bEliminated ? Muted : (A->Profile.Team ? Coral : Blue));
            Center(X+8,RowY,14,FString::FromInt(A->Goals),FLinearColor::White);
            Center(X+110,RowY,14,FString::FromInt(A->Shots),FLinearColor::White);
            Center(X+220,RowY,14,FString::FromInt(A->Saves),FLinearColor::White);
        }
        Center(X,Top+PanelHeight-28,14,PC->HasAuthority() ? TEXT("R  Revanche      F1  Menu") : TEXT("Aguardando anfitrião      F1  Menu"),Mint);
    }
    else if (Score.GoalPause > 0.f)
    {
        const float Progress = FMath::Clamp((1.35f-Score.GoalPause)/.24f,0.f,1.f);
        const float BannerY = Y*.34f+FMath::InterpEaseOut(28.f,0.f,Progress,3.f);
        const float HalfWidth = Elimination.IsEmpty() ? 112.f : 168.f;
        Box(X-HalfWidth,BannerY-46,HalfWidth*2,92,Ink);
        Box(X-HalfWidth+22,BannerY+37,(HalfWidth*2-44)*FMath::Clamp(Score.GoalPause/1.35f,0.f,1.f),3,Mint);
        Center(X,BannerY-(Elimination.IsEmpty() ? 4 : 16),36,TEXT("GOL!"),Mint);
        if (!Elimination.IsEmpty()) Center(X,BannerY+18,13,Elimination,Muted);
    }
    return Layer;
}


