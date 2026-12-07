#pragma once

#include "daisysp.h"
#include "FrequencyDistribution.h"
#include "DecayDistribution.h"
#include "Crush.h"

#include <cstdint>
#include <cmath>

class ResonatorBank {
public:

    static constexpr int kBands = 7;

    // ========================================================
    // CONFIGURATION
    // ========================================================

    static constexpr float kSampleRate = 48000.f;

    // Fixed SVF resonance
    static constexpr float kResonance = 0.999f;

    // Amplitude envelope
    static constexpr float kMinDecay = 0.03f;
    static constexpr float kMaxDecay = 3.00f;
    static constexpr float kAttackTime = 0.002f;

    // Internal excitation
    static constexpr float kExcitationTime = 0.001f;

    // Body
    static constexpr float kPitchSweepAmount = 1.2f;
    static constexpr float kPitchTimeConstant = 0.01f;
    static constexpr float kBodyDrive = 3.0f;

    // Rattle
    static constexpr float kRattleBandwidth = 5000.f;
    static constexpr float kRattleDepth = 1.60f;

    // Frequency smoothing
    static constexpr float kFrequencySmooth = 0.025f;

    // Output gain
    static constexpr float kMasterGain = 2.0f;

    // --------------------------------------------------------
    // STRIKE LEVEL
    // --------------------------------------------------------
    //
    // A resonant SVF struck by a short burst rings with an
    // amplitude proportional to its frequency, so low voices
    // came out far quieter than high ones. Each strike is
    // scaled by the voice's CURRENT frequency to cancel that,
    // then tilted so lows sit a little louder (ears need it).

    // Strike = fixed-polarity pulse + some noise.
    // The pulse makes every hit ring at a consistent level;
    // the noise keeps slight hit-to-hit variation.
    static constexpr float kPulseAmount = 1.0f;
    static constexpr float kNoiseAmount = 0.35f;

    // Frequency where the strike level is unchanged.
    static constexpr float kStrikeRefHz = 1000.f;

    // Low-end tilt: 0 = every voice rings equally,
    // 0.3 = 55 Hz rings ~+7.5 dB louder than 1 kHz.
    static constexpr float kLowTilt = 0.30f;

    // Overall strike calibration (keeps ~1 kHz voices at
    // their previous level).
    static constexpr float kStrikeGain = 0.16f;

    // ========================================================
    // STRIKE RESONATOR
    // ========================================================
    //
    // Same double-sampled Chamberlin SVF as daisysp::Svf
    // (identical tuning and damping), minus its cubic
    // limiter, which clamped LOW voices far harder than high
    // ones. State is exposed so each hit can control the
    // hidden ring left over from earlier hits.

    struct Resonator {

        float low = 0.f;
        float band = 0.f;
        float freq = 0.f;
        float damp = 0.f;

        float cachedRes = -1.f;
        float cachedDamp = 0.f;

        void SetFreq(float fc, float sr, float res) {

            const float maxFc = sr / 3.f;

            if(fc > maxFc)
                fc = maxFc;

            float x = fc / (sr * 2.f);

            if(x > 0.25f)
                x = 0.25f;

            freq = 2.f * sinf(3.14159265359f * x);

            if(res != cachedRes) {
                cachedRes = res;
                cachedDamp = 2.f * (1.f - powf(res, 0.25f));
            }

            float d = cachedDamp;
            const float limit = 2.f / freq - freq * 0.5f;

            if(limit < d) d = limit;
            if(2.f < d) d = 2.f;

            damp = d;
        }

        float Process(float in) {

            float notch = in - damp * band;
            low += freq * band;
            float high = notch - low;
            band += freq * high;

            float out = 0.5f * band;

            notch = in - damp * band;
            low += freq * band;
            high = notch - low;
            band += freq * high;

            return out + 0.5f * band;
        }

        void Scale(float k) {
            low *= k;
            band *= k;
        }
    };

    // ========================================================
    // BAND
    // ========================================================

    struct Band {

        // External input resonator (original behaviour)
        daisysp::Svf filter;

        // Internal strike resonator
        Resonator strike;
        float strikeOut = 0.f;
        float strikePolarity = 1.f;

        Crush crush;

        // Frequency
        float frequency = 100.f;
        float targetFrequency = 100.f;

        // Amplitude envelope
        float amplitude = 0.f;
        float decayCoefficient = 0.999f;

        // Attack
        float attackIncrement = 0.f;
        uint32_t attackRemaining = 0;
        float attackTarget = 1.f;

        // Internal excitation
        float excitation = 0.f;

        // Performance gate
        float gate = 0.f;

        // Body
        float bodyWeight = 0.f;
        float targetBodyWeight = 0.f;
        float pitchEnvelope = 0.f;

        // Rattle
        float noiseWeight = 0.f;
        float targetNoiseWeight = 0.f;
        float noiseModulation = 0.f;

