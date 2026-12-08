#include "TuneEngine.h"
#include <algorithm>
#include <cmath>

namespace aura
{
namespace
{
struct RangeHz { float lo, hi; };
// Bass, Baritone, Tenor, Alto, Mezzo, Soprano, Generic - generous margins so the voice is never cut off,
// but the lag search can no longer lock onto a harmonic or sub-harmonic far outside the singer's range.
constexpr RangeHz ranges[] = { { 60.f, 420.f }, { 70.f, 520.f }, { 85.f, 700.f }, { 120.f, 900.f },
                               { 140.f, 1000.f }, { 160.f, 1100.f }, { 60.f, 1100.f } };
float dbToGain (float db) { return std::pow (10.0f, db / 20.0f); }
}

void TuneEngine::prepare (double sampleRate, int)
{
    sr = sampleRate;
    detector.prepare (sr, minFrequency, 1100.0f);
    hopSeconds = detector.getHopSeconds();
    corrector.prepare (sr);
    for (auto& s : shifters) s.prepare (sr, minFrequency, maxFormant);
    for (auto& d : dryDelay) d.setSize (getLatencySamples() * 2 + 16);

    // A responsive period slew follows vocal motion while rejecting sample-to-sample YIN jitter.
    periodCoeff = (float) (1.0 - std::exp (-1.0 / (0.004 * sr)));
    gainCoeff = (float) (1.0 - std::exp (-1.0 / (0.015 * sr)));
    restPeriod = (float) (sr * 0.005);
    recentDecay = (float) std::exp (-hopSeconds / 15.0);
    rangeIdx = -1;
    reset();
}

void TuneEngine::reset()
{
    detector.reset();
    corrector.reset();
    for (auto& s : shifters) s.reset();
    for (auto& d : dryDelay) d.clear();
    pos = 0;
    targetPeriod = currentPeriod = restPeriod;
    lastHz = clarity = 0.0f;
    lastTargetMidi = -1;
    transitionGuardSamples = 0;
    wetSmoothed = wetTarget;
    inGainSm = inGain; outGainSm = outGain; formantSm = formant;
    telemetry = {};
}

void TuneEngine::setSettings (const TuneSettings& s) noexcept
{
    // Build the active pitch-class mask from the selected root and scale.
    static constexpr int intervals[14][7] = {
        {0,2,4,5,7,9,11}, {0,2,3,5,7,8,10}, {0,2,3,5,7,8,11}, {0,2,3,5,7,9,11},
        {0,2,3,5,7,9,10}, {0,1,3,5,7,8,10}, {0,2,4,6,7,9,11}, {0,2,4,5,7,9,10},
        {0,1,3,5,6,8,10}, {0,2,4,7,9,-1,-1}, {0,3,5,7,10,-1,-1}, {0,3,5,6,7,10,-1},
        {0,2,4,6,8,10,-1}, {0,1,2,3,4,5,6}
    };
    const int scale = std::clamp (s.scale, 0, 13);
    if (scale == 13) activeMask = s.manualNotes;
    else {
        activeMask.fill (false);
        const int count = scale >= 11 ? 6 : (scale >= 9 ? 5 : 7);
        for (int i = 0; i < count; ++i) if (intervals[scale][i] >= 0)
            activeMask[(size_t) ((s.key + intervals[scale][i]) % 12)] = true;
    }
    if (std::none_of (activeMask.begin(), activeMask.end(), [] (bool v) { return v; })) activeMask.fill (true);
    CorrectorParams p;
    p.speedMs = s.retuneMs; p.transitionMs = s.transitionMs; p.humanize = s.humanize;
    p.vibrato = s.vibrato; p.vibratoOn = s.vibratoOn; p.enabled = s.correction;
    p.transpose = s.transposeSt;
    p.toleranceCents = s.toleranceCents; p.toleranceMs = s.toleranceMs; p.flex = s.flexTune; p.a4 = s.a4;
    p.key = s.key; p.activeMask = activeMask;
    corrector.setParameters (p);
    a4 = s.a4;
    wetTarget = s.bypass ? 0.0f : 1.0f;
    inGain = dbToGain (std::clamp (s.inGainDb, -24.0f, 24.0f));
    outGain = dbToGain (std::clamp (s.outGainDb, -24.0f, 24.0f));
    formant = std::clamp (std::exp2 (s.formantSt / 12.0f), 1.0f / maxFormant, maxFormant);
    monitor = std::clamp (s.monitor, 0, 2);

    formantMode = std::clamp (s.formantMode, 0, 1);

    const int r = std::clamp (s.range, 0, 6);
    if (r != rangeIdx) { rangeIdx = r; detector.setSearchRange (ranges[r].lo, ranges[r].hi); }
}

void TuneEngine::process (float* const* channelData, int numChannels, int numSamples) noexcept
{
    const int chans = std::clamp (numChannels, 0, maxChannels);
    if (chans == 0) return;
    const int latency = getLatencySamples();
    const float invCh = 1.0f / (float) chans;

    for (int i = 0; i < numSamples; ++i)
    {
        inGainSm += (inGain - inGainSm) * gainCoeff;
        outGainSm += (outGain - outGainSm) * gainCoeff;
        formantSm += (formant - formantSm) * gainCoeff;
        wetSmoothed += (wetTarget - wetSmoothed) * gainCoeff;

        float mono = 0.0f;
        for (int ch = 0; ch < chans; ++ch) mono += channelData[ch][i];
        mono *= invCh * inGainSm;

        if (detector.pushSample (mono))
        {
            const float detectedHz = detector.getFrequency();
            const float confidence = detector.getConfidence();
            // Reject weakly periodic candidates (room noise, breaths and consonant transients).
            // PitchCorrector holds the previous note briefly instead of snapping to dry.
            lastHz = confidence >= 0.80f ? detectedHz : 0.0f;
            for (auto& r : recent) r *= recentDecay;
            corrector.onPitchEstimate (lastHz, hopSeconds);
            const int targetNow = corrector.getTargetMidi();
            if (targetNow >= 0)
            {
                // Large melodic jumps can make a fresh PSOLA grain train briefly
                // underlap while the analysis period catches up. Keep that short
                // transition on the latency-matched dry path instead of tearing the vowel.
                if (lastTargetMidi >= 0 && std::abs (targetNow - lastTargetMidi) >= 5)
                    transitionGuardSamples = (int) (sr * 0.020);
                lastTargetMidi = targetNow;
            }
            clarity += ((lastHz > 0.0f ? confidence : 0.0f) - clarity) * 0.05f;
            if (lastHz > 0.0f)
            {
                const float stableHz = corrector.getDetectedFrequencyHz();
                if (stableHz > 0.0f) targetPeriod = (float) (sr / stableHz);
            }

            if (detector.hadEnergy())
            {
                ++energeticHops;
                if (lastHz > 0.0f)
                {
                    ++voicedHops;
                    const float m = corrector.getDetectedMidi();
                    // only stable, clearly periodic notes count toward the key
                    if (detector.getConfidence() > 0.8f && std::abs (m - std::round (m)) < 0.50f)
                    {
                        const int pc = ((int) std::lround (m) % 12 + 12) % 12;
                        histogram[(size_t) pc] += (float) hopSeconds;
                        recent[(size_t) pc] += (float) hopSeconds;
                    }
                }
            }
        }

        // Period always stays defined -> no switch between "voiced" and "unvoiced" modes (no clicks/cuts).
        // After a long gap it relaxes toward a neutral grain size; ratio already glides back to 1.
        if (! corrector.isVoiced() && corrector.getTargetMidi() < 0) targetPeriod = restPeriod;
        currentPeriod += (targetPeriod - currentPeriod) * periodCoeff;
        const float ratio = corrector.nextRatio();
        // Keep the PSOLA voice gate alive through the corrector's short detector-loss hold.
        // Requiring lastHz > 0 here bypassed that hold and crossfaded to dry on a single missed pitch hop.
        const bool voiceActive = corrector.shouldProcessVoice() && transitionGuardSamples <= 0;
        // Preserved: grains keep their spectral envelope. Follows Pitch: grains are resampled with the ratio.
        const float fmt = formantMode == 1 ? formantSm * ratio : formantSm;

        for (int ch = 0; ch < chans; ++ch)
        {
            const float raw = channelData[ch][i];
            const float x = raw * inGainSm;
            const float wet = shifters[(size_t) ch].processSample (x, currentPeriod, ratio, fmt, voiceActive);
            dryDelay[(size_t) ch].write (pos, raw);
            const float rawDelayed = dryDelay[(size_t) ch].read (pos - latency); // same latency -> clean A/B
            const float dryIn = rawDelayed * inGainSm;

            const float mixed = wet; // one corrected path; no redundant dry/wet blend
            float mon = mixed;
            if (monitor == (int) Monitor::Original) mon = dryIn;
            else if (monitor == (int) Monitor::Delta) mon = mixed - dryIn;
            const float processed = mon * outGainSm;
            channelData[ch][i] = rawDelayed + wetSmoothed * (processed - rawDelayed);
        }
        if (transitionGuardSamples > 0) --transitionGuardSamples;
        ++pos;
    }

    telemetry.voiced = corrector.isVoiced() && lastHz > 0.0f;
    telemetry.frequencyHz = telemetry.voiced ? lastHz : 0.0f;
    telemetry.detectedMidi = corrector.getDetectedMidi();
    telemetry.targetMidi = telemetry.voiced ? corrector.getTargetMidi() : -1;
    telemetry.correctionCents = corrector.getCorrectionSemitones() * 100.0f * wetTarget;
    telemetry.clarity = clarity;
}

KeyEstimate TuneEngine::estimateKey (const std::array<float, 12>& h) noexcept
{
    static const float major[12] = { 6.35f, 2.23f, 3.48f, 2.33f, 4.38f, 4.09f, 2.52f, 5.19f, 2.39f, 3.66f, 2.29f, 2.88f };
    static const float minor[12] = { 6.33f, 2.68f, 3.52f, 5.38f, 2.60f, 3.53f, 2.54f, 4.75f, 3.98f, 2.69f, 3.34f, 3.17f };

    KeyEstimate e;
    float total = 0.0f; int distinct = 0;
    for (float v : h) { total += v; if (v > 0.05f) ++distinct; }
    e.seconds = total;
    if (total <= 0.0f) return e;

    auto corr = [&h] (const float* prof, int k)
    {
        float mx = 0, my = 0;
        for (int i = 0; i < 12; ++i) { mx += h[(size_t) ((i + k) % 12)]; my += prof[i]; }
        mx /= 12; my /= 12;
        float sxy = 0, sxx = 0, syy = 0;
        for (int i = 0; i < 12; ++i)
        {
            const float dx = h[(size_t) ((i + k) % 12)] - mx, dy = prof[i] - my;
            sxy += dx * dy; sxx += dx * dx; syy += dy * dy;
        }
        return (sxx > 0 && syy > 0) ? sxy / std::sqrt (sxx * syy) : 0.0f;
    };

    float best = -2.0f, second = -2.0f;
    for (int k = 0; k < 12; ++k)
        for (int m = 0; m < 2; ++m)
        {
            const float r = corr (m == 0 ? major : minor, k);
            const int sc = m == 0 ? 1 : 2;
            if (r > best) { second = best; e.altKey = e.key; e.altScale = e.scale; best = r; e.key = k; e.scale = sc; }
            else if (r > second) { second = r; e.altKey = k; e.altScale = sc; }
        }

    const float margin = std::clamp ((best - second) / 0.12f, 0.0f, 1.0f);
    const float fit = std::clamp ((best - 0.3f) / 0.5f, 0.0f, 1.0f);
    const float amountOfData = std::clamp (total / 8.0f, 0.0f, 1.0f);
    const float variety = std::clamp ((float) (distinct - 2) / 3.0f, 0.0f, 1.0f);
    e.confidence = std::clamp (0.45f * margin + 0.55f * fit, 0.0f, 1.0f) * amountOfData * variety;
    e.reliable = e.confidence >= 0.45f && total >= 3.0f;
    return e;
}

void TuneEngine::estimateKey (const std::array<float, 12>& h, int& key, int& scale) noexcept
{
    const auto e = estimateKey (h);
    key = e.key;
    scale = e.scale;
}
} // namespace aura
