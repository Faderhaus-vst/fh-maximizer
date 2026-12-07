#include "PbPlugin.h"
#include "PbFrame.h"

using namespace juce;

namespace pb
{
    //==============================================================================
    // Parameter

    std::unique_ptr<AudioParameterFloat> floatParam (const String& id, const String& name, float min, float max, float def,
                                                     const String& unit, float centre, int decimals)
    {
        NormalisableRange<float> range (min, max);
        if (centre > min && centre < max)
            range.setSkewForCentre (centre);

        return std::make_unique<Translated<AudioParameterFloat>> (
            ParameterID { id, 1 }, name, range, def,
            AudioParameterFloatAttributes()
                .withLabel (unit)
                .withStringFromValueFunction ([decimals, unit, bipolar = min < 0.0f && max > 0.0f] (float v, int)
                {
                    return signedValue (v, decimals, bipolar) + (unit.isNotEmpty() ? " " + tr (unit) : String());
                }));
    }

    String signedValue (float v, int decimals, bool bipolar)
    {
        // Text aus dem gerundeten Wert: juce::String (float, 0) rundet NICHT (Standardformat, "-24.1658"), daher bei
        // 0 Nachkommastellen ganzzahlig. 0 ohne Vorzeichen (auch -0.0), bipolar mit + (Schema 7a); das Minus macht
        // die Anzeige zum echten Minus.
        decimals = jmax (0, decimals);
        const double scale = std::pow (10.0, decimals);
        const double rounded = std::round ((double) v * scale) / scale;
        const auto text = [decimals] (double x) { return decimals > 0 ? String (x, decimals) : String (roundToInt (x)); };
        if (rounded == 0.0)
            return text (0.0);
        return (bipolar && rounded > 0.0 ? "+" : "") + text (rounded);
    }

