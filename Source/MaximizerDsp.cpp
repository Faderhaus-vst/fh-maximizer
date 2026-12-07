#include "MaximizerDsp.h"

using namespace juce;

namespace
{
    constexpr int coreEstimatorPhases = 8, coreEstimatorHalf = 12;     // Spitzenkern mit True Peak (Adaptiv, Psycho)
    constexpr int guardPhases = 16, guardHalf = 32, guardWindowTp = 32, guardWindow = 8;
    constexpr int smallGuardHalf = 6, smallGuardWindowTp = 8, smallGuardWindow = 4;   // Geringe Latenz
    constexpr float guardReleaseMs = 20.0f;
    constexpr double maxLookaheadMs = 3.0;

    inline float dbToGain (float db) noexcept { return std::exp (db * 0.11512925465f); }
    inline float gainToDb (float g) noexcept  { return 8.6858896381f * std::log (g); }

    inline float coefFor (double ms, double rate) noexcept
    {
        return ms <= 0.0 ? 0.0f : (float) std::exp (-1.0 / (ms * 0.001 * rate));
    }

    /** Regelzeiten des Spitzenkerns je Modus (R = Release-Grundzeit aus Character, in ms). */
    struct PeakShape
    {
        float fastMs, bassMs;            // schnelle Release; + bassMs * Bassanteil (0 = nicht adaptiv)
        bool slow;
        float slowAttackMs, slowReleaseMs, programDependency;
        bool forceSustainLink;
    };

    PeakShape peakShapeFor (int mode, int psyStyle, float R) noexcept
    {
        using M = MaximizerDsp::Mode;
        switch ((M) mode)
        {
            case M::lowLatency: return { 0.5f * R + 0.3f, 0.0f, false, 0.0f, 0.0f, 0.0f, false };
            case M::adaptive1:  return { 0.25f * R + 0.5f, 30.0f + 0.3f * R, true, 2.0f + 0.5f * R, 40.0f + 3.0f * R, 1.0f, false };
            case M::adaptive2:  return { 0.12f * R + 0.3f, 30.0f + 0.3f * R, true, 1.0f + 0.3f * R, 30.0f + 2.5f * R, 0.8f, false };
            case M::psychoacoustic:
                switch (jlimit (0, 3, psyStyle))
                {
                    case 0:  return { 0.1f * R + 0.2f, 0.0f, false, 0.0f, 0.0f, 0.0f, false };                           // Clip
                    case 1:  return { 0.2f * R + 0.3f, 0.0f, true, 2.0f + 0.3f * R, 30.0f + R, 0.5f, false };           // Crisp
                    case 3:  return { 0.5f * R + 2.0f, 0.0f, true, 5.0f + R, 120.0f + 4.0f * R, 0.0f, true };           // Pump
                    default: return { 0.3f * R + 0.5f, 30.0f + 0.3f * R, true, 3.0f + 0.5f * R, 50.0f + 2.0f * R, 1.0f, false }; // Balanced
                }
            default: break;
        }
        return { 1.0f, 0.0f, false, 0.0f, 0.0f, 0.0f, false };
    }

    /** Psycho-Clipper je Stil: Schwelle über der Ceiling (dB), Knie, Clip-Fehler nur in den Höhen. */
    struct PsyClip { bool active; float headroomDb, knee; bool highOnly; };
    PsyClip psyClipFor (int style) noexcept
    {
        switch (jlimit (0, 3, style))
        {
            case 0:  return { true, 0.3f, 0.9f, false };   // Clip
            case 1:  return { true, 1.0f, 0.7f, true };    // Crisp
            case 3:  return { false, 0.0f, 1.0f, false };  // Pump
            default: return { true, 2.0f, 0.6f, false };   // Balanced
        }
    }

    float clipKneeFor (int style) noexcept
    {
        static constexpr float knees[] = { 0.8f, 0.6f, 0.35f };   // Light, Moderate, Heavy
        return knees[jlimit (0, 2, style)];
    }
}

//==============================================================================
void MaximizerDsp::SlidingMax::prepare (int maxWindow)
{
    value.assign ((size_t) maxWindow + 2, 0.0f);
    index.assign ((size_t) maxWindow + 2, 0);
    window = 1;
    reset();
}

float MaximizerDsp::SlidingMax::push (float x) noexcept
{
    const int cap = (int) value.size();
    while (size > 0 && value[(size_t) ((head + size - 1) % cap)] <= x)
        --size;
    const int slot = (head + size) % cap;
    value[(size_t) slot] = x;
    index[(size_t) slot] = n;
    ++size;
    while (index[(size_t) head] <= n - window)
    {
        head = (head + 1) % cap;
        --size;
    }
    ++n;
    return value[(size_t) head];
}

//==============================================================================
void MaximizerDsp::PeakStage::prepare (int maxWindow, int phases, int halfTaps)
{
    estimatorHalf = halfTaps;
    for (auto& e : estimator)
        e.prepare (phases, halfTaps, true, true);
    for (auto& h : hold)
        h.prepare (maxWindow + 2 * halfTaps);
    for (auto& b : box)
        b.prepare (maxWindow);
    for (auto& a : audio)
        a.prepare (maxWindow + 2 * halfTaps + 1);
    configure (1, false, false);
}

void MaximizerDsp::PeakStage::configure (int window, bool plateau, bool estimate)
{
    useEstimator = estimate;
    const int hd = useEstimator ? estimatorHalf : 0;
    const int hp = plateau ? hd : 0;
    for (auto& h : hold)
        h.setWindow (window + 2 * hp);
    for (auto& b : box)
        b.setWindow (window);
    delay = hd + hp + window - 1;
    for (auto& a : audio)
        a.setDelay (delay);
    reset();
}

