#include "Systems/FutSaveGame.h"
#include "FutSessionSubsystem.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "HAL/IConsoleManager.h"

FString UFutSaveGame::SlotName()
{
    static const bool bTest = FString(FCommandLine::Get()).Contains(TEXT("-ExecCmds=Fut."));
    return bTest ? TEXT("FutTestPreferences") : TEXT("FutPreferences");
}
void UFutSaveGame::LoadInto(UFutSessionSubsystem* S)
{
    // Controls and records belong to this computer, whatever room we are in.
    S->Keys = Keys;
    S->Keys.Sanitize();
    S->Career = Career;
    S->Career.BestTimes.SetNum(int32(EFutChallenge::Count));
    if (S->bPlaying || S->Settings.Mode == EFutMode::Client || S->Settings.Mode == EFutMode::Host) return;
    S->Settings = Settings;
    S->Settings.Mode = EFutMode::Training;
    S->P1 = P1;
    S->P2 = P2;
    for (FFutPlayerProfile* Profile : {&S->P1,&S->P2})
    {
        Profile->RosterIndex = FMath::Clamp(Profile->RosterIndex, 0, 11);
        Profile->SkinIndex = FMath::Clamp(Profile->SkinIndex, 0, 5);
        Profile->HairStyle = FMath::Clamp(Profile->HairStyle, 0, 4);
        Profile->HairColor = FMath::Clamp(Profile->HairColor, 0, 4);
        Profile->ShirtNumber = FMath::Clamp(Profile->ShirtNumber, 1, 99);
        Profile->DisplayName = Profile->DisplayName.TrimStartAndEnd().Left(24);
    }
    S->bLockCursor = bLockCursor;
    S->bCrowd = bCrowd;
    S->Volume = FMath::Clamp(Volume, 0.f, 1.f);
}
bool UFutSaveGame::SaveFrom(UFutSessionSubsystem* S, const FFutPlayerProfile* First, const FFutPlayerProfile* Second)
{
    if (!S->bPlaying && S->Settings.Mode != EFutMode::Client)
    {
        Settings = S->Settings;
        Settings.Mode = EFutMode::Training;
    }
    P1 = First ? *First : S->P1;
    P2 = Second ? *Second : S->P2;
    bLockCursor = S->bLockCursor;
    bCrowd = S->bCrowd;
    Volume = S->Volume;
    Keys = S->Keys;
    Career = S->Career;
    if (!UGameplayStatics::SaveGameToSlot(this, SlotName(), 0))
    {
        S->Fail(TEXT("Não foi possível salvar as preferências."));
        return false;
    }
    return true;
}

#if WITH_DEV_AUTOMATION_TESTS
// Clears the career numbers and drill records of the player's save, keeping every preference.
static FAutoConsoleCommand ResetCareer(TEXT("Fut.ResetCareer"), TEXT("Zero the career and drill records in the player's save"),
    FConsoleCommandDelegate::CreateLambda([]()
    {
        auto* Save = Cast<UFutSaveGame>(UGameplayStatics::LoadGameFromSlot(TEXT("FutPreferences"), 0));
        if (!Save) { UE_LOG(LogTemp, Display, TEXT("FutResetCareer PASS no save")); return; }
        Save->Career = FFutCareer();
        const bool bOk = UGameplayStatics::SaveGameToSlot(Save, TEXT("FutPreferences"), 0);
        UE_LOG(LogTemp, Display, TEXT("FutResetCareer %s"), bOk ? TEXT("PASS") : TEXT("FAIL"));
    }));
#endif
