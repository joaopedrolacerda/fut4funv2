#include "Net/FutTunnel.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Internationalization/Regex.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/Archive.h"
#include "SocketSubsystem.h"
#include "Sockets.h"
#include "IPAddress.h"

#if PLATFORM_WINDOWS
#include "Windows/AllowWindowsPlatformTypes.h"
#include <wintrust.h>
#include <softpub.h>
#include <wincrypt.h>
#include "Windows/HideWindowsPlatformTypes.h"
#endif

DEFINE_LOG_CATEGORY_STATIC(LogFutTunnel, Log, All);

namespace
{
    const TCHAR* DownloadUrl = TEXT("https://github.com/cloudflare/cloudflared/releases/latest/download/cloudflared-windows-amd64.exe");
    constexpr double UrlTimeout = 60.0;
    constexpr double DnsTimeout = 150.0;
    // The host only shares an invite whose name already resolves, so a guest has little to wait for.
    constexpr double ClientDnsTimeout = 30.0;
    constexpr double ListenerTimeout = 30.0;

    int32 FreeLoopbackPort()
    {
        ISocketSubsystem* Sockets = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
        if (!Sockets) return 0;
        FSocket* Socket = Sockets->CreateSocket(NAME_Stream, TEXT("FutTunnelPort"), false);
        if (!Socket) return 0;
        TSharedRef<FInternetAddr> Addr = Sockets->CreateInternetAddr();
        bool bValid = false;
        Addr->SetIp(TEXT("127.0.0.1"), bValid);
        Addr->SetPort(0);
        int32 Port = 0;
        if (Socket->Bind(*Addr)) Port = Socket->GetPortNo();
        Socket->Close();
        Sockets->DestroySocket(Socket);
        return Port;
    }
}

FFutTunnel::~FFutTunnel()
{
    Stop();
}

FString FFutTunnel::NormalizeHostname(const FString& Input)
{
    FString Host = Input.TrimStartAndEnd().ToLower();
    Host.RemoveFromStart(TEXT("https://"));
    Host.RemoveFromStart(TEXT("http://"));
    Host.RemoveFromStart(TEXT("wss://"));
    Host.RemoveFromStart(TEXT("ws://"));
    int32 Slash;
    if (Host.FindChar(TEXT('/'), Slash)) Host.LeftInline(Slash);
    if (!Host.EndsWith(TEXT(".trycloudflare.com"))) return FString();
    const FString Label = Host.LeftChop(18);
    if (Label.IsEmpty() || Label == TEXT("api")) return FString();
    for (TCHAR C : Label)
        if (!FChar::IsAlnum(C) && C != TEXT('-')) return FString();
    return Host;
}

FString FFutTunnel::BinaryPath()
{
    return FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Cloudflare") / TEXT("cloudflared.exe"));
}

bool FFutTunnel::VerifySignature(const FString& Path)
{
#if PLATFORM_WINDOWS
    WINTRUST_FILE_INFO File = {};
    File.cbStruct = sizeof(File);
    File.pcwszFilePath = *Path;
    WINTRUST_DATA Data = {};
    Data.cbStruct = sizeof(Data);
    Data.dwUIChoice = WTD_UI_NONE;
    Data.fdwRevocationChecks = WTD_REVOKE_NONE;
    Data.dwUnionChoice = WTD_CHOICE_FILE;
    Data.pFile = &File;
    Data.dwStateAction = WTD_STATEACTION_VERIFY;
    GUID Action = WINTRUST_ACTION_GENERIC_VERIFY_V2;
    bool bOk = WinVerifyTrust(nullptr, &Action, &Data) == ERROR_SUCCESS;
    if (bOk)
    {
        bOk = false;
        if (CRYPT_PROVIDER_DATA* Provider = WTHelperProvDataFromStateData(Data.hWVTStateData))
            if (CRYPT_PROVIDER_SGNR* Signer = WTHelperGetProvSignerFromChain(Provider, 0, 0, 0))
                if (CRYPT_PROVIDER_CERT* Cert = WTHelperGetProvCertFromChain(Signer, 0))
                {
                    WCHAR Name[256] = {};
                    CertGetNameStringW(Cert->pCert, CERT_NAME_SIMPLE_DISPLAY_TYPE, 0, nullptr, Name, UE_ARRAY_COUNT(Name));
                    bOk = FString(Name) == TEXT("Cloudflare, Inc.");
                    if (!bOk) UE_LOG(LogFutTunnel, Warning, TEXT("cloudflared signed by unexpected signer: %s"), Name);
                }
    }
    Data.dwStateAction = WTD_STATEACTION_CLOSE;
    WinVerifyTrust(nullptr, &Action, &Data);
    return bOk;
#else
    return FPaths::FileExists(Path);
#endif
}