void MaximizerDsp::PeakStage::reset()
{
    for (auto& e : estimator) e.reset();
    for (auto& h : hold)      h.reset();
    for (auto& b : box)       b.reset();
    for (auto& a : audio)     a.reset();
    fast = {};
    slow = {};
}

void MaximizerDsp::PeakStage::process (float* const* ch, int numCh, int n, const Params& p,
                                       float* grOut, float* grCh0, float* grCh1) noexcept
{
    const float targetLin = dbToGain (p.targetDb);
    const float slowReleaseCoef = std::exp (p.slowReleaseLogCoef);

    for (int i = 0; i < n; ++i)
    {
        float req[2] = { 0.0f, 0.0f }, maxReq = 0.0f;
        for (int c = 0; c < numCh; ++c)
        {
            const float x = ch[c][i];
            const float d = useEstimator ? estimator[(size_t) c].push (x) : std::abs (x);
            req[c] = d > targetLin ? gainToDb (d) - p.targetDb : 0.0f;
            maxReq = jmax (maxReq, req[c]);
        }

        // Hüllkurven je Kanal unverlinkt; verlinkt wird danach: Transienten (schneller Teil) und Sustain
        // (langsamer Teil) getrennt. Verlinkt ist jeder Wert >= dem eigenen, die Spitze bleibt also erfasst.
        juce::ignoreUnused (maxReq);
        const float fastCoef = p.fastReleaseCoefs != nullptr ? p.fastReleaseCoefs[i] : p.fastReleaseCoef;
        float maxFast = 0.0f;
        for (int c = 0; c < numCh; ++c)
        {
            const float t = hold[(size_t) c].push (req[c]);
            auto& f = fast[(size_t) c];
            f = t >= f ? t : t + (f - t) * fastCoef;
            maxFast = jmax (maxFast, f);
        }

        float gr = 0.0f;
        for (int c = 0; c < numCh; ++c)
        {
            const float own = fast[(size_t) c];
            float e = own + p.linkTransients * (maxFast - own);
            if (p.useSlow)
            {
                const float fl = own + p.linkSustain * (maxFast - own);
                auto& s = slow[(size_t) c];
                if (fl > s)
                {
                    s = fl + (s - fl) * p.slowAttackCoef;
                }
                else
                {
                    // programmabhängig: tiefe, lange Absenkung kehrt langsamer zurück (weniger Pumpen)
                    const float coef = p.programDependency > 0.0f
                                         ? std::exp (p.slowReleaseLogCoef / (1.0f + p.programDependency * jmin (s, 12.0f) / 6.0f))
                                         : slowReleaseCoef;
                    s = fl + (s - fl) * coef;
                }
                e = jmax (e, s);
            }

            const float g = box[(size_t) c].push (e);
            gr = jmax (gr, g);
            if (c == 0 && grCh0 != nullptr) grCh0[i] = g;
            if (c == 1 && grCh1 != nullptr) grCh1[i] = g;
            const float delayed = audio[(size_t) c].push (ch[c][i]);
            ch[c][i] = g > 0.0f ? delayed * dbToGain (-g) : delayed;
        }
        if (numCh == 1 && grCh1 != nullptr)
            grCh1[i] = grCh0 != nullptr ? grCh0[i] : gr;

        if (grOut != nullptr)
            grOut[i] = gr;
    }
}

//==============================================================================
void MaximizerDsp::BandStage::prepare (double sampleRate, int maxWindow)
{
    fs = sampleRate;
    for (auto& band : hold)  for (auto& h : band) h.prepare (maxWindow);
    for (auto& band : box)   for (auto& b : band) b.prepare (maxWindow);
    for (auto& band : audio) for (auto& a : band) a.prepare (maxWindow);
    currentHz.fill (0.0f);
    configure (4, 1);
}

void MaximizerDsp::BandStage::configure (int numBands, int w)
{
    bands = jlimit (2, maxBands, numBands);
    window = jmax (1, w);
    for (auto& band : hold)  for (auto& h : band) h.setWindow (window);
    for (auto& band : box)   for (auto& b : band) b.setWindow (window);
    for (auto& band : audio) for (auto& a : band) a.setDelay (window - 1);
    currentHz.fill (0.0f);
    reset();
}

void MaximizerDsp::BandStage::setCrossovers (const float* hz, int count) noexcept
{
    for (int k = 0; k < jmin (count, maxBands - 1); ++k)
    {
        const float f = jlimit (20.0f, (float) (fs * 0.45), hz[k]);
        if (std::abs (f - currentHz[(size_t) k]) < 0.01f)
            continue;
        currentHz[(size_t) k] = f;

        // Butterworth 2. Ordnung (Q = 1/sqrt 2), zweimal hintereinander = Linkwitz-Riley 4. Ordnung
        const double w0 = MathConstants<double>::twoPi * f / fs;
        const double cw = std::cos (w0), alpha = std::sin (w0) / (2.0 * 0.70710678);
        const double a0 = 1.0 + alpha;
        for (auto& bq : lowpass[(size_t) k])
        {
            bq.b0 = (float) ((1.0 - cw) * 0.5 / a0);
            bq.b1 = (float) ((1.0 - cw) / a0);
            bq.b2 = bq.b0;
            bq.a1 = (float) (-2.0 * cw / a0);
            bq.a2 = (float) ((1.0 - alpha) / a0);
        }
    }
}

void MaximizerDsp::BandStage::reset()
{
    for (auto& lp : lowpass) for (auto& bq : lp) bq.reset();
    for (auto& band : hold)  for (auto& h : band) h.reset();
    for (auto& band : box)   for (auto& b : band) b.reset();
    for (auto& band : audio) for (auto& a : band) a.reset();
    for (auto& e : env) e = {};
}

