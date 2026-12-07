#include "PbPlugin.h"
#include "MaximizerDsp.h"
#include "ProEditor.h"

using namespace juce;

namespace
{
    /** Editor-Bild ohne Host: PB_DEMO gesetzt -> echter DSP-Lauf über ein musikähnliches Signal. */
    bool demoRequested() { return SystemStats::getEnvironmentVariable ("PB_DEMO", {}).isNotEmpty(); }

    AudioBuffer<float> demoSignal (double sr, double seconds)
    {
        AudioBuffer<float> b (2, (int) (sr * seconds));
        Random rng (7);
        const double tau = MathConstants<double>::twoPi;
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            const double t = i / sr, beat = std::fmod (t, 0.5), off = std::fmod (t + 0.25, 0.5);
            const double swell = 0.5 + 0.5 * std::sin (tau * t / 6.0);
            double x = 0.06 * (0.3 + swell) * (std::sin (tau * 220.0 * t) + std::sin (tau * 277.2 * t) + std::sin (tau * 329.6 * t));
            x += 0.6 * std::exp (-beat / 0.08) * std::sin (tau * (50.0 + 60.0 * std::exp (-beat / 0.02)) * beat);
            x += 0.18 * std::sin (tau * 55.0 * t);
            x += 0.25 * std::exp (-off / 0.05) * (rng.nextFloat() * 2.0f - 1.0f);
            x += 0.05 * std::exp (-std::fmod (t, 0.125) / 0.01) * (rng.nextFloat() * 2.0f - 1.0f);
            b.setSample (0, i, (float) x);
            b.setSample (1, i, (float) (x * 0.93));
        }
        return b;
    }
}

/** FH Maximizer: ein Regler macht laut - adaptive Modi, Character, Vorstufen, True Peak, Lautheit. */
class MaximizerProcessor : public pb::Processor
{
public:
    MaximizerProcessor() : pb::Processor (createLayout()) {}

    static pb::Layout createLayout()
    {
        pb::Layout layout;
        layout.add (pb::dbParam ("gain", "param.gain", 0.0f, 24.0f, 0.0f));
        layout.add (pb::floatParam ("output", "param.output", -20.0f, 0.0f, -1.0f, "dB", -6.0f, 1));
        layout.add (pb::boolParam ("link", "param.link", false));
        layout.add (pb::floatParam ("character", "param.character", 0.0f, 10.0f, 5.0f, {}, 0.0f, 1));
        layout.add (pb::choiceParam ("mode", "param.mode", MaximizerDsp::modeNames(), (int) MaximizerDsp::Mode::adaptive1));
        layout.add (pb::choiceParam ("psystyle", "param.psystyle", MaximizerDsp::psyStyleNames(), 2));
        layout.add (pb::choiceParam ("specstyle", "param.specstyle", MaximizerDsp::specStyleNames(), 1));
        layout.add (pb::boolParam ("truepeak", "param.truepeak", true));
        // Vorstufen (alle 0 = aus)
        layout.add (pb::dbParam ("upward", "param.upward", 0.0f, 12.0f, 0.0f));
        layout.add (pb::floatParam ("softclip", "param.softclip", 0.0f, 100.0f, 0.0f, "%", 0.0f, 0));
        layout.add (pb::choiceParam ("clipstyle", "param.clipstyle", MaximizerDsp::clipStyleNames(), 1));
        layout.add (pb::floatParam ("transient", "param.transient", 0.0f, 100.0f, 0.0f, "%", 0.0f, 0));
        // Stereo Independence
        layout.add (pb::floatParam ("indeptrans", "param.indeptrans", 0.0f, 100.0f, 0.0f, "%", 0.0f, 0));
        layout.add (pb::floatParam ("indepsust", "param.indepsust", 0.0f, 100.0f, 0.0f, "%", 0.0f, 0));
        layout.add (pb::boolParam ("indeplink", "param.indeplink", true));
        layout.add (pb::boolParam ("delta", "param.delta", false));
        layout.add (std::make_unique<pb::Translated<AudioParameterFloat>> (   // Ziel fürs Lernen, ganze LU
            ParameterID { "target", 1 }, "param.target", NormalisableRange<float> (-24.0f, -6.0f, 1.0f), -14.0f,
            AudioParameterFloatAttributes().withLabel ("LUFS").withStringFromValueFunction ([] (float v, int)
                                                                                           { return String (roundToInt (v)) + " LUFS"; })));
        // Multiband: Übergänge, Attack und Release je Band
        layout.add (pb::hzParam ("xover1", "param.xover1", 40.0f, 500.0f, 120.0f));
        layout.add (pb::hzParam ("xover2", "param.xover2", 200.0f, 4000.0f, 1000.0f));
        layout.add (pb::hzParam ("xover3", "param.xover3", 1500.0f, 16000.0f, 6000.0f));
        const float att[] = { 2.0f, 1.0f, 0.5f, 0.2f }, rel[] = { 250.0f, 150.0f, 80.0f, 40.0f };
        const char* attNames[] = { "param.att1", "param.att2", "param.att3", "param.att4" };
        const char* relNames[] = { "param.rel1", "param.rel2", "param.rel3", "param.rel4" };
        for (int k = 0; k < 4; ++k)
        {
            layout.add (pb::floatParam ("att" + String (k + 1), attNames[k], 0.0f, 20.0f, att[k], "ms", 2.0f, 1));
            layout.add (pb::msParam ("rel" + String (k + 1), relNames[k], 5.0f, 1000.0f, rel[k]));
        }
        return layout;
    }

