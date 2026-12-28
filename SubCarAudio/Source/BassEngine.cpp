#include "BassEngine.h"
#include <algorithm>
#include <cmath>

namespace
{
    constexpr double kTwoPi = 6.283185307179586;

    inline float dbToLin (float db) noexcept   { return std::pow (10.0f, db / 20.0f); }
    inline float linToDb (float lin) noexcept  { return 20.0f * std::log10 (std::max (lin, 1.0e-5f)); }

    // Coeficiente de un seguidor de un polo: exp(-1 / (tau * fs)). Devuelve 0 para respuesta instantánea.
    inline double timeCoef (double ms, double fs) noexcept
    {
        return ms <= 0.0 ? 0.0 : std::exp (-1.0 / (ms * 0.001 * fs));
    }

    // Soft clipper: lineal hasta 0.7 y redondea hacia 1.0 por encima.
    inline float softKnee (float x) noexcept
    {
        constexpr float knee = 0.7f;
        const float a = std::abs (x);
        if (a <= knee)
            return x;
        const float y = knee + (1.0f - knee) * std::tanh ((a - knee) / (1.0f - knee));
        return std::copysign (y, x);
    }
}

void BassEngine::prepare (double newSampleRate)
{
    sampleRate = newSampleRate > 0.0 ? newSampleRate : 44100.0;

    fastAtk  = static_cast<float> (timeCoef (1.0,   sampleRate));
    fastRel  = static_cast<float> (timeCoef (10.0,  sampleRate));
    slowAtk  = static_cast<float> (timeCoef (40.0,  sampleRate));
    slowRel  = static_cast<float> (timeCoef (250.0, sampleRate));
    limRel   = static_cast<float> (timeCoef (50.0,  sampleRate));
    autoCoef = static_cast<float> (timeCoef (300.0, sampleRate));
    attackInc = 1.0 / (0.002 * sampleRate); // rampa de 2 ms para evitar clics

    applied = settings;
    reset();
    updateFilters();
}

void BassEngine::reset()
{
    hpfL.reset(); hpfR.reset();
    subL.reset(); subR.reset();
    carL.reset(); carR.reset();
    lpL.reset();  lpR.reset();

    voiceActive = false;
    phase = 0.0;
    ampEnv = 0.0;
    attackRamp = 1.0;
    pitchEnv = 0.0;

    fastEnv = slowEnv = 0.0f;
    dynGain = 1.0f;
    autoRms = 0.0f;
    autoGain = 1.0f;
    limGain = 1.0f;
    peakLin = 0.0f;
}

void BassEngine::updateFilters()
{
    using Coef = juce::dsp::IIR::Coefficients<float>;

    // Profundidad: realce de sub-graves centrado en 55 Hz (hasta +6 dB).
    const float subDb = settings.profundidad / 100.0f * 6.0f;
    auto sub = Coef::makePeakFilter (sampleRate, 55.0, 0.9, dbToLin (subDb));
    subL.coefficients = sub;
    subR.coefficients = sub;

    // Realce de cabina (si está desactivado, ganancia 1 = plano).
    auto car = Coef::makePeakFilter (sampleRate, settings.carFreqHz, 1.1,
                                     dbToLin (settings.carOn ? settings.carBoostDb : 0.0f));
    carL.coefficients = car;
    carR.coefficients = car;

    // Subsónico seleccionable.
    auto hpf = Coef::makeHighPass (sampleRate, settings.hpfHz, 0.707f);
    hpfL.coefficients = hpf;
    hpfR.coefficients = hpf;

    // Separación para mono sub (corte de 110 Hz).
    auto lp = Coef::makeLowPass (sampleRate, 110.0, 0.707f);
    lpL.coefficients = lp;
    lpR.coefficients = lp;
}

void BassEngine::setSettings (const BassSettings& newSettings)
{
    settings = newSettings;
    if (! (settings == applied))
    {
        applied = settings;
        updateFilters();
    }
}

void BassEngine::noteOn (int midiNote, float vel)
{
    targetFreq = 440.0 * std::pow (2.0, (midiNote - 69) / 12.0);

    // Sin deslizamiento cuando la voz estaba en silencio.
    if (! voiceActive)
        freq = targetFreq;

    velocity = juce::jlimit (0.0, 1.0, static_cast<double> (vel));

    // Envolvente de pitch: caída de 7 semitonos con constante de tiempo Golpe / 3.
    pitchEnv  = 1.0;
    pitchCoef = timeCoef (std::max (1.0, static_cast<double> (settings.golpeMs)) / 3.0, sampleRate);

    // Envolvente de amplitud: -60 dB al cabo de "Decay" segundos.
    ampEnv  = 1.0;
    ampCoef = timeCoef (std::max (20.0, settings.decaySec * 1000.0 / 6.9), sampleRate);

    // Glide: constante de tiempo Glide / 3 (0 = salto directo).
    glideCoef = 1.0 - timeCoef (settings.glideMs / 3.0, sampleRate);

    // Armónicos 2 y 3 proporcionales a "Especial".
    h2 = 0.35 * settings.especial / 100.0;
    h3 = 0.12 * settings.especial / 100.0;

    attackRamp = 0.0;
    voiceActive = true;
}

