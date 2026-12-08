#pragma once
#include <array>
#include "../DSP/CircularBuffer.h"

namespace aura
{
/**
    Real-time TD-PSOLA pitch shifter.
    Pitch-synchronous grains (2 periods, Hann) are re-spaced at period/ratio. Because each grain keeps
    its spectral envelope, formants are preserved by design. The formant factor resamples the grain
    content (f > 1 raises formants, f < 1 lowers them) independently of pitch.
    Constant latency, reported to the host for delay compensation.
*/
class PsolaShifter
{
public:
    void prepare (double sampleRate, float minFrequencyHz, float maxFormantFactor);
    void reset();
    int getLatency() const noexcept { return latency; }

    /** period: analysis period in samples; voiced selects PSOLA or the latency-matched dry path. */
    float processSample (float x, float period, float ratio, float formantFactor, bool voiced) noexcept;

private:
    void placeGrain (double synthCentre, double anaCentre, float period, float f) noexcept;

    static constexpr int windowTableSize = 4096;
    std::array<float, windowTableSize + 1> windowTable {};
    CircularBuffer input, accum, weights;
    int64_t n = 0;
    double sampleRate = 44100.0;
    int nearUnitySamples = 0;
    float dryPower = 1.0e-8f, shiftedPower = 1.0e-8f, quality = 1.0f, levelComp = 1.0f;
    float powerCoeff = 0.01f, qualityFallCoeff = 0.01f, qualityRiseCoeff = 0.001f, levelCompCoeff = 0.001f;
    double synthPos = 0.0, anaMark = 0.0;
    float maxPeriod = 600.0f, minPeriod = 40.0f, unvoicedPeriod = 220.0f, maxFormant = 1.8f;
    int lookahead = 0, latency = 0;
    float shiftMix = 0.0f, shiftCoeff = 0.01f;
    bool shifting = false;
};
} // namespace aura
