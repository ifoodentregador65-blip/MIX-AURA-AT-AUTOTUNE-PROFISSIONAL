# MIX AURA AUTO TUNE 007

Real-time vocal pitch correction plugin (VST3, Windows x64) — C++17, JUCE 8, CMake. Pitch correction only: no effects.

## Controls
- **Corrigir Voz**: detecta a frequência fundamental, escolhe a nota permitida mais próxima da escala e aplica a correção ao áudio via PSOLA. O botão liga/desliga o processamento real.
- **Retune Speed**: controla a velocidade de aproximação à nota-alvo.
- **Note Transition**: suaviza a troca do deslocamento de correção entre notas consecutivas.
- **Humanize**: aumenta gradualmente o tempo de correção em notas sustentadas para preservar expressão.
- **Flex-Tune**: cria uma zona de tolerância em torno da nota; pequenas inflexões passam, mas desvios grandes e notas fora da escala continuam sendo corrigidos.
- **Correction Amount**: intensidade da correção; o preset Mix Aura usa 100% para trazer a nota à escala.
- **A4 Reference** (420–460 Hz): referência de afinação (432 / 440 / 442 Hz).
- **Vocal Range, Root Note e Scale**: seletores compactos; a seleção de escala inclui 14 escalas e Custom.
- **Allowed notes keyboard**: clique nas teclas para incluir/bloquear notas (muda para Custom).
- **Bypass**: comparação A/B alinhada pela latência, também exposta ao host.
- Medidores IN/OUT, nota detectada, nota-alvo, cents e frequência.

## DSP
`Source/PitchDetection` (YIN) → `Source/PitchCorrection` (quantizador de escala, corretor, TD-PSOLA com sincronização de fase e overlap-add normalizado) → `Source/DSP/TuneEngine`.
Latência fixa aproximada: 40,8 ms (reportada ao host para compensação de atraso). Offline tests: `tests/OfflineTest.cpp` (inclui regressões de correção, Humanize e Flex-Tune).

## Build (Windows 10/11)
Requires Visual Studio 2022 (Desktop C++), CMake ≥ 3.22, Git.
```
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
ctest --test-dir build -C Release
```
Output: `build/AutoTune007_artefacts/Release/VST3/MIX AURA AUTO TUNE 007.vst3` and `.../Standalone/MIX AURA AUTO TUNE 007.exe` (test app). The Windows workflow runs CTest and pluginval before publishing the install ZIP when the source is pushed to GitHub.

## Install in FL Studio
Copy the `.vst3` to `C:\Program Files\Common Files\VST3\`, then Options → Manage plugins → Find plugins. Insert on the vocal track's mixer slot.

## GitHub Actions
Push this folder as a repo root; `.github/workflows/build-windows.yml` builds, tests and uploads the VST3 artifact.

## Updating
Edit sources, bump `VERSION` in CMakeLists.txt, rebuild, run tests, replace the `.vst3` (FL Studio closed).

## Versao 2.0 - Atualizacao profissional
- Correcao natural: sem cortes entre silabas (correcao mantida em pausas curtas, retorno suave), filtro mediano contra erros de oitava, detector YIN com fallback para voz soprosa e gate em -60 dB.
- Controles: Key, Scale, Auto Key, Speed, Note Transition, Correction Amount, Humanize, Formant, Vibrato, Flex-Tune, Range, Reference Tuning, Input Gain, Output Gain, Bypass, Monitor (Corrigido / Original / Delta) e Scale Notes.
- 12 tonalidades (C, C#, D, Eb, E, F, F#, G, Ab, A, Bb, B) e 15 escalas: Chromatic, Major, Minor, Harmonic/Melodic Minor, Dorian, Phrygian, Lydian, Mixolydian, Locrian, pentatonicas, Blues, Whole Tone e Custom.
- Auto Key com indice de confianca, tom alternativo e aviso de sinal com acompanhamento/acordes.
- Nova interface: medidor de afinacao, grafico de pitch original x corrigido, teclado de notas, medidores IN/OUT.

## Acesso de desenvolvimento
Esta configuração do plugin não inclui cliente de licença, tela de ativação nem validação por senha/chave. O VST3/Standalone de desenvolvimento abre diretamente para testes na DAW. O sistema de licenças do painel de vendas é separado e não bloqueia este build.
