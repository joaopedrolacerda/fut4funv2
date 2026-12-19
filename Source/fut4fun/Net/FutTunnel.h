#pragma once
#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "HAL/PlatformProcess.h"

/**
 * Cloudflare quick tunnel (trycloudflare.com) for online rooms.
 *
 * Host:   cloudflared tunnel --url tcp://127.0.0.1:<GamePort>      -> publishes <name>.trycloudflare.com
 * Client: cloudflared access tcp --hostname <name> --url 127.0.0.1:<LocalPort>
 *
 * The game's WebSocketNetDriver (TCP) runs through the tunnel. cloudflared.exe is downloaded
 * on demand from Cloudflare's GitHub releases and must carry a valid "Cloudflare, Inc." signature.
 */
class FFutTunnel : public TSharedFromThis<FFutTunnel>
{
public:
    using FStatus = TFunction<void(const FString& Status)>;
    using FFail = TFunction<void(const FString& Error)>;

    ~FFutTunnel();

    /** Opens a public tunnel to a local TCP port. OnReady receives the public hostname, once it resolves in DNS. */
    void StartHost(int32 GamePort, FStatus OnStatus, TFunction<void(const FString& Hostname)> OnReady, FFail OnFail);
    /** Opens a local TCP listener bridged to a host's tunnel. OnReady receives the local port to connect to. */
    void StartClient(const FString& Hostname, FStatus OnStatus, TFunction<void(int32 LocalPort)> OnReady, FFail OnFail);
    void Stop();
    bool IsActive() const { return Step != EStep::Idle && Step != EStep::Running; }

    /** Accepts "name.trycloudflare.com", "https://name.trycloudflare.com/" etc. Returns empty if not a quick tunnel host. */
    static FString NormalizeHostname(const FString& Input);

private:
    enum class EStep : uint8 { Idle, Downloading, WaitUrl, WaitDns, WaitListener, Running };

    void EnsureBinary(TFunction<void()> Then);
    void Launch(const FString& Args);
    bool Tick(float);
    void PollDns();
    void Resolved();
    void Finish();
    void Error(const FString& Message);
    FString ReadLog() const;

    static FString BinaryPath();
    static bool VerifySignature(const FString& Path);

    EStep Step = EStep::Idle;
    bool bHost = false;
    uint32 Generation = 0;
    int32 Port = 0;
    FString Hostname;
    FString LogPath;
    double Deadline = 0;
    double NextDns = 0;
    bool bDnsInFlight = false;
    /** Lookups that got no usable answer: blocked by a network, antivirus or VPN. */
    int32 DnsFailures = 0;
    bool bGoogleDns = false;
    FProcHandle Proc;
    void* Job = nullptr;
    FTSTicker::FDelegateHandle TickHandle;

    FStatus OnStatus;
    FFail OnFail;
    TFunction<void(const FString&)> OnHostReady;
    TFunction<void(int32)> OnClientReady;
};
