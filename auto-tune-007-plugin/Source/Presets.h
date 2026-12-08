#pragma once

struct AuraPreset
{
    const char* name;
    const char* category;
    const char* reference;
    const char* description;
    float speed, transition, tolCents, tolTime, vibOn, vibDepth, humanize, flexTune;
    int key, scale;
};

inline const AuraPreset auraPresets[] = {
    // Presets originally delivered with Auto-Tune 007.
    { "01 - Mix Aura Signature", "Original", "Assinatura Mix Aura", "Equilibrio premium para vocal principal.", 35.0f, 45.0f, 0.0f, 0.0f, 1.0f, 1.00f, 0.12f, 0.10f, -1, -1 },
    { "02 - Heavy Auto-Tune", "Original", "Efeito pesado", "Correcao rapida com articulacao marcada.", 4.0f, 12.0f, 0.0f, 0.0f, 1.0f, 0.25f, 0.00f, 0.00f, -1, -1 },
    { "03 - Velvet Natural", "Original", "Natural suave", "Vibrato preservado e transicoes lentas.", 60.0f, 200.0f, 10.0f, 55.0f, 1.0f, 1.00f, 0.45f, 0.50f, -1, -1 },
    { "04 - Pure Vocal Studio", "Original", "Estudio limpo", "Afinacao firme sem perder o colorido vocal.", 40.0f, 150.0f, 5.0f, 30.0f, 1.0f, 1.00f, 0.30f, 0.30f, -1, -1 },
    { "05 - Modern Pop Gloss", "Original", "Pop moderno", "Brilho contemporaneo com retune equilibrado.", 24.0f, 100.0f, 0.0f, 15.0f, 1.0f, 0.90f, 0.20f, 0.15f, -1, -1 },
    { "06 - Soul & R&B Silk", "Original", "Soul/R&B", "Correcoes suaves e vibrato expressivo.", 55.0f, 210.0f, 5.0f, 45.0f, 1.0f, 1.00f, 0.40f, 0.40f, -1, -1 },
    { "07 - Melodic Trap Flow", "Original", "Trap melodico", "Correcoes rapidas com fluxo melódico estável.", 25.0f, 90.0f, 0.0f, 15.0f, 1.0f, 0.85f, 0.15f, 0.10f, -1, -1 },
    { "08 - HyperTune FX", "Original", "Efeito extremo", "Resposta instantanea para passagens Auto-Tune.", 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.00f, 0.00f, 0.00f, -1, -1 },
    { "09 - Studio Manual", "Original", "Controle manual", "Resposta atenta para ajuste fino da performance.", 65.0f, 180.0f, 4.0f, 35.0f, 1.0f, 1.00f, 0.45f, 0.60f, -1, -1 },

    // Artistas: inspiracao geral, nao sao presets oficiais ou originais dos artistas.
    { "10 - Matuê Flow", "Artista", "Matuê - referência geral", "Trap melódico com efeito curto e presença marcada.", 14.0f, 45.0f, 0.0f, 8.0f, 1.0f, 0.70f, 0.08f, 0.05f, 9, 13 },
    { "11 - Teto Glow", "Artista", "Teto - referência geral", "Brilho pop-trap com transições firmes e naturais.", 22.0f, 85.0f, 2.0f, 18.0f, 1.0f, 0.80f, 0.16f, 0.12f, 1, 13 },
    { "12 - WIU Low Gravity", "Artista", "WIU - referência geral", "Afinação pesada em graves com attack rápido.", 8.0f, 30.0f, 0.0f, 5.0f, 1.0f, 0.60f, 0.05f, 0.04f, 9, 13 },
    { "13 - PH / MC PH Bounce", "Artista", "PH / MC PH - referência geral", "Funk moderno com correção curta e energia rítmica.", 10.0f, 38.0f, 0.0f, 10.0f, 1.0f, 0.55f, 0.06f, 0.03f, 0, 13 },
    { "14 - Livinho Funk Silk", "Artista", "MC Livinho - referência geral", "Funk melódico suave com vibrato discreto.", 38.0f, 120.0f, 4.0f, 25.0f, 1.0f, 0.90f, 0.24f, 0.18f, 2, 13 },
    { "15 - Veigh Velvet", "Artista", "Veigh - referência geral", "Trap melódico profundo, detalhado e expressivo.", 32.0f, 150.0f, 3.0f, 28.0f, 1.0f, 1.00f, 0.28f, 0.22f, 7, 13 },

    // Categorias de uso.
    { "16 - Funk Suave", "Estilo", "Funk Suave", "Melodia estável, natural e leve.", 48.0f, 160.0f, 5.0f, 35.0f, 1.0f, 0.95f, 0.30f, 0.32f, 0, 13 },
    { "17 - Funk Pesado", "Estilo", "Funk Pesado", "Auto-Tune forte para frases curtas e efeito evidente.", 4.0f, 10.0f, 0.0f, 0.0f, 1.0f, 0.20f, 0.00f, 0.00f, 0, 13 },
    { "18 - Trap", "Estilo", "Trap", "Resposta rápida com estabilidade em notas graves.", 12.0f, 55.0f, 0.0f, 8.0f, 1.0f, 0.65f, 0.08f, 0.06f, 9, 13 },
    { "19 - Rap", "Estilo", "Rap", "Preserva ataques enquanto fixa a tonalidade.", 28.0f, 95.0f, 3.0f, 20.0f, 1.0f, 0.75f, 0.18f, 0.14f, 0, 13 },
    { "20 - R&B", "Estilo", "R&B", "Correção discreta para melodias extensas.", 58.0f, 220.0f, 8.0f, 50.0f, 1.0f, 1.00f, 0.42f, 0.48f, 2, 13 },
    { "21 - Pop", "Estilo", "Pop", "Afinacao limpa e uniforme para lead vocal.", 26.0f, 105.0f, 2.0f, 16.0f, 1.0f, 0.90f, 0.20f, 0.16f, 0, 13 },
};