void FFutTunnel::StartHost(int32 GamePort, FStatus InStatus, TFunction<void(const FString&)> InReady, FFail InFail)
{
    Stop();
    bHost = true;
    Port = GamePort;
    OnStatus = MoveTemp(InStatus);
    OnHostReady = MoveTemp(InReady);
    OnFail = MoveTemp(InFail);
    EnsureBinary([this]()
    {
        Step = EStep::WaitUrl;
        Deadline = FPlatformTime::Seconds() + UrlTimeout;
        OnStatus(TEXT("Criando túnel Cloudflare…"));
        Launch(FString::Printf(TEXT("tunnel --no-autoupdate --url tcp://127.0.0.1:%d"), Port));
    });
}

void FFutTunnel::StartClient(const FString& InHostname, FStatus InStatus, TFunction<void(int32)> InReady, FFail InFail)
{
    Stop();
    bHost = false;
    Hostname = InHostname;
    OnStatus = MoveTemp(InStatus);
    OnClientReady = MoveTemp(InReady);
    OnFail = MoveTemp(InFail);
    EnsureBinary([this]()
    {
        Step = EStep::WaitDns;
        Deadline = FPlatformTime::Seconds() + ClientDnsTimeout;
        NextDns = 0;
        OnStatus(TEXT("Procurando a sala…"));
    });
}

void FFutTunnel::EnsureBinary(TFunction<void()> Then)
{
    const uint32 Gen = ++Generation;
    if (!TickHandle.IsValid())
        TickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateSP(this, &FFutTunnel::Tick), 0.25f);

    const FString Path = BinaryPath();
    if (FPaths::FileExists(Path) && VerifySignature(Path)) { Then(); return; }

    Step = EStep::Downloading;
    OnStatus(TEXT("Baixando Cloudflare…"));
    UE_LOG(LogFutTunnel, Display, TEXT("Downloading cloudflared to %s"), *Path);
    auto Request = FHttpModule::Get().CreateRequest();
    Request->SetURL(DownloadUrl);
    Request->SetVerb(TEXT("GET"));
    Request->SetTimeout(600.f);
    TWeakPtr<FFutTunnel> Weak = AsShared();
    Request->OnRequestProgress64().BindLambda([Weak, Gen](FHttpRequestPtr, uint64, uint64 Received)
    {
        auto This = Weak.Pin();
        if (!This || This->Generation != Gen) return;
        This->OnStatus(FString::Printf(TEXT("Baixando Cloudflare…  %.0f MB"), Received / (1024.0 * 1024.0)));
    });
    Request->OnProcessRequestComplete().BindLambda([Weak, Gen, Path, Then = MoveTemp(Then)](FHttpRequestPtr, FHttpResponsePtr Response, bool bOk)
    {
        auto This = Weak.Pin();
        if (!This || This->Generation != Gen) return;
        if (!bOk || !Response.IsValid() || Response->GetResponseCode() != 200 || Response->GetContent().Num() < 1024 * 1024)
            return This->Error(FString::Printf(TEXT("Não foi possível baixar o Cloudflare (HTTP %d)."), Response.IsValid() ? Response->GetResponseCode() : 0));
        const FString Part = Path + TEXT(".part");
        IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path), true);
        if (!FFileHelper::SaveArrayToFile(Response->GetContent(), *Part))
            return This->Error(TEXT("Não foi possível salvar o Cloudflare."));
        if (!VerifySignature(Part))
        {
            IFileManager::Get().Delete(*Part);
            return This->Error(TEXT("O Cloudflare baixado não tem assinatura válida."));
        }
        if (!IFileManager::Get().Move(*Path, *Part, true))
            return This->Error(TEXT("Não foi possível instalar o Cloudflare."));
        UE_LOG(LogFutTunnel, Display, TEXT("cloudflared installed"));
        Then();
    });
    Request->ProcessRequest();
}

