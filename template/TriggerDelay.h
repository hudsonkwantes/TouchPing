#pragma once

#include <cstdint>
#include <cmath>

// ============================================================
// TRIGGER DELAY
// ============================================================
//
// Clock-synchronized trigger echo.
//
// S33: Feedback       = 1 to 4 repeats
// S34: Delay Time     = OFF, 1/32, 1/16, 1/8, 1/4
//
// All seven voices share one delay interval.
//
// Each echo retriggers its resonator.
// No audio buffering.
// No modification of recorded sequences.
//
// ============================================================

class TriggerDelay {
public:

    static constexpr int kVoices = 7;

    static constexpr int kMaxEchoes = 8;

    // Each voice can hold multiple pending echoes.
    static constexpr int kEventsPerVoice = 16;

    static constexpr float kSampleRate = 48000.f;

    // Each repeat retains 50% of the previous velocity.
    static constexpr float kEchoAttenuation = 0.50f;

    // Small tolerance for analog control noise.
    static constexpr float kOffThreshold = 0.008f;

    // ========================================================
    // EVENT
    // ========================================================

    struct Event {

        uint32_t remaining = 0;

        float velocity = 0.f;

        bool active = false;
    };

    // ========================================================
    // STATE
    // ========================================================

    Event events[kVoices][kEventsPerVoice]{};

    bool enabled = false;

    int echoCount = 1;

    uint32_t delaySamples = 6000;

    // ========================================================
    // UTILITIES
    // ========================================================

    static float Clamp(
        float x,
        float lo,
        float hi
    ) {

        return x < lo
            ? lo
            : (x > hi ? hi : x);
    }

    // ========================================================
    // INITIALIZATION
    // ========================================================

    void Init() {

        Clear();

        enabled = false;

        echoCount = 1;

        delaySamples = 6000;
    }

    // ========================================================
    // CLEAR PENDING ECHOES
    // ========================================================

    void Clear() {

        for(int v = 0; v < kVoices; ++v) {

            for(int e = 0;
                e < kEventsPerVoice;
                ++e) {

                events[v][e] = Event{};
            }
        }
    }

    // ========================================================
    // CONFIGURATION
    // ========================================================

    // The fourth argument is retained for compatibility
    // with the existing main.cpp.
    //
    // Frequency distribution no longer affects delay.

    void Configure(
        float delayControl,
        float feedback,
        float bpm,
        float frequencyDistribution
    ) {

        (void)frequencyDistribution;

        delayControl = Clamp(
            delayControl,
            0.f,
            1.f
        );

        feedback = Clamp(
            feedback,
            0.f,
            1.f
        );

        bpm = Clamp(
            bpm,
            30.f,
            240.f
        );

        // ====================================================
        // DELAY OFF
        // ====================================================

        if(delayControl <= kOffThreshold) {

            if(enabled)
                Clear();

            enabled = false;

            return;
        }

        enabled = true;

        // ====================================================
        // FEEDBACK: 1 TO 4 ECHOES
        // ====================================================

        echoCount = 1 + int(
            feedback * float(kMaxEchoes - 1)
            + 0.5f
        );

        if(echoCount < 1)
            echoCount = 1;

        if(echoCount > kMaxEchoes)
            echoCount = kMaxEchoes;

        // ====================================================
        // CLOCK-SYNCHRONIZED DELAY TIME
        // ====================================================

        // Duration of one quarter note in samples.
        const float quarterNoteSamples =
            kSampleRate * 60.f / bpm;

        float division = 0.25f;

        // ----------------------------------------------------
        // 1/32 NOTE
        // ----------------------------------------------------

        if(delayControl < 0.25f) {

            division = 0.125f;
        }

        // ----------------------------------------------------
        // 1/16 NOTE
        // ----------------------------------------------------

        else if(delayControl < 0.50f) {

            division = 0.25f;
        }

        // ----------------------------------------------------
        // 1/8 NOTE
        // ----------------------------------------------------

        else if(delayControl < 0.75f) {

            division = 0.5f;
        }

        // ----------------------------------------------------
        // 1/4 NOTE
        // ----------------------------------------------------

        else {

            division = 1.f;
        }

        delaySamples = uint32_t(
            quarterNoteSamples * division + 0.5f
        );

        if(delaySamples < 1)
            delaySamples = 1;
    }

    // ========================================================
    // SCHEDULE EVENT
    // ========================================================

    void Schedule(
        int voice,
        uint32_t delay,
        float velocity
    ) {

        if(voice < 0 || voice >= kVoices)
            return;

        for(int e = 0;
            e < kEventsPerVoice;
            ++e) {

            Event& event = events[voice][e];

            if(!event.active) {

                event.remaining = delay;

                event.velocity = velocity;

                event.active = true;

                return;
            }
        }

        // Queue full:
        // Discard excess events to prevent overload.
    }

    // ========================================================
    // ORIGINAL TRIGGER
    // ========================================================

    void Trigger(
        int voice,
        float velocity
    ) {

        if(!enabled)
            return;

        if(voice < 0 || voice >= kVoices)
            return;

        float echoVelocity = velocity;

        // ====================================================
        // GENERATE FEEDBACK REPEATS
        // ====================================================

        for(int n = 1; n <= echoCount; ++n) {

            // Progressively reduce trigger velocity.
            echoVelocity *= kEchoAttenuation;

            // Each successive repeat occurs one
            // additional delay interval later.
            const uint32_t eventDelay =
                delaySamples * uint32_t(n);

            Schedule(
                voice,
                eventDelay,
                echoVelocity
            );
        }
    }

    // ========================================================
    // PROCESS DELAYED TRIGGERS
    // ========================================================

    // Called once per audio sample.
    //
    // Returns the velocity of any echo that
    // needs to fire on this sample.

    void Process(float* velocities) {

        for(int v = 0; v < kVoices; ++v)
            velocities[v] = 0.f;

        if(!enabled)
            return;

        // ====================================================
        // PROCESS EACH VOICE
        // ====================================================

        for(int v = 0; v < kVoices; ++v) {

            for(int e = 0;
                e < kEventsPerVoice;
                ++e) {

                Event& event = events[v][e];

                if(!event.active)
                    continue;

                // --------------------------------------------
                // COUNT DOWN
                // --------------------------------------------

                if(event.remaining > 0)
                    --event.remaining;

                // --------------------------------------------
                // FIRE ECHO
                // --------------------------------------------

                if(event.remaining == 0) {

                    // If multiple echoes coincide,
                    // retain the strongest velocity.
                    if(event.velocity > velocities[v]) {

                        velocities[v] =
                            event.velocity;
                    }

                    // Remove event after firing.
                    event.active = false;
                }
            }
        }
    }
};