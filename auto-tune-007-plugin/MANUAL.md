# MIX AURA AUTO TUNE - Manual, arquitetura e limitacoes (v3)

## Instalacao (Windows)
1. Instale Visual Studio 2022 (workload "Desktop development with C++"), CMake e Git.
2. Execute `COMPILAR_E_INSTALAR.bat` como Administrador. Na 1a vez o JUCE 8.0.4 e baixado automaticamente.
3. FL Studio: Options > Manage plugins > Find installed plugins. Abra "MIX AURA AUTO TUNE 007" em um insert da voz.
   Alternativa: GitHub Actions (`.github/workflows/build-windows.yml`) compila, roda os testes, valida com pluginval e gera um ZIP instalavel.

## Controles reais da interface
| Controle | Funcao |
|---|---|
| CORRIGIR VOZ ON/OFF | Liga/desliga a correção real: detecta F0, escolhe a nota permitida mais próxima na escala e aplica o deslocamento via PSOLA. OFF deixa a voz sem correção de afinação. |
| Correction Amount | 0–100% da correção aplicada; presets de correção de escala usam 100%. |
| Speed | Tempo de aproximação à nota-alvo. |
| Note Transition | Suaviza a troca do deslocamento de correção entre notas consecutivas. |
| Tolerance Cents | Desvios dentro desta margem não são corrigidos. |
| Tolerance Time | A correção só entra depois que a nota permanece estável pelo tempo configurado. |
| Vibrato ON/OFF + Depth | OFF reduz o vibrato; ON preserva ou escala a profundidade natural (0–200%). |
| Humanize | Aumenta gradualmente o tempo de correção em notas sustentadas. |
| Flex-Tune | Cria uma zona protegida ao redor da nota: pequenas inflexões passam; desvios grandes e notas fora da escala continuam sendo corrigidos. |
| Vocal Range | Bass, Baritone, Tenor, Alto, Mezzo Soprano, Soprano, Generic; limita a busca do detector. |
| Reference (A4) | 420–460 Hz. |
| Root Note + Scale | 12 tônicas e 14 escalas musicais mais Custom. |
| Teclado | Clique em uma nota para incluir/bloquear essa classe de nota em todas as oitavas. |
| MIDI NOTES | Notas MIDI recebidas pelo plugin tornam-se as notas-alvo enquanto o modo está ativo. |
| Reset Scale | Volta para a escala Maior na tônica atual. |
| Bypass | Alterna entre o áudio processado e o caminho seco alinhado pela latência. |
| Presets | Mix Aura, Vocal Perfeito, Natural Suave, Pop Moderno, Balada, Rap Melódico e Hard Tune (Trap). |
| Auto Key | Analisa material melódico, mostra tom, alternativa e confiança. ENVIAR aplica Root Note + Scale. |

A indicação FORMANTS PRESERVADOS é informativa; não é um botão nem um controle ajustável nesta versão. Mix, monitor e ganhos de entrada/saída não são controles expostos na interface e, por isso, não são anunciados como funções disponíveis.

## Arquitetura de processamento
- Deteccao F0: YIN proprio (diferenca cumulativa normalizada + interpolacao parabolica), sinal decimado para ~22 kHz, hop de 5 ms,
  limiar 0.2 com fallback para voz soprosa, gate em -60 dB, busca limitada pela extensao vocal, mediana de 3 pontos contra saltos de oitava.
- Centro da nota separado do vibrato (media lenta de 100 ms com re-ancoragem rapida em mudancas reais de nota).
- Alvo com histerese; correcao = deslocamento ate o alvo + (1 - vibrato) x desvio; suavizacao por Speed/Note Transition/Humanize.
- Continuidade: quando o detector não encontra F0, o PSOLA cruza em 5 ms para o sinal seco com a mesma latência, preservando consoantes e respirações; o retorno ao sinal corrigido também é gradual.
- Pitch shift: TD-PSOLA proprio, sincronizado ao periodo, graos Hann de 2 periodos -> formantes preservados por construcao.
- Sem alocacao de memoria nem locks na thread de audio (buffers alocados em prepareToPlay).

## Testes realizados (offline, ver tests/)
- `OfflineTest` e `AudioQualityTest`: frases masculina (C3-A3) e feminina (Eb4-Bb5) com notas levemente e muito desafinadas,
  corridas rapidas de 120 ms, respiracao, silencio, notas sustentadas com vibrato; graves (E2) e agudos (A5); as 12 notas;
  44.1/48/96 kHz; buffers de 64/512/2048; tolerancias, vibrato, mix, MIDI, formant, CPU e Auto Key.
- Resultado: todos passam. Erro de afinacao tipico < 15 cents ja na nota de 120 ms; sem quedas de nivel nem saltos de amostra
  maiores que os do sinal de entrada; CPU ~4 % de um nucleo (estereo, 48 kHz).
- `test_audio/*.wav`: antes/depois para ouvir.

## Limitacoes conhecidas (honestas)
- As vozes de teste sao sinteticas. Nao foi possivel testar com gravacoes reais nem dentro do FL Studio neste ambiente.
- O VST3 para Windows nao foi compilado aqui (ambiente Linux sem MSVC/SDK do Windows). Use o .bat ou o GitHub Actions.
- Latencia fixa de ~41 ms (informada ao host; o FL compensa na reproducao, mas e perceptivel ao cantar ao vivo).
- Auto Key funciona melhor com voz isolada/melodia. Em mix completo (acordes, varias vozes) a precisao cai e o plugin avisa.
- "Follows Pitch" limita o fator de formante a +-6,4 semitons; acima disso o efeito satura.
- Mix < 100 % mistura duas afinacoes diferentes (efeito de dobra/chorus) - comportamento esperado.
- Presets de fabrica apenas (sem salvar presets do usuario ainda; o estado e salvo no projeto do FL normalmente).
