#include "FutUpdateSubsystem.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Serialization/JsonSerializer.h"
#include "Dom/JsonObject.h"
#include "HAL/PlatformProcess.h"
#include "GeneralProjectSettings.h"

void UFutUpdateSubsystem::Check()
{
    if (bChecking) return;
    bChecking = true;
    Status = TEXT("Consultando o GitHub…");
    OnChanged.Broadcast();
    auto Request = FHttpModule::Get().CreateRequest();
    Request->SetURL(TEXT("https://api.github.com/repos/joaopedrolacerda/fut4funv2/releases/latest"));
    Request->SetVerb(TEXT("GET"));
    Request->SetHeader(TEXT("User-Agent"), TEXT("Fut4Fun-Unreal"));
    Request->SetTimeout(15.f);
    Request->OnProcessRequestComplete().BindWeakLambda(this, [this](FHttpRequestPtr, FHttpResponsePtr Response, bool bSuccess)
    {
        bChecking = false;
        Status = TEXT("Não foi possível consultar as versões.");
        TSharedPtr<FJsonObject> Data;
        FString Tag;
        const TArray<TSharedPtr<FJsonValue>>* Assets = nullptr;
        if (bSuccess && Response && Response->GetResponseCode() == 200
            && FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Response->GetContentAsString()), Data)
            && Data && Data->TryGetStringField(TEXT("tag_name"), Tag) && Data->TryGetArrayField(TEXT("assets"), Assets))
        {
            const FString Current = GetDefault<UGeneralProjectSettings>()->ProjectVersion;
            Status = Tag.Left(32) + TEXT(" • Sem pacote Windows publicado.");
            for (const auto& Asset : *Assets)
            {
                FString Name, Digest;
                double Size = 0;
                const TSharedPtr<FJsonObject>* Item = nullptr;
                if (Asset->TryGetObject(Item) && (*Item)->TryGetStringField(TEXT("name"), Name)
                    && Name == TEXT("fut4fun-Windows.zip") && (*Item)->TryGetNumberField(TEXT("size"), Size)
                    && Size > 0 && (*Item)->TryGetStringField(TEXT("digest"), Digest)
                    && Digest.StartsWith(TEXT("sha256:")) && Digest.Len() == 71)
                    Status = FString::Printf(TEXT("Nova versão %s disponível (você tem v%s). Abra a página de versões."), *Tag.Left(32), *Current);
            }
            Tag.RemoveFromStart(TEXT("v"));
            if (Tag == Current) Status = FString::Printf(TEXT("Você já tem a versão mais recente (v%s)."), *Current);
        }
        OnChanged.Broadcast();
    });
    if (!Request->ProcessRequest())
    {
        bChecking = false;
        Status = TEXT("Falha ao iniciar consulta.");
        OnChanged.Broadcast();
    }
}
void UFutUpdateSubsystem::OpenRelease()
{
    FPlatformProcess::LaunchURL(TEXT("https://github.com/joaopedrolacerda/fut4funv2/releases/latest"), nullptr, nullptr);
}