    StringArray getEditorParameters() const override { return {}; }   // eigener Editor (createEditor)
    // Akzent der Profi-Linie (palette.json): FH Maximizer
    Colour getPluginColour() const override { return pb::pro::accentFor ("Maximizer").dark; }

    // Werks-Presets: je Kategorie von zurückhaltend bis extrem. Nur Abweichungen vom Standard
    // (Gain 0, Output -1, Character 5, Adaptiv 1, True Peak an, Vorstufen aus, Ziel -14 LUFS).
    // Modus: 0 Geringe Latenz, 1 Adaptiv 1, 2 Adaptiv 2, 3 Psychoakustisch, 4 Spektral, 5 Multiband.
    // Psycho-Stil: 0 Clip, 1 Crisp, 2 Balanced, 3 Pump. Spektral-Stil: 0 Classic, 1 Modern, 2 Transient.
    std::vector<pb::Preset> getFactoryPresets() const override
    {
        return {
            { "Dezent",    "preset.gentle",     { { "gain", 3 }, { "character", 7 } } },
            { "Dezent",    "preset.acoustic",   { { "gain", 4 }, { "mode", 4 }, { "specstyle", 0 }, { "character", 6 } } },

            { "Streaming", "preset.streaming",  { { "gain", 6 } } },
            { "Streaming", "preset.podcast",    { { "gain", 8 }, { "output", -1.5f }, { "mode", 2 }, { "upward", 4 }, { "target", -16 } } },
            { "Streaming", "preset.live",       { { "gain", 6 }, { "mode", 0 }, { "character", 4 } } },

            { "Genre",     "preset.pop",        { { "gain", 9 }, { "mode", 4 }, { "transient", 20 } } },
            { "Genre",     "preset.rock",       { { "gain", 10 }, { "mode", 2 }, { "upward", 3 }, { "softclip", 40 } } },
            { "Genre",     "preset.hiphop",     { { "gain", 9 }, { "mode", 5 }, { "transient", 30 }, { "att1", 6 }, { "rel1", 400 },
                                                  { "indeptrans", 30 }, { "indepsust", 30 } } },

            { "Club",      "preset.club",       { { "gain", 12 }, { "output", -0.3f }, { "mode", 3 }, { "psystyle", 2 }, { "softclip", 30 },
                                                  { "character", 3 } } },
            { "Club",      "preset.pump",       { { "gain", 10 }, { "mode", 3 }, { "psystyle", 3 }, { "character", 6 } } },

            { "Kreativ",   "preset.loud",       { { "gain", 12 }, { "mode", 3 }, { "psystyle", 1 }, { "upward", 2 } } },
            { "Kreativ",   "preset.veryloud",   { { "gain", 16 }, { "mode", 3 }, { "psystyle", 0 }, { "softclip", 50 }, { "clipstyle", 2 },
                                                  { "character", 1 } } },
            { "Kreativ",   "preset.wall",       { { "gain", 20 }, { "output", -0.3f }, { "mode", 4 }, { "specstyle", 2 }, { "softclip", 70 },
                                                  { "clipstyle", 2 }, { "upward", 6 }, { "character", 2 } } },
        };
    }

