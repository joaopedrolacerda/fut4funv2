#include "FutGameMode.h"
#include "FutPlayerController.h"
#include "FutSessionSubsystem.h"
#include "UI/FutHUD.h"
#include "Kismet/GameplayStatics.h"

AFutGameMode::AFutGameMode()
{
    DefaultPawnClass = nullptr;
    PlayerControllerClass = AFutPlayerController::StaticClass();
    HUDClass = AFutHUD::StaticClass();
}
void AFutGameMode::PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage)
{
    Super::PreLogin(Options, Address, UniqueId, ErrorMessage);
    auto* S = GetGameInstance()->GetSubsystem<UFutSessionSubsystem>();
    if (S->bPlaying || S->Players.Num() >= 8 || S->RoomToken.IsEmpty()
        || UGameplayStatics::ParseOption(Options, TEXT("Invite")) != S->RoomToken)
        ErrorMessage = TEXT("Sala indisponível ou convite inválido.");
}
void AFutGameMode::PostLogin(APlayerController* NewPlayer)
{
    Super::PostLogin(NewPlayer);
    auto* PC = CastChecked<AFutPlayerController>(NewPlayer);
    if (PC->IsLocalController()) return;
    auto* S = GetGameInstance()->GetSubsystem<UFutSessionSubsystem>();
    FFutPlayerProfile Profile;
    Profile.Seat = S->Players.Num();
    Profile.DisplayName = FString::Printf(TEXT("P%d"), Profile.Seat+1);
    int32 Blues = 0;
    for (const auto& P : S->Players) Blues += P.Team == 0;
    Profile.Team = Blues <= Profile.Seat - Blues ? 0 : 1;
    PC->Seat = Profile.Seat;
    S->Players.Add(Profile);
    S->SyncRoom();
}
void AFutGameMode::Logout(AController* Exiting)
{
    auto* PC = Cast<AFutPlayerController>(Exiting);
    const int32 Departed = PC ? PC->Seat : -1;
    Super::Logout(Exiting);
    if (Departed <= 0 || GetWorld()->bIsTearingDown) return;
    auto* S = GetGameInstance()->GetSubsystem<UFutSessionSubsystem>();
    if (!S->Players.IsValidIndex(Departed)) return;
    if (S->bPlaying)
    {
        // The match goes on without them: their athlete stands still. Tell everyone why.
        const FString Name = S->Players[Departed].DisplayName.IsEmpty() ? FString::Printf(TEXT("P%d"), Departed + 1) : S->Players[Departed].DisplayName;
        const FString Message = Name + TEXT(" saiu da partida.");
        S->Notify(Message);
        for (auto It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
            if (auto* Other = Cast<AFutPlayerController>(It->Get()); Other && !Other->IsLocalController() && Other != PC)
                Other->ClientNotice(Message);
        return;
    }
    S->Players.RemoveAt(Departed);
    for (int32 i = Departed; i < S->Players.Num(); ++i) S->Players[i].Seat = i;
    for (auto It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
        if (auto* Other = Cast<AFutPlayerController>(It->Get()); Other && Other->Seat > Departed) --Other->Seat;
    S->SyncRoom();
}
