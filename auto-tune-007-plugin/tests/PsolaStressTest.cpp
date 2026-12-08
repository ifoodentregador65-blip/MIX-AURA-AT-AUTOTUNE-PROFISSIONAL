#include "../Source/PitchCorrection/PsolaShifter.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <random>

using namespace aura;

int main()
{
    std::mt19937 rng (20261206);
    std::uniform_real_distribution<double> frequency (75.0, 850.0);
    std::uniform_real_distribution<double> pitchRatio (0.90, 1.10);
    std::uniform_real_distribution<double> amplitude (0.08, 0.43);
    std::uniform_real_distribution<double> noiseLevel (0.0, 0.012);
    std::uniform_real_distribution<double> vibratoDepth (0.0, 35.0);
    std::uniform_real_distribution<double> vibratoRate (4.0, 7.5);
    constexpr double sampleRates[] { 44100.0, 48000.0, 96000.0 };

    int failures = 0, nonFiniteCases = 0, clippedCases = 0, clickCases = 0, levelCases = 0;
    double worstStepRatio = 0.0, lowestRmsRatio = 10.0, highestPeak = 0.0;

    for (int test = 0; test < 1000; ++test)
    {
        const double sr = sampleRates[test % 3];
        const double f0 = frequency (rng), targetRatio = pitchRatio (rng);
        const double amp = amplitude (rng), noise = noiseLevel (rng);
        const double vibrato = vibratoDepth (rng), vibRate = vibratoRate (rng);
        const int harmonics = 1 + (int) (rng() % 7);

        PsolaShifter shifter;
        shifter.prepare (sr, 60.0f, 1.45f);
        const int sampleCount = (int) (sr * 0.14), latency = shifter.getLatency();

        double phase = 0.0, inputEnergy = 0.0, outputEnergy = 0.0;
        double maxInputStep = 0.0, maxOutputStep = 0.0, outputPeak = 0.0;
        float previousInput = 0.0f, previousOutput = 0.0f;
        int nonFinite = 0, clipped = 0;
        uint32_t noiseState = (uint32_t) (test * 747796405u + 2891336453u);

        for (int i = 0; i < sampleCount; ++i)
        {
            const double t = (double) i / sr;
            const double instantaneousHz = f0 * std::pow (
                2.0, vibrato * std::sin (2.0 * 3.141592653589793 * vibRate * t) / 1200.0);
            phase += 2.0 * 3.141592653589793 * instantaneousHz / sr;

            double signal = std::sin (phase);
            for (int h = 2; h <= harmonics; ++h)
                signal += 0.18 / h * std::sin (h * phase + 0.17 * h);

            noiseState = 1664525u * noiseState + 1013904223u;
            signal += noise * ((double) noiseState / 4294967296.0 * 2.0 - 1.0);

            const float input = (float) (amp * signal);
            const float ratio = (float) (targetRatio * f0 / instantaneousHz);
            const float output = shifter.processSample (
                input, (float) (sr / instantaneousHz), ratio, 1.0f, true);

            if (! std::isfinite (output)) ++nonFinite;
            if (std::abs (output) > 1.0f) ++clipped;

            if (i > latency + (int) (sr * 0.02) && i < sampleCount - (int) (sr * 0.01))
            {
                inputEnergy += (double) input * input;
                outputEnergy += (double) output * output;
                outputPeak = std::max (outputPeak, (double) std::abs (output));
                maxInputStep = std::max (maxInputStep, (double) std::abs (input - previousInput));
                maxOutputStep = std::max (maxOutputStep, (double) std::abs (output - previousOutput));
            }
            previousInput = input;
            previousOutput = output;
        }

        const double rmsRatio = std::sqrt (outputEnergy / std::max (1.0e-12, inputEnergy));
        const double stepRatio = maxOutputStep / std::max (1.0e-5, maxInputStep);
        const bool clickFailure = maxOutputStep > 0.25;
        const bool levelFailure = rmsRatio < 0.42 || rmsRatio > 1.70;
        const bool failed = nonFinite > 0 || clipped > 0 || clickFailure || levelFailure;

        worstStepRatio = std::max (worstStepRatio, stepRatio);
        lowestRmsRatio = std::min (lowestRmsRatio, rmsRatio);
        highestPeak = std::max (highestPeak, outputPeak);
        if (nonFinite > 0) ++nonFiniteCases;
        if (clipped > 0) ++clippedCases;
        if (clickFailure) ++clickCases;
        if (levelFailure) ++levelCases;
        if (failed) ++failures;
    }

    std::printf (
        "PSOLA stress: %d/1000 | failures=%d | non-finite=%d | clipped=%d | click=%d | level=%d | worst step ratio=%.2f | lowest RMS ratio=%.3f | peak=%.3f\n",
        1000, failures, nonFiniteCases, clippedCases, clickCases, levelCases,
        worstStepRatio, lowestRmsRatio, highestPeak);
    return failures == 0 ? 0 : 1;
}
