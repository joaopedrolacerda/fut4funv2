#pragma once
#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "FutTypes.h"

namespace FutKeys
{
    /** Short Portuguese label for a key, as shown in the menus and the match hints. */
    inline FString Name(const FKey& Key)
    {
        if (!Key.IsValid()) return TEXT("—");
        static const TMap<FName, const TCHAR*> Names = {
            {EKeys::LeftMouseButton.GetFName(), TEXT("Clique esquerdo")},
            {EKeys::RightMouseButton.GetFName(), TEXT("Clique direito")},
            {EKeys::MiddleMouseButton.GetFName(), TEXT("Botão do meio")},
            {EKeys::ThumbMouseButton.GetFName(), TEXT("Mouse 4")},
            {EKeys::ThumbMouseButton2.GetFName(), TEXT("Mouse 5")},
            {EKeys::SpaceBar.GetFName(), TEXT("Espaço")},
            {EKeys::LeftShift.GetFName(), TEXT("Shift esq.")},
            {EKeys::RightShift.GetFName(), TEXT("Shift dir.")},
            {EKeys::LeftControl.GetFName(), TEXT("Ctrl esq.")},
            {EKeys::RightControl.GetFName(), TEXT("Ctrl dir.")},
            {EKeys::LeftAlt.GetFName(), TEXT("Alt esq.")},
            {EKeys::RightAlt.GetFName(), TEXT("Alt dir.")},
            {EKeys::Enter.GetFName(), TEXT("Enter")},
            {EKeys::Tab.GetFName(), TEXT("Tab")},
            {EKeys::BackSpace.GetFName(), TEXT("Backspace")},
            {EKeys::CapsLock.GetFName(), TEXT("Caps Lock")},
            {EKeys::Up.GetFName(), TEXT("Seta ↑")},
            {EKeys::Down.GetFName(), TEXT("Seta ↓")},
            {EKeys::Left.GetFName(), TEXT("Seta ←")},
            {EKeys::Right.GetFName(), TEXT("Seta →")},
            {EKeys::NumPadZero.GetFName(), TEXT("Num 0")},
            {EKeys::NumPadOne.GetFName(), TEXT("Num 1")},
            {EKeys::NumPadTwo.GetFName(), TEXT("Num 2")},
            {EKeys::NumPadThree.GetFName(), TEXT("Num 3")},
            {EKeys::NumPadFour.GetFName(), TEXT("Num 4")},
            {EKeys::NumPadFive.GetFName(), TEXT("Num 5")},
            {EKeys::NumPadSix.GetFName(), TEXT("Num 6")},
            {EKeys::NumPadSeven.GetFName(), TEXT("Num 7")},
            {EKeys::NumPadEight.GetFName(), TEXT("Num 8")},
            {EKeys::NumPadNine.GetFName(), TEXT("Num 9")},
            {EKeys::Decimal.GetFName(), TEXT("Num ,")},
            {EKeys::Add.GetFName(), TEXT("Num +")},
            {EKeys::Subtract.GetFName(), TEXT("Num −")},
            {EKeys::Multiply.GetFName(), TEXT("Num *")},
            {EKeys::Divide.GetFName(), TEXT("Num /")},
        };
        if (const TCHAR* const* Found = Names.Find(Key.GetFName())) return *Found;
        return Key.GetDisplayName(false).ToString();
    }

    inline const TCHAR* ActionName(EFutAction Action)
    {
        switch (Action)
        {
        case EFutAction::Up: return TEXT("Frente");
        case EFutAction::Down: return TEXT("Trás");
        case EFutAction::Left: return TEXT("Esquerda");
        case EFutAction::Right: return TEXT("Direita");
        case EFutAction::Sprint: return TEXT("Correr");
        case EFutAction::Jump: return TEXT("Saltar");
        case EFutAction::Slide: return TEXT("Carrinho");
        case EFutAction::Lob: return TEXT("Levantar a bola");
        case EFutAction::Shoot: return TEXT("Chutar (segure)");
        case EFutAction::Camera: return TEXT("Trocar câmera");
        default: return TEXT("");
        }
    }

    /** Keys the game keeps for itself: menu, cursor, crowd and rematch. */
    inline bool IsReserved(const FKey& Key)
    {
        return Key == EKeys::Escape || Key == EKeys::F1 || Key == EKeys::F2 || Key == EKeys::M || Key == EKeys::R;
    }

    /** "1:05" or "0:42.3" for drill times. */
    inline FString Clock(float Seconds, bool bTenths)
    {
        Seconds = FMath::Max(0.f, Seconds);
        const int32 Minutes = FMath::FloorToInt(Seconds / 60.f);
        const float Rest = Seconds - Minutes * 60.f;
        return bTenths ? FString::Printf(TEXT("%d:%04.1f"), Minutes, Rest)
            : FString::Printf(TEXT("%d:%02d"), Minutes, FMath::FloorToInt(Rest));
    }
}
