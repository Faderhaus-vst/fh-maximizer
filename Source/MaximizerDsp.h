#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include <memory>
#include <vector>
#include "TruePeak.h"
#include "Loudness.h"

/**
    DSP von FH Maximizer - ohne JUCE-Processor, damit der Test ihn direkt messen kann.

    Ein Lautmacher fürs Mastering: Gain treibt gegen die Ceiling (Output), Character (0..10) stellt mit einem
    Regler die Regelzeiten ein, der Modus entscheidet, wie begrenzt wird.

    Kette (pro Block, in Stücken von höchstens 512 Samples):
      Lernen (Eingang vor Gain) -> Gain -> Upward (parallel, pegelgleich) -> [4x hoch] Soft Clip [4x runter]
      -> Transient Emphasis -> Kern des Modus -> Ceiling-Wächter -> Delta -> Messung

    Kern je Modus (alles in dB Absenkung je Kanal, Lookahead-Fenster W):
      Geringe Latenz  Spitzenkern, W = 0,25 ms, nur schnelle Release, kleiner Wächter
      Adaptiv 1       Spitzenkern, W = 3 ms: schnelle Release für Transienten, die mit dem Bassanteil länger wird
                      (keine Bassverzerrung), dazu langsamer programmabhängiger Teil (kein Pumpen)
      Adaptiv 2       wie Adaptiv 1, W = 1,5 ms und kürzere schnelle Release: Transienten schärfer
      Psychoakustisch Clipper (2x Oversampling) knapp über der Ceiling vor einem schnellen Kern;
                      Stile Clip / Crisp (Clip-Fehler nur in den Höhen) / Balanced / Pump
      Spektral        10 Bänder (perfekte Rekonstruktion, ohne Latenz): abgesenkt werden nur die Bänder, die in
                      Richtung der Spitze beitragen; Stile Classic / Modern / Transient
      Multiband       wie Spektral mit 4 Bändern, Übergänge und Attack/Release je Band einstellbar

    Ceiling-Wächter (Grundrate): fängt ab, was der Kern übrig lässt - mit True Peak zwischen den Samples.
    Latenz (ganze Samples) = Soft-Clip-Oversampling + [Psycho-Oversampling] + Kern + Wächter; sie hängt nur vom
    Modus und von True Peak ab. Moduswechsel setzt den Zustand zurück.
*/
class MaximizerDsp
{
public:
    enum class Mode { lowLatency, adaptive1, adaptive2, psychoacoustic, spectral, multiband };
    static constexpr int numModes = 6;
    static juce::StringArray modeNames()
    {
        return { "choice.mode.lowlatency", "choice.mode.adaptive1", "choice.mode.adaptive2",
                 "choice.mode.psychoacoustic", "choice.mode.spectral", "choice.mode.multiband" };
    }
    static juce::StringArray psyStyleNames()  { return { "Clip", "Crisp", "choice.psy.balanced", "choice.psy.pump" }; }
    static juce::StringArray specStyleNames() { return { "choice.spec.classic", "Modern", "Transient" }; }
    static juce::StringArray clipStyleNames() { return { "choice.clip.light", "choice.clip.moderate", "choice.clip.heavy" }; }

    static constexpr int numBandsSpectral = 10, numBandsMulti = 4, maxBands = 10;

    struct Settings
    {
        float gainDb = 0.0f;          // 0..24
        float outputDb = -1.0f;       // Ceiling, -20..0
        float character = 5.0f;       // 0 (Clipping) .. 10 (sehr langsam)
        int mode = (int) Mode::adaptive1;
        int psyStyle = 2;             // Balanced
        int specStyle = 1;            // Modern
        bool truePeak = true;

        float upwardDb = 0.0f;        // 0..12
        float softClip = 0.0f;        // 0..1 (0 = aus)
        int clipStyle = 1;            // Light / Moderate / Heavy
        float transient = 0.0f;       // 0..1 (bis +6 dB auf Anschläge)

        float independenceTransient = 0.0f;   // 0..1 (0 = verlinkt)
        float independenceSustain = 0.0f;     // 0..1
        bool delta = false;