void MaximizerDsp::BandStage::process (float* const* ch, int numCh, int n, const Params& p,
                                       float* grOut, float* grCh0, float* grCh1, float* bandGrMax) noexcept
{
    const float targetLin = dbToGain (p.targetDb);
    const int nb = bands;

    float b[2][maxBands], req[2][maxBands];

    for (int i = 0; i < n; ++i)
    {
        // 1) Bänder: Differenzen aufeinanderfolgender LR4-Tiefpässe (Summe = Eingang, Bit für Bit bis auf Rundung)
        for (int c = 0; c < numCh; ++c)
        {
            const float x = ch[c][i];
            float prev = 0.0f;
            for (int k = 0; k < nb - 1; ++k)
            {
                auto& lp = lowpass[(size_t) k];
                const float l = lp[1].process (lp[0].process (x, c), c);
                b[c][k] = l - prev;
                prev = l;
            }
            b[c][nb - 1] = x - prev;

            // 2) Absenkung je Band: nur Bänder, die in Richtung der Spitze beitragen
            for (int k = 0; k < nb; ++k)
                req[c][k] = 0.0f;
            const float ax = std::abs (x);
            if (ax > targetLin)
            {
                const float excess = ax - targetLin;
                const float sign = x >= 0.0f ? 1.0f : -1.0f;
                float positive = 0.0f, smallest = 1.0e30f;
                for (int k = 0; k < nb; ++k)
                {
                    const float con = b[c][k] * sign;
                    if (con > 0.0f)
                    {
                        positive += con;
                        smallest = jmin (smallest, con);
                    }
                }
                if (positive > 1.0e-9f)
                {
                    float frac[maxBands] {};
                    if (p.exponent <= 1.0f)
                    {
                        const float a = jmin (0.999f, excess / positive);
                        for (int k = 0; k < nb; ++k)
                            frac[k] = b[c][k] * sign > 0.0f ? a : 0.0f;
                    }
                    else
                    {
                        // Anteil proportional zum Beitrag (stärkste Bänder zuerst): sum con * min(1, beta * con) = excess
                        float lo = 0.0f, hi = 1.0f / jmax (smallest, 1.0e-9f);
                        for (int it = 0; it < 22; ++it)
                        {
                            const float mid = 0.5f * (lo + hi);
                            float sum = 0.0f;
                            for (int k = 0; k < nb; ++k)
                            {
                                const float con = b[c][k] * sign;
                                if (con > 0.0f)
                                    sum += con * jmin (1.0f, mid * con);
                            }
                            (sum < excess ? lo : hi) = mid;
                        }
                        for (int k = 0; k < nb; ++k)
                        {
                            const float con = b[c][k] * sign;
                            frac[k] = con > 0.0f ? jmin (0.999f, hi * con) : 0.0f;
                        }
                    }
                    for (int k = 0; k < nb; ++k)
                        req[c][k] = frac[k] > 0.0f ? -gainToDb (1.0f - frac[k]) : 0.0f;
                }
            }
        }

        // 3) Stereo-Link (Transienten), gleitendes Maximum, Link (Sustain), Hüllkurve, Mittelwert, Ausgang
        float weighted[2] = { 0.0f, 0.0f }, magnitude[2] = { 0.0f, 0.0f };
        float out[2] = { 0.0f, 0.0f };
        for (int k = 0; k < nb; ++k)
        {
            // Hüllkurve je Kanal unverlinkt; Transienten-Link auf das gehaltene Maximum, Sustain-Link auf die Hüllkurve
            float held[2] = { 0.0f, 0.0f };
            for (int c = 0; c < numCh; ++c)
            {
                held[c] = hold[(size_t) k][(size_t) c].push (req[c][k]);
                auto& e = env[(size_t) k][(size_t) c];
                e = held[c] > e ? held[c] + (e - held[c]) * p.attackCoef[(size_t) k] : held[c] + (e - held[c]) * p.releaseCoef[(size_t) k];
            }
            // schneller Teil = gehaltenes Maximum (mit Attack: die Hüllkurve, sonst ginge die Attack verloren)
            const bool slowAttack = p.attackCoef[(size_t) k] > 0.0f;
            float fastPart[2] = { 0.0f, 0.0f };
            for (int c = 0; c < numCh; ++c)
                fastPart[c] = slowAttack ? env[(size_t) k][(size_t) c] : held[c];
            const float maxFastPart = numCh > 1 ? jmax (fastPart[0], fastPart[1]) : fastPart[0];
            const float maxEnv = numCh > 1 ? jmax (env[(size_t) k][0], env[(size_t) k][1]) : env[(size_t) k][0];

            for (int c = 0; c < numCh; ++c)
            {
                const float e = env[(size_t) k][(size_t) c];
                const float target = jmax (fastPart[c] + p.linkTransients * (maxFastPart - fastPart[c]),
                                           e + p.linkSustain * (maxEnv - e));
                const float g = box[(size_t) k][(size_t) c].push (target);
                const float delayed = audio[(size_t) k][(size_t) c].push (b[c][k]);
                const float gain = g > 0.0f ? dbToGain (-g) : 1.0f;
                out[c] += delayed * gain;
                weighted[c] += std::abs (delayed) * gain;
                magnitude[c] += std::abs (delayed);
                bandGrMax[k] = jmax (bandGrMax[k], g);
            }
        }

        float gr = 0.0f;
        for (int c = 0; c < numCh; ++c)
        {
            ch[c][i] = out[c];
            // wirksame Absenkung: mit dem Betrag der Bänder gewichtet
            const float g = magnitude[c] > 1.0e-9f ? jmax (0.0f, -gainToDb (jmax (1.0e-6f, weighted[c] / magnitude[c]))) : 0.0f;
            gr = jmax (gr, g);
            if (c == 0 && grCh0 != nullptr) grCh0[i] = g;
            if (c == 1 && grCh1 != nullptr) grCh1[i] = g;
        }
        if (numCh == 1 && grCh1 != nullptr && grCh0 != nullptr)
            grCh1[i] = grCh0[i];
        if (grOut != nullptr)
            grOut[i] = gr;
    }
}

