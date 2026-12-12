// SPDX-License-Identifier: GPLv3-or-later
// TailSONcale - system audio capture. See SystemAudioCapture.h

#if defined(_WIN32)
 // This translation unit needs Windows 10 era WASAPI declarations; the rest of the app keeps WINVER=0x0601.
 #undef WINVER
 #undef _WIN32_WINNT
 #define WINVER 0x0A00
 #define _WIN32_WINNT 0x0A00
#endif

#include "SystemAudioCapture.h"

#if JUCE_WINDOWS
 #include <windows.h>
 #include <objbase.h>
 #include <mmdeviceapi.h>
 #include <audioclient.h>
 #include <mmreg.h>
 #include <ks.h>
 #include <ksmedia.h>
#elif JUCE_LINUX
 #include <dlfcn.h>
#endif

namespace tailsoncale {

#if JUCE_WINDOWS

// The SDK only exposes these when NTDDI_VERSION >= WIN10_FE, but SonoBus builds with WINVER=0x0601
// so that it still starts on older Windows. We declare the (stable, documented) ABI here and resolve
// ActivateAudioInterfaceAsync at runtime, falling back to endpoint loopback if unavailable.
namespace win {
    enum TS_AUDIOCLIENT_ACTIVATION_TYPE { TS_ACTIVATION_TYPE_DEFAULT = 0, TS_ACTIVATION_TYPE_PROCESS_LOOPBACK = 1 };
    enum TS_PROCESS_LOOPBACK_MODE { TS_LOOPBACK_INCLUDE_TARGET_PROCESS_TREE = 0, TS_LOOPBACK_EXCLUDE_TARGET_PROCESS_TREE = 1 };
    struct TS_AUDIOCLIENT_PROCESS_LOOPBACK_PARAMS { DWORD TargetProcessId; TS_PROCESS_LOOPBACK_MODE ProcessLoopbackMode; };
    struct TS_AUDIOCLIENT_ACTIVATION_PARAMS {
        TS_AUDIOCLIENT_ACTIVATION_TYPE ActivationType;
        union { TS_AUDIOCLIENT_PROCESS_LOOPBACK_PARAMS ProcessLoopbackParams; };
    };

    using ActivateFn = HRESULT (STDAPICALLTYPE*) (LPCWSTR, REFIID, PROPVARIANT*, IActivateAudioInterfaceCompletionHandler*, IActivateAudioInterfaceAsyncOperation**);

    class CompletionHandler : public IActivateAudioInterfaceCompletionHandler, public IAgileObject
    {
    public:
        CompletionHandler() { done = CreateEventW (nullptr, TRUE, FALSE, nullptr); }
        virtual ~CompletionHandler() { if (done) CloseHandle (done); }

        ULONG STDMETHODCALLTYPE AddRef() override { return (ULONG) InterlockedIncrement (&refs); }
        ULONG STDMETHODCALLTYPE Release() override
        {
            auto r = InterlockedDecrement (&refs);
            if (r == 0) delete this;
            return (ULONG) r;
        }
        HRESULT STDMETHODCALLTYPE QueryInterface (REFIID riid, void** out) override
        {
            if (riid == __uuidof (IUnknown) || riid == __uuidof (IActivateAudioInterfaceCompletionHandler))
                *out = static_cast<IActivateAudioInterfaceCompletionHandler*> (this);
            else if (riid == __uuidof (IAgileObject))
                *out = static_cast<IAgileObject*> (this);
            else { *out = nullptr; return E_NOINTERFACE; }
            AddRef();
            return S_OK;
        }
        HRESULT STDMETHODCALLTYPE ActivateCompleted (IActivateAudioInterfaceAsyncOperation* op) override
        {
            IUnknown* unk = nullptr;
            HRESULT activateHr = E_FAIL;
            result = op->GetActivateResult (&activateHr, &unk);
            if (SUCCEEDED (result)) result = activateHr;
            if (SUCCEEDED (result) && unk != nullptr)
                result = unk->QueryInterface (__uuidof (IAudioClient), (void**) &client);
            if (unk) unk->Release();
            SetEvent (done);
            return S_OK;
        }

        HANDLE done = nullptr;
        HRESULT result = E_PENDING;
        IAudioClient* client = nullptr;
    private:
        LONG refs = 1;
    };

    template <typename T> struct ComPtr {
        T* p = nullptr;
        ~ComPtr() { if (p) p->Release(); }
        T** operator&() { return &p; }
        T* operator->() const { return p; }
        explicit operator bool() const { return p != nullptr; }
    };

    static juce::String hr (HRESULT h) { return "HRESULT 0x" + juce::String::toHexString ((int) h); }