        std::array<float, 3> crossoverHz { 120.0f, 1000.0f, 6000.0f };
        std::array<float, 4> bandAttackMs { 2.0f, 1.0f, 0.5f, 0.2f };
        std::array<float, 4> bandReleaseMs { 250.0f, 150.0f, 80.0f, 40.0f };
    };

    /** Release-Grundzeit aus Character: 1 ms bei 0, 32 ms bei 5, 1 s bei 10. */
    static float characterReleaseMs (float character) noexcept
    {
        return std::pow (10.0f, juce::jlimit (0.0f, 10.0f, character) * 0.3f);
    }

    /** Mittenfrequenzen der 10 Spektral-Bänder (Übergänge dazwischen, Oktavabstand). */
    static const std::array<float, numBandsSpectral - 1>& spectralCrossovers()
    {
        static const std::array<float, numBandsSpectral - 1> hz { 60.0f, 120.0f, 250.0f, 500.0f, 1000.0f,
                                                                  2000.0f, 4000.0f, 8000.0f, 13000.0f };
        return hz;
    }

    //--- Lernen auf Ziel-LUFS -------------------------------------------------------------
    enum LearnState { learnIdle, learnMeasuring, learnDone, learnFailed };
    void startLearning (double seconds = 5.0) noexcept { learnRequest.store ((float) seconds); }
    std::atomic<int> learnState { learnIdle };
    std::atomic<float> learnedLufs { LoudnessMeter::silentLufs };
    std::atomic<float> learnProgress { 0.0f };
    static float gainForTarget (float inputLufs, float targetLufs) noexcept
    {
        return juce::jlimit (0.0f, 24.0f, targetLufs - inputLufs);
    }

    static constexpr int chunk = 512;

    void prepare (double sampleRate, int maxBlockSize, int numChannels);
    void reset();
    void process (juce::AudioBuffer<float>&, const Settings&);

    /** Latenz in Samples für diese Einstellungen (so wie process() sie anwendet). */
    int latencyFor (const Settings&) const noexcept;
    int getLatencySamples() const noexcept { return latency; }

    /** Samples, in denen der Wächter mehr als 0,1 dB absenken musste (Test). */
    juce::int64 getGuardActivity() const noexcept { return guardActive; }

    //--- Anzeige ---------------------------------------------------------------------------
    struct Column { float outPeak = 0.0f, inPeak = 0.0f, grDb = 0.0f, upDb = 0.0f; };
    static constexpr int columnsPerSecond = 100;
    int readColumns (Column* dest, int maxColumns) noexcept;

    /** Spektrum: Eingang (nach Gain) und Ausgang, Mono-Summe; über 50 kHz Abtastrate jedes 2. Sample. */
    struct SpectrumSample { float in = 0.0f, out = 0.0f; };
    int readSpectrum (SpectrumSample* dest, int maxSamples) noexcept;
    double getSpectrumRate() const noexcept { return sampleRate / spectrumDecimation; }

    LoudnessMeter loudness;
    std::atomic<float> truePeakHold { 0.0f };
    std::array<std::atomic<float>, 2> reductionNow {};           // größte Absenkung je Kanal seit dem Abholen
    std::array<std::atomic<float>, maxBands> bandReductionNow {}; // Spektral/Multiband: je Band
    std::atomic<int> activeBands { 0 };
    void resetMeters() noexcept { loudness.requestReset(); truePeakResetRequested.store (true); }

private:
    //==============================================================================
    struct SlidingMax
    {
        void prepare (int maxWindow);
        void setWindow (int w) noexcept { window = juce::jlimit (1, (int) value.size() - 1, w); reset(); }
        void reset() noexcept { head = size = 0; n = 0; }
        float push (float x) noexcept;

        int window = 1, head = 0, size = 0;
        juce::int64 n = 0;
        std::vector<float> value;
        std::vector<juce::int64> index;
    };

