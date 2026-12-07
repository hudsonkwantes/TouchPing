#pragma once

#include <cstdint>
#include <cmath>

// ============================================================
// TRIGGER DELAY
// ============================================================
//
// Clock-synchronized trigger echo.
//
// S33: Feedback       = 1 to 8 repeats
// S34: Delay Time     = OFF, 1/32, 1/16, 1/8, 1/4
//
// All seven voices share one delay interval.
//
// Each echo retriggers its resonator.
// No audio buffering.
// No modification of recorded sequences.
//
// Each original trigger owns ONE chained event per voice:
// when it fires, it reschedules itself one delay interval
// later until its repeats are used up. Echoes that land on
// the same moment are merged, so the queue only overflows
// in extreme cases, and then the weakest echo is dropped.
//
// ============================================================

class TriggerDelay {
public:

    static constexpr int kVoices = 7;

    static constexpr int kMaxEchoes = 8;

    // Concurrent echo chains per voice.
    static constexpr int kEventsPerVoice = 32;

    static constexpr float kSampleRate = 48000.f;

    // First repeat is 50% of the original velocity.
    // Short settings keep halving per repeat.
    static constexpr float kEchoAttenuation = 0.50f;

    // At long feedback settings the fade is stretched so the
    // final repeat lands at this velocity instead of
    // vanishing (0.5^8 would be 0.004).
    static constexpr float kTailFloor = 0.10f;

    // Echoes due within this many samples of each other
    // are merged into one event.
    static constexpr int32_t kMergeWindow = 32;

    // Small tolerance for analog control noise.
    static constexpr float kOffThreshold = 0.008f;

    // ========================================================
    // EVENT
    // ========================================================

    struct Event {

        uint32_t fireTime = 0;

        float velocity = 0.f;

        float ratio = kEchoAttenuation;

        uint8_t echoesLeft = 0;
    };

    // ========================================================
    // STATE
    // ========================================================

    // Active events per voice are packed into
    // events[v][0 .. count[v] - 1].
    Event events[kVoices][kEventsPerVoice]{};

    uint8_t count[kVoices]{};

    uint32_t nextDue[kVoices]{};

    uint32_t now = 0;

    bool enabled = false;

    int echoCount = 1;

    float echoRatio = kEchoAttenuation;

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

    // True when time a is at or after time b
    // (wraparound safe).
    static bool Reached(uint32_t a, uint32_t b) {
        return int32_t(a - b) >= 0;
    }

    // ========================================================
    // INITIALIZATION
    // ========================================================

    void Init() {

        Clear();

        now = 0;

        enabled = false;

        echoCount = 1;

        echoRatio = kEchoAttenuation;

        delaySamples = 6000;
    }

    // ========================================================
    // CLEAR PENDING ECHOES
    // ========================================================