//==============================================================================
float MaximizerDsp::clipCurve (float x, float ceiling, float knee) noexcept
{
    const float a = std::abs (x);
    const float theta = knee * ceiling, span = ceiling - theta;
    if (a <= theta || span <= 1.0e-9f)
        return a <= ceiling ? x : std::copysign (ceiling, x);
    return std::copysign (theta + span * std::tanh ((a - theta) / span), x);
}

int MaximizerDsp::lookaheadFor (int mode) const noexcept
{
    static constexpr double ms[] = { 0.25, 3.0, 1.5, 1.5, 3.0, 3.0 };
    return jmax (1, (int) std::lround (ms[jlimit (0, numModes - 1, mode)] * 0.001 * sampleRate));
}

MaximizerDsp::Structure MaximizerDsp::structureFor (const Settings& s) const noexcept
{
    return { jlimit (0, numModes - 1, s.mode), s.truePeak };
}

int MaximizerDsp::coreDelayFor (const Structure& st) const noexcept
{
    const int w = lookaheadFor (st.mode);
    const bool estimates = st.truePeak && st.mode >= (int) Mode::adaptive1 && st.mode <= (int) Mode::psychoacoustic;
    return (estimates ? coreEstimatorHalf : 0) + w - 1;
}

int MaximizerDsp::guardDelayFor (const Structure& st) const noexcept
{
    const bool small = st.mode == (int) Mode::lowLatency;
    if (st.truePeak)
        return small ? 2 * smallGuardHalf + smallGuardWindowTp - 1 : 2 * guardHalf + guardWindowTp - 1;
    return (small ? smallGuardWindow : guardWindow) - 1;
}

int MaximizerDsp::latencyFor (const Settings& s) const noexcept
{
    const auto st = structureFor (s);
    return clipOsLatency + (st.mode == (int) Mode::psychoacoustic ? psyOsLatency : 0) + coreDelayFor (st) + guardDelayFor (st);
}

void MaximizerDsp::prepare (double sr, int, int numChannels)
{
    sampleRate = sr;
    channels = jlimit (1, 2, numChannels);

    // Oversampling mit ganzzahliger Latenz (FIR, linearphasig), damit Delta und Latenz exakt stimmen
    clipOs = std::make_unique<dsp::Oversampling<float>> (2, 2, dsp::Oversampling<float>::filterHalfBandFIREquiripple, false, true);
    clipOs->initProcessing (chunk);
    clipOsLatency = (int) std::lround (clipOs->getLatencyInSamples());
    psyOs = std::make_unique<dsp::Oversampling<float>> (2, 1, dsp::Oversampling<float>::filterHalfBandFIREquiripple, false, true);
    psyOs->initProcessing (chunk);
    psyOsLatency = (int) std::lround (psyOs->getLatencyInSamples());

    const int maxLook = (int) std::ceil (maxLookaheadMs * 0.001 * sr) + 2;
    peak.prepare (maxLook, coreEstimatorPhases, coreEstimatorHalf);
    guard.prepare (guardWindowTp, guardPhases, guardHalf);
    guardSmall.prepare (smallGuardWindowTp, guardPhases, smallGuardHalf);
    bandStage.prepare (sr, maxLook);

    const int maxLatency = clipOsLatency + psyOsLatency + coreEstimatorHalf + maxLook + 2 * guardHalf + guardWindowTp + 8;
    for (auto& d : refPreDelay)  d.prepare (maxLatency);
    for (auto& d : refPostDelay) d.prepare (maxLatency);
    for (auto& r : ref) r.assign ((size_t) chunk, 0.0f);

    for (auto& m : meterTp)
        m.prepare (1, 6, false, true);   // Anzeige: True Peak nach BS.1770-4
    loudness.prepare (sr);
    learnMeter.prepare (sr);
    learnBuf.assign ((size_t) chunk * 2, 0.0f);

    for (auto* v : { &coreGr, &coreGr0, &coreGr1, &guardGr, &guardGr0, &guardGr1, &inPeakBuf, &upBuf, &releaseCoefs })
        v->assign ((size_t) chunk, 0.0f);
    spectrumIn.assign ((size_t) chunk, 0.0f);

    columnLength = jmax (1, (int) std::lround (sr / columnsPerSecond));
    spectrumDecimation = sr > 50000.0 ? 2 : 1;

    inputGain.reset (sr, 0.02);
    outputDb.reset (sr, 0.02);
    upwardAmount.reset (sr, 0.05);
    clipAmount.reset (sr, 0.03);
    transientAmount.reset (sr, 0.05);
    deltaMix.reset (sr, 0.02);

    upAttackCoef = coefFor (5.0, sr);
    upReleaseCoef = coefFor (200.0, sr);
    trReleaseCoef = coefFor (80.0, sr);
    trSlowAttackCoef = coefFor (15.0, sr);
    bassLpCoef = (float) std::exp (-MathConstants<double>::twoPi * 150.0 / sr);
    bassEnvCoef = coefFor (30.0, sr);
    crispCoef = (float) std::exp (-MathConstants<double>::twoPi * 2000.0 / (2.0 * sr));

    current = { -1, false };
    reset();
}