void FFutTunnel::Launch(const FString& Args)
{
    LogPath = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Cloudflare") /
        (bHost ? TEXT("host.log") : TEXT("client.log")));
    IFileManager::Get().Delete(*LogPath);
    const FString Full = Args + FString::Printf(TEXT(" --loglevel info --logfile \"%s\""), *LogPath);
    UE_LOG(LogFutTunnel, Display, TEXT("cloudflared %s"), *Full);
    Proc = FPlatformProcess::CreateProc(*BinaryPath(), *Full, false, true, true, nullptr, 0, nullptr, nullptr);
    if (!Proc.IsValid()) return Error(TEXT("Não foi possível iniciar o Cloudflare."));
#if PLATFORM_WINDOWS
    // Make sure cloudflared dies together with the game, even if the game crashes.
    if (!Job)
    {
        Job = CreateJobObjectW(nullptr, nullptr);
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION Limits = {};
        Limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        if (Job) SetInformationJobObject((HANDLE)Job, JobObjectExtendedLimitInformation, &Limits, sizeof(Limits));
    }
    if (Job) AssignProcessToJobObject((HANDLE)Job, (HANDLE)Proc.Get());
#endif
}

FString FFutTunnel::ReadLog() const
{
    FString Text;
    TUniquePtr<FArchive> Reader(IFileManager::Get().CreateFileReader(*LogPath, FILEREAD_AllowWrite | FILEREAD_Silent));
    if (!Reader) return Text;
    TArray<uint8> Bytes;
    Bytes.SetNumUninitialized(Reader->TotalSize());
    Reader->Serialize(Bytes.GetData(), Bytes.Num());
    FFileHelper::BufferToString(Text, Bytes.GetData(), Bytes.Num());
    return Text;
}

bool FFutTunnel::Tick(float)
{
    const double Now = FPlatformTime::Seconds();
    const bool bNeedsProc = Step == EStep::WaitUrl || Step == EStep::WaitListener || Step == EStep::Running
        || (Step == EStep::WaitDns && bHost);
    if (bNeedsProc && (!Proc.IsValid() || !FPlatformProcess::IsProcRunning(Proc)))
    {
        FString Last;
        TArray<FString> Lines;
        ReadLog().ParseIntoArrayLines(Lines);
        for (int32 i = Lines.Num() - 1; i >= 0 && Last.IsEmpty(); --i)
            if (Lines[i].Contains(TEXT(" ERR "))) Last = Lines[i];
        UE_LOG(LogFutTunnel, Warning, TEXT("cloudflared exited: %s"), *Last);
        Error(Step == EStep::Running ? TEXT("O túnel Cloudflare foi encerrado.") : TEXT("O Cloudflare não conseguiu abrir o túnel. Tente de novo em instantes."));
        return true;
    }

    switch (Step)
    {
    case EStep::WaitUrl:
    {
        FRegexMatcher Match(FRegexPattern(TEXT("https://([a-z0-9-]+\\.trycloudflare\\.com)")), ReadLog());
        while (Match.FindNext())
        {
            const FString Found = NormalizeHostname(Match.GetCaptureGroup(1));
            if (Found.IsEmpty()) continue;
            Hostname = Found;
            UE_LOG(LogFutTunnel, Display, TEXT("Tunnel hostname %s"), *Hostname);
            Step = EStep::WaitDns;
            Deadline = Now + DnsTimeout;
            NextDns = Now + 3.0;
            OnStatus(TEXT("Publicando a sala na internet…"));
            break;
        }
        if (Step == EStep::WaitUrl && Now > Deadline) Error(TEXT("O Cloudflare demorou demais para criar o túnel."));
        break;
    }
    case EStep::WaitDns:
        if (Now > Deadline) Error(bHost ? TEXT("O endereço da sala ainda não apareceu na internet. Tente de novo.")
            : TEXT("Sala não encontrada. Peça um convite novo: ele muda toda vez que a sala é aberta."));
        else if (!bDnsInFlight && Now >= NextDns) PollDns();
        break;
    case EStep::WaitListener:
        if (ReadLog().Contains(TEXT("Start Websocket listener"))) Finish();
        else if (Now > Deadline) Error(TEXT("O Cloudflare local não respondeu."));
        break;
    default:
        break;
    }
    return true;
}