    void Clear() {

        for(int v = 0; v < kVoices; ++v)
            count[v] = 0;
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
        // FEEDBACK: 1 TO 8 ECHOES
        // ====================================================

        int newCount = 1 + int(
            feedback * float(kMaxEchoes - 1)
            + 0.5f
        );

        if(newCount < 1)
            newCount = 1;

        if(newCount > kMaxEchoes)
            newCount = kMaxEchoes;

        if(newCount != echoCount) {

            echoCount = newCount;

            // Repeat n has velocity 0.5 * ratio^(n-1).
            // Ratio stays 0.5 (pure halving) unless that
            // would push the last repeat below kTailFloor.
            echoRatio = kEchoAttenuation;

            if(echoCount > 1) {

                const float stretched = powf(
                    kTailFloor / kEchoAttenuation,
                    1.f / float(echoCount - 1)
                );

                if(stretched > echoRatio)
                    echoRatio = stretched;
            }
        }

        // ====================================================
        // CLOCK-SYNCHRONIZED DELAY TIME
        // ====================================================

        // Duration of one quarter note in samples.
        const float quarterNoteSamples =
            kSampleRate * 60.f / bpm;

        float division = 0.25f;

        if(delayControl < 0.25f)
            division = 0.125f;      // 1/32
        else if(delayControl < 0.50f)
            division = 0.25f;       // 1/16
        else if(delayControl < 0.75f)
            division = 0.5f;        // 1/8
        else
            division = 1.f;         // 1/4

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
        uint32_t fireTime,
        float velocity,
        float ratio,
        int echoesLeft
    ) {

        if(voice < 0 || voice >= kVoices)
            return;

        Event* list = events[voice];
        const int n = count[voice];

        // ----------------------------------------------------
        // MERGE WITH A COINCIDING ECHO
        // ----------------------------------------------------

        // Coinciding echoes already fired as one hit
        // (strongest velocity), so merging is inaudible.

        for(int e = 0; e < n; ++e) {

            Event& event = list[e];

            const int32_t diff =
                int32_t(event.fireTime - fireTime);

            if(diff > kMergeWindow || diff < -kMergeWindow)
                continue;

            if(diff > 0)
                event.fireTime = fireTime;

            if(velocity > event.velocity) {
                event.velocity = velocity;
                event.ratio = ratio;
            }

            if(uint8_t(echoesLeft) > event.echoesLeft)
                event.echoesLeft = uint8_t(echoesLeft);

            if(!Reached(event.fireTime, nextDue[voice]))
                nextDue[voice] = event.fireTime;

            return;
        }

        // ----------------------------------------------------
        // NEW SLOT, OR REPLACE THE WEAKEST
        // ----------------------------------------------------

        int slot = n;

        if(n >= kEventsPerVoice) {

            int weakest = 0;

            for(int e = 1; e < n; ++e) {

                if(list[e].velocity < list[weakest].velocity)
                    weakest = e;
            }

            if(velocity <= list[weakest].velocity)
                return;

            slot = weakest;
        }
        else {

            count[voice] = uint8_t(n + 1);
        }

        list[slot].fireTime = fireTime;
        list[slot].velocity = velocity;
        list[slot].ratio = ratio;
        list[slot].echoesLeft = uint8_t(echoesLeft);

        if(n == 0 || !Reached(fireTime, nextDue[voice]))
            nextDue[voice] = fireTime;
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

        // First repeat one interval later; the event
        // chains itself for the remaining repeats.
        Schedule(
            voice,
            now + delaySamples,
            velocity * kEchoAttenuation,
            echoRatio,
            echoCount - 1
        );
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

        const uint32_t t = now++;

        if(!enabled)
            return;

        for(int v = 0; v < kVoices; ++v) {

            if(count[v] == 0)
                continue;

            // Cheap early-out: nothing due yet.
            if(!Reached(t, nextDue[v]))
                continue;

            Event* list = events[v];

            int n = count[v];
            int e = 0;

            bool haveNext = false;
            uint32_t earliest = 0;

            while(e < n) {

                Event& event = list[e];

                if(Reached(t, event.fireTime)) {

                    // If multiple echoes coincide,
                    // retain the strongest velocity.
                    if(event.velocity > velocities[v])
                        velocities[v] = event.velocity;

                    if(event.echoesLeft > 0) {

                        // Chain: next repeat.
                        --event.echoesLeft;
                        event.velocity *= event.ratio;
                        event.fireTime = t + delaySamples;

                        // Fold into a chain already due at
                        // the same moment, if there is one.
                        int other = -1;

                        for(int o = 0; o < n; ++o) {

                            if(o == e)
                                continue;

                            const int32_t diff = int32_t(
                                list[o].fireTime -
                                event.fireTime
                            );

                            if(diff <= kMergeWindow &&
                               diff >= -kMergeWindow) {

                                other = o;
                                break;
                            }
                        }

                        if(other >= 0) {

                            Event& keep = list[other];

                            if(Reached(keep.fireTime,
                                       event.fireTime) &&
                               keep.fireTime != event.fireTime)
                                keep.fireTime = event.fireTime;

                            if(event.velocity > keep.velocity) {
                                keep.velocity = event.velocity;
                                keep.ratio = event.ratio;
                            }

                            if(event.echoesLeft > keep.echoesLeft)
                                keep.echoesLeft = event.echoesLeft;

                            // Restart the scan so `keep` is
                            // counted correctly in earliest.
                            list[e] = list[n - 1];
                            --n;
                            e = 0;
                            haveNext = false;
                            continue;
                        }
                    }
                    else {

                        // Done: swap-remove.
                        list[e] = list[n - 1];
                        --n;
                        continue;
                    }
                }

                if(!haveNext ||
                   !Reached(event.fireTime, earliest)) {

                    earliest = event.fireTime;
                    haveNext = true;
                }

                ++e;
            }

            count[v] = uint8_t(n);

            if(haveNext)
                nextDue[v] = earliest;
        }
    }
};
