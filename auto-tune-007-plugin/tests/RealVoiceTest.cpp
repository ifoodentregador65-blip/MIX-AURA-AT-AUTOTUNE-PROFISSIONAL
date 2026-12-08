#include "../Source/DSP/TuneEngine.h"
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iostream>
#include <vector>

using namespace aura;

static bool readMonoPcm16 (const char* path, double& sr, std::vector<float>& samples)
{
    std::ifstream f (path, std::ios::binary);
    if (! f) return false;
    char riff[12] {};
    f.read (riff, 12);
    if (std::memcmp (riff, "RIFF", 4) != 0 || std::memcmp (riff + 8, "WAVE", 4) != 0) return false;
    std::uint32_t dataSize = 0;
    std::uint16_t channels = 0, bits = 0;
    while (f)
    {
        char id[4] {};
        std::uint32_t size = 0;
        f.read (id, 4);
        f.read (reinterpret_cast<char*> (&size), 4);
        if (std::memcmp (id, "fmt ", 4) == 0)
        {
            std::uint16_t format = 0;
            std::uint32_t sampleRate = 0, byteRate = 0;
            std::uint16_t blockAlign = 0;
            f.read (reinterpret_cast<char*> (&format), 2);
            f.read (reinterpret_cast<char*> (&channels), 2);
            f.read (reinterpret_cast<char*> (&sampleRate), 4);
            f.read (reinterpret_cast<char*> (&byteRate), 4);
            f.read (reinterpret_cast<char*> (&blockAlign), 2);
            f.read (reinterpret_cast<char*> (&bits), 2);
            sr = sampleRate;
            if (size > 16) f.seekg ((std::streamoff) size - 16, std::ios::cur);
        }
        else if (std::memcmp (id, "data", 4) == 0)
        {
            dataSize = size;
            break;
        }
        else f.seekg ((std::streamoff) size, std::ios::cur);
    }
    if (! f || channels != 1 || bits != 16) return false;
    const size_t frames = dataSize / 2;
    samples.resize (frames);
    for (size_t i = 0; i < frames; ++i)
    {
        std::int16_t v = 0;
        f.read (reinterpret_cast<char*> (&v), 2);
        samples[i] = v / 32768.0f;
    }
    return true;
}

static void writeMonoPcm16 (const char* path, double sr, const std::vector<float>& samples)
{
    std::ofstream f (path, std::ios::binary);
    const std::uint32_t dataSize = (std::uint32_t) (samples.size() * 2);
    f.write ("RIFF", 4);
    std::uint32_t riffSize = 36 + dataSize;
    f.write (reinterpret_cast<char*> (&riffSize), 4);
    f.write ("WAVEfmt ", 8);
    std::uint32_t fmtSize = 16;
    std::uint16_t format = 1, channels = 1, bits = 16;
    std::uint32_t sampleRate = (std::uint32_t) sr, byteRate = sampleRate * 2;
    std::uint16_t blockAlign = 2;
    f.write (reinterpret_cast<char*> (&fmtSize), 4);
    f.write (reinterpret_cast<char*> (&format), 2);
    f.write (reinterpret_cast<char*> (&channels), 2);
    f.write (reinterpret_cast<char*> (&sampleRate), 4);
    f.write (reinterpret_cast<char*> (&byteRate), 4);
    f.write (reinterpret_cast<char*> (&blockAlign), 2);
    f.write (reinterpret_cast<char*> (&bits), 2);
    f.write ("data", 4);
    std::uint32_t dataSizeLE = dataSize;
    f.write (reinterpret_cast<char*> (&dataSizeLE), 4);
    for (float x : samples)
    {
        const float clamped = std::max (-1.0f, std::min (1.0f, x));
        std::int16_t v = (std::int16_t) std::lround (clamped * 32767.0f);
        f.write (reinterpret_cast<char*> (&v), 2);
    }
}

int main (int argc, char** argv)
{
    if (argc < 2) { std::cerr << "Missing real voice WAV path\n"; return 2; }
    double sr = 0.0;
    std::vector<float> input, output;
    if (! readMonoPcm16 (argv[1], sr, input) || input.empty()) { std::cerr << "Unable to read real voice WAV\n"; return 3; }
    output = input;
    TuneEngine engine;
    TuneSettings s;
    s.scale = 13;
    s.manualNotes.fill (true);
    s.retuneMs = 35.0f;
    s.transitionMs = 45.0f;
    s.humanize = 0.12f;
    s.flexTune = 0.10f;
    s.vibratoOn = true;
    s.vibrato = 1.0f;
    engine.prepare (sr, 1);
    engine.setSettings (s);

    float peakIn = 0.0f, peakOut = 0.0f, sumSquaresIn = 0.0f, sumSquaresOut = 0.0f;
    int voicedHops = 0;
    float correctionCents = 0.0f;
    for (size_t pos = 0; pos < output.size();)
    {
        const size_t count = std::min (size_t (512), output.size() - pos);
        float* ptr = output.data() + pos;
        engine.process (&ptr, 1, (int) count);
        for (size_t i = 0; i < count; ++i)
        {
            const float x = input[pos + i], y = output[pos + i];
            peakIn = std::max (peakIn, std::abs (x));
            peakOut = std::max (peakOut, std::abs (y));
            sumSquaresIn += x * x;
            sumSquaresOut += y * y;
        }
        const auto t = engine.getTelemetry();
        if (t.voiced) ++voicedHops;
        correctionCents += std::abs (t.correctionCents);
        pos += count;
    }
    writeMonoPcm16 ("real_voice_corrected.wav", sr, output);
    const float rmsIn = std::sqrt (sumSquaresIn / input.size());
    const float rmsOut = std::sqrt (sumSquaresOut / output.size());
    std::cout << "Real voice frames: " << input.size() << "\n";
    std::cout << "Real voice sample rate: " << sr << "\n";
    std::cout << "Real voice voiced telemetry hops: " << voicedHops << "\n";
    std::cout << "Real voice RMS input/output: " << rmsIn << "/" << rmsOut << "\n";
    std::cout << "Real voice peak input/output: " << peakIn << "/" << peakOut << "\n";
    std::cout << "Real voice mean absolute correction cents: "
              << correctionCents / std::max (1, (int) ((input.size() + 511) / 512)) << "\n";
    return peakOut > 1.0f ? 1 : 0;
}
