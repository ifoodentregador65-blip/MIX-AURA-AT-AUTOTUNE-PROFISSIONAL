#include "../Source/DSP/TuneEngine.h"
#include <array>
#include <cmath>
#include <iostream>

using namespace aura;

int main()
{
    int combinations = 0;
    int failures = 0;
    for (double sr : { 44100.0, 48000.0 })
    {
        for (int key = 0; key < 12; ++key)
        {
            for (int scale = 0; scale < 14; ++scale)
            {
                for (float speed : { 0.1f, 4.0f, 12.0f, 35.0f, 100.0f, 300.0f })
                {
                    for (float flex : { 0.0f, 0.5f, 1.0f })
                    {
                        TuneEngine engine;
                        TuneSettings s;
                        s.key = key;
                        s.scale = scale;
                        s.manualNotes.fill (true);
                        s.retuneMs = speed;
                        s.transitionMs = speed * 1.5f;
                        s.flexTune = flex;
                        s.humanize = 0.2f;
                        s.a4 = 440.0f;
                        engine.prepare (sr, 2);
                        engine.setSettings (s);

                        std::array<float, 2> ch {};
                        for (int i = 0; i < 4096; ++i)
                        {
                            const float x = 0.12f * std::sin (2.0f * 3.1415926535f * 220.0f * i / (float) sr);
                            ch[0] = ch[1] = x;
                            float* ptr[2] = { &ch[0], &ch[1] };
                            engine.process (ptr, 2, 1);
                        }
                        ++combinations;
                        const auto t = engine.getTelemetry();
                        if (t.detectedMidi >= 1.0f && t.targetMidi < 0)
                        {
                            ++failures;
                            if (failures < 20)
                                std::cerr << "[FAIL] matrix key=" << key << " scale=" << scale
                                          << " speed=" << speed << " flex=" << flex << "\n";
                        }
                    }
                }
            }
        }
    }
    std::cout << "Unique matrix combinations: " << combinations << "\n";
    std::cout << "Matrix failures: " << failures << "\n";
    return failures == 0 ? 0 : 1;
}