void MaximizerDsp::reset()
{
    peak.reset();
    guard.reset();
    guardSmall.reset();
    bandStage.reset();
    if (clipOs != nullptr) clipOs->reset();
    if (psyOs != nullptr)  psyOs->reset();
    for (auto& d : refPreDelay)  d.reset();
    for (auto& d : refPostDelay) d.reset();
    for (auto& m : meterTp) m.reset();
    loudness.reset();
    truePeakMax = 0.0f;
    truePeakHold.store (0.0f);
    columnPos = 0;
    col = {};
    inHistory.fill (0.0f);
    upHistory.fill (0.0f);
    upEnv = 0.0f;
    trFast = {};
    trSlow = {};
    bassLp = envLow = envAll = 0.0f;
    crispX = {};
    crispY = {};
    first = true;
}

void MaximizerDsp::configure (const Settings& s)
{
    const auto st = structureFor (s);
    if (st.mode == current.mode && st.truePeak == current.truePeak)
        return;
    current = st;

    const int w = lookaheadFor (st.mode);
    const bool bands = st.mode == (int) Mode::spectral || st.mode == (int) Mode::multiband;
    if (bands)
    {
        bandStage.configure (st.mode == (int) Mode::spectral ? numBandsSpectral : numBandsMulti, w);
        activeBands.store (bandStage.bands);
    }
    else
    {
        const bool estimates = st.truePeak && st.mode != (int) Mode::lowLatency;
        peak.configure (w, false, estimates);
        activeBands.store (0);
    }

    if (st.mode == (int) Mode::lowLatency)
        guardSmall.configure (st.truePeak ? smallGuardWindowTp : smallGuardWindow, st.truePeak, st.truePeak);
    else
        guard.configure (st.truePeak ? guardWindowTp : guardWindow, st.truePeak, st.truePeak);

    clipOs->reset();
    psyOs->reset();
    crispX = {};
    crispY = {};

    latency = latencyFor (s);
    for (auto& d : refPreDelay)  d.setDelay (clipOsLatency);
    for (auto& d : refPostDelay) d.setDelay (latency - clipOsLatency);
    jassert ((bands ? bandStage.getDelay() : peak.getDelay()) == coreDelayFor (st));
    jassert (activeGuard().getDelay() == guardDelayFor (st));
}

//==============================================================================
void MaximizerDsp::process (AudioBuffer<float>& buffer, const Settings& s)
{
    const int numCh = jmin (2, buffer.getNumChannels(), channels == 1 ? 1 : 2);
    const int n = buffer.getNumSamples();
    if (numCh <= 0 || n <= 0 || coreGr.empty())
        return;

    configure (s);

    const float gIn = Decibels::decibelsToGain (jlimit (0.0f, 24.0f, s.gainDb));
    const float out = jlimit (-20.0f, 0.0f, s.outputDb);
    const float up = jlimit (0.0f, 12.0f, s.upwardDb);
    const float clip = jlimit (0.0f, 1.0f, s.softClip);
    const float tr = jlimit (0.0f, 1.0f, s.transient);
    const float dm = s.delta ? 1.0f : 0.0f;
    if (first)
    {
        inputGain.setCurrentAndTargetValue (gIn);
        outputDb.setCurrentAndTargetValue (out);
        upwardAmount.setCurrentAndTargetValue (up);
        clipAmount.setCurrentAndTargetValue (clip);
        transientAmount.setCurrentAndTargetValue (tr);
        deltaMix.setCurrentAndTargetValue (dm);
        first = false;
    }
    inputGain.setTargetValue (gIn);
    outputDb.setTargetValue (out);
    upwardAmount.setTargetValue (up);
    clipAmount.setTargetValue (clip);
    transientAmount.setTargetValue (tr);
    deltaMix.setTargetValue (dm);

    if (const float seconds = learnRequest.exchange (0.0f); seconds > 0.0f)
    {
        learnMeter.reset();
        learnTotal = learnLeft = jmax ((juce::int64) 1, (juce::int64) (seconds * sampleRate));
        learnProgress.store (0.0f);
        learnState.store (learnMeasuring);
    }

    if (truePeakResetRequested.exchange (false))
        truePeakMax = 0.0f;

    for (int pos = 0; pos < n; pos += chunk)
    {
        const int len = jmin (chunk, n - pos);
        float* ptr[2] = { buffer.getWritePointer (0) + pos, buffer.getWritePointer (numCh - 1) + pos };
        processChunk (ptr, numCh, len, s);
    }

    truePeakHold.store (truePeakMax);
}