void FFutTunnel::PollDns()
{
    // Ask Cloudflare's DNS over HTTPS instead of the system resolver: a lookup made before the
    // name exists would leave a negative answer in the Windows DNS cache for several minutes.
    bDnsInFlight = true;
    const uint32 Gen = Generation;
    auto Request = FHttpModule::Get().CreateRequest();
    Request->SetURL((bGoogleDns ? TEXT("https://dns.google/resolve?type=A&name=") : TEXT("https://cloudflare-dns.com/dns-query?type=A&name=")) + Hostname);
    Request->SetHeader(TEXT("Accept"), TEXT("application/dns-json"));
    Request->SetTimeout(5.f);
    TWeakPtr<FFutTunnel> Weak = AsShared();
    Request->OnProcessRequestComplete().BindLambda([Weak, Gen](FHttpRequestPtr, FHttpResponsePtr Response, bool bOk)
    {
        auto This = Weak.Pin();
        if (!This || This->Generation != Gen || This->Step != EStep::WaitDns) return;
        This->bDnsInFlight = false;
        This->NextDns = FPlatformTime::Seconds() + 3.0;
        constexpr int32 NoError = 0, NameDoesNotExist = 3;
        TSharedPtr<FJsonObject> Json;
        int32 Status = INDEX_NONE;
        const bool bAnswered = bOk && Response.IsValid()
            && FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Response->GetContentAsString()), Json) && Json.IsValid()
            && Json->TryGetNumberField(TEXT("Status"), Status) && (Status == NoError || Status == NameDoesNotExist);
        const TArray<TSharedPtr<FJsonValue>>* Answer = nullptr;
        if (bAnswered && Status == NoError && Json->TryGetArrayField(TEXT("Answer"), Answer) && !Answer->IsEmpty())
        {
            UE_LOG(LogFutTunnel, Display, TEXT("%s resolves"), *This->Hostname);
            return This->Resolved();
        }
        // A guest asks both services in turn. The host sticks to one that answers, so that it does not
        // leave "no such name" cached in the other while the name is still being published.
        if (!bAnswered || !This->bHost) This->bGoogleDns = !This->bGoogleDns;
        if (bAnswered) return;
        // Not being able to ask is not the same as the room not existing: after trying both services, go
        // ahead and let cloudflared use the system's DNS. The host tries longer, as its name is brand new.
        if (++This->DnsFailures < (This->bHost ? 4 : 2)) return;
        UE_LOG(LogFutTunnel, Warning, TEXT("Could not look up %s, going ahead without it"), *This->Hostname);
        This->Resolved();
    });
    Request->ProcessRequest();
}

void FFutTunnel::Resolved()
{
    if (bHost) return Finish();
    Port = FreeLoopbackPort();
    if (Port <= 0) return Error(TEXT("Nenhuma porta local livre."));
    Step = EStep::WaitListener;
    Deadline = FPlatformTime::Seconds() + ListenerTimeout;
    OnStatus(TEXT("Conectando pela Cloudflare…"));
    Launch(FString::Printf(TEXT("access tcp --hostname %s --url 127.0.0.1:%d"), *Hostname, Port));
}

void FFutTunnel::Finish()
{
    Step = EStep::Running;
    if (bHost) { if (OnHostReady) OnHostReady(Hostname); }
    else if (OnClientReady) OnClientReady(Port);
}

void FFutTunnel::Error(const FString& Message)
{
    UE_LOG(LogFutTunnel, Warning, TEXT("%s"), *Message);
    FFail Callback = OnFail;
    Stop();
    if (Callback) Callback(Message);
}

void FFutTunnel::Stop()
{
    ++Generation;
    Step = EStep::Idle;
    bDnsInFlight = false;
    DnsFailures = 0;
    bGoogleDns = false;
    if (TickHandle.IsValid())
    {
        FTSTicker::GetCoreTicker().RemoveTicker(TickHandle);
        TickHandle.Reset();
    }
    if (Proc.IsValid())
    {
        if (FPlatformProcess::IsProcRunning(Proc)) FPlatformProcess::TerminateProc(Proc, true);
        FPlatformProcess::CloseProc(Proc);
        Proc.Reset();
    }
#if PLATFORM_WINDOWS
    if (Job) { CloseHandle((HANDLE)Job); Job = nullptr; }
#endif
}
