#pragma once
#include <cmath>
#include <array>

namespace aura
{
struct CorrectorParams
{
    float speedMs = 30.0f;       // glide toward the target (0 = hard tune)
    float transitionMs = 60.0f;  // glide between consecutive notes
    float humanize = 0.25f;      // slows correction on sustained notes
    bool  enabled = true;        // Correction ON/OFF
    bool  vibratoOn = true;      // keep natural vibrato
    float vibrato = 1.0f;        // Vibrato Depth 0..2 (1 = original depth)
    float toleranceCents = 0.0f; // notes closer than this to the target are left alone
    float toleranceMs = 0.0f;    // a note must be held this long before it is corrected
    float flex = 0.0f;           // Flex-Tune: far-off bends pass through
    float a4 = 440.0f;
    float transpose = 0.0f;
    int key = 0;
    std::array<bool, 12> activeMask { { true, true, true, true, true, true, true, true, true, true, true, true } };
};

/**
    Decides the target note and produces a smoothed per-sample pitch ratio.
    Continuity: short unvoiced gaps (consonants, breath, detector misses) HOLD the current correction
    instead of snapping back, and the return to unity is always a gentle glide -> no swallowed syllables.
    A 3-point median rejects single-hop octave errors.
*/
class PitchCorrector
{
public:
    void prepare (double sampleRate);
    void reset();

    void setParameters (const CorrectorParams& p) noexcept;

    void onPitchEstimate (float hz, double hopSeconds) noexcept;
    float nextRatio() noexcept;

    bool  isVoiced() const noexcept               { return voiced; }
    // Keep PSOLA active through a short 12-hop (~60 ms) detector dropout.
    bool  shouldProcessVoice() const noexcept      { return voiced || (target >= 0 && unvoicedHops <= 12); }
    float getDetectedFrequencyHz() const noexcept  { return params.a4 * std::exp2 ((detectedMidi - 69.0f) / 12.0f); }
    float getDetectedMidi() const noexcept        { return detectedMidi; }
    int   getTargetMidi() const noexcept          { return target; }
    float getCorrectionSemitones() const noexcept { return current; }

private:
    float median3 (float m) noexcept;

    CorrectorParams params;
    double sr = 44100.0;
    float speedCoeff = 1.0f, releaseCoeff = 0.001f, coeff = 1.0f;
    bool voiced = false;
    float gate = 0.0f, detectedMidi = 0.0f, centreMidi = 0.0f, targetPitch = 0.0f, desired = 0.0f, current = 0.0f, sustain = 0.0f;
    float hist[3] {};
    float noteOffset = 0.0f;
    int settleHops = 0, fastHops = 0, histCount = 0, target = -1, unvoicedHops = 0;
    // A new chromatic semitone must remain the candidate for several analysis hops before the lock moves.
    // This rejects vibrato / YIN jitter around note boundaries without preventing real note changes.
    int targetCandidate = -1, candidateHops = 0;
    float jumpCandidateMidi = 0.0f;
    int jumpCandidateHops = 0;
};
} // namespace aura