double BassEngine::renderVoice() noexcept
{
    if (! voiceActive)
        return 0.0;

    freq += (targetFreq - freq) * glideCoef;

    const double pitchMul = std::pow (2.0, 7.0 * pitchEnv / 12.0);
    pitchEnv *= pitchCoef;

    phase += freq * pitchMul / sampleRate;
    if (phase >= 1.0)
        phase -= 1.0;

    const double w = std::sin (kTwoPi * phase)
                   + h2 * std::sin (2.0 * kTwoPi * phase)
                   + h3 * std::sin (3.0 * kTwoPi * phase);

    attackRamp = std::min (1.0, attackRamp + attackInc);
    ampEnv *= ampCoef;
    if (ampEnv < 1.0e-4)
        voiceActive = false;

    return w / (1.0 + h2 + h3) * ampEnv * attackRamp * velocity;
}

float BassEngine::follow (float current, float input, float coefAttack, float coefRelease) noexcept
{
    const float c = (input > current) ? coefAttack : coefRelease;
    return c * current + (1.0f - c) * input;
}

void BassEngine::processFx (float& l, float& r) noexcept
{
    const auto& s = settings;

    // 1) Filtro subsónico: quita energía inaudible que el subwoofer no reproduce.
    if (s.hpfOn)
    {
        l = hpfL.processSample (l);
        r = hpfR.processSample (r);
    }

    // 2) Fuerza: saturación armónica normalizada (ganancia unitaria a escala completa).
    const float drive = dbToLin (s.fuerzaDb);
    const float norm  = std::tanh (drive);
    l = std::tanh (drive * l) / norm;
    r = std::tanh (drive * r) / norm;

    // 3) Profundidad: presencia del sub en 30-80 Hz.
    l = subL.processSample (l);
    r = subR.processSample (r);

    // 4) Especial: separa sub y medios. Bajo 110 Hz se pasa a mono (si mono sub está activo)
    //    y los medios-agudos se ensanchan en estéreo.
    const float width = 1.0f + 0.35f * (s.especial / 100.0f);
    float lowL = lpL.processSample (l);
    float lowR = lpR.processSample (r);
    float hiL = l - lowL;
    float hiR = r - lowR;
    const float mid  = 0.5f * (hiL + hiR);
    const float side = 0.5f * (hiL - hiR) * width;
    hiL = mid + side;
    hiR = mid - side;
    if (s.monoSub)
    {
        const float m = 0.5f * (lowL + lowR);
        lowL = m;
        lowR = m;
    }
    l = lowL + hiL;
    r = lowR + hiR;

    // 5) Realce de cabina (frecuencia central configurable, por defecto 52 Hz).
    l = carL.processSample (l);
    r = carR.processSample (r);

    // 6) Dinámica dividida: compara un seguidor rápido con uno lento para detectar
    //    subidas (ataque) y bajadas (caída), y aplica una ganancia distinta a cada una.
    const float m = 0.5f * (std::abs (l) + std::abs (r));
    fastEnv = follow (fastEnv, m, fastAtk, fastRel);
    slowEnv = follow (slowEnv, m, slowAtk, slowRel);

    const float diff = fastEnv - slowEnv;
    const float ref  = slowEnv + 1.0e-6f;
    const float rise = juce::jlimit (0.0f, 1.0f, std::max (0.0f,  diff) / ref);
    const float fall = juce::jlimit (0.0f, 1.0f, std::max (0.0f, -diff) / ref);
    const float dynTarget = dbToLin (s.dynSubidaDb * rise + s.dynBajadaDb * fall);
    dynGain += (dynTarget - dynGain) * 0.01f;
    l *= dynGain;
    r *= dynGain;

    // 7) Modo auto: nivela la potencia media hacia ~-15 dBFS. Sin modo auto, vuelve a 1.0.
    autoRms = autoCoef * autoRms + (1.0f - autoCoef) * 0.5f * (l * l + r * r);
    const float autoTarget = autoRms > 1.0e-6f
                                 ? juce::jlimit (0.25f, 4.0f, 0.18f / std::sqrt (autoRms))
                                 : 1.0f;
    const float wantedAuto = s.autoMode ? autoTarget : 1.0f;
    autoGain += (wantedAuto - autoGain) * 0.0005f;
    l *= autoGain;
    r *= autoGain;

    // 8) Ganancia de salida.
    const float outG = dbToLin (s.outputDb);
    l *= outG;
    r *= outG;

    // 9) Soft clipper y limitador de techo (el último paso antes de salir).
    if (s.softClip)
    {
        l = softKnee (l);
        r = softKnee (r);
    }

    const float ceiling = dbToLin (s.limiterDb);
    const float peak = std::max (std::abs (l), std::abs (r));
    const float needed = peak > ceiling ? ceiling / peak : 1.0f;
    limGain = needed < limGain ? needed : needed + (limGain - needed) * limRel;
    l *= limGain;
    r *= limGain;
}

void BassEngine::render (float* left, float* right, int numSamples)
{
    if (numSamples <= 0)
        return;

    float blockPeak = 0.0f;
    float sumSquares = 0.0f;

    for (int i = 0; i < numSamples; ++i)
    {
        float l = static_cast<float> (renderVoice());
        float r = l;
        processFx (l, r);

        left[i]  = l;
        right[i] = r;

        blockPeak = std::max (blockPeak, std::max (std::abs (l), std::abs (r)));
        sumSquares += l * l + r * r;
    }

    // Medidores: pico con caída suave y RMS del bloque.
    peakLin = std::max (blockPeak, peakLin * 0.92f);
    meterPeakDb.store (linToDb (peakLin));
    meterRmsDb.store (linToDb (std::sqrt (sumSquares / (2.0f * numSamples))));
}