    static IAudioClient* activateProcessLoopbackExcludingSelf (juce::String& err)
    {
        auto lib = LoadLibraryW (L"Mmdevapi.dll");
        if (! lib) { err = "Mmdevapi.dll not available"; return nullptr; }
        auto fn = (ActivateFn) GetProcAddress (lib, "ActivateAudioInterfaceAsync");
        if (! fn) { err = "ActivateAudioInterfaceAsync not available"; return nullptr; }

        TS_AUDIOCLIENT_ACTIVATION_PARAMS params {};
        params.ActivationType = TS_ACTIVATION_TYPE_PROCESS_LOOPBACK;
        params.ProcessLoopbackParams.TargetProcessId = GetCurrentProcessId();
        params.ProcessLoopbackParams.ProcessLoopbackMode = TS_LOOPBACK_EXCLUDE_TARGET_PROCESS_TREE;

        PROPVARIANT pv {};
        pv.vt = VT_BLOB;
        pv.blob.cbSize = sizeof (params);
        pv.blob.pBlobData = (BYTE*) &params;

        auto* handler = new CompletionHandler();
        IActivateAudioInterfaceAsyncOperation* op = nullptr;
        HRESULT h = fn (L"VAD\\Process_Loopback", __uuidof (IAudioClient), &pv, handler, &op);
        IAudioClient* client = nullptr;

        if (SUCCEEDED (h)) {
            if (WaitForSingleObject (handler->done, 5000) == WAIT_OBJECT_0 && SUCCEEDED (handler->result)) {
                client = handler->client;
                handler->client = nullptr;
            } else {
                err = "process loopback activation failed: " + hr (handler->result);
            }
        } else {
            err = "process loopback not supported (needs Windows 10 2004+): " + hr (h);
        }
        if (handler->client) handler->client->Release();
        if (op) op->Release();
        handler->Release();
        return client;
    }