        // Crush
        float crushWeight = 0.f;
        float targetCrushWeight = 0.f;

        // Strike level for the current hit
        float strikeGain = 1.f;

    };

    // ========================================================
    // STATE
    // ========================================================

    Band bands[kBands];

    float sampleRate = kSampleRate;

    uint32_t attackSamples = 96;

    float excitationCoefficient = 0.f;
    float pitchCoefficient = 0.f;
    float rattleFilterCoefficient = 0.f;

    float baselineDecay = 0.45f;
    float stepDecayDepth = 0.f;

    // External share of the excitation, from the last block.
    float lastExternalGain = 0.f;

    uint32_t noiseState = 0xA341316Cu;
    uint32_t modulationCounter = 0;

    // ========================================================
    // UTILITIES
    // ========================================================

    static float Clamp(float x, float lo, float hi) {
        return x < lo ? lo : (x > hi ? hi : x);
    }

    static float Soft(float x) {
        return x / (1.f + fabsf(x));
    }

    float EnvelopeCoefficient(float seconds) const {
        return expf(
            -6.907755f / (sampleRate * seconds)
        );
    }

    // ========================================================
    // INITIALIZATION
    // ========================================================

    void Init(float sr) {

        sampleRate = sr;

        noiseState = 0xA341316Cu;
        modulationCounter = 0;

        attackSamples = uint32_t(
            sampleRate * kAttackTime + 0.5f
        );

        if(attackSamples < 1)
            attackSamples = 1;

        static constexpr float frequencies[kBands] = {
            65.f,
            110.f,
            185.f,
            310.f,
            520.f,
            875.f,
            1470.f
        };

        excitationCoefficient =
            EnvelopeCoefficient(kExcitationTime);

        pitchCoefficient = expf(
            -1.f /
            (sampleRate * kPitchTimeConstant)
        );

        rattleFilterCoefficient =
            1.f - expf(
                -2.f * 3.14159265359f *
                kRattleBandwidth / sampleRate
            );

        baselineDecay = 0.45f;
        stepDecayDepth = 0.f;

        const float initialSeconds =
            kMinDecay *
            powf(
                kMaxDecay / kMinDecay,
                baselineDecay
            );

        for(int i = 0; i < kBands; ++i) {

            Band& b = bands[i];

            b.filter.Init(sampleRate);
            b.filter.SetRes(kResonance);

            b.strike = Resonator{};
            b.strikeOut = 0.f;
            b.strikePolarity = 1.f;

            b.crush.Init();

            b.frequency = frequencies[i];
            b.targetFrequency = frequencies[i];

            b.filter.SetFreq(b.frequency);
            b.strike.SetFreq(b.frequency, sampleRate, kResonance);

            b.amplitude = 0.f;

            b.decayCoefficient =
                EnvelopeCoefficient(initialSeconds);

            b.attackIncrement = 0.f;
            b.attackRemaining = 0;
            b.attackTarget = 1.f;

            b.excitation = 0.f;
            b.gate = 0.f;

            b.bodyWeight = 0.f;
            b.targetBodyWeight = 0.f;
            b.pitchEnvelope = 0.f;

            b.noiseWeight = 0.f;
            b.targetNoiseWeight = 0.f;
            b.noiseModulation = 0.f;

            b.crushWeight = 0.f;
            b.targetCrushWeight = 0.f;
        }
    }

    // ========================================================
    // FREQUENCY DISTRIBUTION
    // ========================================================

    void SetFrequencyDistribution(float position) {

        float frequencies[kBands];

        FrequencyDistribution::Calculate(
            position,
            frequencies
        );

        for(int i = 0; i < kBands; ++i) {

            bands[i].targetFrequency =
                frequencies[i];
        }
    }

    // ========================================================
    // DECAY
    // ========================================================

    void SetDecay(float baseline, float depth) {

        baselineDecay = Clamp(
            baseline,
            0.f,
            1.f
        );

        stepDecayDepth = Clamp(
            depth,
            0.f,
            1.f
        );
    }

    // ========================================================
    // CHARACTER WEIGHTS
    // ========================================================

    void SetBodyWeight(int voice, float weight) {

        if(voice < 0 || voice >= kBands)
            return;

        bands[voice].targetBodyWeight =
            Clamp(weight, 0.f, 1.f);
    }

    void SetRattleWeight(int voice, float weight) {

        if(voice < 0 || voice >= kBands)
            return;

        bands[voice].targetNoiseWeight =
            Clamp(weight, 0.f, 1.f);
    }

    void SetCrushWeight(int voice, float weight) {

        if(voice < 0 || voice >= kBands)
            return;

        bands[voice].targetCrushWeight =
            Clamp(weight, 0.f, 1.f);
    }

