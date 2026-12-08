#include "PsolaShifter.h"
#include <algorithm>
#include <cmath>

namespace aura
{
void PsolaShifter::prepare (double newSampleRate, float minFrequencyHz, float maxFormantFactor)
{
    this->sampleRate = newSampleRate;
    maxFormant = maxFormantFactor;
    maxPeriod = (float) (sampleRate / minFrequencyHz);
    minPeriod = (float) (sampleRate / 1200.0);
    unvoicedPeriod = (float) (sampleRate * 0.005);
    lookahead = (int) std::ceil (maxPeriod * maxFormant) + 4;
    latency = lookahead + (int) std::ceil (maxPeriod) + 4;
    // Smooth the dry/shifted handoff to suppress grain-boundary clicks.
    shiftCoeff = (float) (1.0 - std::exp (-1.0 / (0.012 * sampleRate)));
    powerCoeff = (float) (1.0 - std::exp (-1.0 / (0.015 * sampleRate)));
    qualityFallCoeff = (float) (1.0 - std::exp (-1.0 / (0.006 * sampleRate)));
    qualityRiseCoeff = (float) (1.0 - std::exp (-1.0 / (0.040 * sampleRate)));
    levelCompCoeff = (float) (1.0 - std::exp (-1.0 / (0.030 * sampleRate)));

    // Precompute the Hann grain window off the audio thread. The previous
    // implementation evaluated cos() for every sample of every overlapping grain.
    for (int i = 0; i <= windowTableSize; ++i)
    {
        const float x = (float) i / (float) windowTableSize;
        windowTable[(size_t) i] = 0.5f + 0.5f * std::cos (3.14159265358979323846f * x);
    }

    const int size = latency * 2 + (int) maxPeriod * 4;
    input.setSize (size);
    accum.setSize (size);
    weights.setSize (size);
    reset();
}

void PsolaShifter::reset()
{
    input.clear(); accum.clear(); weights.clear();
    n = 0;
    synthPos = anaMark = 0.0;
    shiftMix = 0.0f;
    shifting = false;
    nearUnitySamples = 0;
    dryPower = shiftedPower = 1.0e-8f;
    quality = 1.0f;
    levelComp = 1.0f;
}

float PsolaShifter::processSample (float x, float period, float ratio, float formantFactor, bool voiced) noexcept
{
    input.write (n, x);

    // The analysis period is deliberately held through short detector gaps. The corrector
    // keeps voiceActive true for its full hold window, preventing a premature dry switch.

    const float P = voiced ? std::clamp (period, minPeriod, maxPeriod) : unvoicedPeriod;
    const float r = voiced ? std::clamp (ratio, 0.5f, 2.0f) : 1.0f;
    const float f = std::clamp (formantFactor, 0.5f, maxFormant);
    // Do not synthesize PSOLA grains while the correction is inside its deadband.
    // The previous path built and discarded overlapping grains even for perfectly in-tune
    // vocals, wasting most of the DSP budget on the common no-correction case.
    // Hysteresis prevents rapid on/off toggling around the ~12-cent activation threshold.
    if (! voiced)
    {
        shifting = false;
        nearUnitySamples = 0;
    }
    else if (! shifting && std::abs (ratio - 1.0f) > 0.007f)
    {
        shifting = true;
        nearUnitySamples = 0;
        anaMark = synthPos;
    }
    else if (shifting)
    {
        // Vibrato and small expressive motion cross unity briefly. Do not tear down
        // and reacquire PSOLA phase on every crossing. A 120 ms hold spans a full
        // slow-vibrato crossing and prevents repeated dry/wet phase resets.
        if (std::abs (ratio - 1.0f) < 0.0045f)
        {
            if (++nearUnitySamples >= (int) (sampleRate * 0.120))
            {
                shifting = false;
                nearUnitySamples = 0;
            }
        }
        else
            nearUnitySamples = 0;
    }

    const bool needsShift = shifting;
    const double Ps = (double) P / r;
    const double limit = (double) (n - lookahead);

    while (synthPos <= limit)
    {
        if (needsShift)
        {
            // Rebase by whole periods only when the source mark approaches a ring-buffer
            // boundary. The 2-period limit avoids repeated one-cycle rewinds on sustained
            // notes; the buffer-derived limits keep low notes from reading future samples.
            const double timelineDrift = anaMark - synthPos;
            const double safeAhead = std::max (0.0, (double) lookahead - P - 2.0);
            const double safeBehind = std::max (0.0, (double) input.getSize() - lookahead - P - 2.0);
            const double aheadLimit = std::min (2.0 * P, safeAhead);
            const double behindLimit = std::min (2.0 * P, safeBehind);
            if (timelineDrift > aheadLimit)
                anaMark -= std::round (timelineDrift / P) * P;
            else if (timelineDrift < -behindLimit)
                anaMark += std::round (-timelineDrift / P) * P;

            // Keep the analysis phase continuous: each synthesis grain consumes exactly
            // one input period, while the output centres are spaced by P / ratio.
            // Do not snap complex vowels to local extrema; different formant peaks can
            // lie within one search window and cause abrupt phase jumps.
            placeGrain (synthPos, anaMark, P, f);
            anaMark += P;
        }
        synthPos += Ps;
    }

    const int64_t o = n - latency;
    const float dry = input.read (o);
    const float coverage = weights.read (o);
    // Normalize by the actual overlap weight. A fixed 0.35 floor attenuates valid
    // low-coverage grains and creates audible level holes during pitch shifts.
    const float shifted = coverage > 1.0e-4f ? accum.read (o) / coverage : dry;

    // A low-only quality guard prevents weak/cancelled PSOLA grains from hollowing out
    // a voiced frame. It never boosts the signal: it smoothly returns to the latency-matched
    // dry voice when the shifted grains lose too much local energy.
    dryPower += (dry * dry - dryPower) * powerCoeff;
    shiftedPower += (shifted * shifted - shiftedPower) * powerCoeff;
    float qualityTarget = 1.0f;
    if (dryPower > 1.0e-7f)
    {
        const float levelRatio = std::sqrt (std::max (0.0f, shiftedPower / dryPower));
        qualityTarget = std::clamp ((levelRatio - 0.45f) / 0.30f, 0.0f, 1.0f);
    }
    const float qCoeff = qualityTarget < quality ? qualityFallCoeff : qualityRiseCoeff;
    quality += (qualityTarget - quality) * qCoeff;

    accum.write (o, 0.0f);
    weights.write (o, 0.0f);
    // Crossfade only between voiced PSOLA and dry unvoiced audio. Never blend two
    // differently pitched copies in proportion to correction size (comb filtering/doubling).
    // The latency-aligned dry path remains exact while no pitch shift is needed.
    // The overlap-add weights already normalize PSOLA grain energy. A second,
    // fast RMS-based gain loop caused transient pumping and sample overshoots on
    // real vocal envelopes, so keep the normalized shifter output unamplified.
    // Bounded, smoothed level compensation offsets energy lost when pitch-shifted
    // harmonics move across the vocal formant envelope. The cap prevents pumping
    // and never turns a failed grain train into an uncontrolled boost.
    const float gainTarget = shiftedPower > 1.0e-7f
        ? std::clamp (std::sqrt (dryPower / shiftedPower), 1.0f, 1.35f) : 1.0f;
    levelComp += (gainTarget - levelComp) * levelCompCoeff;
    const float compensated = shifted * levelComp;
    // Start the wet crossfade only after a valid shifted grain reaches the output
    // latency line. This prevents a dry-to-wet step when PSOLA has just been re-enabled.
    const float shiftTarget = (needsShift && coverage > 1.0e-4f) ? quality : 0.0f;
    shiftMix += (shiftTarget - shiftMix) * shiftCoeff;
    ++n;
    return dry + shiftMix * (compensated - dry);
}


void PsolaShifter::placeGrain (double synthCentre, double anaCentre, float period, float f) noexcept
{
    const auto first = (int64_t) std::ceil (synthCentre - period);
    const auto last = (int64_t) std::floor (synthCentre + period);
    const double invP = 1.0 / period;

    for (int64_t d = first; d <= last; ++d)
    {
        const double k = (double) d - synthCentre;
        const float phase = (float) std::clamp (std::abs (k) * invP, 0.0, 1.0);
        const float tablePos = phase * (float) windowTableSize;
        const int tableIndex = std::min (windowTableSize - 1, (int) tablePos);
        const float frac = tablePos - (float) tableIndex;
        const float w = windowTable[(size_t) tableIndex]
                      + frac * (windowTable[(size_t) (tableIndex + 1)] - windowTable[(size_t) tableIndex]);
        if (w <= 0.0f) continue;
        const float s = input.readInterpolated (anaCentre + k * f);
        accum.add (d, s * w);
        weights.add (d, w);
    }
}
} // namespace aura