    static IAudioClient* activateEndpointLoopback (juce::String& err)
    {
        ComPtr<IMMDeviceEnumerator> enumerator;
        HRESULT h = CoCreateInstance (__uuidof (MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof (IMMDeviceEnumerator), (void**) &enumerator);
        if (FAILED (h)) { err = "MMDeviceEnumerator: " + hr (h); return nullptr; }
        ComPtr<IMMDevice> device;
        h = enumerator->GetDefaultAudioEndpoint (eRender, eConsole, &device);
        if (FAILED (h)) { err = "no default render device: " + hr (h); return nullptr; }
        IAudioClient* client = nullptr;
        h = device->Activate (__uuidof (IAudioClient), CLSCTX_ALL, nullptr, (void**) &client);
        if (FAILED (h)) { err = "activate render device: " + hr (h); return nullptr; }
        return client;
    }

    static WAVEFORMATEXTENSIBLE makeFormat (double sampleRate, bool asFloat)
    {
        WAVEFORMATEXTENSIBLE f {};
        f.Format.wFormatTag = WAVE_FORMAT_EXTENSIBLE;
        f.Format.nChannels = 2;
        f.Format.nSamplesPerSec = (DWORD) sampleRate;
        f.Format.wBitsPerSample = asFloat ? 32 : 16;
        f.Format.nBlockAlign = (WORD) (f.Format.nChannels * f.Format.wBitsPerSample / 8);
        f.Format.nAvgBytesPerSec = f.Format.nSamplesPerSec * f.Format.nBlockAlign;
        f.Format.cbSize = sizeof (WAVEFORMATEXTENSIBLE) - sizeof (WAVEFORMATEX);
        f.Samples.wValidBitsPerSample = f.Format.wBitsPerSample;
        f.dwChannelMask = SPEAKER_FRONT_LEFT | SPEAKER_FRONT_RIGHT;
        f.SubFormat = asFloat ? KSDATAFORMAT_SUBTYPE_IEEE_FLOAT : KSDATAFORMAT_SUBTYPE_PCM;
        return f;
    }
}

bool SystemAudioCapture::isSupported() { return true; }

void SystemAudioCapture::captureThreadMain (double sampleRate)
{
    using namespace win;
    juce::Thread::setCurrentThreadName ("TailSONcale capture");
    CoInitializeEx (nullptr, COINIT_MULTITHREADED);

    juce::String err, err2;
    Mode m = Mode::ProcessLoopbackExcludeSelf;
    IAudioClient* client = activateProcessLoopbackExcludingSelf (err);
    if (! client) {
        m = Mode::EndpointLoopback;
        client = activateEndpointLoopback (err2);
    }

    HANDLE evt = CreateEventW (nullptr, FALSE, FALSE, nullptr);
    IAudioCaptureClient* capture = nullptr;
    bool isFloat = true;
    bool ok = false;

    if (client) {
        const DWORD flags = AUDCLNT_STREAMFLAGS_LOOPBACK | AUDCLNT_STREAMFLAGS_EVENTCALLBACK
                          | AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY;
        const REFERENCE_TIME bufferDuration = 200 * 10000; // 200 ms device buffer

        auto fmt = makeFormat (sampleRate, true);
        HRESULT h = client->Initialize (AUDCLNT_SHAREMODE_SHARED, flags, bufferDuration, 0, (WAVEFORMATEX*) &fmt, nullptr);
        if (FAILED (h)) {
            // some drivers / older builds refuse float with AUTOCONVERTPCM: re-activate and try 16 bit
            client->Release();
            client = (m == Mode::ProcessLoopbackExcludeSelf) ? activateProcessLoopbackExcludingSelf (err) : activateEndpointLoopback (err2);
            isFloat = false;
            fmt = makeFormat (sampleRate, false);
            if (client)
                h = client->Initialize (AUDCLNT_SHAREMODE_SHARED, flags, bufferDuration, 0, (WAVEFORMATEX*) &fmt, nullptr);
        }

        if (client && SUCCEEDED (h)) h = client->SetEventHandle (evt);
        if (client && SUCCEEDED (h)) h = client->GetService (__uuidof (IAudioCaptureClient), (void**) &capture);
        if (client && SUCCEEDED (h)) h = client->Start();

        ok = client && SUCCEEDED (h);
        if (! ok) err2 = "WASAPI initialize/start failed: " + hr (h);
    }

    if (! ok) {
        setError ((err.isNotEmpty() ? err + "; " : juce::String()) + err2);
        mode = Mode::None;
        running = false;
    } else {
        mode = m;
        setError (m == Mode::EndpointLoopback
                  ? "Using endpoint loopback (" + err + "). TailSONcale's own output will be captured too - avoid playing received audio on this PC while sending."
                  : juce::String());

        std::vector<float> tmp;
        while (! shouldStop.load()) {
            // the timeout doubles as 10 ms polling in case a loopback stream never signals the event
            WaitForSingleObject (evt, 10);

            UINT32 packet = 0;
            while (SUCCEEDED (capture->GetNextPacketSize (&packet)) && packet > 0) {
                BYTE* data = nullptr; UINT32 frames = 0; DWORD bflags = 0;
                if (FAILED (capture->GetBuffer (&data, &frames, &bflags, nullptr, nullptr))) break;

                tmp.resize ((size_t) frames * 2);
                if ((bflags & AUDCLNT_BUFFERFLAGS_SILENT) || data == nullptr) {
                    std::fill (tmp.begin(), tmp.end(), 0.0f);
                } else if (isFloat) {
                    std::memcpy (tmp.data(), data, sizeof (float) * tmp.size());
                } else {
                    auto* s = (const int16_t*) data;
                    for (size_t i = 0; i < tmp.size(); ++i) tmp[i] = (float) s[i] / 32768.0f;
                }
                capture->ReleaseBuffer (frames);

                bool nonSilent = false;
                for (auto v : tmp) if (std::abs (v) > 1.0e-5f) { nonSilent = true; break; }
                if (nonSilent) lastNonSilentMs = juce::Time::getMillisecondCounter();

                fifo.write (tmp.data(), (int) frames);
            }
        }
        client->Stop();
    }

    if (capture) capture->Release();
    if (client) client->Release();
    if (evt) CloseHandle (evt);
    CoUninitialize();
}

#elif JUCE_LINUX

// PulseAudio "simple" API, loaded at runtime so the binary does not depend on libpulse and simply
// reports capture as unsupported without it. PipeWire provides the same API (pipewire-pulse).
// The declarations mirror the stable public ABI of <pulse/simple.h>.
namespace pulse {
    struct SampleSpec { int format; uint32_t rate; uint8_t channels; };
    struct BufferAttr { uint32_t maxlength, tlength, prebuf, minreq, fragsize; };
    constexpr int sampleFloat32LE = 5;  // PA_SAMPLE_FLOAT32LE
    constexpr int streamRecord = 2;     // PA_STREAM_RECORD

    struct Lib
    {
        using NewFn = void* (*) (const char*, const char*, int, const char*, const char*, const SampleSpec*, const void*, const BufferAttr*, int*);
        using ReadFn = int (*) (void*, void*, size_t, int*);
        using FreeFn = void (*) (void*);
        using StrerrorFn = const char* (*) (int);

        NewFn newFn = nullptr;
        ReadFn readFn = nullptr;
        FreeFn freeFn = nullptr;
        StrerrorFn strerrorFn = nullptr;

