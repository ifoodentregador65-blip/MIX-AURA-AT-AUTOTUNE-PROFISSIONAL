# Mix Aura Auto-Tune 007 — pacote de desenvolvimento

Este pacote reúne o código-fonte nativo JUCE/C++ do plugin, os testes DSP, os arquivos WAV sintéticos de referência, relatórios técnicos, documentação, instalador auxiliar e workflow de compilação Windows.

## Funcionalidades e alterações reunidas

- Plugin nativo JUCE 8 / C++17 para Windows x64, formatos VST3 e Standalone.
- Detecção de frequência fundamental baseada em YIN.
- Correção de afinação por escala com PSOLA/TD-PSOLA e preservação de formantes.
- Seleção de tonalidade, escala, faixa vocal e notas permitidas; Auto-Key e teclado de notas.
- Controles de Retune Speed, Note Transition, Humanize, Flex-Tune, Correction Amount, referência A4, ganho, bypass e monitoramento.
- Correções de continuidade: retenção curta da nota durante falhas de detecção, sincronização de fase dos grãos PSOLA com picos da forma de onda, crossfade entre áudio seco/corrigido e normalização overlap-add.
- Remoção da segunda compensação rápida de RMS que podia causar bombeamento e overshoots.
- Otimização para evitar sintetizar grãos PSOLA quando a correção está dentro da zona morta.
- Interpolação cúbica Catmull-Rom de quatro pontos nas leituras fracionárias do buffer PSOLA, adicionada no commit mais recente (3724400). Esta alteração passou por um teste isolado de interpolação; ainda precisa passar novamente pela suíte de qualidade de áudio no build nativo.

## Testes e evidências já registradas

Consulte os arquivos em `test_audio/RESULTADO_*.txt`:
- Testes offline de correção em 44,1 / 48 / 96 kHz.
- Testes de continuidade e qualidade com frases sintéticas masculina e feminina.
- Testes de Auto-Key, escalas, Humanize, Flex-Tune, vibrato, bypass e preservação de formantes.
- Testes de estresse PSOLA e relatórios de estabilidade das versões anteriores.
- Medição de referência anterior: latência aproximada de 41 ms; benchmark anterior de CPU não deve ser tratado como medição da alteração cúbica mais recente.

## Estado de validação — importante

- O pacote inclui o código-fonte atualizado e relatórios de testes anteriores.
- A interpolação cúbica mais recente ainda não foi submetida à suíte completa AudioQualityTest/PSOLA stress após sua inclusão.
- Este ambiente de empacotamento não dispõe de CMake, compilador C++ ou MSVC. Portanto, este ZIP **não contém um VST3 recém-compilado**.
- Ainda é necessário compilar no Windows com Visual Studio 2022 e CMake, executar CTest e pluginval e testar o VST3 no FL Studio com gravações reais.
- Os WAVs incluídos são fixtures sintéticos do projeto, não as gravações pessoais do usuário.

## Compilar no Windows

1. Instale Visual Studio 2022 com a carga de trabalho **Desenvolvimento para desktop com C++**, CMake e Git.
2. Extraia o ZIP e abra o terminal dentro de `auto-tune-007-plugin`.
3. Execute `COMPILAR_E_INSTALAR.bat` ou siga os comandos do `README.md`.
4. Execute CTest e pluginval antes de instalar no FL Studio.
5. O artefato VST3 esperado fica em `build/AutoTune007_artefacts/Release/VST3/`.

## Arquivos de referência

- `README.md`: visão geral e compilação.
- `MANUAL.md`: controles e uso.
- `LICENCIAMENTO.md` e `LICENSES.md`: notas de licenciamento.
- `tests/`: fontes dos testes automatizados.
- `test_audio/`: WAVs sintéticos e relatórios de execução.
- `.github/workflows/build-windows.yml`: pipeline Windows para build/testes quando conectado a um repositório GitHub Actions.