void MaximizerDsp::processChunk (float* const* ch, int numCh, int n, const Settings& s)
{
    const auto mode = (Mode) current.mode;
    const double fs = sampleRate;

    // 1) Lernen (Eingang vor Gain) und Gain; Referenz für Delta = Signal nach Gain
    const bool learning = learnState.load (std::memory_order_relaxed) == learnMeasuring;
    float learnPeak = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        const float g = inputGain.getNextValue();
        float pk = 0.0f;
        for (int c = 0; c < numCh; ++c)
        {
            const float x = ch[c][i];
            if (learning)
            {
                learnBuf[(size_t) (c * chunk + i)] = x;
                learnPeak = jmax (learnPeak, std::abs (x));
            }
            const float v = x * g;
            ch[c][i] = v;
            ref[(size_t) c][(size_t) i] = v;
            pk = jmax (pk, std::abs (v));
        }
        inPeakBuf[(size_t) i] = pk;
    }

    if (learning && learnPeak > 3.2e-4f)   // nur Abschnitte mit Signal (über -70 dBFS)
    {
        const float* lp[2] = { learnBuf.data(), learnBuf.data() + chunk };
        learnMeter.process (lp, numCh, n);
        learnLeft -= n;
        learnProgress.store (jlimit (0.0f, 1.0f, 1.0f - (float) learnLeft / (float) learnTotal));
        if (learnLeft <= 0)
        {
            const float lufs = learnMeter.integrated.load();
            learnedLufs.store (lufs);
            learnState.store (lufs > -70.0f ? learnDone : learnFailed);
        }
    }

    const float cDb = outputDb.skip (n);
    const float cLin = dbToGain (cDb);
    const float targetDb = cDb - (current.truePeak ? 0.001f : 0.0f);   // Abstand gegen Rundung in float

    // 2) Upward: Parallelkompression (Schwelle Ceiling - 36 dB, unendliche Ratio) dazugemischt; die Mischung ist so
    //    gewählt, dass leise Passagen um bis zu 'upward' dB steigen und alles ab Ceiling - 6 dB gleich laut bleibt.
    //    Unter -70 dBFS blendet die Anhebung aus (Stille und Rauschen bleiben unten). Stereo verlinkt.
    for (int i = 0; i < n; ++i)
        upBuf[(size_t) i] = 0.0f;
    if (upwardAmount.isSmoothing() || upwardAmount.getTargetValue() > 0.0f)
    {
        const float threshold = cDb - 36.0f, reference = cDb - 6.0f;
        const float wetAtReference = dbToGain (threshold - reference);
        for (int i = 0; i < n; ++i)
        {
            const float amount = upwardAmount.getNextValue();
            float power = 0.0f;
            for (int c = 0; c < numCh; ++c)
                power = jmax (power, ch[c][i] * ch[c][i]);
            upEnv = power + (upEnv - power) * (power > upEnv ? upAttackCoef : upReleaseCoef);
            const float level = 4.3429448f * std::log (upEnv * 2.0f + 1.0e-20f);   // Effektivwert, auf Spitze (Sinus) bezogen
            if (amount < 0.01f || level >= reference)
                continue;
            const float G = dbToGain (amount);
            const float w = (G - 1.0f) / jmax (1.0e-3f, 1.0f - wetAtReference * G);
            const float wet = level > threshold ? dbToGain (threshold - level) : 1.0f;
            float boostDb = gainToDb ((1.0f + w * wet) / (1.0f + w * wetAtReference));
            boostDb = jmax (0.0f, boostDb) * jlimit (0.0f, 1.0f, (level + 70.0f) * 0.1f);
            if (boostDb > 0.0f)
            {
                const float g = dbToGain (boostDb);
                for (int c = 0; c < numCh; ++c)
                    ch[c][i] *= g;
                upBuf[(size_t) i] = boostDb;
            }
        }
    }

    // 3) Soft Clip (4x Oversampling, läuft immer mit - gleiche Latenz, kein Umschaltknacken).
    //    Amount: Clip-Schwelle von Ceiling + 3 dB (0 %) bis zur Ceiling (100 %), unter 25 % eingeblendet.
    {
        dsp::AudioBlock<float> block (ch, (size_t) numCh, (size_t) n);
        auto upBlock = clipOs->processSamplesUp (block);
        const int nOs = (int) upBlock.getNumSamples();
        const float from = clipAmount.getCurrentValue();
        const float to = clipAmount.skip (n);
        if (from > 0.0f || to > 0.0f)
        {
            const float knee = clipKneeFor (s.clipStyle);
            for (int c = 0; c < numCh; ++c)
            {
                float* x = upBlock.getChannelPointer ((size_t) c);
                for (int i = 0; i < nOs; ++i)
                {
                    const float amt = from + (to - from) * (float) (i + 1) / (float) nOs;
                    const float ceiling = cLin * dbToGain (3.0f * (1.0f - amt));
                    const float wet = clipCurve (x[i], ceiling, knee);
                    x[i] += jmin (1.0f, amt * 4.0f) * (wet - x[i]);
                }
            }
        }
        clipOs->processSamplesDown (block);
    }
    for (int c = 0; c < numCh; ++c)
        for (int i = 0; i < n; ++i)
            ref[(size_t) c][(size_t) i] = refPreDelay[(size_t) c].push (ref[(size_t) c][(size_t) i]);

    // 4) Transient Emphasis: Spitze (sofort hoch, 80 ms runter) gegen ihre geglättete Kopie (15 ms hoch);
    //    der Unterschied (bis 12 dB) x Menge / 2 wird angehoben. Gleiche Anhebung auch auf der Referenz
    //    (Delta zeigt nur Limiter, Upward und Soft Clip). Stereo-Link wie die Transienten des Kerns.
    const float linkT = 1.0f - jlimit (0.0f, 1.0f, s.independenceTransient);
    float linkS = 1.0f - jlimit (0.0f, 1.0f, s.independenceSustain);
    if (transientAmount.isSmoothing() || transientAmount.getTargetValue() > 0.0f)
    {
        for (int i = 0; i < n; ++i)
        {
            const float amount = transientAmount.getNextValue();
            float boost[2] = { 0.0f, 0.0f }, maxBoost = 0.0f;
            for (int c = 0; c < numCh; ++c)
            {
                auto& f = trFast[(size_t) c];
                auto& sl = trSlow[(size_t) c];
                f = jmax (std::abs (ch[c][i]), f * trReleaseCoef);
                sl = f > sl ? f + (sl - f) * trSlowAttackCoef : f;
                const float diff = f > 1.0e-7f && sl < f ? jmin (12.0f, gainToDb (f / jmax (sl, f * 0.0625f))) : 0.0f;
                boost[c] = amount * 0.5f * diff;
                maxBoost = jmax (maxBoost, boost[c]);
            }
            for (int c = 0; c < numCh; ++c)
            {
                const float b = boost[c] + linkT * (maxBoost - boost[c]);
                if (b > 0.0f)
                {
                    const float g = dbToGain (b);
                    ch[c][i] *= g;
                    ref[(size_t) c][(size_t) i] *= g;
                }
            }
        }
    }

    // 5) Kern des Modus
    const float R = characterReleaseMs (s.character);
    bandGrBlock.fill (0.0f);
    if (mode == Mode::spectral || mode == Mode::multiband)
    {
        BandStage::Params p;
        p.targetDb = targetDb;
        p.linkTransients = linkT;
        p.linkSustain = linkS;
        const int nb = bandStage.bands;
        float edges[maxBands - 1];
        if (mode == Mode::spectral)
        {
            const auto& hz = spectralCrossovers();
            for (int k = 0; k < nb - 1; ++k)
                edges[k] = hz[(size_t) k];
            const int style = jlimit (0, 2, s.specStyle);
            p.exponent = style == 0 ? 1.0f : 2.0f;
            for (int k = 0; k < nb; ++k)
            {
                const float centre = k == 0 ? edges[0] * 0.5f : k == nb - 1 ? edges[nb - 2] * 1.5f
                                                                             : std::sqrt (edges[k - 1] * edges[k]);
                // Classic: alle Bänder gleich schnell; Modern: tiefe Bänder langsamer (kein Bassklirren);
                // Transient: dazu die Höhen sehr schnell zurück (Anschläge bleiben offen)
                float scale = style == 0 ? 1.0f : jlimit (0.35f, 4.0f, std::sqrt (1000.0f / centre));
                if (style == 2 && centre > 2000.0f)
                    scale *= 0.3f;
                p.attackCoef[(size_t) k] = 0.0f;
                p.releaseCoef[(size_t) k] = coefFor ((0.5f * R + 5.0f) * scale, fs);
            }
        }
        else
        {
            float prev = 30.0f;
            for (int k = 0; k < nb - 1; ++k)
            {
                edges[k] = jlimit (prev * 1.5f, 16000.0f, s.crossoverHz[(size_t) k]);
                prev = edges[k];
            }
            p.exponent = 2.0f;
            const float factor = std::pow (2.0f, (jlimit (0.0f, 10.0f, s.character) - 5.0f) / 2.5f);   // 0,25x .. 4x
            for (int k = 0; k < nb; ++k)
            {
                p.attackCoef[(size_t) k] = coefFor (jlimit (0.0f, 50.0f, s.bandAttackMs[(size_t) k]) * factor, fs);
                p.releaseCoef[(size_t) k] = coefFor (jlimit (1.0f, 2000.0f, s.bandReleaseMs[(size_t) k]) * factor, fs);
            }
        }
        bandStage.setCrossovers (edges, nb - 1);
        bandStage.process (ch, numCh, n, p, coreGr.data(), coreGr0.data(), coreGr1.data(), bandGrBlock.data());
    }
    else
    {
        // Psychoakustisch: Clipper knapp über der Ceiling (2x Oversampling, läuft im Modus immer mit)
        if (mode == Mode::psychoacoustic)
        {
            const auto pc = psyClipFor (s.psyStyle);
            dsp::AudioBlock<float> block (ch, (size_t) numCh, (size_t) n);
            auto upBlock = psyOs->processSamplesUp (block);
            const int nOs = (int) upBlock.getNumSamples();
            if (pc.active)
            {
                const float ceiling = cLin * dbToGain (pc.headroomDb);
                for (int c = 0; c < numCh; ++c)
                {
                    float* x = upBlock.getChannelPointer ((size_t) c);
                    for (int i = 0; i < nOs; ++i)
                    {
                        const float wet = clipCurve (x[i], ceiling, pc.knee);
                        if (pc.highOnly)
                        {
                            // Crisp: nur der hochpassgefilterte Clip-Fehler (über 2 kHz) - Bass bleibt unverzerrt
                            const float e = wet - x[i];
                            const float hp = crispCoef * (crispY[(size_t) c] + e - crispX[(size_t) c]);
                            crispX[(size_t) c] = e;
                            crispY[(size_t) c] = hp;
                            x[i] += hp;
                        }
                        else
                        {
                            x[i] = wet;
                        }
                    }
                }
            }
            psyOs->processSamplesDown (block);
        }

        const auto shape = peakShapeFor ((int) mode, s.psyStyle, R);
        PeakStage::Params p;
        p.targetDb = targetDb;
        p.linkTransients = linkT;
        p.linkSustain = shape.forceSustainLink ? 1.0f : linkS;
        p.fastReleaseCoef = coefFor (shape.fastMs, fs);
        p.useSlow = shape.slow;
        p.slowAttackCoef = coefFor (shape.slowAttackMs, fs);
        p.slowReleaseLogCoef = shape.slowReleaseMs > 0.0f ? (float) (-1.0 / (shape.slowReleaseMs * 0.001 * fs)) : -1.0f;
        p.programDependency = shape.programDependency;

        // Adaptiv: Anteil des Basses (unter ~150 Hz) an der Spitze -> schnelle Release länger als eine Bassperiode
        if (shape.bassMs > 0.0f)
        {
            for (int i = 0; i < n; ++i)
            {
                const float m = numCh > 1 ? 0.5f * (ch[0][i] + ch[1][i]) : ch[0][i];
                bassLp = m + (bassLp - m) * bassLpCoef;
                envLow = jmax (std::abs (bassLp), envLow * bassEnvCoef);
                envAll = jmax (std::abs (m), envAll * bassEnvCoef);
                const float share = envAll > 1.0e-6f ? jlimit (0.0f, 1.0f, (envLow / envAll - 0.2f) * 1.25f) : 0.0f;
                releaseCoefs[(size_t) i] = coefFor (shape.fastMs + share * shape.bassMs, fs);
            }
            p.fastReleaseCoefs = releaseCoefs.data();
        }
        peak.process (ch, numCh, n, p, coreGr.data(), coreGr0.data(), coreGr1.data());
    }

    // 6) Ceiling-Wächter
    {
        PeakStage::Params p;
        p.targetDb = targetDb;
        p.linkTransients = linkT;
        p.fastReleaseCoef = coefFor (guardReleaseMs, fs);
        p.useSlow = false;
        activeGuard().process (ch, numCh, n, p, guardGr.data(), guardGr0.data(), guardGr1.data());
        for (int i = 0; i < n; ++i)
            if (guardGr[(size_t) i] > 0.1f)
                ++guardActive;
    }

    // 7) Referenz ausrichten; Delta = Ausgang - Referenz (nur die Änderung durch Limiter, Upward, Soft Clip)
    for (int c = 0; c < numCh; ++c)
        for (int i = 0; i < n; ++i)
            ref[(size_t) c][(size_t) i] = refPostDelay[(size_t) c].push (ref[(size_t) c][(size_t) i]);
    if (deltaMix.isSmoothing() || deltaMix.getTargetValue() > 0.0f)
        for (int i = 0; i < n; ++i)
        {
            const float d = deltaMix.getNextValue();
            for (int c = 0; c < numCh; ++c)
                ch[c][i] -= d * ref[(size_t) c][(size_t) i];
        }

    // 8) Messung
    for (int c = 0; c < numCh; ++c)
        for (int i = 0; i < n; ++i)
            truePeakMax = jmax (truePeakMax, meterTp[(size_t) c].push (ch[c][i]));
    loudness.process (ch, numCh, n);

    float gr0 = 0.0f, gr1 = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        gr0 = jmax (gr0, coreGr0[(size_t) i] + guardGr0[(size_t) i]);
        gr1 = jmax (gr1, coreGr1[(size_t) i] + guardGr1[(size_t) i]);
    }
    const auto raise = [] (std::atomic<float>& a, float v)
    {
        auto cur = a.load();
        while (v > cur && ! a.compare_exchange_weak (cur, v)) {}
    };
    raise (reductionNow[0], gr0);
    raise (reductionNow[1], gr1);
    for (int k = 0; k < maxBands; ++k)
        raise (bandReductionNow[(size_t) k], bandGrBlock[(size_t) k]);

    // Spektrum: Eingang = ausgerichtete Referenz (nach Gain), Ausgang
    {
        int k = 0;
        for (int i = 0; i < n; ++i)
        {
            float inM = 0.0f, outM = 0.0f;
            for (int c = 0; c < numCh; ++c)
            {
                inM += ref[(size_t) c][(size_t) i];
                outM += ch[c][i];
            }
            spectrumIn[(size_t) k] += inM / (float) numCh;
            const float o = outM / (float) numCh;
            if (++spectrumPhase >= spectrumDecimation)
            {
                const auto scope = spectrumFifo.write (1);
                if (scope.blockSize1 > 0)
                    spectrumBuf[(size_t) scope.startIndex1] = { spectrumIn[(size_t) k] / (float) spectrumDecimation, o };
                spectrumIn[(size_t) k] = 0.0f;
                spectrumPhase = 0;
            }
        }
    }

    pushColumns (numCh, ch, n);
}