    // ========================================================
    // EXCITATION
    // ========================================================

    void Excite(
        int index,
        float velocity,
        float strength,
        int step
    ) {

        if(index < 0 || index >= kBands)
            return;

        Band& b = bands[index];

        const float level = Clamp(
            velocity * strength,
            0.f,
            1.f
        );

        // ----------------------------------------------------
        // PER-STEP DECAY
        // ----------------------------------------------------

        const float baselineSeconds =
            kMinDecay *
            powf(
                kMaxDecay / kMinDecay,
                baselineDecay
            );

        const float multiplier =
            DecayDistribution::Calculate(
                index,
                step,
                stepDecayDepth
            );

        const float seconds =
            baselineSeconds * multiplier;

        b.decayCoefficient =
            EnvelopeCoefficient(seconds);

        // ----------------------------------------------------
        // ATTACK + HIDDEN RING
        // ----------------------------------------------------

        // The strike resonator keeps ringing (Q ~ 2000) long
        // after the envelope closes. Left alone, a new hit
        // lands on that hidden ring at a random phase and can
        // partly cancel. So on every hit the ring is first
        // scaled down to the level actually being heard.

        float strikeLevel = level;

        if(lastExternalGain > 0.001f) {

            // External input in use: the original envelope
            // ramp (it gates the external resonance).
            //
            // A quieter retrigger (e.g. an echo) must never
            // pull the envelope down: ramp only upward, and
            // never below an attack already in progress.

            float target = level;

            if(b.amplitude > target)
                target = b.amplitude;

            if(b.attackRemaining > 0 &&
               b.attackTarget > target)
                target = b.attackTarget;

            // Ring ends the ramp at today's audible level.
            b.strike.Scale(
                target > 0.f ? b.amplitude / target : 0.f
            );

            b.attackRemaining = attackSamples;
            b.attackTarget = target;

            b.attackIncrement =
                (target - b.amplitude) /
                float(attackSamples);
        }
        else {

            // Internal only: fold the envelope into the ring
            // and open the envelope fully. Output is exactly
            // continuous, so no ramp is needed.
            b.strike.Scale(b.amplitude);

            b.amplitude = 1.f;
            b.attackRemaining = 0;
            b.attackTarget = 1.f;
            b.attackIncrement = 0.f;

            // The envelope used to carry velocity as well:
            // keep the same velocity response.
            strikeLevel = level * level;
        }

        // ----------------------------------------------------
        // RETRIGGER
        // ----------------------------------------------------

        // Push in the direction the ring is already moving,
        // so a retrigger never cancels what is sounding.
        b.strikePolarity =
            b.strike.band < 0.f ? -1.f : 1.f;

        if(strikeLevel > b.excitation)
            b.excitation = strikeLevel;

        b.strikeGain = StrikeGain(b.frequency);

        b.pitchEnvelope = 1.f;
    }

    // ========================================================
    // STRIKE GAIN
    // ========================================================

    // Burst-to-ring gain of the SVF is ~ f * |burst spectrum|.
    // The burst is an exponential pulse, flat up to its corner
    // frequency. Invert that, then apply the low-end tilt.

    float StrikeGain(float frequency) const {

        const float f = Clamp(frequency, 20.f, 18000.f);

        const float tau =
            kExcitationTime / 6.907755f;

        const float corner =
            1.f / (6.28318531f * tau);

        const float rf = f / corner;
        const float rr = kStrikeRefHz / corner;

        const float response =
            (f / kStrikeRefHz) *
            sqrtf((1.f + rr * rr) / (1.f + rf * rf));

        const float tilt = powf(
            f / kStrikeRefHz,
            -kLowTilt
        );

        return kStrikeGain * tilt / response;
    }

    // ========================================================
    // WHITE NOISE
    // ========================================================

    float GenerateNoise() {

        noiseState ^= noiseState << 13;
        noiseState ^= noiseState >> 17;
        noiseState ^= noiseState << 5;

        return float(noiseState >> 8) *
            (1.f / 8388607.5f) - 1.f;
    }

    // ========================================================
    // AUDIO PROCESSING
    // ========================================================