    // Editor der FH Profi-Linie (Source/ProEditor.h). Editor-Bild ohne Host (PB_DEMO): echter DSP-Lauf über ein
    // musikähnliches Signal (Gain +7 dB, Upward 2 dB wie im Mockup).
    AudioProcessorEditor* createEditor() override
    {
        if (! demoRequested())
            return new mxui::Editor (*this, dsp, nullptr);

        for (auto [id, v] : { std::pair<const char*, float> { "gain", 7.0f }, { "upward", 2.0f } })
            if (auto* prm = params.getParameter (id))
                prm->setValueNotifyingHost (prm->convertTo0to1 (v));
        constexpr double sr = 48000.0;
        MaximizerDsp run;
        run.prepare (sr, 480, 2);
        const auto s = settings();
        auto signal = demoSignal (sr, 12.0);
        AudioBuffer<float> block (2, 480);
        mxui::Demo demo;
        MaximizerDsp::Column tmp[64];
        MaximizerDsp::SpectrumSample st[512];
        for (int pos = 0; pos + 480 <= signal.getNumSamples(); pos += 480)
        {
            for (int ch = 0; ch < 2; ++ch)
                block.copyFrom (ch, 0, signal, ch, pos, 480);
            run.process (block, s);
            const int n = run.readColumns (tmp, 64);
            demo.columns.insert (demo.columns.end(), tmp, tmp + n);
            const int m = run.readSpectrum (st, 512);
            demo.spectrum.insert (demo.spectrum.end(), st, st + m);
            for (int c = 0; c < 2; ++c)
                demo.grNow[c] = run.reductionNow[(size_t) c].exchange (0.0f);
        }
        demo.spectrumRate = run.getSpectrumRate();
        demo.shortTerm = run.loudness.shortTerm.load();
        demo.integrated = run.loudness.integrated.load();
        demo.truePeak = run.truePeakHold.load();
        if (! demo.columns.empty())
            demo.outDb = Decibels::gainToDecibels (demo.columns.back().outPeak, -120.0f);
        for (int k = 0; k < MaximizerDsp::maxBands; ++k)
            demo.bandGr[k] = run.bandReductionNow[(size_t) k].load();
        return new mxui::Editor (*this, dsp, &demo);
    }

    void prepareDsp (double newSampleRate, int maxBlockSize, int numChannels) override
    {
        dsp.prepare (newSampleRate, maxBlockSize, numChannels);
        setDspLatency (dsp.latencyFor (settings()));
    }

    void resetDsp() override { dsp.reset(); }

    void processDsp (AudioBuffer<float>& buffer) override
    {
        dsp.process (buffer, settings());
        setDspLatency (dsp.getLatencySamples());
    }

private:
    MaximizerDsp::Settings settings() const
    {
        MaximizerDsp::Settings s;
        s.gainDb = param ("gain");
        s.outputDb = param ("output");
        s.character = param ("character");
        s.mode = (int) param ("mode");
        s.psyStyle = (int) param ("psystyle");
        s.specStyle = (int) param ("specstyle");
        s.truePeak = param ("truepeak") > 0.5f;
        s.upwardDb = param ("upward");
        s.softClip = param ("softclip") / 100.0f;
        s.clipStyle = (int) param ("clipstyle");
        s.transient = param ("transient") / 100.0f;
        s.independenceTransient = param ("indeptrans") / 100.0f;
        // verknüpft: Sustain folgt dem Transient-Regler
        s.independenceSustain = param ("indeplink") > 0.5f ? s.independenceTransient : param ("indepsust") / 100.0f;
        s.delta = param ("delta") > 0.5f;
        s.crossoverHz = { param ("xover1"), param ("xover2"), param ("xover3") };
        for (int k = 0; k < 4; ++k)
        {
            s.bandAttackMs[(size_t) k] = param ("att" + String (k + 1));
            s.bandReleaseMs[(size_t) k] = param ("rel" + String (k + 1));
        }
        return s;
    }

    MaximizerDsp dsp;
};

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new MaximizerProcessor(); }
