#pragma once
#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include <tuple>

// Todos los parámetros que consume el motor, en unidades reales (dB, ms, Hz...).
struct BassSettings
{
    float golpeMs     = 24.0f;   // Tiempo del envolvente de pitch (ataque / pegada)
    float fuerzaDb    = 6.4f;    // Drive de saturación armónica
    float profundidad = 82.0f;   // Peso de sub-graves (%)
    float especial    = 68.0f;   // Armónicos del 808 y ancho estéreo de medios (%)
    float glideMs     = 140.0f;  // Portamento entre notas
    float decaySec    = 1.82f;   // Cola del envolvente de amplitud
    float dynSubidaDb = 3.2f;    // Ganancia aplicada a las subidas de energía
    float dynBajadaDb = -1.8f;   // Ganancia aplicada a las bajadas de energía
    float carFreqHz   = 52.0f;   // Centro del realce de cabina
    float carBoostDb  = 4.2f;    // Ganancia del realce de cabina
    float hpfHz       = 25.0f;   // Frecuencia del filtro subsónico
    float limiterDb   = -0.2f;   // Techo del limitador
    float outputDb    = 0.0f;    // Ganancia de salida
    bool  carOn       = true;
    bool  monoSub     = true;
    bool  hpfOn       = true;
    bool  softClip    = true;
    bool  autoMode    = false;
};

inline bool operator== (const BassSettings& a, const BassSettings& b) noexcept
{
    return std::tie (a.golpeMs, a.fuerzaDb, a.profundidad, a.especial, a.glideMs, a.decaySec,
                     a.dynSubidaDb, a.dynBajadaDb, a.carFreqHz, a.carBoostDb, a.hpfHz,
                     a.limiterDb, a.outputDb, a.carOn, a.monoSub, a.hpfOn, a.softClip, a.autoMode)
        == std::tie (b.golpeMs, b.fuerzaDb, b.profundidad, b.especial, b.glideMs, b.decaySec,
                     b.dynSubidaDb, b.dynBajadaDb, b.carFreqHz, b.carBoostDb, b.hpfHz,
                     b.limiterDb, b.outputDb, b.carOn, b.monoSub, b.hpfOn, b.softClip, b.autoMode);
}

// Motor monofónico 808 + cadena de procesado de car audio.
// Toda la señal se procesa muestra a muestra para poder usarla igual en tiempo real y en exportación.
class BassEngine
{
public:
    void prepare (double sampleRate);
    void setSettings (const BassSettings& newSettings);
    void noteOn (int midiNote, float velocity);

    // Genera numSamples muestras estéreo en left/right (sobrescribe el contenido).
    void render (float* left, float* right, int numSamples);

    float getPeakDb() const noexcept { return meterPeakDb.load(); }
    float getRmsDb()  const noexcept { return meterRmsDb.load(); }

private:
    void reset();
    void updateFilters();
    double renderVoice() noexcept;
    void processFx (float& l, float& r) noexcept;
    static float follow (float current, float input, float coefAttack, float coefRelease) noexcept;

    double sampleRate = 44100.0;
    BassSettings settings;
    BassSettings applied;

    // Voz 808
    bool   voiceActive = false;
    double phase = 0.0, freq = 55.0, targetFreq = 55.0, glideCoef = 1.0;
    double pitchEnv = 0.0, pitchCoef = 0.0;
    double ampEnv = 0.0, ampCoef = 0.0;
    double attackRamp = 1.0, attackInc = 0.0, velocity = 1.0;
    double h2 = 0.0, h3 = 0.0;

    // Filtros (estéreo)
    juce::dsp::IIR::Filter<float> hpfL, hpfR, subL, subR, carL, carR, lpL, lpR;

    // Dinámica dividida, auto y limitador
    float fastEnv = 0.0f, slowEnv = 0.0f, dynGain = 1.0f;
    float fastAtk = 0.0f, fastRel = 0.0f, slowAtk = 0.0f, slowRel = 0.0f;
    float autoRms = 0.0f, autoGain = 1.0f, autoCoef = 0.0f;
    float limGain = 1.0f, limRel = 0.0f;
    float peakLin = 0.0f;

    std::atomic<float> meterPeakDb { -100.0f };
    std::atomic<float> meterRmsDb  { -100.0f };
};