    struct Box
    {
        void prepare (int maxWindow) { ring.assign ((size_t) juce::jmax (1, maxWindow), 0.0f); }
        void setWindow (int w) noexcept { window = juce::jlimit (1, (int) ring.size(), w); reset(); }
        void reset() noexcept { std::fill (ring.begin(), ring.end(), 0.0f); sum = 0.0; pos = 0; count = 0; }
        float push (float x) noexcept
        {
            sum += (double) x - (double) ring[(size_t) pos];
            ring[(size_t) pos] = x;
            pos = (pos + 1) % window;
            if (++count >= 65536)
            {
                count = 0;
                sum = 0.0;
                for (int k = 0; k < window; ++k)
                    sum += ring[(size_t) k];
            }
            return (float) juce::jmax (0.0, sum / (double) window);
        }

        std::vector<float> ring;
        double sum = 0.0;
        int window = 1, pos = 0, count = 0;
    };

    struct Delay
    {
        void prepare (int maxDelay) { ring.assign ((size_t) maxDelay + 1, 0.0f); }
        void setDelay (int d) noexcept { delay = juce::jlimit (0, (int) ring.size() - 1, d); reset(); }
        void reset() noexcept { std::fill (ring.begin(), ring.end(), 0.0f); pos = 0; }
        float push (float x) noexcept
        {
            if (delay == 0)
                return x;
            const int size = (int) ring.size();
            ring[(size_t) pos] = x;
            const float y = ring[(size_t) ((pos - delay + size) % size)];
            pos = (pos + 1) % size;
            return y;
        }

        std::vector<float> ring;
        int delay = 0, pos = 0;
    };

    /** Spitzenkern bzw. Wächter (Aufbau wie in PB Limiter 2): req -> gleitendes Maximum -> schnell/langsam -> Mittelwert. */
    struct PeakStage
    {
        struct Params
        {
            float targetDb = 0.0f;
            float linkTransients = 1.0f, linkSustain = 1.0f;
            float fastReleaseCoef = 0.0f;
            const float* fastReleaseCoefs = nullptr;   // optional je Sample (Adaptiv: Bassanteil)
            bool useSlow = false;
            float slowAttackCoef = 0.0f, slowReleaseLogCoef = -0.001f, programDependency = 0.0f;
        };

        void prepare (int maxWindow, int phases, int halfTaps);
        void configure (int window, bool plateau, bool estimate);
        void reset();
        int getDelay() const noexcept { return delay; }
        void process (float* const* ch, int numCh, int n, const Params&, float* grOut, float* grCh0, float* grCh1) noexcept;

        std::array<PeakInterpolator, 2> estimator;
        std::array<SlidingMax, 2> hold;
        std::array<Box, 2> box;
        std::array<Delay, 2> audio;
        std::array<float, 2> fast {}, slow {};
        int estimatorHalf = 1;
        bool useEstimator = false;
        int delay = 0;
    };

    /** Bandkern (Spektral, Multiband): Bänder als Differenzen von Linkwitz-Riley-Tiefpässen (Summe = Eingang,
        keine Latenz); abgesenkt werden die Bänder, die zur Spitze beitragen. */
    struct BandStage
    {
        struct Biquad
        {
            float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f;
            std::array<float, 2> z1 {}, z2 {};
            float process (float x, int c) noexcept
            {
                const float y = b0 * x + z1[(size_t) c];
                z1[(size_t) c] = b1 * x - a1 * y + z2[(size_t) c];
                z2[(size_t) c] = b2 * x - a2 * y;
                return y;
            }
            void reset() noexcept { z1 = {}; z2 = {}; }
        };

        struct Params
        {
            float targetDb = 0.0f;
            float exponent = 1.0f;   // 1 = gleichmäßig über die beitragenden Bänder, 2 = vor allem die stärksten
            float linkTransients = 1.0f, linkSustain = 1.0f;
            std::array<float, maxBands> attackCoef {}, releaseCoef {};
        };

        void prepare (double sampleRate, int maxWindow);
        void configure (int numBands, int window);
        void setCrossovers (const float* hz, int count) noexcept;   // count = bands - 1, aufsteigend
        void reset();
        int getDelay() const noexcept { return window - 1; }
        void process (float* const* ch, int numCh, int n, const Params&, float* grOut, float* grCh0, float* grCh1,
                      float* bandGrMax) noexcept;

