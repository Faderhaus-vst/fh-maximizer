// Rendert den Editor eines eigenen Plugins in ein PNG (Design-Prüfung ohne DAW):
//
//   <Plugin>EditorSnapshot.exe <bild.png> [light|dark]
//
// Wird gegen den Shared-Code des Plugins gelinkt (design_system_add_editor_snapshot in DesignSystem.cmake).

#include <juce_audio_processors/juce_audio_processors.h>
#include "DesignSystem.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();

int main (int argc, char** argv)
{
    if (argc < 2)
    {
        std::printf ("Aufruf: EditorSnapshot <bild.png> [light|dark]\n");
        return 2;
    }

    juce::ScopedJuceInitialiser_GUI gui;

   #if DS_HAS_RUNTIME
    if (argc > 2)
        ds::Theme::get().setMode (ds::Theme::modeFromString (argv[2]));
   #endif

    std::unique_ptr<juce::AudioProcessor> processor (createPluginFilter());
    processor->setPlayConfigDetails (2, 2, 48000.0, 512);
    processor->prepareToPlay (48000.0, 512);

    std::unique_ptr<juce::AudioProcessorEditor> editor (processor->createEditorAndMakeActive());

    if (editor == nullptr)
        return 1;

    const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.5f);
    const juce::File target (juce::File::getCurrentWorkingDirectory().getChildFile (juce::String::fromUTF8 (argv[1])));
    target.deleteFile();

    {
        juce::FileOutputStream out (target);
        juce::PNGImageFormat().writeImageToStream (image, out);
    }

    processor->editorBeingDeleted (editor.get());
    editor = nullptr;
    processor->releaseResources();
    processor = nullptr;

    std::printf ("%s: %dx%d\n", target.getFullPathName().toRawUTF8(), image.getWidth(), image.getHeight());
    return 0;
}
