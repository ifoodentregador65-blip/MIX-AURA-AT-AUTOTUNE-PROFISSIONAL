#include "PitchCorrector.h"
#include <cmath>
#include <algorithm>

namespace aura
{
namespace
{
float coeffFor (double ms, double rate) { return ms < 0.5 ? 1.0f : (float) (1.0 - std::exp (-1.0 / (ms * 0.001 * rate))); }
constexpr int voicedLossHops = 12; // ~60 ms: bridge consonants and short detector misses
constexpr int holdHops = 12;       // keep the previous note through short gaps; never mute the input
}

void PitchCorrector::prepare (double sampleRate)
{
    sr = sampleRate;
    releaseCoeff = coeffFor (40.0, sr);
    setParameters (params);
    reset();
}

void PitchCorrector::reset()
{
    voiced = false;
    gate = 1.0f;
    settleHops = fastHops = 0; noteOffset = 0.0f;
    detectedMidi = centreMidi = targetPitch = desired = current = sustain = 0.0f;
    histCount = 0;
    target = -1;
    targetCandidate = -1; candidateHops = 0;
    jumpCandidateMidi = 0.0f; jumpCandidateHops = 0;
    unvoicedHops = 0;
}

void PitchCorrector::setParameters (const CorrectorParams& p) noexcept
{
    params = p;
    params.humanize = std::clamp (p.humanize, 0.0f, 1.0f);
    params.vibrato = std::clamp (p.vibrato, 0.0f, 2.0f);
    params.toleranceCents = std::clamp (p.toleranceCents, 0.0f, 100.0f);
    params.toleranceMs = std::clamp (p.toleranceMs, 0.0f, 1000.0f);
    params.flex = std::clamp (p.flex, 0.0f, 1.0f);
    params.a4 = std::clamp (p.a4, 400.0f, 480.0f);
    params.transpose = std::clamp (p.transpose, -12.0f, 12.0f);
    if (target >= 0)
    {
        const int baseTarget = (int) std::clamp ((float) target - params.transpose, 24.0f, 96.0f);
        if (! params.activeMask[(size_t) (baseTarget % 12)]) { target = -1; targetCandidate = -1; candidateHops = 0; noteOffset = 0.0f; }
    }
    speedCoeff = coeffFor (p.speedMs, sr);
}

float PitchCorrector::median3 (float m) noexcept
{
    // Seed the filter on the first voiced frame after reset/dropout. Reusing
    // the previous phrase's history can inject an old pitch into a new onset.
    if (histCount == 0)
    {
        hist[0] = hist[1] = hist[2] = m;
        histCount = 1;
        return m;
    }

    hist[0] = hist[1]; hist[1] = hist[2]; hist[2] = m;
    if (histCount < 3) { ++histCount; return m; }
    const float a = hist[0], b = hist[1], c = hist[2];
    return std::max (std::min (a, b), std::min (std::max (a, b), c));
}

void PitchCorrector::onPitchEstimate (float hz, double hopSeconds) noexcept
{
    if (hz <= 0.0f)
    {
        ++unvoicedHops;
        if (unvoicedHops > voicedLossHops) voiced = false;
        if (unvoicedHops > holdHops)
        {
            desired = 0.0f; target = -1; histCount = 0; sustain = 0.0f;
            coeff = releaseCoeff; // release only after the short consonant/dropout hold window
        }
        // During brief unvoiced gaps, retain the last correction coefficient and target.
        // Releasing immediately here made pitch wobble toward dry between voiced frames.
        return;
    }

    const bool resumed = unvoicedHops > holdHops || target < 0;
    const bool afterGap = unvoicedHops > voicedLossHops; // new onset: no legato to glide from
    unvoicedHops = 0;

    const float raw = 69.0f + 12.0f * std::log2 (hz / params.a4);
    // A sudden octave/large jump is usually a transient or background harmonic,
    // not an instantaneous vocal leap. Hold the previous pitch until the new
    // candidate persists for three hops (~15 ms), then accept the real melody.
    if (! resumed && ! afterGap && centreMidi > 0.0f && std::abs (raw - centreMidi) > 7.0f)
    {
        if (std::abs (raw - jumpCandidateMidi) < 2.0f) ++jumpCandidateHops;
        else { jumpCandidateMidi = raw; jumpCandidateHops = 1; }
        if (jumpCandidateHops < 3) { voiced = true; return; }
        hist[0] = hist[1] = hist[2] = raw;
        histCount = 3;
    }
    else
    {
        jumpCandidateMidi = 0.0f;
        jumpCandidateHops = 0;
    }
    const float midi = median3 (raw);
    if (resumed) centreMidi = midi;
    voiced = true;

    // Note centre (vibrato removed). Do not re-lock from one bad pitch estimate:
    // a sustained displacement is required, while a genuinely large melodic leap
    // can re-lock immediately. This prevents adjacent-note detector jitter from
    // making the correction target chase two notes and roughen the vocal.
    const float a = (float) (1.0 - std::exp (-hopSeconds / (fastHops > 0 ? 0.025 : 0.06)));
    if (fastHops > 0) --fastHops;
    centreMidi += (midi - centreMidi) * a;
    const float off = std::abs (midi - centreMidi);
    if (afterGap || off > 3.0f)
    {
        centreMidi = midi; settleHops = 0; fastHops = 6;
    }
    else if (off > 0.95f)
    {
        if (++settleHops >= 6) { centreMidi = midi; settleHops = 0; fastHops = 6; }
    }
    else settleHops = 0;

    // Stable note lock: keep the current target through small pitch motion and vibrato.
    // A different chromatic semitone must be observed for consecutive hops before it can replace
    // the lock. Large melodic leaps need fewer hops so fast runs remain responsive.
    const int prev = target;
    int candidate = (int) std::lround (midi);
    float nearestDistance = 1.0e9f;
    for (int note = 24; note <= 96; ++note)
    {
        if (! params.activeMask[(size_t) (note % 12)]) continue;
        const float distance = std::abs ((float) note - midi);
        if (distance < nearestDistance) { nearestDistance = distance; candidate = note; }
    }
    candidate = (int) std::clamp ((float) candidate + params.transpose, 24.0f, 96.0f);
    const bool insideCurrentNote = target >= 0 && std::abs (midi - (float) target) < 0.72f;
    bool targetPending = false;

    if (resumed || afterGap)
    {
        targetCandidate = -1;
        candidateHops = 0;
    }

    if (target < 0)
    {
        target = candidate;
        targetCandidate = -1;
        candidateHops = 0;
    }
    else if (insideCurrentNote || candidate < 0 || candidate == target)
    {
        targetCandidate = -1;
        candidateHops = 0;
    }
    else
    {
        targetPending = true;
        if (candidate != targetCandidate)
        {
            targetCandidate = candidate;
            candidateHops = 1;
        }
        else
            ++candidateHops;

        // Require sustained evidence before changing the locked note; large leaps stay responsive.
        const int requiredHops = std::abs (candidate - target) >= 4 ? 3 : 8;
        if (candidateHops >= requiredHops)
        {
            target = candidate;
            // A confirmed melodic change starts a new pitch centre. The slow
            // vibrato follower must not keep the old note's centre during the transition.
            centreMidi = midi;
            settleHops = 0;
            fastHops = 6;
            targetCandidate = -1;
            candidateHops = 0;
            targetPending = false;
        }
    }

    if (target < 0) { desired = 0.0f; coeff = releaseCoeff; detectedMidi = midi; return; }

    if (target != prev) sustain = 0.0f; else sustain += (float) hopSeconds;

    // Note Transition: the correction OFFSET (target - sung centre) glides between notes. The singer's own
    // movement is never pulled back toward the previous note.
    const float offsetTarget = (float) target - centreMidi;
    if (resumed || afterGap || prev < 0) { noteOffset = offsetTarget; gate = params.toleranceMs > 0.0f ? 0.0f : 1.0f; }
    // The displayed value is the approximate 95% settling time. A first-order
    // envelope reaches 95% after roughly three time constants.
    // Center Intensity has been removed. Correction depth is no longer scaled
    // by a separate control; musical response is shaped by Speed, Transition,
    // Flex-Tune, Humanize and Vibrato.
    const float effectiveTransition = params.transitionMs;
    const float transitionTau = std::max (0.001f, effectiveTransition * 0.001f / 3.0f);
    const float tc = effectiveTransition < 0.5f ? 1.0f : (float) (1.0 - std::exp (-hopSeconds / transitionTau));
    // Keep the transition envelope active for the entire note-to-note movement.
    // The former sustain comparison expired after only a fraction of the
    // configured transition time and then snapped the remaining offset.
    if (! targetPending) noteOffset += (offsetTarget - noteOffset) * tc;

    // Correction = offset to the target; the natural deviation (vibrato) is removed, kept (depth 100 %) or scaled.
    const float dev = midi - centreMidi;
    const float vibKeep = params.vibratoOn ? params.vibrato : 0.0f;
    // Scale-aware Auto-Tune: target is the nearest enabled pitch class in the selected key.
    const float distCents = std::abs (offsetTarget) * 100.0f;
    // Tolerance and Flex-Tune shape the note-centre correction only.
    // Vibrato control is independent: when Vibrato is OFF, the detected deviation
    // must still be removed even if the sung note centre is already inside the scale.
    float noteCorrection = distCents > params.toleranceCents ? noteOffset : 0.0f;
    float vibratoCorrection = (1.0f - vibKeep) * dev;

    // Tolerance Time: short notes / passing tones are left untouched; correction fades in after the hold time.
    // Apply this gate to both note-centre correction and vibrato reduction.
    const float gTarget = sustain * 1000.0f >= params.toleranceMs ? 1.0f : 0.0f;
    gate += (gTarget - gate) * (float) std::min (1.0, hopSeconds / 0.02);
    noteCorrection *= gate;
    vibratoCorrection *= gate;

    // Flex-Tune preserves small expressive deviations around the selected scale note,
    // without disabling the independent vibrato control.
    const float effectiveFlex = params.flex;
    if (effectiveFlex > 0.0f)
    {
        const float flexZoneCents = effectiveFlex * 50.0f;
        const float correctionWeight = std::clamp ((distCents - flexZoneCents) / 12.0f, 0.0f, 1.0f);
        noteCorrection *= correctionWeight;
    }

    float d = noteCorrection - vibratoCorrection;
    if (! params.enabled) d = 0.0f;
    desired = std::clamp (d, -12.0f, 12.0f);

    // Humanize and retune speed remain independent musical controls.
    const float slow = 1.0f + 3.0f * params.humanize * std::min (1.0f, sustain / 0.35f);
    const float effectiveSpeed = std::max (4.0f, params.speedMs * slow);
    coeff = coeffFor (effectiveSpeed, sr);
    detectedMidi = midi;
}

float PitchCorrector::nextRatio() noexcept
{
    current += (desired - current) * coeff;
    return std::exp2 (current / 12.0f);
}
} // namespace aura