        double fs = 44100.0;
        int bands = 4, window = 1;
        std::array<float, maxBands - 1> currentHz {};
        std::array<std::array<Biquad, 2>, maxBands - 1> lowpass;   // LR4 = zwei Butterworth 2. Ordnung
        std::array<std::array<SlidingMax, 2>, maxBands> hold;
        std::array<std::array<Box, 2>, maxBands> box;
        std::array<std::array<Delay, 2>, maxBands> audio;
        std::array<std::array<float, 2>, maxBands> env {};
    };

    //==============================================================================
    struct Structure { int mode; bool truePeak; };
    Structure structureFor (const Settings&) const noexcept;
    int lookaheadFor (int mode) const noexcept;
    void configure (const Settings&);
    void processChunk (float* const* ch, int numCh, int n, const Settings&);
    void pushColumns (int numCh, float* const* ch, int n) noexcept;

    /** Weiche Begrenzung auf 'ceiling': linear bis knee * ceiling, darüber tanh-Knie. */
    static float clipCurve (float x, float ceiling, float knee) noexcept;

    double sampleRate = 44100.0;
    int channels = 2;
    int latency = 0;
    Structure current { -1, false };

    std::unique_ptr<juce::dsp::Oversampling<float>> clipOs, psyOs;
    int clipOsLatency = 0, psyOsLatency = 0;
    PeakStage peak, guard, guardSmall;   // guardSmall: Geringe Latenz (kurzes True-Peak-Fenster)
    BandStage bandStage;
    PeakStage& activeGuard() noexcept { return current.mode == (int) Mode::lowLatency ? guardSmall : guard; }
    int coreDelayFor (const Structure&) const noexcept;
    int guardDelayFor (const Structure&) const noexcept;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> inputGain { 1.0f };
    juce::SmoothedValue<float> outputDb { -1.0f }, upwardAmount { 0.0f }, clipAmount { 0.0f },
                               transientAmount { 0.0f }, deltaMix { 0.0f };
    bool first = true;

    // Upward
    float upEnv = 0.0f, upAttackCoef = 0.0f, upReleaseCoef = 0.0f;
    // Transienten
    std::array<float, 2> trFast {}, trSlow {};
    float trReleaseCoef = 0.0f, trSlowAttackCoef = 0.0f;
    // Adaptiv: Bassanteil
    float bassLpCoef = 0.0f, bassLp = 0.0f, envLow = 0.0f, envAll = 0.0f, bassEnvCoef = 0.0f;
    // Psycho Crisp: Hochpass auf den Clip-Fehler (2x Rate)
    std::array<float, 2> crispX {}, crispY {};
    float crispCoef = 0.0f;

    // Delta: Referenz (nach Gain), auf die Kette ausgerichtet
    std::array<Delay, 2> refPreDelay, refPostDelay;
    std::array<std::vector<float>, 2> ref;

    // Lernen
    LoudnessMeter learnMeter;
    std::atomic<float> learnRequest { 0.0f };
    juce::int64 learnLeft = 0, learnTotal = 1;
    std::vector<float> learnBuf;

    std::array<PeakInterpolator, 2> meterTp;
    std::atomic<bool> truePeakResetRequested { false };
    float truePeakMax = 0.0f;
    juce::int64 guardActive = 0;

    std::vector<float> coreGr, coreGr0, coreGr1, guardGr, guardGr0, guardGr1, inPeakBuf, upBuf, releaseCoefs;
    std::array<float, maxBands> bandGrBlock {};

    static constexpr int fifoSize = 4096;
    std::array<Column, fifoSize> fifo;
    juce::AbstractFifo columnFifo { fifoSize };
    int columnLength = 480, columnPos = 0;
    Column col;
    std::array<float, 64> inHistory {}, upHistory {};
    int inHistoryPos = 0;

    static constexpr int spectrumFifoSize = 16384;
    std::vector<SpectrumSample> spectrumBuf = std::vector<SpectrumSample> (spectrumFifoSize);
    juce::AbstractFifo spectrumFifo { spectrumFifoSize };
    int spectrumDecimation = 1, spectrumPhase = 0;
    std::vector<float> spectrumIn;
};
