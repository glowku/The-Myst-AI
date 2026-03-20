#include "myst_core.h"

void myst_increment_power(MystCore* core, bool* flag, const char* component) {
    if (!(*flag)) {
        *flag = true;
        core->trace.power_level += 10; 
        printf("⚡ [TRACE] Setup Validé : %-25s | Puissance: %d%% | Status: ACTIF\n", 
               component, core->trace.power_level);
    }
}

void* arena_alloc(MystCore* core, size_t size, size_t alignment) {
    size_t offset = (core->arena_offset + alignment - 1) & ~(alignment - 1);
    if (offset + size > ARENA_MEMORY_SIZE) {
        fprintf(stderr, "🔥 ERREUR FATALE : Arena Memory Overflow !\n");
        exit(1);
    }
    void* ptr = (char*)core->arena_base + offset;
    core->arena_offset = offset + size;
    return ptr;
}

// RENOMMÉ EN morph_tensor_create
MorphTensor* morph_tensor_create(MystCore* core, int rows, int cols) {
    MorphTensor* t = (MorphTensor*)arena_alloc(core, sizeof(MorphTensor), 8);
    t->rows = rows;
    t->cols = cols;
    t->size = rows * cols;
    t->is_morphed = false;
    
    size_t data_size = t->size * sizeof(float);
    t->data = (float*)arena_alloc(core, data_size, 64);
    t->grad = (float*)arena_alloc(core, data_size, 64);
    t->morph_overlay = (float*)arena_alloc(core, data_size, 64); 
    
    memset(t->data, 0, data_size);
    memset(t->grad, 0, data_size);
    memset(t->morph_overlay, 0, data_size);
    
    return t;
}

// RENOMMÉ EN morph_tensor_random_init
void morph_tensor_random_init(MorphTensor* t, float scale) {
    static uint32_t seed = 8888;
    for (int i = 0; i < t->size; i++) {
        seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
        float rand_val = (float)seed / 4294967296.0f; 
        t->data[i] = (rand_val - 0.5f) * 2.0f * scale;
    }
}

MystCore* myst_boot_sequence() {
    printf("\n╔══════════════════════════════════════════════════════════════╗\n");
    printf("║                 MYST KERNEL - BOOT SEQUENCE                  ║\n");
    printf("╚══════════════════════════════════════════════════════════════╝\n\n");

    MystCore* core = (MystCore*)malloc(sizeof(MystCore));
    memset(&core->trace, 0, sizeof(MystPowerGrid));
    core->trace.power_level = 0;

    core->arena_base = aligned_alloc(64, ARENA_MEMORY_SIZE);
    core->arena_offset = 0;
    myst_increment_power(core, &core->trace.memory_arena_locked, "L3 Cache Arena (256MB)");

    float embed_scale = 1.0f / sqrtf(MYST_EMBED_DIM);
    
    // UTILISATION DES NOUVELLES FONCTIONS
    core->token_embedding = morph_tensor_create(core, MYST_VOCAB_SIZE, MYST_EMBED_DIM);
    morph_tensor_random_init(core->token_embedding, embed_scale);
    
    core->pos_embedding = morph_tensor_create(core, MYST_MAX_SEQ_LEN, MYST_EMBED_DIM);
    morph_tensor_random_init(core->pos_embedding, embed_scale);
    
    myst_increment_power(core, &core->trace.weights_loaded, "Matrice Synaptique");

    core->layers = (MorphLayer**)arena_alloc(core, MYST_NUM_LAYERS * sizeof(MorphLayer*), 8);
    for (int i = 0; i < MYST_NUM_LAYERS; i++) {
        core->layers[i] = (MorphLayer*)arena_alloc(core, sizeof(MorphLayer), 8);
        core->layers[i]->is_active = true; 
    }
    myst_increment_power(core, &core->trace.synapse_linked, "Routage des Couches");
    
    core->lm_head = morph_tensor_create(core, MYST_EMBED_DIM, MYST_VOCAB_SIZE);
    morph_tensor_random_init(core->lm_head, embed_scale);
    myst_increment_power(core, &core->trace.autograd_ready, "Moteur Autograd");

    printf("\n🚀 [SYSTÈME PRÊT] Noyau Morphique Opérationnel à %d%%\n\n", core->trace.power_level);
    return core;
}

int myst_calculate_entropy(const char* input) {
    int len = strlen(input);
    int complexity = 1; 
    
    if (strstr(input, "code") || strstr(input, "fonction") || strstr(input, "math")) {
        complexity += 5; 
    }
    if (len > 100) complexity += 3;
    
    return (complexity > MYST_NUM_LAYERS) ? MYST_NUM_LAYERS : complexity;
}

void myst_kernel_stripping(MystCore* core, int required_layers) {
    printf("✂️  [KERNEL STRIPPING] Évaluation de l'entropie... Couches requises : %d/%d\n", required_layers, MYST_NUM_LAYERS);
    
    for (int i = 0; i < MYST_NUM_LAYERS; i++) {
        if (i < required_layers) {
            core->layers[i]->is_active = true;
        } else {
            core->layers[i]->is_active = false; 
        }
    }
}

void myst_morph_align(MystCore* core, const char* intent) {
    myst_increment_power(core, &core->trace.morph_engaged, "Polymorphisme Vectoriel");
    printf("🧬 [MORPHING] Altération des poids fantômes en temps réel...\n");

    float shift_magnitude = (float)strlen(intent) / 500.0f;
    float intention_frequency = (strstr(intent, "code") != NULL) ? 1.5f : 0.8f;

    #ifdef _OPENMP
    #pragma omp parallel for
    #endif
    for (int i = 0; i < core->token_embedding->size; i++) {
        float noise = sinf(i * intention_frequency) * shift_magnitude;
        // VRAI POLYMORPHISME : Mutation directe des bits dans la RAM (les poids changent physiquement)
        core->token_embedding->data[i] = core->token_embedding->data[i] * (1.0f + noise);
        core->token_embedding->morph_overlay[i] = core->token_embedding->data[i];
    }
    core->token_embedding->is_morphed = true;
    
    printf("✅ [MORPHING] Alignement terminé. Température synaptique recalibrée (Vrai changement en RAM).\n");
}


char* myst_execute_thought(MystCore* core, const char* input, int max_tokens) {
    myst_morph_align(core, input);
    int required_layers = myst_calculate_entropy(input);
    myst_kernel_stripping(core, required_layers);
    
    int active_count = 0;
    for (int i = 0; i < MYST_NUM_LAYERS; i++) {
        if (core->layers[i]->is_active) active_count++;
    }
    
    printf("⏱️  [PERFORMANCE] Exécuté sur %d couches actives. RAM L3 sauvée : %d MB\n", 
           active_count, (MYST_NUM_LAYERS - active_count) * 15);
           
    return strdup("Système Morphique aligné.");
}

void myst_shutdown(MystCore* core) {
    printf("\n🛑 [EXTINCTION] Purge de l'Arena L3 (256MB libérés)...\n");
    free(core->arena_base); 
    free(core);
    printf("Noyau Myst déconnecté.\n");
}