    std::unique_ptr<AudioParameterFloat> percentParam (const String& id, const String& name, float def01)
    {
        return std::make_unique<Translated<AudioParameterFloat>> (
            ParameterID { id, 1 }, name, NormalisableRange<float> (0.0f, 1.0f), def01,
            AudioParameterFloatAttributes()
                .withLabel ("%")
                .withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100.0f)) + " %"; })
                .withValueFromStringFunction ([] (const String& s) { return s.getFloatValue() / 100.0f; }));
    }

    std::unique_ptr<AudioParameterFloat> dbParam (const String& id, const String& name, float minDb, float maxDb, float defDb)
    {
        return floatParam (id, name, minDb, maxDb, defDb, "dB", 0.0f, 1);
    }

    std::unique_ptr<AudioParameterFloat> hzParam (const String& id, const String& name, float minHz, float maxHz, float defHz)
    {
        NormalisableRange<float> range (minHz, maxHz);
        range.setSkewForCentre (std::sqrt (minHz * maxHz));   // logarithmisch: geometrische Mitte

        return std::make_unique<Translated<AudioParameterFloat>> (
            ParameterID { id, 1 }, name, range, defHz,
            AudioParameterFloatAttributes()
                .withLabel ("Hz")
                .withStringFromValueFunction ([] (float v, int)
                {
                    return v >= 1000.0f ? String (v / 1000.0f, v >= 10000.0f ? 1 : 2) + " kHz" : String (roundToInt (v)) + " Hz";
                }));
    }

    std::unique_ptr<AudioParameterFloat> msParam (const String& id, const String& name, float minMs, float maxMs, float defMs)
    {
        NormalisableRange<float> range (minMs, maxMs);
        range.setSkewForCentre (std::sqrt (jmax (0.01f, minMs) * maxMs));

        return std::make_unique<Translated<AudioParameterFloat>> (
            ParameterID { id, 1 }, name, range, defMs,
            AudioParameterFloatAttributes()
                .withLabel ("ms")
                .withStringFromValueFunction ([] (float v, int)
                {
                    return v >= 1000.0f ? String (v / 1000.0f, 2) + " s" : (v < 10.0f ? String (v, 1) : String (roundToInt (v))) + " ms";
                }));
    }

    std::unique_ptr<AudioParameterChoice> choiceParam (const String& id, const String& name, const StringArray& choices, int def)
    {
        // choices sind Schlüssel: der Host bekommt den Text in der aktuellen Sprache, Eingaben werden in
        // beiden Sprachen (und als Schlüssel) erkannt
        return std::make_unique<Translated<AudioParameterChoice>> (
            ParameterID { id, 1 }, name, choices, def,
            AudioParameterChoiceAttributes()
                .withStringFromValueFunction ([choices] (int index, int maximumLength)
                {
                    const auto text = tr (choices[index]);
                    return maximumLength > 0 ? text.substring (0, maximumLength) : text;
                })
                .withValueFromStringFunction ([choices] (const String& text)
                {
                    const auto t = text.trim();
                    for (int i = 0; i < choices.size(); ++i)
                        if (t.equalsIgnoreCase (choices[i])
                            || t.equalsIgnoreCase (i18n::lookup (choices[i], Language::english))
                            || t.equalsIgnoreCase (i18n::lookup (choices[i], Language::german)))
                            return i;
                    return jlimit (0, choices.size() - 1, t.getIntValue());
                }));
    }

    String panText (float v)
    {
        const int r = roundToInt (v);
        return r == 0 ? String ("C") : (r < 0 ? "L " : "R ") + String (std::abs (r));
    }

    std::unique_ptr<AudioParameterFloat> panParam (const String& id, const String& name, float def)
    {
        return std::make_unique<Translated<AudioParameterFloat>> (
            ParameterID { id, 1 }, name, NormalisableRange<float> (-100.0f, 100.0f), def,
            AudioParameterFloatAttributes()
                .withStringFromValueFunction ([] (float v, int) { return panText (v); })
                .withValueFromStringFunction ([] (const String& text)
                {
                    const auto t = ds::alu::withAsciiMinus (text).trim().toUpperCase();
                    if (t.isEmpty() || t == "C") return 0.0f;
                    if (t.startsWithChar ('L')) return -std::abs (t.substring (1).trim().getFloatValue());
                    if (t.startsWithChar ('R')) return std::abs (t.substring (1).trim().getFloatValue());
                    return t.getFloatValue();
                }));
    }

    //==============================================================================
    // Kopf-Bausteine (auch für eigene Editoren)

    namespace head
    {
        float readoutWidth (const String& caption, int wellWidth)
        {
            const float cw = caption.isNotEmpty() ? GlyphArrangement::getStringWidth (Font (ds::alu::captionFont()), ds::alu::upper (caption)) + 2.0f
                                                    + (float) ds::aluMetrics::latencyLabelGap
                                                  : 0.0f;
            return cw + (float) wellWidth;
        }

        void drawReadout (Graphics& g, Rectangle<float> area, const String& caption, const String& value, int wellWidth, const ds::AluTheme& t)
        {
            namespace mm = ds::aluMetrics;
            const auto well = Rectangle<float> ((float) wellWidth, (float) mm::latencyReadoutH)
                                  .withPosition (area.getRight() - (float) wellWidth, area.getCentreY() - mm::latencyReadoutH * 0.5f);
            ds::alu::drawWell (g, well, (float) mm::readoutRadius, t);
            g.setFont (ds::alu::font (12.0f, ds::Weight::medium, true));
            g.setColour (t.readout);
            g.drawText (ds::alu::withRealMinus (value), well, Justification::centred, false);
            if (caption.isNotEmpty())
            {
                g.setFont (ds::alu::captionFont());
                ds::alu::drawEngraved (g, ds::alu::upper (caption), area.withRight (well.getX() - (float) mm::latencyLabelGap),
                                       Justification::centredRight, t.textLabel, t);
            }
        }

        float statusWidth (const String& offText, const String& onText)
        {
            const Font f (ds::alu::font (11.0f, ds::Weight::bold, false, 0.08f));
            return 10.0f + 7.0f + 7.0f + jmax (GlyphArrangement::getStringWidth (f, ds::alu::upper (offText)),
                                               GlyphArrangement::getStringWidth (f, ds::alu::upper (onText))) + 2.0f + 10.0f;
        }

        void drawStatus (Graphics& g, Rectangle<float> area, const String& text, bool lit, Colour pc, const ds::AluTheme& t)
        {
            // Statusanzeige (7b): Mulde 24 px, LED 7 px + Text 11 px Bold, Großbuchstaben, readout
            const auto well = area.withSizeKeepingCentre (area.getWidth(), 24.0f);
            ds::alu::drawWell (g, well, 5.0f, t);
            ds::alu::drawLed (g, { well.getX() + 10.0f + 3.5f, well.getCentreY() }, lit, pc, ds::AluTheme::get (true), 7.0f);
            g.setFont (ds::alu::font (11.0f, ds::Weight::bold, false, 0.08f));
            g.setColour (lit ? t.readout : t.scale);
            g.drawText (ds::alu::upper (text), well.withTrimmedLeft (10.0f + 7.0f + 7.0f), Justification::centredLeft, false);
        }
    }

    std::unique_ptr<AudioParameterBool> boolParam (const String& id, const String& name, bool def)
    {
        return std::make_unique<Translated<AudioParameterBool>> (
            ParameterID { id, 1 }, name, def,
            AudioParameterBoolAttributes()
                .withStringFromValueFunction ([] (bool v, int) { return tr (v ? "kit.on" : "kit.off"); })
                .withValueFromStringFunction ([] (const String& text)
                {
                    const auto t = text.trim().toLowerCase();
                    for (auto key : { "kit.on", "kit.off" })
                        for (auto l : { Language::english, Language::german })
                            if (t == i18n::lookup (key, l).toLowerCase())
                                return String (key) == "kit.on";
                    return t == "true" || t == "yes" || t == "ja" || t.getIntValue() != 0;
                }));
    }

    //==============================================================================
    // Processor

    Layout Processor::withBypass (Layout layout)
    {
        layout.add (boolParam ("bypass", "kit.bypass", false));
        return layout;
    }

    void Processor::languageChanged()
    {
        // Parameternamen, Auswahltexte und Programmnamen neu beim Host abholen lassen
        updateHostDisplay (ChangeDetails().withParameterInfoChanged (true).withProgramChanged (true));
    }

    Processor::Processor (Layout layout)
        : AudioProcessor (BusesProperties()
                              .withInput ("Input", AudioChannelSet::stereo(), true)
                              .withOutput ("Output", AudioChannelSet::stereo(), true)),
          params (*this, nullptr, "PARAMS", withBypass (std::move (layout)))
    {
        bypassParam = dynamic_cast<AudioParameterBool*> (params.getParameter ("bypass"));
    }

    float Processor::param (const String& id) const
    {
        if (auto* p = params.getRawParameterValue (id))
            return p->load();
        jassertfalse;   // unbekannte ID
        return 0.0f;
    }

    bool Processor::isBusesLayoutSupported (const BusesLayout& layouts) const
    {
        const auto& out = layouts.getMainOutputChannelSet();
        return (out == AudioChannelSet::mono() || out == AudioChannelSet::stereo())
            && layouts.getMainInputChannelSet() == out;
    }

    void Processor::prepareToPlay (double newSampleRate, int samplesPerBlock)
    {
        sampleRate = newSampleRate;
        const int channels = jmax (1, getTotalNumOutputChannels());

        dry.setSize (channels, jmax (1, samplesPerBlock), false, false, true);
        dryDelay.prepare ({ newSampleRate, (uint32) jmax (1, samplesPerBlock), (uint32) channels });
        dryDelay.reset();

        wet.reset (newSampleRate, 0.02);   // 20 ms Überblendung beim Bypass
        wet.setCurrentAndTargetValue (bypassParam != nullptr && bypassParam->get() ? 0.0f : 1.0f);

        prepareDsp (newSampleRate, samplesPerBlock, channels);
        dryDelay.setDelay ((float) latency);
        setLatencySamples (latency);
    }

    void Processor::reset()
    {
        dryDelay.reset();
        resetDsp();
    }

    void Processor::setDspLatency (int samples)
    {
        samples = jlimit (0, (1 << 16) - 1, samples);
        if (samples == latency)
            return;

        latency = samples;
        dryDelay.setDelay ((float) samples);

        // Host aus dem Message-Thread informieren (aus processBlock heraus darf das nicht direkt passieren)
        if (MessageManager::getInstanceWithoutCreating() != nullptr && MessageManager::getInstance()->isThisTheMessageThread())
            setLatencySamples (samples);
        else
            MessageManager::callAsync ([safe = WeakReference<Processor> (this), samples]
            {
                if (auto* p = safe.get())
                    p->setLatencySamples (samples);
            });
    }

    void Processor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
    {
        ScopedNoDenormals noDenormals;

        const int numChannels = jmin (buffer.getNumChannels(), getTotalNumInputChannels(), 2);
        const int numSamples = buffer.getNumSamples();

        for (int ch = numChannels; ch < buffer.getNumChannels(); ++ch)
            buffer.clear (ch, 0, numSamples);

        if (numSamples == 0 || numChannels == 0)
            return;

        float inPeak = 0.0f;
        for (int ch = 0; ch < numChannels; ++ch)
            inPeak = jmax (inPeak, buffer.getMagnitude (ch, 0, numSamples));
        if (inPeak > inputPeak.load())
            inputPeak.store (inPeak);

        wet.setTargetValue (bypassParam->get() ? 0.0f : 1.0f);

        // trockenes Signal merken - um die Latenz verzögert, damit Bypass und Mischung zeitgleich bleiben
        dry.setSize (numChannels, numSamples, false, false, true);
        for (int ch = 0; ch < numChannels; ++ch)
        {
            const auto* in = buffer.getReadPointer (ch);
            auto* d = dry.getWritePointer (ch);
            for (int i = 0; i < numSamples; ++i)
            {
                dryDelay.pushSample (ch, in[i]);
                d[i] = dryDelay.popSample (ch);
            }
        }

        const bool fullyBypassed = ! wet.isSmoothing() && wet.getTargetValue() == 0.0f;

        if (fullyBypassed)
        {
            for (int ch = 0; ch < numChannels; ++ch)
                buffer.copyFrom (ch, 0, dry, ch, 0, numSamples);
        }
        else
        {
            AudioBuffer<float> view (buffer.getArrayOfWritePointers(), numChannels, numSamples);
            processDsp (view);

            if (wet.isSmoothing() || wet.getTargetValue() < 1.0f)
            {
                for (int i = 0; i < numSamples; ++i)
                {
                    const float w = wet.getNextValue();
                    for (int ch = 0; ch < numChannels; ++ch)
                    {
                        auto* out = buffer.getWritePointer (ch);
                        out[i] = dry.getSample (ch, i) + w * (out[i] - dry.getSample (ch, i));
                    }
                }
            }
        }

        float outPeak = 0.0f;
        for (int ch = 0; ch < numChannels; ++ch)
            outPeak = jmax (outPeak, buffer.getMagnitude (ch, 0, numSamples));
        if (outPeak > outputPeak.load())
            outputPeak.store (outPeak);
    }

    void Processor::getStateInformation (MemoryBlock& dest)
    {
        if (presetManager != nullptr)
            presetManager->writeModifiedFlag();   // "*" nach dem Neuladen erhalten
        if (auto xml = params.copyState().createXml())
            copyXmlToBinary (*xml, dest);
    }

    void Processor::setStateInformation (const void* data, int size)
    {
        if (auto xml = getXmlFromBinary (data, size))
            if (xml->hasTagName (params.state.getType()))
            {
                params.replaceState (ValueTree::fromXml (*xml));
                presets().stateRestored();
            }
    }

    //--- Presets / Programme --------------------------------------------------------
    PresetManager& Processor::presets()
    {
        if (presetManager == nullptr)
            presetManager = std::make_unique<PresetManager> (params, getFactoryPresets(), String (JucePlugin_Name));
        return *presetManager;
    }

    int Processor::getNumPrograms()
    {
        return 1 + (int) presets().getFactoryPresets().size();
    }

    int Processor::getCurrentProgram()
    {
        auto& p = presets();
        if (p.currentIsUser())
            return 0;
        const auto& list = p.getFactoryPresets();
        for (size_t i = 0; i < list.size(); ++i)
            if (list[i].name == p.getCurrentName() && list[i].category == p.getCurrentCategory())
                return (int) i + 1;
        return 0;
    }

    void Processor::setCurrentProgram (int index)
    {
        // Gleiches Programm nicht neu laden: manche Hosts melden das Programm nach dem Laden eines Projekts
        // noch einmal - das würde verstellte Werte auf das Preset zurücksetzen.
        if (index == getCurrentProgram() && ! presets().currentIsUser())
            return;
        if (index <= 0) presets().loadDefault();
        else            presets().loadFactory (index - 1);
    }

    const String Processor::getProgramName (int index)
    {
        if (index <= 0)
            return tr ("Standard");
        const auto& list = presets().getFactoryPresets();
        if (! isPositiveAndBelow (index - 1, (int) list.size()))
            return {};
        const auto& p = list[(size_t) index - 1];
        return p.category.isNotEmpty() ? tr (p.category) + " - " + tr (p.name) : tr (p.name);
    }

    AudioProcessorEditor* Processor::createEditor()
    {
       #if defined (PB_FRAME) && PB_FRAME > 0
        return new frame::Framed<Editor> (*this, (frame::Kind) PB_FRAME);   // Rahmen aus pb_add_plugin(... FRAME ...)
       #else
        return new Editor (*this);
       #endif
    }

    //==============================================================================
    // Anzeige (Mulde)

    void Display::drawStatus (Graphics& g, Rectangle<float> area, const String& text, Justification just) const
    {
        ds::alu::drawStatus (g, area.reduced (8.0f, 6.0f), text, lookColour, just);
    }

    void Display::setLook (bool isDark, Colour pluginColour)
    {
        if (isDark == lookDark && pluginColour == lookColour && background.isValid())
            return;
        lookDark = isDark;
        lookColour = pluginColour;
        background = {};
        repaint();
    }

    void Display::paint (Graphics& g)
    {
        const auto& t = theme();
        const auto well = wellArea();
        const float radius = ds::aluMetrics::displayRadius;
        const float scale = ds::alu::pixelScale (g);

        if (background.isNull() || cachedScale != scale)
        {
            const int w = roundToInt ((float) getWidth() * scale), h = roundToInt ((float) getHeight() * scale);
            background = Image (Image::ARGB, jmax (1, w), jmax (1, h), true);
            overlay = Image (Image::ARGB, jmax (1, w), jmax (1, h), true);
            {
                Graphics bg (background);
                bg.addTransform (AffineTransform::scale (scale));
                ds::alu::drawWellBase (bg, well, radius, t);
                Path clip;
                clip.addRoundedRectangle (well, radius);
                bg.reduceClipRegion (clip);
                paintBackground (bg, well, t, lookColour);
            }
            {
                Graphics ov (overlay);
                ov.addTransform (AffineTransform::scale (scale));
                ds::alu::drawWellOverlay (ov, well, radius, t);
                ds::alu::drawGlass (ov, well, radius);
            }
            cachedScale = scale;
        }

        g.setOpacity (1.0f);
        g.drawImage (background, getLocalBounds().toFloat());
        {
            Graphics::ScopedSaveState s (g);
            Path clip;
            clip.addRoundedRectangle (well, radius);
            g.reduceClipRegion (clip);
            paintContent (g, well, t, lookColour);
        }
        g.setOpacity (1.0f);
        g.drawImage (overlay, getLocalBounds().toFloat());
    }

    //==============================================================================
    // Spalte für einen Parameter (Schema §6.2-6.8, 7g, 7e.1)

    namespace m = ds::aluMetrics;
    namespace alu = ds::alu;

    namespace
    {
        /** Schlüssel des Parameternamens (Translated speichert den Schlüssel in name). */
        String nameKeyOf (const AudioProcessorParameter& p)
        {
            if (auto* w = dynamic_cast<const AudioProcessorParameterWithID*> (&p))
                return w->name;
            return p.getName (100);
        }

        /** Schlüssel und seine Texte in beiden Sprachen (klein), zum Erkennen der Funktion. */
        StringArray namesOf (const String& key)
        {
            StringArray n;
            n.add (key.trim().toLowerCase());
            for (auto l : { Language::english, Language::german })
            {
                const auto text = i18n::lookup (key, l).trim().toLowerCase();
                if (text.isNotEmpty()) n.addIfNotAlreadyThere (text);
            }
            if (key.startsWith ("param."))
                n.addIfNotAlreadyThere (key.fromFirstOccurrenceOf ("param.", false, false).toLowerCase());
            return n;
        }

        bool anyIn (const StringArray& names, std::initializer_list<const char*> set)
        {
            for (auto& n : names)
                for (auto* s : set)
                    if (n == String::fromUTF8 (s)) return true;
            return false;
        }

        Function functionFor (const StringArray& names)
        {
            for (auto& n : names)
                if (auto f = alu::functionForName (n); f != Function::none)
                    return f;
            return Function::none;
        }

        // Schema §6.8 / 7e: Fader nur für Pegel; Mini-Slider für Nebenregler
        bool isLevelName (const StringArray& n)
        {
            return anyIn (n, { "input", "output", "in", "out", "makeup", "ausgang", "eingang", "pegel", "level" });
        }

        bool isMiniName (const StringArray& n)
        {
            return anyIn (n, { "knee", "hysterese", "hysteresis", "vorlauf", "glättung", "smoothing", "dither", "jitter",
                               "crossfade", "damping", "dämpfung", "early", "normalize", "pump", "intensität", "intensity",
                               "quantize", "adc", "dac", "dynamics", "crosstalk", "duck" });
        }

        bool isBeatName (const String& id, const StringArray& n)
        {
            for (auto& x : n)
                if (x.startsWith ("takt") || x.contains ("sync") || x == "note" || x == "note value" || x == "notenwert"
                    || x == "division" || x == "beat")
                    return true;
            const auto lid = id.toLowerCase();
            return lid.startsWith ("sync") || lid == "division" || lid == "note" || lid == "beat" || lid.startsWith ("takt");
        }

        bool isFreeOption (const String& key)
        {
            return anyIn (namesOf (key), { "frei", "free", "off", "aus", "ms", "kit.off", "kit.free" });
        }

        /** Zeiteinheit am Parameter (ms, s): nur dann bekommt ein "Länge"/"Time"-Regler das Uhr-Symbol. */
        bool hasTimeUnit (const RangedAudioParameter& p)
        {
            const auto unit = p.getLabel().trim().toLowerCase();
            return unit == "ms" || unit == "s" || unit == "sec";
        }

        void gesture (RangedAudioParameter& p, float normalised)
        {
            p.beginChangeGesture();
            p.setValueNotifyingHost (normalised);
            p.endChangeGesture();
        }

        double midiToHz (int note) { return 440.0 * std::pow (2.0, (note - 69) / 12.0); }

        String hzText (double hz)
        {
            return hz >= 1000.0 ? String (hz / 1000.0, 2) + " kHz" : String (hz, 1) + " Hz";
        }

        bool isTimeName (const StringArray& n)
        {
            return functionFor (n) == Function::time;
        }
    }

    String noteName (int pitchClass)
    {
        // Deutsch: H statt B (Schema 7g, Soll-Bild Resonator)
        static const char* const names[] = { "C", "C\xe2\x99\xaf", "D", "D\xe2\x99\xaf", "E", "F", "F\xe2\x99\xaf", "G",
                                             "G\xe2\x99\xaf", "A", "A\xe2\x99\xaf", "B" };
        pitchClass = ((pitchClass % 12) + 12) % 12;
        if (pitchClass == 11 && i18n::current() == Language::german)
            return "H";
        return String::fromUTF8 (names[pitchClass]);
    }

    String noteText (int midiNote)
    {
        return noteName (midiNote) + String (midiNote / 12 - 1);
    }

    ParamControl::ParamControl (Processor& p, const String& parameterId)
        : ParamControl (p, parameterId, p.getControlStyle (parameterId))
    {
        styleFromProcessor = true;
    }

    ParamControl::ParamControl (Processor& p, const String& parameterId, ControlStyle s)
        : state (p.params), processor (&p), id (parameterId), style (std::move (s))
    {
        init();
    }

    ParamControl::ParamControl (AudioProcessorValueTreeState& apvts, const String& parameterId, ControlStyle s)
        : state (apvts), id (parameterId), style (std::move (s))
    {
        init();
    }

    void ParamControl::init()
    {
        parameter = state.getParameter (id);
        jassert (parameter != nullptr);   // ID gibt es nicht
        if (parameter == nullptr)
            return;
        build();
        parameter->addListener (this);
        if (style.tooltipKey.isNotEmpty())
            setTooltipKey (style.tooltipKey);
        updateTexts();
        handleAsyncUpdate();
    }

    ParamControl::~ParamControl()
    {
        cancelPendingUpdate();
        if (parameter != nullptr)
            parameter->removeListener (this);
    }

    //--- Diskrete Werte: Auswahl-Index oder ganzzahliger Schritt ab der Untergrenze --------------------------
    int ParamControl::numSteps() const
    {
        if (auto* choice = dynamic_cast<AudioParameterChoice*> (parameter))
            return choice->choices.size();
        const auto& r = parameter->getNormalisableRange();
        const float step = r.interval > 0.0f ? r.interval : 1.0f;
        return jmax (1, roundToInt ((r.end - r.start) / step) + 1);
    }

    int ParamControl::choiceIndex() const
    {
        const float v = parameter->convertFrom0to1 (parameter->getValue());
        if (dynamic_cast<AudioParameterChoice*> (parameter) != nullptr)
            return roundToInt (v);
        const auto& r = parameter->getNormalisableRange();
        return roundToInt ((v - r.start) / (r.interval > 0.0f ? r.interval : 1.0f));
    }

    void ParamControl::setChoice (int index)
    {
        float v = (float) index;
        if (dynamic_cast<AudioParameterChoice*> (parameter) == nullptr)
        {
            const auto& r = parameter->getNormalisableRange();
            v = r.start + (float) index * (r.interval > 0.0f ? r.interval : 1.0f);
        }
        gesture (*parameter, parameter->convertTo0to1 (v));
    }

    StringArray ParamControl::optionTexts() const
    {
        StringArray texts;
        if (auto* choice = dynamic_cast<AudioParameterChoice*> (parameter))
        {
            for (auto& key : choice->choices)
                texts.add (tr (key));
        }
        else
        {
            const auto& r = parameter->getNormalisableRange();
            const float step = r.interval > 0.0f ? r.interval : 1.0f;
            for (int i = 0; i < numSteps(); ++i)
                texts.add (alu::withRealMinus (parameter->getText (parameter->convertTo0to1 (r.start + (float) i * step), 40)));
        }
        return texts;
    }

    int ParamControl::firstNote() const
    {
        // Tonhöhe: Auswahl = MIDI-Note firstMidiNote + Index; Float/Int = der Wert selbst ist die MIDI-Note
        if (dynamic_cast<AudioParameterChoice*> (parameter) != nullptr)
            return style.firstMidiNote;
        return roundToInt (parameter->getNormalisableRange().start);
    }

    String ParamControl::caption() const
    {
        if (captionOverride.isNotEmpty()) return captionOverride;
        if (style.captionKey.isNotEmpty()) return tr (style.captionKey);
        return parameter != nullptr ? parameter->getName (40) : String();
    }

    void ParamControl::setCaption (const String& text)
    {
        captionOverride = text;
        if (toggle != nullptr) toggle->setButtonText (caption());
        if (syncKey != nullptr) syncKey->setButtonText (caption());
        resized();
        repaint();
    }

    void ParamControl::setTooltipKey (const String& key)
    {
        style.tooltipKey = key;
        if (key.isEmpty()) return;
        for (auto* c : std::initializer_list<Component*> { slider.get(), toggle.get(), switcher.get(), keypad.get(), stepper.get(),
                                                            rast.get(), picker.get(), combo.get(), this })
            if (c != nullptr)
                pb::setTooltipKey (*c, key);
    }

    Slider* ParamControl::getSlider() const   { return slider.get(); }
    Button* ParamControl::getButton() const   { return toggle.get(); }

    void ParamControl::build()
    {
        const auto names = namesOf (nameKeyOf (*parameter));
        auto* choice = dynamic_cast<AudioParameterChoice*> (parameter);
        auto* intParam = dynamic_cast<AudioParameterInt*> (parameter);
        const int numChoices = choice != nullptr ? choice->choices.size() : 0;

        // Bauteil wählen (Schema §6.8)
        widget = style.widget;
        if (widget == Widget::automatic)
        {
            if (dynamic_cast<AudioParameterBool*> (parameter) != nullptr)  widget = Widget::key;
            else if (choice != nullptr)
            {
                const bool numeric = [choice]
                {
                    for (auto& k : choice->choices)
                        if (! k.trim().containsOnly ("0123456789.,-+") || k.trim().isEmpty()) return false;
                    return true;
                }();
                if (isBeatName (id, names))                 widget = Widget::beat;
                else if (numeric && numChoices >= 5)        widget = Widget::rast;   // Zahlen-Auswahl (Stimmen, Stufen)
                else if (numChoices <= 4)    widget = Widget::switcher;
                else if (numChoices <= 8)    widget = Widget::keypad;
                else                         widget = Widget::stepper;
            }
            // Ganzzahlige Stufen (Stimmen, Stufen): Rastregler mit so vielen Rasten wie Werten (§6.8)
            else if (intParam != nullptr && intParam->getRange().getLength() >= 2 && intParam->getRange().getLength() <= 15)
                widget = Widget::rast;
            else if (isLevelName (names))    widget = Widget::fader;
            else if (isMiniName (names))     widget = Widget::mini;
            else                             widget = Widget::knob;
        }
        function = style.function.has_value() ? *style.function : functionFor (names);
        if (! style.function.has_value() && function == Function::time && ! hasTimeUnit (*parameter))
            function = Function::none;   // "Länge" als Schrittzahl (Trance Gate) ist keine Zeit
        if (widget == Widget::fader && ! style.function.has_value())
            function = Function::gain;

        const auto addFocusable = [this] (Component& c)
        {
            c.setWantsKeyboardFocus (true);
            c.setMouseClickGrabsKeyboardFocus (false);   // Fokusring nur bei Tastatur (Tab)
            addAndMakeVisible (c);
        };

        switch (widget)
        {
            case Widget::knob:
            case Widget::fader:
            case Widget::mini:
            {
                const bool compact = widget == Widget::knob && style.size == ControlStyle::Size::compact;
                slider = std::make_unique<ds::AluSlider> (Slider::RotaryHorizontalVerticalDrag, compact ? Slider::TextBoxRight : Slider::TextBoxBelow);
                if (widget == Widget::fader)
                {
                    alu::setFader (*slider);
                    slider->setTextBoxStyle (Slider::TextBoxBelow, false, m::faderReadoutW, m::readoutH);
                    if (style.size == ControlStyle::Size::small)
                    {
                        slider->getProperties().set (alu::knobScaleProperty, smallGroove / (float) m::knobGroove);
                        alu::setReadoutSize (*slider, smallReadoutW, smallReadoutH);   // 62 x 18 wie beim kleinen Regler (7e.1)
                    }
                }
                else if (widget == Widget::mini)
                {
                    alu::setMini (*slider);
                    slider->onValueChange = [this] { repaint(); };
                }
                else if (compact)
                {
                    slider->setTextBoxStyle (Slider::TextBoxRight, false, compactReadoutW, m::readoutH);
                }
                else
                {
                    slider->setTextBoxStyle (Slider::TextBoxBelow, false, m::readoutW, m::readoutH);
                    if (style.size == ControlStyle::Size::small)
                    {
                        slider->getProperties().set (alu::knobScaleProperty, smallGroove / (float) m::knobGroove);
                        alu::setReadoutSize (*slider, smallReadoutW, smallReadoutH);
                    }
                    else if (style.knobScale > 1.0f)
                        alu::setKnobScale (*slider, style.knobScale);
                }
                alu::setFunction (*slider, function);
                if (style.arcFromStart)
                    alu::setArcFromStart (*slider);
                slider->centreDetent = style.centreDetent && ! style.arcFromStart;
                addFocusable (*slider);
                break;
            }
            case Widget::key:
            case Widget::flatKey:
            {
                toggle = std::make_unique<ToggleButton>();
                if (widget == Widget::key) alu::setKey (*toggle);
                else                       alu::setFlatKey (*toggle);
                if (style.size == ControlStyle::Size::small)
                    toggle->getProperties().set (alu::smallProperty, true);
                addFocusable (*toggle);
                break;
            }
            case Widget::switcher:
            {
                switcher = std::make_unique<ds::AluSwitch>();
                switcher->onChange = [this] (int i) { setChoice (i); };
                addAndMakeVisible (*switcher);
                break;
            }
            case Widget::keypad:
            {
                keypad = std::make_unique<ds::AluKeypad>();
                keypad->onChange = [this] (int i) { setChoice (i); };
                addAndMakeVisible (*keypad);
                break;
            }
            case Widget::stepper:
            {
                stepper = std::make_unique<ds::AluStepper>();
                stepper->onChange = [this] (int i) { setChoice (i); };
                addAndMakeVisible (*stepper);
                break;
            }
            case Widget::rast:
            case Widget::beat:
            {
                rast = std::make_unique<ds::AluRastKnob>();
                rast->onChange = [this] (int i)
                {
                    if (! isPositiveAndBelow (i, (int) rastToChoice.size())) return;
                    lastNote = rastToChoice[(size_t) i];
                    // Sync aus: der gewählte Notenwert wird gemerkt und gilt beim Wiedereinschalten (§6.7)
                    if (freeIndex >= 0 && choiceIndex() == freeIndex) { repaint(); return; }
                    setChoice (lastNote);
                };
                addFocusable (*rast);
                break;
            }
            case Widget::picker:
            {
                picker = std::make_unique<ds::AluPicker>();
                picker->createPanel = [this]() -> std::unique_ptr<Component>
                {
                    const int index = choiceIndex();
                    if (style.picker == ControlStyle::Picker::chord)
                    {
                        auto panel = std::make_unique<ds::AluChordPanel> (style.chordGroups, index);
                        panel->onSelect = [this] (int i) { setChoice (i); };
                        return panel;
                    }
                    const int lo = firstNote(), n = numSteps();
                    const auto followId = style.followParameter;
                    auto* follow = followId.isNotEmpty() ? state.getParameter (followId) : nullptr;
                    auto panel = std::make_unique<ds::AluNotePanel> (lo + index, lo, lo + n - 1, tr ("kit.octave"),
                                                                     follow != nullptr ? tr ("kit.followMidi") : String(),
                                                                     follow != nullptr && follow->getValue() > 0.5f);
                    panel->frequencyText = [] (int note) { return hzText (midiToHz (note)); };
                    panel->noteName = [] (int pc) { return noteName (pc); };
                    panel->onSelect = [this, lo] (int note) { setChoice (note - lo); };
                    if (follow != nullptr)
                        panel->onFollow = [follow] (bool on) { gesture (*follow, on ? 1.0f : 0.0f); };
                    return panel;
                };
                picker->onWheel = [this] (int delta, bool shift)
                {
                    const int step = style.picker == ControlStyle::Picker::note && shift ? 12 : 1;
                    setChoice (jlimit (0, numSteps() - 1, choiceIndex() + delta * step));
                };
                addAndMakeVisible (*picker);
                break;
            }
            case Widget::combo:
            case Widget::automatic:
            {
                widget = Widget::combo;
                combo = std::make_unique<ComboBox>();
                addFocusable (*combo);
                break;
            }
        }
        attach();
    }

    void ParamControl::attach()
    {
        // Bindung an den aktuellen Parameter (auch nach rebind)
        auto* choice = dynamic_cast<AudioParameterChoice*> (parameter);
        sliderAttachment.reset();
        buttonAttachment.reset();
        comboAttachment.reset();

        if (slider != nullptr)
        {
            sliderAttachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (state, id, *slider);
            // Eingaben mit echtem Minus (U+2212) annehmen
            slider->valueFromTextFunction = [ranged = parameter] (const String& text)
            {
                const auto ascii = alu::withAsciiMinus (text);
                return (double) ranged->convertFrom0to1 (ranged->getValueForText (ascii));
            };
            slider->setDoubleClickReturnValue (true, (double) parameter->convertFrom0to1 (parameter->getDefaultValue()));
            slider->updateText();
        }
        if (toggle != nullptr)
            buttonAttachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (state, id, *toggle);
        if (combo != nullptr)
        {
            if (choice != nullptr)
                fillChoices (*combo, choice->choices);
            comboAttachment = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (state, id, *combo);
        }
        if (rast != nullptr)
        {
            rastToChoice.clear();
            freeIndex = -1;
            if (widget == Widget::beat && choice != nullptr)
            {
                freeIndex = style.freeIndex;
                if (freeIndex == -2)
                {
                    freeIndex = -1;
                    for (int i = 0; i < choice->choices.size(); ++i)
                        if (isFreeOption (choice->choices[i])) { freeIndex = i; break; }
                }
            }
            for (int i = 0; i < numSteps(); ++i)
                if (i != freeIndex)
                    rastToChoice.push_back (i);

            const int def = [this]
            {
                const float v = parameter->convertFrom0to1 (parameter->getDefaultValue());
                if (dynamic_cast<AudioParameterChoice*> (parameter) != nullptr) return roundToInt (v);
                const auto& r = parameter->getNormalisableRange();
                return roundToInt ((v - r.start) / (r.interval > 0.0f ? r.interval : 1.0f));
            }();
            const auto it = std::find (rastToChoice.begin(), rastToChoice.end(), def);
            rast->defaultIndex = it != rastToChoice.end() ? (int) (it - rastToChoice.begin()) : 0;

            // Notenwert, den der Takt bei "Frei" zeigt: Vorgabe, sonst 1/8, sonst die Mitte (nie das Ende der Liste)
            lastNote = style.beatShownWhenFree;
            if (lastNote < 0 && it != rastToChoice.end())
                lastNote = def;
            if (lastNote < 0 && choice != nullptr)
                for (int i = 0; i < choice->choices.size(); ++i)
                    if (i != freeIndex && (choice->choices[i] == "1/8" || tr (choice->choices[i]) == "1/8")) { lastNote = i; break; }
            if (lastNote < 0)
                lastNote = rastToChoice.empty() ? 0 : rastToChoice[rastToChoice.size() / 2];

            if (freeIndex >= 0 && syncKey == nullptr)
            {
                syncKey = std::make_unique<ToggleButton>();
                alu::setSyncKey (*syncKey);
                pb::setTooltipKey (*syncKey, "kit.sync.tip");
                syncKey->onClick = [this]
                {
                    const bool syncOn = choiceIndex() != freeIndex;
                    if (syncOn) { lastNote = choiceIndex(); setChoice (freeIndex); }
                    else        setChoice (lastNote);
                };
                syncKey->setWantsKeyboardFocus (true);
                syncKey->setMouseClickGrabsKeyboardFocus (false);
                addAndMakeVisible (*syncKey);
            }
            if (syncKey != nullptr)
                syncKey->setVisible (freeIndex >= 0);
        }
    }

    void ParamControl::rebind (const String& parameterId)
    {
        auto* next = state.getParameter (parameterId);
        jassert (next != nullptr);
        if (next == nullptr || next == parameter)
            return;
        cancelPendingUpdate();
        parameter->removeListener (this);
        id = parameterId;
        parameter = next;
        if (processor != nullptr && styleFromProcessor)
        {
            // Stil des neuen Parameters (Tasten, Beschriftung, Tooltip); das Bauteil bleibt
            const auto widgetBefore = widget;
            style = processor->getControlStyle (id);
            widget = widgetBefore;
        }
        attach();
        parameter->addListener (this);
        if (style.tooltipKey.isNotEmpty())
            setTooltipKey (style.tooltipKey);
        updateTexts();
    }

    void ParamControl::updateTexts()
    {
        if (parameter == nullptr) return;

        // Sprachwechsel: Kürzel, Beschriftung und Tooltip des Stils neu holen (getControlStyle liefert übersetzte Texte)
        if (processor != nullptr && styleFromProcessor)
        {
            const auto fresh = processor->getControlStyle (id);
            style.keys = fresh.keys;
            style.captionKey = fresh.captionKey;
            style.chordGroups = fresh.chordGroups;
            if (fresh.tooltipKey.isNotEmpty() && fresh.tooltipKey != style.tooltipKey)
                setTooltipKey (fresh.tooltipKey);
        }

        const auto options = optionTexts();
        if (toggle != nullptr)   toggle->setButtonText (caption());
        if (syncKey != nullptr)  syncKey->setButtonText (caption());   // das Label des Takt-Reglers ist die Sync-Taste
        if (switcher != nullptr) switcher->setOptions (options);
        if (stepper != nullptr)  stepper->setOptions (options);
        if (keypad != nullptr)
        {
            keypad->setOptions (options);
            keypad->setKeys (style.keys);
            const int n = options.size();
            const int cols = style.keypadColumns > 0 ? style.keypadColumns : n <= 5 ? n : 4;
            const bool twoRows = n > cols;
            // zwei Reihen: Tasten 28 px, damit die Werteanzeige auf der Linie der anderen Regler bleibt
            keypad->setLayout (cols, style.keyWidth, twoRows && ! style.noReadout ? 28 : m::padKey);
        }
        if (rast != nullptr)
        {
            StringArray dots;
            for (auto i : rastToChoice)
                dots.add (options[i]);
            rast->setOptions (dots);
        }
        if (combo != nullptr)
            if (auto* choice = dynamic_cast<AudioParameterChoice*> (parameter))
                fillChoices (*combo, choice->choices);
        handleAsyncUpdate();
        resized();
        repaint();
    }

    void ParamControl::handleAsyncUpdate()
    {
        if (parameter == nullptr) return;
        const int index = choiceIndex();
        if (switcher != nullptr) switcher->setSelectedIndex (index);
        if (keypad != nullptr)   keypad->setSelectedIndex (index);
        if (stepper != nullptr)  stepper->setSelectedIndex (index);
        if (rast != nullptr)
        {
            if (freeIndex < 0 || index != freeIndex)
                lastNote = index;
            const auto it = std::find (rastToChoice.begin(), rastToChoice.end(), lastNote);
            if (it != rastToChoice.end())
                rast->setSelectedIndex ((int) (it - rastToChoice.begin()));
            updateSync();
        }
        if (picker != nullptr)
        {
            if (style.picker == ControlStyle::Picker::chord)
            {
                const auto options = optionTexts();
                int k = 0;
                for (auto& g : style.chordGroups)
                    for (auto& e : g.entries)
                        if (k++ == index)
                        {
                            picker->setValue (options[index].isNotEmpty() ? options[index] : e.name, {});
                            picker->setIntervals (e.intervals);
                        }
            }
            else
            {
                // Tonhöhe: Notenname wie im Panel (Deutsch H), Frequenz darunter
                const int note = firstNote() + index;
                picker->setValue (noteText (note), hzText (midiToHz (note)));
            }
        }
        repaint();
    }

    void ParamControl::updateSync()
    {
        if (rast == nullptr || freeIndex < 0) return;
        const bool syncOn = choiceIndex() != freeIndex;
        if (syncKey != nullptr) syncKey->setToggleState (syncOn, dontSendNotification);
        // Sync an: Takt gilt, Zeit-Regler gedimmt. Sync aus: Takt gedimmt, zeigt den zuletzt gewählten Wert
        alu::setDimmed (*rast, ! syncOn);
        if (timePartner != nullptr)
            timePartner->setDimmed (syncOn);
        repaint();
    }

    void ParamControl::setActive (bool active)
    {
        if (isEnabled() == active) return;
        setEnabled (active);
        repaint();
    }

    void ParamControl::setDimmed (bool dim)
    {
        if (alu::isDimmed (*this) == dim) return;
        alu::setDimmed (*this, dim);
        if (slider != nullptr)
            for (auto* c : slider->getChildren())
                alu::setDimmed (*c, dim);
        repaint();
    }

    void ParamControl::setFlatKey (bool flat)
    {
        if (toggle == nullptr) return;
        widget = flat ? Widget::flatKey : Widget::key;
        if (flat) alu::setFlatKey (*toggle);
        else      alu::setKey (*toggle);
        resized();
    }

    int ParamControl::getFixedWidth() const
    {
        const auto text = caption();
        const bool small = style.size == ControlStyle::Size::small;
        switch (widget)
        {
            case Widget::key:      return alu::keyColumnWidth (text);
            case Widget::flatKey:  return alu::flatKeyWidth (text, small) + 12;
            // Fader-Spalte so breit wie das Label (lange deutsche Labels wie "Bass-Pegel" werden nicht gekürzt)
            case Widget::fader:    return small ? jmax (smallReadoutW + 6, roundToInt (alu::captionWidth (text, function, 9.0f)) + 8)
                                                : jmax (m::faderColW, roundToInt (alu::captionWidth (text, function)) + 8);
            case Widget::switcher: return jmax (roundToInt (alu::captionWidth (text, function)) + 8, switcher->getIdealWidth()) + 16;
            case Widget::keypad:   return jmax (roundToInt (alu::captionWidth (text, function)) + 8, keypad->getIdealWidth() + 8);
            case Widget::picker:   return m::pickerColW;
            case Widget::knob:
                if (style.size == ControlStyle::Size::compact) return compactColW;
                return style.knobScale > 1.0f && ! small ? roundToInt (jmax (112.0f, 64.0f * style.knobScale + 40.0f)) : 0;
            default:               return 0;
        }
    }

    int ParamControl::getRowHeight() const
    {
        if (widget == Widget::mini) return m::miniHeadH + 4 + m::miniTrackH;
        if (style.size == ControlStyle::Size::compact && widget == Widget::knob) return compactRowH;
        if (style.size == ControlStyle::Size::small) return smallRowH;
        return m::rowH + (widget == Widget::knob && style.knobScale > 1.0f ? roundToInt ((style.knobScale - 1.0f) * (float) m::knobGroove) : 0);
    }

    float ParamControl::captionHeight() const
    {
        return style.size == ControlStyle::Size::small ? 14.0f : style.size == ControlStyle::Size::compact ? 16.0f : (float) m::labelH;
    }

    void ParamControl::resized()
    {
        const auto b = getLocalBounds();
        auto inner = b.reduced (m::colPad, 0);
        const int labelBottom = roundToInt (captionHeight());
        const bool small = style.size == ControlStyle::Size::small;

        switch (widget)
        {
            case Widget::knob:
                if (style.size == ControlStyle::Size::compact)
                    slider->setBounds (6, labelBottom + 3, 56 + compactReadoutW, compactGroove);   // Kappe links, Wertfeld rechts (EQ 2)
                else
                    slider->setBounds (inner.withTrimmedTop (labelBottom));
                break;
            case Widget::fader:
                slider->setBounds (inner.withTrimmedTop (labelBottom + (small ? 2 : 6))
                                        .withHeight ((small ? smallGroove : m::knobGroove) + m::readoutGap + (small ? smallReadoutH : m::readoutH)));
                break;
            case Widget::mini:
                slider->setBounds (b.reduced (2, 0).withTrimmedTop (m::miniHeadH + 4).withHeight (m::miniTrackH));
                break;
            case Widget::key:
            case Widget::flatKey:
                toggle->setBounds (b);
                break;
            case Widget::switcher:
            {
                const int w = switcher->getIdealWidth();
                switcher->setBounds ((b.getWidth() - w) / 2, labelBottom + 8, w, switcher->getIdealHeight() + 1);
                break;
            }
            case Widget::keypad:
            {
                const int w = keypad->getIdealWidth(), h = keypad->getIdealHeight();
                const bool twoRows = h > m::padKey + 2 * m::padInset;
                keypad->setBounds ((b.getWidth() - w) / 2, labelBottom + (twoRows ? 2 : 6), w, h + 1);
                break;
            }
            case Widget::stepper:
                stepper->setBounds (inner.withTrimmedTop (labelBottom).withHeight (70).withSizeKeepingCentre (inner.getWidth(), m::stepperH + 8));
                break;
            case Widget::rast:
            case Widget::beat:
            {
                rast->setBounds (Rectangle<int> (m::knobGroove, m::knobGroove).withCentre ({ b.getCentreX(), labelBottom + 6 + m::knobGroove / 2 }));
                if (syncKey != nullptr)
                {
                    const int w = jmin (b.getWidth(), alu::syncKeyWidth (caption()) + 2);
                    syncKey->setBounds (Rectangle<int> (w, labelBottom).withCentre ({ b.getCentreX(), labelBottom / 2 }));
                }
                break;
            }
            case Widget::picker:
                picker->setBounds (Rectangle<int> (m::pickerW + 10, m::pickerH + 12).withCentre ({ b.getCentreX(), labelBottom + 8 + m::pickerH / 2 + 2 }));
                break;
            case Widget::combo:
            {
                const auto field = Rectangle<int> (jmin (inner.getWidth(), 100), m::comboH).withCentre ({ b.getCentreX(), labelBottom + 6 + m::comboH / 2 + 18 });
                combo->setBounds (ds::AluLookAndFeel::boundsForRaised (field));
                break;
            }
            case Widget::automatic:
                break;
        }
    }

    void ParamControl::paint (Graphics& g)
    {
        if (parameter == nullptr) return;
        auto* lnf = dynamic_cast<ds::AluLookAndFeel*> (&getLookAndFeel());
        const auto& t = lnf != nullptr ? lnf->theme() : ds::AluTheme::get (ds::isDark());
        const auto pc = lnf != nullptr ? lnf->getPluginColour() : ds::AluTheme::aluIndigo();
        const auto b = getLocalBounds().toFloat();
        const bool enabled = isEnabled();
        const auto labelArea = b.withHeight (captionHeight());

        const auto drawLabel = [&]
        {
            if (style.size == ControlStyle::Size::small)
            {
                // kleine Regler (7e.1, Bass Control 2): Label 9 px mit Funktionssymbol wie im Mockup
                alu::drawCaption (g, caption(), labelArea, function, enabled, t, Justification::centred, 9.0f);
            }
            else
                alu::drawCaption (g, caption(), labelArea.reduced (style.size == ControlStyle::Size::compact ? 2.0f : 0.0f, 0.0f),
                                  function, enabled, t, style.size == ControlStyle::Size::compact ? Justification::centredLeft : Justification::centred);
        };

        switch (widget)
        {
            case Widget::mini:
            {
                // Kopfzeile 16 px: Name links (Label-Stil 10 px), Wert rechts (11 px Medium, textTitle, Gravur, tnum)
                alu::ScopedFade fade (g, ! enabled);
                const auto head = b.reduced (2.0f, 0.0f).withHeight ((float) m::miniHeadH);
                const auto value = alu::withRealMinus (slider->getTextFromValue (slider->getValue()));
                const auto valueFont = alu::font (11.0f, ds::Weight::medium, true);
                const float vw = GlyphArrangement::getStringWidth (Font (valueFont), value) + 2.0f;
                g.setFont (valueFont);
                alu::drawEngraved (g, value, head.withTrimmedLeft (head.getWidth() - vw), Justification::centredRight,
                                   enabled ? t.textTitle : t.textDisabled, t);
                g.setFont (alu::font (10.0f, ds::Weight::semiBold, false, 0.02f));
                alu::drawEngraved (g, alu::upper (caption()), head.withTrimmedRight (vw + 6.0f), Justification::centredLeft,
                                   enabled ? t.textLabel : t.textDisabled, t);
                break;
            }
            case Widget::key:
            case Widget::flatKey:
                break;   // Name zeichnet die Taste
            case Widget::rast:
            case Widget::beat:
            {
                if (syncKey == nullptr || ! syncKey->isVisible())
                {
                    alu::ScopedFade fade (g, ! enabled);
                    if (widget == Widget::beat)
                    {
                        // Takt ohne "Frei": normales Label mit Notensymbol
                        const auto text = alu::upper (caption());
                        g.setFont (alu::captionFont());
                        const float tw = GlyphArrangement::getStringWidth (Font (alu::captionFont()), text);
                        const float x0 = labelArea.getCentreX() - (tw + 16.0f) * 0.5f;
                        alu::drawNote (g, Rectangle<float> (12.0f, 12.0f).withPosition (x0, labelArea.getCentreY() - 6.5f),
                                       enabled ? t.textLabel : t.textDisabled, false);
                        alu::drawEngraved (g, text, labelArea.withTrimmedLeft (x0 + 16.0f - labelArea.getX()), Justification::centredLeft,
                                           enabled ? t.textLabel : t.textDisabled, t);
                    }
                    else
                        drawLabel();
                }
                const auto readout = Rectangle<float> ((float) m::readoutW, (float) m::readoutH)
                                         .withPosition (b.getCentreX() - m::readoutW * 0.5f, (float) (m::labelH + 6 + m::knobGroove + m::readoutGap));
                const auto options = optionTexts();
                const auto text = options.isEmpty() ? parameter->getCurrentValueAsText() : options[lastNote];
                alu::ScopedFade fade (g, ! enabled);
                alu::drawReadout (g, readout, text, t, alu::isDimmed (*rast),
                                  widget == Widget::beat ? alu::lightColour (*rast, pc, t) : Colour());
                break;
            }
            case Widget::keypad:
            {
                alu::ScopedFade fade (g, ! enabled);
                drawLabel();
                if (! style.noReadout)
                {
                    // Werteanzeige auf der Linie der anderen Regler (92 px), unter einem hohen Feld darunter
                    const float w = jmin (118.0f, b.getWidth() - 8.0f);
                    const float y = jmax ((float) (m::labelH + 6 + m::knobGroove + m::readoutGap), (float) keypad->getBottom() + 2.0f);
                    const auto readout = Rectangle<float> (w, (float) m::readoutH).withPosition (b.getCentreX() - w * 0.5f, jmin (y, b.getBottom() - (float) m::readoutH));
                    alu::drawReadout (g, readout, optionTexts()[choiceIndex()], t);
                }
                break;
            }
            default:
            {
                alu::ScopedFade fade (g, ! enabled);
                drawLabel();
                break;
            }
        }
    }

    //==============================================================================
    // Editor

    /** Spalte der Reglerzeile: ein Bauteil, ein Paar Mini-Slider, eine Naht vor Mix, eine Gruppe Zeit + Takt
        oder ein Stapel flacher LED-Tasten. */
    struct Editor::Column
    {
        enum class Kind { single, miniPair, seam, group, flatStack, section } kind = Kind::single;
        std::vector<ParamControl*> controls;
        String title;   // section: Schlüssel des Abschnittstitels (7c)
    };

    struct Editor::Row
    {
        std::vector<Column> columns;
        std::vector<ParamControl*> longKeys;   // Taster mit langen Namen (> 10 Zeichen) - bei Platznot gestapelt
        int height = m::rowH;
        int titleBand = 0;                     // Abschnitte mit Titel: 18 px über den Reglern (7c)
    };

    Editor::Editor (Processor& p)
        : AudioProcessorEditor (&p), processor (p)
    {
        lookAndFeel.setPluginColour (processor.getPluginColour());
        setLookAndFeel (&lookAndFeel);
        lookAndFeel.onThemeChanged = [this] { themeChanged(); };

        // Reihen aus den Parameter-IDs ("|" = neue Reihe, "#schluessel" = Abschnitt mit Titel, 7c)
        std::vector<std::vector<ParamControl*>> rowControls (1);
        std::vector<std::vector<std::pair<size_t, String>>> rowSections (1);   // Position in der Reihe, Titel
        for (auto& id : processor.getEditorParameters())
        {
            if (id == "|")
            {
                rowControls.emplace_back();
                rowSections.emplace_back();
                continue;
            }
            if (id.startsWithChar ('#'))
            {
                rowSections.back().push_back ({ rowControls.back().size(), id.substring (1) });
                continue;
            }
            if (processor.params.getParameter (id) == nullptr)
            {
                jassertfalse;   // ID gibt es nicht
                continue;
            }
            auto* c = controls.add (new ParamControl (processor, id));
            addAndMakeVisible (*c);
            rowControls.back().push_back (c);
        }

        for (size_t r = 0; r < rowControls.size(); ++r)
        {
            auto& list = rowControls[r];
            if (list.empty()) continue;
            auto row = std::make_unique<Row>();
            const auto& sections = rowSections[r];
            if (! sections.empty())
                row->titleBand = m::labelH;

            // Mix immer ganz rechts hinter einer Naht (§6.7)
            ParamControl* mix = nullptr;
            for (auto* c : list)
                if (c->isMix()) { mix = c; break; }

            std::vector<ParamControl*> minis;
            for (auto* c : list)
                if (c->getWidget() == Widget::mini) minis.push_back (c);

            for (size_t i = 0; i < list.size(); ++i)
            {
                for (auto& [pos, title] : sections)
                    if (pos == i)
                    {
                        // neuer Abschnitt: Naht davor (außer beim ersten), Titel über der Gruppe
                        if (! row->columns.empty())
                            row->columns.push_back ({ Column::Kind::seam, {} });
                        row->columns.push_back ({ Column::Kind::section, {}, title });
                    }
                auto* c = list[i];
                if (c == mix) continue;
                row->height = jmax (row->height, c->getRowHeight());
                if (c->getWidget() == Widget::mini)
                {
                    // Mini-Slider paarweise in der Reihenfolge, die Spalte steht beim ersten des Paars
                    const auto k = (size_t) (std::find (minis.begin(), minis.end(), c) - minis.begin());
                    if (k % 2 == 1) continue;
                    Column col { Column::Kind::miniPair, { c } };
                    if (k + 1 < minis.size()) col.controls.push_back (minis[k + 1]);
                    row->columns.push_back (col);
                    continue;
                }
                // Zeit + Takt: feste Gruppe in einer flachen Mulde, Sync dimmt die Zeit (§6.7)
                if (c->isTime() && i + 1 < list.size() && list[i + 1]->getWidget() == Widget::beat && list[i + 1] != mix)
                {
                    row->columns.push_back ({ Column::Kind::group, { c, list[i + 1] } });
                    list[i + 1]->setTimePartner (c);
                    ++i;
                    continue;
                }
                if (c->getWidget() == Widget::key && c->getParameterId().isNotEmpty()
                    && processor.params.getParameter (c->getParameterId())->getName (100).length() > 10)
                    row->longKeys.push_back (c);
                row->columns.push_back ({ Column::Kind::single, { c } });
            }
            if (mix != nullptr)
            {
                row->columns.push_back ({ Column::Kind::seam, {} });
                row->columns.push_back ({ Column::Kind::single, { mix } });
            }
            rows.push_back (std::move (row));
        }

        display = processor.createDisplay();
        if (display != nullptr)
            addAndMakeVisible (*display);

        bypassButton.setClickingTogglesState (false);
        setTooltipKey (bypassButton, "kit.bypass.tip");
        bypassButton.setWantsKeyboardFocus (true);
        bypassButton.setMouseClickGrabsKeyboardFocus (false);
        bypassButton.onClick = [this]
        {
            if (auto* b = dynamic_cast<AudioParameterBool*> (processor.getBypassParameter()))
            {
                b->beginChangeGesture();
                b->setValueNotifyingHost (b->get() ? 0.0f : 1.0f);
                b->endChangeGesture();
            }
        };
        addAndMakeVisible (bypassButton);

        // Kopf-Extras (7b): Wertanzeigen, flache Taste, Statuslampe
        headItems = processor.getHeadItems();
        for (auto& item : headItems)
            if (item.kind == Processor::HeadItem::Kind::key && processor.params.getParameter (item.parameterId) != nullptr)
            {
                ControlStyle s;
                s.widget = Widget::flatKey;
                s.captionKey = item.captionKey;
                addAndMakeVisible (headKeys.add (new ParamControl (processor, item.parameterId, s)));
            }

        // Preset-Leiste im Kopf, sobald das Plugin Werks-Presets hat. Die Sprache wählt der Nutzer in Faderhaus
        // (%APPDATA%\Faderhaus\settings.json) - kein Einstellungs- oder Sprachknopf im Kopf (Schema §6.1).
        if (processor.presets().hasFactoryPresets())
        {
            presetBar = std::make_unique<PresetBar> (processor.presets());
            addAndMakeVisible (*presetBar);
        }

        // Regler-Textboxen mit dem Alu-LookAndFeel neu anlegen (JUCE erzeugt sie beim setTextBoxStyle noch mit dem
        // Standard-LookAndFeel, bevor der Regler am Editor hängt)
        sendLookAndFeelChange();

        // Anfangsfokus beim Editor selbst, damit der Fokusring erst mit der Tab-Taste erscheint
        setWantsKeyboardFocus (true);
        updateControlTexts();
        themeChanged();

        const auto size = processor.getEditorSize();
        setSize (size.x, size.y);
        startTimerHz (10);
        timerCallback();
    }

    Editor::~Editor()
    {
        stopTimer();
        presetBar.reset();
        rows.clear();
        controls.clear();
        headKeys.clear();
        setLookAndFeel (nullptr);
    }

    void Editor::updateControlTexts()
    {
        for (auto* c : controls)
            c->updateTexts();
        for (auto* c : headKeys)
            c->updateTexts();
    }

    void Editor::languageChanged()
    {
        updateControlTexts();
        if (display != nullptr)
        {
            applyLanguage (*display);
            // Gecachte Hintergründe der Mulden können Text enthalten (Skalen, Beschriftungen)
            struct Invalidate
            {
                static void in (Component& c)
                {
                    if (auto* d = dynamic_cast<Display*> (&c))
                        d->invalidateBackground();
                    for (auto* child : c.getChildren())
                        in (*child);
                }
            };
            Invalidate::in (*display);
        }
        applyLanguage (bypassButton);
        if (presetBar != nullptr)
            applyLanguage (*presetBar);
        resized();
        repaint();
    }

    void Editor::themeChanged()
    {
        // Auch verschachtelte Anzeigen: eine durchsichtige Gruppe mit mehreren Mulden (pb::Display) und
        // Reglern dazwischen auf der Platte. Später hinzugefügte Mulden: refreshDisplayLook() am Editor.
        refreshDisplayLook();
        repaint();
    }

    void Editor::refreshDisplayLook()
    {
        struct Apply
        {
            static void to (Component& c, bool dark, Colour pc)
            {
                if (auto* d = dynamic_cast<Display*> (&c))
                    d->setLook (dark, pc);
                for (auto* child : c.getChildren())
                    to (*child, dark, pc);
            }
        };
        if (display != nullptr)
            Apply::to (*display, lookAndFeel.isDark(), lookAndFeel.getPluginColour());
    }

    void Editor::timerCallback()
    {
        if (auto* b = dynamic_cast<AudioParameterBool*> (processor.getBypassParameter()))
            bypassButton.setToggleState (! b->get(), dontSendNotification);   // leuchtet, wenn der Effekt an ist

        // Inaktive Regler: 45 %, entsättigt (§6.2, 7e.1)
        for (auto* c : controls)
            c->setActive (processor.isControlActive (c->getParameterId()));

        const auto sr = processor.getProcessingSampleRate();
        const double ms = processor.getLatencySamples() > 0 && sr > 0.0 ? processor.getLatencySamples() * 1000.0 / sr : 0.0;
        const auto text = ms < 0.05 ? String ("0 ms") : String (ms, 1) + " ms";   // 1 Sample = "0 ms" (Soll-Bild)
        if (text != latencyText || ! headItems.empty())
        {
            latencyText = text;
            repaint (getLocalBounds().removeFromTop (m::headerH));
        }
    }

    namespace
    {
        /** Name im Kopf ohne "(test)" der Test-Builds und ohne Kürzel "FH "/"PB " - das Kürzel ist die Faderhaus-Marke. */
        String headName()
        {
            auto n = String (JucePlugin_Name).upToLastOccurrenceOf (" (test)", false, false);
            if (n.startsWith ("FH ") || n.startsWith ("PB "))
                n = n.substring (3);
            return n;
        }

        /** Faderhaus-Kürzel für den Plugin-Kopf (Logo/plugin/fh-kuerzel-20.svg, 20er-Raster) */
        const Path& faderhausMark()
        {
            static const Path p = Drawable::parseSVGPath (
                "M2.5 8.35C2.5 7.88 2.83 7.3 3.23 7.06L9.38 3.37C9.72 3.17 10.28 3.17 10.62 3.37L16.77 7.06C17.17 7.3 17.5 7.88 17.5 8.35"
                "V14.35C17.5 15.26 16.76 16 15.85 16H4.15C3.24 16 2.5 15.26 2.5 14.35ZM7 10.5C6.45 10.5 6 10.95 6 11.5C6 12.05 6.45 12.5 7 12.5"
                "H13C13.55 12.5 14 12.05 14 11.5C14 10.95 13.55 10.5 13 10.5ZM11 17.25V18.5C11 19.05 10.55 19.5 10 19.5C9.45 19.5 9 19.05 9 18.5"
                "V17.25ZM10 0.5C10.55 0.5 11 0.95 11 1.5V2.02L10.81 1.9C10.37 1.61 9.63 1.61 9.19 1.9L9 2.02V1.5C9 0.95 9.45 0.5 10 0.5Z");
            return p;
        }

        constexpr float markSize = 20.0f, markGap = 7.0f;
    }

    float Editor::titleWidth() const
    {
        const Font f (alu::titleFont());
        return markSize + markGap + GlyphArrangement::getStringWidth (f, headName());
    }

    Rectangle<float> Editor::latencyWell() const
    {
        // Latenz-Mulde 52 x 20, 8 px vor dem Bypass (§6.1, 6.12)
        const float right = (float) (getWidth() - m::margin - m::bypassSize - m::headGap);
        return { right - (float) m::latencyReadoutW, ((float) m::headerH - (float) m::latencyReadoutH) * 0.5f,
                 (float) m::latencyReadoutW, (float) m::latencyReadoutH };
    }

    void Editor::paint (Graphics& g)
    {
        const auto& t = lookAndFeel.theme();
        const auto pc = lookAndFeel.getPluginColour();
        const float w = (float) getWidth();

        // Platte und Naht
        lookAndFeel.drawPlate (g, getLocalBounds());
        alu::drawSeam (g, (float) m::headerH, 0.0f, w, t);

        // Kennstreifen 4 x 20 mit Glow
        const auto tag = Rectangle<float> (m::tagW, m::tagH).withPosition ((float) m::margin, ((float) m::headerH - m::tagH) * 0.5f);
        Path tagPath;
        tagPath.addRoundedRectangle (tag, 2.0f);
        DropShadow (pc.withAlpha (0.6f), 6, {}).drawForPath (g, tagPath);
        g.setColour (pc);
        g.fillPath (tagPath);
        g.setColour (Colours::white.withAlpha (0.35f));
        g.fillRect (tag.reduced (1.0f, 0.0f).withHeight (1.0f).translated (0.0f, 1.0f));

        // Latenz: "LATENZ" + Mulde 52 x 20 (unter 700 px nur die Mulde)
        const auto well = latencyWell();
        if (processor.showsLatency())
        {
        alu::drawWell (g, well, (float) m::readoutRadius, t);
        g.setFont (alu::font (12.0f, ds::Weight::medium, true));
        g.setColour (t.readout);
        g.drawText (alu::withRealMinus (latencyText), well, Justification::centred, false);
        }
        if (! compactLatency && processor.showsLatency())
        {
            g.setFont (alu::captionFont());
            alu::drawEngraved (g, alu::upper (tr ("kit.latency")),
                               Rectangle<float> (well.getX() - (float) m::latencyLabelGap - 120.0f, 0.0f, 120.0f, (float) m::headerH),
                               Justification::centredRight, t.textLabel, t);
        }

        // Kopf-Extras (7b): Wertanzeige (Label + Mulde), Statuslampe (Mulde mit LED + Text)
        for (size_t i = 0; i < headItems.size() && i < headItemAreas.size(); ++i)
        {
            const auto& item = headItems[i];
            const auto area = headItemAreas[i];
            if (item.kind == Processor::HeadItem::Kind::readout)
                head::drawReadout (g, area, tr (item.captionKey), item.value ? item.value() : String(), item.wellWidth, t);
            else if (item.kind == Processor::HeadItem::Kind::status)
            {
                const bool on = item.lit ? item.lit() : false;
                head::drawStatus (g, area, on ? (item.value ? item.value() : String()) : tr (item.captionKey), on, pc, t);
            }
        }

        // Kürzel: Faderhaus-Marke 20 x 20 mit 55 % Deckkraft und Gravur (Logo/LOGO.md "Plugin-Kopf"), 7 px Abstand, dann der Name
        auto nameArea = Rectangle<float> (tag.getRight() + (float) m::headGap, 0.0f, titleWidth() + 8.0f, (float) m::headerH);
        {
            const auto box = Rectangle<float> (markSize, markSize)
                                 .withPosition (std::round (nameArea.getX()), std::round (((float) m::headerH - markSize) * 0.5f));
            const auto& mark = faderhausMark();
            g.beginTransparencyLayer (0.55f);
            g.setColour (t.engrave);
            g.fillPath (mark, AffineTransform::translation (box.getX(), box.getY() + t.engraveDy));
            g.setColour (t.textTitle);
            g.fillPath (mark, AffineTransform::translation (box.getX(), box.getY()));
            g.endTransparencyLayer();
            nameArea.removeFromLeft (markSize + markGap);
        }
        g.setFont (alu::titleFont());
        alu::drawEngraved (g, headName(), nameArea, Justification::centredLeft, t.textTitle, t);

        // Reglerzeilen: Nähte zwischen Reihen und vor Mix, flache Mulden der Gruppen Zeit + Takt
        for (auto& r : rowSeams)
        {
            g.setOpacity (1.0f);
            alu::drawSeam (g, r.getY(), r.getX(), r.getRight(), t);
        }
        for (auto& r : mixSeams)
            alu::drawVerticalSeam (g, r, t);
        for (auto& r : groupWells)
            alu::drawGroupWell (g, r, t);

        // Abschnittstitel (7c): 11 px Bold, Großbuchstaben, textTitle, mittig über der Gruppe
        g.setFont (alu::font (11.0f, ds::Weight::bold, false, 0.1f));
        for (auto& [r, key] : sectionTitles)
            alu::drawEngraved (g, alu::upper (tr (key)), r, Justification::centred, t.textTitle, t);
    }

    void Editor::layoutRow (Row& row, int top)
    {
        const int available = getWidth() - 2 * m::margin;

        const auto measure = [&row] (int& fixed, int& flexible)
        {
            fixed = 0; flexible = 0;
            for (auto& col : row.columns)
            {
                switch (col.kind)
                {
                    case Column::Kind::seam:      fixed += m::mixSeamW; break;
                    case Column::Kind::section:   break;
                    case Column::Kind::miniPair:  ++flexible; break;
                    case Column::Kind::flatStack:
                    {
                        int w = 0;
                        for (auto* c : col.controls) w = jmax (w, c->getFixedWidth());
                        fixed += w;
                        break;
                    }
                    case Column::Kind::group:     fixed += m::groupExtra; [[fallthrough]];
                    case Column::Kind::single:
                        for (auto* c : col.controls)
                        {
                            const int f = c->getFixedWidth();
                            if (f > 0) fixed += f; else ++flexible;
                        }
                        break;
                }
            }
        };

        int fixed = 0, flexible = 0;
        measure (fixed, flexible);
        auto colWidth = [&] { return flexible > 0 ? jlimit (m::colMinW, m::colW, (available - fixed) / flexible) : m::colW; };

        // Gestapelte flache Taster (7b): reicht der Platz nicht (Spalten unter 96 px), kommen Taster mit langen
        // Namen als flache LED-Tasten übereinander in eine Spalte
        if (colWidth() < 96 && ! row.longKeys.empty())
        {
            std::vector<Column> columns;
            bool placed = false;
            for (auto& col : row.columns)
            {
                const bool isLong = col.kind == Column::Kind::single && col.controls.size() == 1
                                    && std::find (row.longKeys.begin(), row.longKeys.end(), col.controls[0]) != row.longKeys.end();
                if (! isLong) { columns.push_back (col); continue; }
                if (! placed) { columns.push_back ({ Column::Kind::flatStack, row.longKeys }); placed = true; }
            }
            row.columns = columns;
            for (auto* c : row.longKeys) c->setFlatKey (true);
            row.longKeys.clear();
            measure (fixed, flexible);
        }

        const int colW = colWidth();
        int total = 0;
        for (auto& col : row.columns)
        {
            switch (col.kind)
            {
                case Column::Kind::seam:      total += m::mixSeamW; break;
                case Column::Kind::section:   break;
                case Column::Kind::miniPair:  total += colW; break;
                case Column::Kind::flatStack: { int w = 0; for (auto* c : col.controls) w = jmax (w, c->getFixedWidth()); total += w; break; }
                case Column::Kind::group:     total += m::groupExtra; [[fallthrough]];
                case Column::Kind::single:    for (auto* c : col.controls) total += c->getColumnWidth (colW); break;
            }
        }

        // Abschnitte: Titel im Band über den Reglern, Regler darunter
        const int bandTop = top;
        top += row.titleBand;
        int sectionStart = -1;
        String sectionKey;
        const auto closeSection = [&] (int end)
        {
            if (sectionStart >= 0 && sectionKey.isNotEmpty())
                sectionTitles.push_back ({ Rectangle<float> ((float) sectionStart, (float) bandTop, (float) (end - sectionStart), (float) m::labelH), sectionKey });
            sectionStart = -1;
        };

        int x = m::margin + jmax (0, (available - total) / 2);
        for (auto& col : row.columns)
        {
            switch (col.kind)
            {
                case Column::Kind::section:
                    closeSection (x);
                    sectionStart = x;
                    sectionKey = col.title;
                    break;
                case Column::Kind::seam:
                    closeSection (x);
                    mixSeams.push_back ({ (float) (x + 7), (float) (bandTop + m::mixSeamInset), 2.0f,
                                          (float) (row.height + row.titleBand - 2 * m::mixSeamInset) });
                    x += m::mixSeamW;
                    break;
                case Column::Kind::miniPair:
                    // Spalte beginnt 8 px unter der Zeile, 10 px Abstand: erster Slider bei 18 px
                    for (size_t i = 0; i < col.controls.size(); ++i)
                        col.controls[i]->setBounds (x + m::colPad, top + m::miniTop + m::miniGap + (int) i * (m::miniHeadH + 4 + m::miniTrackH + m::miniGap),
                                                    colW - 2 * m::colPad, m::miniHeadH + 4 + m::miniTrackH);
                    x += colW;
                    break;
                case Column::Kind::flatStack:
                {
                    int w = 0;
                    for (auto* c : col.controls) w = jmax (w, c->getFixedWidth());
                    const int n = (int) col.controls.size();
                    const int h = n * m::flatKeyH + (n - 1) * 10;
                    int y = top + (row.height - h) / 2;
                    for (auto* c : col.controls)
                    {
                        c->setBounds (ds::AluLookAndFeel::boundsForRaised ({ x + 6, y, w - 12, m::flatKeyH }));
                        y += m::flatKeyH + 10;
                    }
                    x += w;
                    break;
                }
                case Column::Kind::group:
                {
                    int w = m::groupExtra;
                    for (auto* c : col.controls) w += c->getColumnWidth (colW);
                    groupWells.push_back ({ (float) (x + 1), (float) (top - 4), (float) (w - 2), (float) (row.height + 8) });
                    int cx = x + m::groupPad;
                    for (auto* c : col.controls)
                    {
                        c->setBounds (cx, top, c->getColumnWidth (colW), row.height);
                        cx += c->getColumnWidth (colW);
                    }
                    x += w;
                    break;
                }
                case Column::Kind::single:
                {
                    auto* c = col.controls[0];
                    const int w = c->getColumnWidth (colW);
                    c->setBounds (x, top, w, row.height);
                    x += w;
                    break;
                }
            }
        }
        closeSection (x);
    }

    float Editor::headExtrasWidth() const
    {
        float w = 0.0f;
        int k = 0;
        for (auto& item : headItems)
        {
            if (item.kind == Processor::HeadItem::Kind::readout)     w += head::readoutWidth (tr (item.captionKey), item.wellWidth);
            else if (item.kind == Processor::HeadItem::Kind::status) w += head::statusWidth (tr (item.captionKey), item.value ? item.value() : String());
            else if (k < headKeys.size())                             w += (float) alu::flatKeyWidth (tr (item.captionKey).isNotEmpty() ? tr (item.captionKey)
                                                                                                    : headKeys[k++]->getParameter()->getName (40));
            w += (float) m::headGap;
        }
        return w;
    }

    void Editor::resized()
    {
        const int w = getWidth(), h = getHeight();

        // Kopf (§6.1): Kennstreifen, Name, Preset-Leiste mittig im freien Platz, Latenz, Bypass; Abstände 8 px
        bypassButton.setBounds (ds::AluLookAndFeel::boundsForRaised (
            { w - m::margin - m::bypassSize, (m::headerH - m::bypassSize) / 2, m::bypassSize, m::bypassSize }));
        compactLatency = w < m::compactLatencyBelow;

        // Kopf-Extras von rechts nach links vor der Latenz (bzw. vor dem Bypass)
        const auto well = latencyWell();
        const float labelW = ! processor.showsLatency() ? 0.0f
                             : compactLatency ? 0.0f
                             : GlyphArrangement::getStringWidth (Font (alu::captionFont()), alu::upper (tr ("kit.latency"))) + 2.0f
                                   + (float) m::latencyLabelGap;
        float extrasRight = processor.showsLatency() ? well.getX() - labelW - (float) m::headGap : well.getRight();
        headItemAreas.assign (headItems.size(), {});
        {
            int k = (int) headKeys.size();
            for (int i = (int) headItems.size(); --i >= 0;)
            {
                const auto& item = headItems[(size_t) i];
                float iw = 0.0f;
                if (item.kind == Processor::HeadItem::Kind::readout)     iw = head::readoutWidth (tr (item.captionKey), item.wellWidth);
                else if (item.kind == Processor::HeadItem::Kind::status) iw = head::statusWidth (tr (item.captionKey), item.value ? item.value() : String());
                else if (--k >= 0)
                {
                    auto* key = headKeys[k];
                    iw = (float) (key->getFixedWidth() - 12);
                    key->setBounds (ds::AluLookAndFeel::boundsForRaised (Rectangle<int> (roundToInt (extrasRight - iw), (m::headerH - m::flatKeyH) / 2,
                                                                                          roundToInt (iw), m::flatKeyH)));
                }
                headItemAreas[(size_t) i] = Rectangle<float> (extrasRight - iw, 0.0f, iw, (float) m::headerH);
                extrasRight -= iw + (float) m::headGap;
            }
        }

        if (presetBar != nullptr)
        {
            const int left = m::margin + (int) m::tagW + m::headGap + (int) std::ceil (titleWidth()) + m::headGap;
            const int right = (int) extrasRight + (headItems.empty() && processor.showsLatency() ? 0 : 0);
            const int arrows = 2 * (m::presetArrowW + 4);
            const int field = jlimit (60, m::presetFieldW (w), right - left - arrows);
            const int barW = arrows + field;
            const int x = jmax (left, left + (right - left - barW) / 2);
            presetBar->setBounds (x - ds::AluLookAndFeel::insetSide, 0, barW + 2 * ds::AluLookAndFeel::insetSide, m::headerH);
        }

        // Reglerzeilen: je 118 px, 10 px Abstand mit Naht; mit Anzeige unten bündig, sonst mittig unter dem Kopf
        mixSeams.clear();
        groupWells.clear();
        rowSeams.clear();
        int total = 0;
        for (auto& r : rows) total += r->height;
        total += jmax (0, (int) rows.size() - 1) * m::rowGap;

        sectionTitles.clear();
        for (auto& r : rows) total += r->titleBand;

        const int blockTop = display != nullptr ? h - m::margin - total : m::headerH + (h - m::headerH - total) / 2;
        if (display != nullptr && rows.empty())
        {
            // Ohne Reglerzeile (große Plugins mit freier Fläche): eine Mulde füllt den Bereich unter dem Kopf mit
            // Rand, eine durchsichtige Fläche bekommt alles unter der Naht und setzt ihre Teile selbst
            if (dynamic_cast<Display*> (display.get()) != nullptr)
                display->setBounds (m::margin, m::headerH + m::displayGapTop, w - 2 * m::margin, h - m::margin - m::headerH - m::displayGapTop);
            else
                display->setBounds (0, m::headerH + m::seamH, w, h - m::headerH - m::seamH);
        }
        else if (display != nullptr)
        {
            const int top = m::headerH + m::displayGapTop;
            display->setBounds (m::margin, top, w - 2 * m::margin, blockTop - m::displayGapBottom - top);
        }

        int y = blockTop;
        for (size_t i = 0; i < rows.size(); ++i)
        {
            if (i > 0)
                rowSeams.push_back ({ (float) m::seamInset, (float) (y - m::rowGap / 2 - 1), (float) (w - 2 * m::seamInset), 2.0f });
            layoutRow (*rows[i], y);
            y += rows[i]->height + rows[i]->titleBand + m::rowGap;
        }
        repaint();
    }
}
