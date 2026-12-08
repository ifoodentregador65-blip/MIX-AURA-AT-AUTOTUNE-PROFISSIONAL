# Relatorio consolidado - Mix Aura Auto-Tune 007

## 1. Repositorios auditados
- MIXAURA_AT: repositorio sem codigo de plugin ou DSP no estado auditado.
- MIXAURA_AUTO-TUNE: repositorio sem codigo de plugin ou DSP no estado auditado.
- kerosd/Autotune---Pitch-Correction: referencia de PYIN/librosa, correção por escala e PSOLA. Os conceitos foram usados como referencia; nao foi copiado codigo Python nem incorporado ao caminho de audio em tempo real.
- Repositorio atual e arquivos do Auto-Tune 007: projeto principal JUCE 8 preservado e consolidado.

## 2. Recursos integrados
- Correção cromática e por escala.
- YIN adaptativo com range vocal.
- Retune Speed, Transition, Humanize, Flex-Tune e Vibrato.
- Transposição de semitons.
- Formant preservado ou seguindo o pitch.
- Tolerância de cents e tempo.
- Target por teclado virtual e preparação para MIDI.
- Auto-Key por histograma.
- Preservação da latência dry/wet alinhada.
- Interface com presets agrupados por artista e estilo.

## 3. Presets
- Preservados: 9 presets originais com os nomes e parâmetros originais.
- Adicionados: 6 presets de referências gerais de artistas e 6 presets por estilo.
- Total consolidado na interface: 21 presets.

## 4. Artistas e estilos
- Matuê, Teto, WIU, PH/MC PH, MC Livinho e Veigh, todos identificados como inspiração geral e não como presets oficiais.
- Funk Suave, Funk Pesado, Trap, Rap, R&B e Pop.

## 5. Testes
- 6048 combinações únicas na matriz: 12 raízes x 14 escalas x 6 velocidades x 3 valores Flex-Tune x 2 taxas de amostragem.
- 5 targets CTest: DSP offline, qualidade de audio, stress PSOLA, matriz e voz real.
- 44.1 kHz, 48 kHz e 96 kHz cobertos pela bateria DSP/audio.

## 6. Voz real
- Arquivo: WhatsApp_Audio_2026-12-08.mp4 convertido para WAV mono PCM 44.1 kHz.
- Duração: 143.1278 s.
- Frames processados: 6.311.936.
- Hops com voz detectada: 5.058.
- RMS entrada/saída: 0.0396092 / 0.0393658.
- Pico entrada/saída: 0.541351 / 0.541351.
- Correção absoluta média: 10.8583 cents.
- Saída: build/real_voice_corrected.wav.

## 7. Problemas corrigidos
- Identificador de bundle com espaço substituido por com.mixaura.autotune007.
- Dependência de setTooltip removida da classe gráfica incompatível.
- Shadowing de sampleRate corrigido.
- Escala restaurada como autoridade em relação ao mask MIDI legado.
- Preset cromático padrão corrigido.
- Expectativas antigas conflitantes atualizadas.

## 8. Compatibilidade
- Linux x86-64 validado.
- Windows: compilação nativa preparada por GitHub Actions com Visual Studio/MSVC. MinGW não foi utilizado porque JUCE 8 não o suporta neste projeto.
- Caminho de artefato e instalação Windows será gerado pelo workflow.
 - Compilação Windows concluida no run GitHub Actions 48143554678.
 - Pluginval strictness 5 passou em loading, editor, processamento, estado e automação.