        Lib()
        {
            auto* h = dlopen ("libpulse-simple.so.0", RTLD_NOW | RTLD_LOCAL);
            if (h == nullptr) return;
            newFn = (NewFn) dlsym (h, "pa_simple_new");
            readFn = (ReadFn) dlsym (h, "pa_simple_read");
            freeFn = (FreeFn) dlsym (h, "pa_simple_free");
            strerrorFn = (StrerrorFn) dlsym (h, "pa_strerror"); // from libpulse, a dependency of libpulse-simple
        }
        bool ok() const { return newFn && readFn && freeFn; }
        juce::String error (int e) const { return strerrorFn ? juce::String (strerrorFn (e)) : "error " + juce::String (e); }
    };

    static const Lib& lib() { static Lib l; return l; }
}

bool SystemAudioCapture::isSupported() { return pulse::lib().ok(); }

void SystemAudioCapture::captureThreadMain (double sampleRate)
{
    juce::Thread::setCurrentThreadName ("TailSONcale capture");
    const auto& pa = pulse::lib();

    const int chunkFrames = juce::jmax (64, (int) (sampleRate * 0.010)); // 10 ms reads
    pulse::SampleSpec spec { pulse::sampleFloat32LE, (uint32_t) sampleRate, 2 };
    pulse::BufferAttr attr { (uint32_t) -1, (uint32_t) -1, (uint32_t) -1, (uint32_t) -1, (uint32_t) (chunkFrames * 2 * sizeof (float)) };

    // the monitor of the default output = everything played on this computer (resampled by the server)
    int err = 0;
    void* stream = pa.newFn (nullptr, "TailSONcale", pulse::streamRecord, "@DEFAULT_MONITOR@", "System audio capture",
                             &spec, nullptr, &attr, &err);
    if (stream == nullptr) {
        setError ("PulseAudio/PipeWire capture failed: " + pa.error (err));
        mode = Mode::None;
        running = false;
        return;
    }

    mode = Mode::MonitorSource;
    setError ({});

    std::vector<float> tmp ((size_t) chunkFrames * 2);
    while (! shouldStop.load()) {
        if (pa.readFn (stream, tmp.data(), tmp.size() * sizeof (float), &err) < 0) {
            setError ("PulseAudio/PipeWire capture stopped: " + pa.error (err));
            break;
        }

        bool nonSilent = false;
        for (auto v : tmp) if (std::abs (v) > 1.0e-5f) { nonSilent = true; break; }
        if (nonSilent) lastNonSilentMs = juce::Time::getMillisecondCounter();

        fifo.write (tmp.data(), chunkFrames);
    }

    pa.freeFn (stream);
    mode = Mode::None;
    running = false;
}

#else // neither Windows nor Linux

bool SystemAudioCapture::isSupported() { return false; }
void SystemAudioCapture::captureThreadMain (double)
{
    setError ("System audio capture is not implemented on this platform yet");
    running = false;
}

#endif

SystemAudioCapture::SystemAudioCapture() = default;
SystemAudioCapture::~SystemAudioCapture() { stop(); }

bool SystemAudioCapture::start (double sampleRate, int maxBlockSize, int blockSize)
{
    stop();
    if (! isSupported() || sampleRate <= 0) return false;

    // keep ~40 ms plus one *actual* block queued: enough to absorb capture-thread scheduling
    // jitter (WASAPI delivers ~10 ms packets). Using the allocation size here instead of the
    // real block size used to add ~85 ms of needless latency.
    const int target = (int) (sampleRate * 0.040) + (blockSize > 0 ? juce::jmin (blockSize, maxBlockSize) : maxBlockSize);
    fifo.prepare ((int) (sampleRate * 0.5) + maxBlockSize * 4, target, maxBlockSize);

    shouldStop = false;
    running = true;
    mode = Mode::None;
    thread = std::make_unique<std::thread> ([this, sampleRate] { captureThreadMain (sampleRate); });
    return true;
}

void SystemAudioCapture::stop()
{
    shouldStop = true;
    if (thread) {
        if (thread->joinable()) thread->join();
        thread.reset();
    }
    running = false;
    mode = Mode::None;
}

void SystemAudioCapture::setError (const juce::String& e)
{
    const juce::ScopedLock sl (errorLock);
    lastError = e;
}

juce::String SystemAudioCapture::getLastError() const
{
    const juce::ScopedLock sl (errorLock);
    return lastError;
}

juce::String SystemAudioCapture::getModeDescription() const
{
    switch (mode.load()) {
        case Mode::ProcessLoopbackExcludeSelf: return "WASAPI process loopback (excludes TailSONcale)";
        case Mode::EndpointLoopback:           return "WASAPI endpoint loopback (includes own output)";
        case Mode::MonitorSource:              return "PulseAudio/PipeWire monitor of default output (includes own output)";
        default:                               return running.load() ? "starting" : "off";
    }
}

} // namespace tailsoncale