    float Process(
        uint8_t audibleMask,
        float fadeSeconds = 0.002f,
        float externalAudio = 0.f,
        float internalMix = 1.f
    ) {

        float mix = 0.f;

        // ----------------------------------------------------
        // SOURCE MIX
        // ----------------------------------------------------

        const float internalGain =
            Clamp(internalMix, 0.f, 1.f);

        const float externalGain =
            1.f - internalGain;

        lastExternalGain = externalGain;

        const bool updateFrequency =
            (modulationCounter++ & 15u) == 0u;

        for(int i = 0; i < kBands; ++i) {

            Band& b = bands[i];

            // ------------------------------------------------
            // SMOOTH CHARACTER WEIGHTS
            // ------------------------------------------------

            b.bodyWeight += 0.002f *
                (b.targetBodyWeight - b.bodyWeight);

            b.noiseWeight += 0.002f *
                (b.targetNoiseWeight - b.noiseWeight);

            b.crushWeight += 0.002f *
                (b.targetCrushWeight - b.crushWeight);

            // ------------------------------------------------
            // FREQUENCY + BODY
            // ------------------------------------------------

            if(updateFrequency) {

                b.frequency += kFrequencySmooth *
                    (b.targetFrequency - b.frequency);

                const float pitchExcursion =
                    b.pitchEnvelope *
                    b.bodyWeight *
                    kPitchSweepAmount;

                const float frequency = Clamp(
                    b.frequency * (1.f + pitchExcursion),
                    20.f,
                    18000.f
                );

                b.filter.SetFreq(frequency);
                b.strike.SetFreq(frequency, sampleRate, kResonance);
            }

            // ------------------------------------------------
            // BODY ENVELOPE
            // ------------------------------------------------

            b.pitchEnvelope *= pitchCoefficient;

            if(b.pitchEnvelope < 0.0001f)
                b.pitchEnvelope = 0.f;

            // ------------------------------------------------
            // INTERNAL EXCITATION
            // ------------------------------------------------

            const float internalExcitation =
                (kPulseAmount +
                 kNoiseAmount * GenerateNoise()) *
                b.strikePolarity *
                b.excitation *
                b.strikeGain;

            b.excitation *= excitationCoefficient;

            if(b.excitation < 0.0001f)
                b.excitation = 0.f;

            // ------------------------------------------------
            // EXTERNAL EXCITATION
            // ------------------------------------------------

            // Continuously receives external audio.
            // Sequencer envelopes control audibility.

            const float externalExcitation =
                externalAudio;

            // ------------------------------------------------
            // INTERNAL / EXTERNAL CROSSFADE
            // ------------------------------------------------

            // ------------------------------------------------
            // SVF BANDPASS
            // ------------------------------------------------

            // External: same filter and level as before.
            b.filter.Process(
                externalExcitation * externalGain
            );

            // Internal: own clean resonator.
            b.strikeOut = b.strike.Process(
                internalExcitation * internalGain
            );

            const float filtered =
                b.filter.Band() +
                b.strikeOut;

            // ------------------------------------------------
            // BODY SOFT CLIPPING
            // ------------------------------------------------

            const float bodyAmount = Clamp(
                b.bodyWeight * b.pitchEnvelope,
                0.f,
                1.f
            );

            const float drive =
                1.f + kBodyDrive * bodyAmount;

            const float saturated =
                tanhf(filtered * drive);

            const float bodyProcessed =
                filtered +
                bodyAmount * (saturated - filtered);

            // ------------------------------------------------
            // RATTLE: NOISE AM
            // ------------------------------------------------

            const float rawNoise =
                GenerateNoise();

            b.noiseModulation +=
                rattleFilterCoefficient *
                (rawNoise - b.noiseModulation);

            const float amGain = Clamp(
                1.f +
                b.noiseWeight *
                kRattleDepth *
                b.noiseModulation,
                0.f,
                2.f
            );

            const float rattled =
                bodyProcessed * amGain;

            // ------------------------------------------------
            // CRUSH: BIT + RATE REDUCTION
            // ------------------------------------------------

            const float transformed =
                b.crush.Process(
                    rattled,
                    b.crushWeight
                );

            // ------------------------------------------------
            // AMPLITUDE ATTACK + DECAY
            // ------------------------------------------------

            if(b.attackRemaining > 0) {

                b.amplitude += b.attackIncrement;

                --b.attackRemaining;

                if(b.attackRemaining == 0)
                    b.amplitude = b.attackTarget;
            }
            else {

                b.amplitude *= b.decayCoefficient;
            }

            if(b.amplitude < 0.0001f &&
               b.attackRemaining == 0) {

                b.amplitude = 0.f;
            }

            // ------------------------------------------------
            // SHARED AMPLITUDE ENVELOPE
            // ------------------------------------------------

            const float voice =
                transformed * b.amplitude;


            // ------------------------------------------------
            // PERFORMANCE GATE
            // ------------------------------------------------

            const float target =
                (audibleMask & (1u << i))
                    ? 1.f
                    : 0.f;

            const float fadeTime = Clamp(
                fadeSeconds,
                0.002f,
                3.f
            );

            const float increment =
                1.f / (sampleRate * fadeTime);

            b.gate += Clamp(
                target - b.gate,
                -increment,
                increment
            );

            // ------------------------------------------------
            // OUTPUT MIX
            // ------------------------------------------------

            mix += voice *
                b.gate;
        }

        // ====================================================
        // MASTER OUTPUT
        // ====================================================

        return Soft(mix * kMasterGain);
    }
};