//==============================================================================
void MaximizerDsp::pushColumns (int numCh, float* const* ch, int n) noexcept
{
    const int shift = jlimit (0, (int) inHistory.size() - 1, (int) std::lround ((double) latency / columnLength));

    for (int i = 0; i < n; ++i)
    {
        float o = 0.0f;
        for (int c = 0; c < numCh; ++c)
            o = jmax (o, std::abs (ch[c][i]));
        col.outPeak = jmax (col.outPeak, o);
        col.inPeak = jmax (col.inPeak, inPeakBuf[(size_t) i]);
        col.grDb = jmax (col.grDb, coreGr[(size_t) i] + guardGr[(size_t) i]);
        col.upDb = jmax (col.upDb, upBuf[(size_t) i]);

        if (++columnPos >= columnLength)
        {
            // Eingang und Upward wirken vor der Latenz: um sie verschoben, damit sie zum Ausgang passen
            const int size = (int) inHistory.size();
            inHistory[(size_t) inHistoryPos] = col.inPeak;
            upHistory[(size_t) inHistoryPos] = col.upDb;
            const int back = (inHistoryPos - shift + size) % size;
            Column c = col;
            c.inPeak = inHistory[(size_t) back];
            c.upDb = upHistory[(size_t) back];
            inHistoryPos = (inHistoryPos + 1) % size;

            const auto scope = columnFifo.write (1);
            if (scope.blockSize1 > 0)
                fifo[(size_t) scope.startIndex1] = c;
            columnPos = 0;
            col = {};
        }
    }
}

int MaximizerDsp::readColumns (Column* dest, int maxColumns) noexcept
{
    const auto scope = columnFifo.read (jmin (maxColumns, columnFifo.getNumReady()));
    int k = 0;
    for (int i = 0; i < scope.blockSize1; ++i)
        dest[k++] = fifo[(size_t) (scope.startIndex1 + i)];
    for (int i = 0; i < scope.blockSize2; ++i)
        dest[k++] = fifo[(size_t) (scope.startIndex2 + i)];
    return k;
}

int MaximizerDsp::readSpectrum (SpectrumSample* dest, int maxSamples) noexcept
{
    const auto scope = spectrumFifo.read (jmin (maxSamples, spectrumFifo.getNumReady()));
    int k = 0;
    for (int i = 0; i < scope.blockSize1; ++i)
        dest[k++] = spectrumBuf[(size_t) (scope.startIndex1 + i)];
    for (int i = 0; i < scope.blockSize2; ++i)
        dest[k++] = spectrumBuf[(size_t) (scope.startIndex2 + i)];
    return k;
}
