#include "PresetManager.h"
#include "Parameters.h"

std::vector<FactoryPreset> getFactoryPresets()
{
    namespace P = ParamIDs;

    return {
        { "808 Cabina Clásica",
          { { P::golpe, 18.f }, { P::fuerza, 7.5f }, { P::profundidad, 85.f }, { P::especial, 55.f },
            { P::glide, 120.f }, { P::decay, 1.6f }, { P::dynSubida, 3.f }, { P::dynBajada, -2.f },
            { P::carFreq, 52.f }, { P::carBoost, 4.f } } },

        { "Sub Pegado Dembow",
          { { P::golpe, 10.f }, { P::fuerza, 9.f }, { P::profundidad, 92.f }, { P::especial, 30.f },
            { P::glide, 60.f }, { P::decay, 1.1f }, { P::dynSubida, 5.f }, { P::dynBajada, -4.f },
            { P::carFreq, 50.f }, { P::carBoost, 3.f }, { P::limiter, -0.5f } } },

        { "Perreo Largo",
          { { P::golpe, 30.f }, { P::fuerza, 5.f }, { P::profundidad, 78.f }, { P::especial, 70.f },
            { P::glide, 220.f }, { P::decay, 2.6f }, { P::dynSubida, 1.f }, { P::dynBajada, -1.f },
            { P::carFreq, 55.f }, { P::carBoost, 3.f } } },

        { "Mono Seguro Auto",
          { { P::golpe, 22.f }, { P::fuerza, 4.f }, { P::profundidad, 88.f }, { P::especial, 20.f },
            { P::glide, 100.f }, { P::decay, 1.8f }, { P::monoSub, 1.f }, { P::hpfOn, 1.f },
            { P::hpfHz, 1.f }, { P::softClip, 1.f }, { P::carFreq, 50.f }, { P::carBoost, 2.f } } },

        { "Brillo Parlantes",
          { { P::golpe, 35.f }, { P::fuerza, 10.f }, { P::profundidad, 60.f }, { P::especial, 90.f },
            { P::glide, 140.f }, { P::decay, 1.4f }, { P::dynSubida, 4.f }, { P::carFreq, 62.f },
            { P::carBoost, 6.f } } },

        { "Sub Limpio Club",
          { { P::golpe, 15.f }, { P::fuerza, 3.f }, { P::profundidad, 70.f }, { P::especial, 40.f },
            { P::decay, 0.9f }, { P::carBoost, 1.5f }, { P::limiter, -0.5f }, { P::output, -1.f } } },

        { "Auto Calibrado",
          { { P::autoMode, 1.f }, { P::golpe, 24.f }, { P::fuerza, 6.f }, { P::profundidad, 82.f },
            { P::especial, 60.f }, { P::glide, 140.f }, { P::decay, 1.82f }, { P::softClip, 1.f } } },
    };
}

namespace PresetManager
{
    namespace
    {
        // Escribe el estado actual del APVTS en un objeto JSON.
        juce::var buildPresetVar (juce::AudioProcessorValueTreeState& apvts, const juce::String& name)
        {
            juce::DynamicObject::Ptr root = new juce::DynamicObject();
            juce::DynamicObject::Ptr params = new juce::DynamicObject();

            for (auto* id : ParamIDs::all)
                if (auto* p = apvts.getParameter (id))
                    params->setProperty (id, p->convertFrom0to1 (p->getValue()));

            root->setProperty ("nombre", name);
            root->setProperty ("version", 1);
            root->setProperty ("params", juce::var (params.get()));
            return juce::var (root.get());
        }
    }

    juce::File presetsDirectory()
    {
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                   .getChildFile ("SubCarAudio")
                   .getChildFile ("Presets");
    }

    juce::Array<juce::File> listUserPresets()
    {
        juce::Array<juce::File> result;
        presetsDirectory().findChildFiles (result, juce::File::findFiles, false, "*.json");
        return result;
    }

    void applyPreset (juce::AudioProcessorValueTreeState& apvts,
                      const std::vector<std::pair<const char*, float>>& values)
    {
        for (auto* id : ParamIDs::all)
            if (auto* p = apvts.getParameter (id))
                p->setValueNotifyingHost (p->getDefaultValue());

        for (const auto& [id, value] : values)
            if (auto* p = apvts.getParameter (id))
                p->setValueNotifyingHost (p->convertTo0to1 (value));
    }

    bool saveUserPreset (juce::AudioProcessorValueTreeState& apvts,
                         const juce::String& name, juce::File& outFile)
    {
        auto dir = presetsDirectory();
        dir.createDirectory();

        outFile = dir.getChildFile (juce::File::createLegalFileName (name) + ".json");
        const auto json = juce::JSON::toString (buildPresetVar (apvts, name), true);
        return outFile.replaceWithText (json);
    }

    bool loadPresetFile (juce::AudioProcessorValueTreeState& apvts, const juce::File& file)
    {
        const auto parsed = juce::JSON::parse (file);
        auto* root = parsed.getDynamicObject();
        if (root == nullptr)
            return false;

        auto* params = root->getProperty ("params").getDynamicObject();
        if (params == nullptr)
            return false;

        for (const auto& prop : params->getProperties())
        {
            if (auto* p = apvts.getParameter (prop.name.toString()))
            {
                const auto value = static_cast<float> (static_cast<double> (prop.value));
                p->setValueNotifyingHost (p->convertTo0to1 (value));
            }
        }
        return true;
    }

    bool renameUserPreset (const juce::File& source, const juce::String& newName, juce::File& outFile)
    {
        auto parsed = juce::JSON::parse (source);
        auto* root = parsed.getDynamicObject();
        if (root == nullptr)
            return false;

        root->setProperty ("nombre", newName);
        outFile = source.getSiblingFile (juce::File::createLegalFileName (newName) + ".json");

        if (! outFile.replaceWithText (juce::JSON::toString (parsed, true)))
            return false;

        if (outFile != source)
            source.deleteFile();
        return true;
    }

    bool deleteUserPreset (const juce::File& file)
    {
        return file.deleteFile();
    }
}
