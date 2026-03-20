/**
 * MYST ENGINE v2.1 - Morphic Alignment Technology
 * Correction : Isolation des Namespaces (morph_tensor)
 */

#ifndef MYST_CORE_H
#define MYST_CORE_H

#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include <stdint.h>
#include <stdbool.h>
#include <assert.h>

#ifdef _OPENMP
#include <omp.h>
#endif

// --- CONFIGURATION BARE-METAL ---
#define MYST_VOCAB_SIZE 32000
#define MYST_EMBED_DIM 512
#define MYST_NUM_HEADS 8
#define MYST_NUM_LAYERS 12       
#define MYST_FF_DIM 2048
#define MYST_MAX_SEQ_LEN 1024
#define ARENA_MEMORY_SIZE (1024 * 1024 * 1024) // 1 GB pré-alloué (RAM Unifiée Massive)

// --- SYSTÈME DE TRAÇABILITÉ & PUISSANCE ---
typedef struct {
    bool memory_arena_locked;
    bool avx_simd_active;
    bool autograd_ready;
    bool weights_loaded;
    bool synapse_linked;
    bool morph_engaged;
    int power_level;             
    float entropy_threshold;
} MystPowerGrid;

// --- TENSOR MORPHIQUE ---
typedef struct {
    float* data;
    float* grad;
    float* morph_overlay; 
    int rows;
    int cols;
    int size;
    bool is_morphed;
} MorphTensor;

// --- COUCHES TRANSFORMER (DYNAMIQUES) ---
typedef struct {
    MorphTensor* w_q;
    MorphTensor* w_k;
    MorphTensor* w_v;
    MorphTensor* w_o;
} MorphAttention;

typedef struct {
    MorphTensor* w1;
    MorphTensor* w2;
} MorphFFN;

typedef struct {
    MorphTensor* gamma;
    MorphTensor* beta;
    float epsilon;
} MorphNorm;

typedef struct {
    MorphAttention* attn;
    MorphFFN* ffn;
    MorphNorm* norm1;
    MorphNorm* norm2;
    bool is_active; 
} MorphLayer;

// --- LE NOYAU CENTRAL ---
typedef struct {
    MystPowerGrid trace;
    
    MorphTensor* token_embedding;
    MorphTensor* pos_embedding;
    MorphLayer** layers;
    MorphNorm* final_norm;
    MorphTensor* lm_head;
    
    void* arena_base;
    size_t arena_offset;
} MystCore;

// --- FONCTIONS SYSTÈMES ---
MystCore* myst_boot_sequence();
void myst_shutdown(MystCore* core);
void myst_increment_power(MystCore* core, bool* flag, const char* component);

// --- ALLOCATION & TENSORS (RENOMMÉS POUR ÉVITER LE CONFLIT) ---
void* arena_alloc(MystCore* core, size_t size, size_t alignment);
MorphTensor* morph_tensor_create(MystCore* core, int rows, int cols);
void morph_tensor_random_init(MorphTensor* t, float scale);

// --- MORPHING & INFÉRENCE ---
void myst_morph_align(MystCore* core, const char* intent);
int myst_calculate_entropy(const char* input);
void myst_kernel_stripping(MystCore* core, int required_layers);
char* myst_execute_thought(MystCore* core, const char* input, int max_tokens);

#endif // MYST_CORE_H
