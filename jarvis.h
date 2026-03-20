/**
 * JARVIS - Just A Rather Very Intelligent System
 * LLM Ultra-Léger en C - Optimisé pour la langue française
 *
 * Architecture: Transformer minimaliste avec MOTEUR AUTOGRAD INTÉGRÉ
 * Auteur: Assistant AI & slash
 * Licence: MIT
 */

#ifndef JARVIS_H
#define JARVIS_H

#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include <stdint.h>
#include <stdbool.h>
#include <ctype.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#ifdef _OPENMP
#include <omp.h>
#endif

/* ============================================================================
 * CONFIGURATION - Paramètres du modèle
 * ============================================================================ */
#define JARVIS_VOCAB_SIZE 32000
#define JARVIS_EMBED_DIM 512      // Dimension des embeddings
#define JARVIS_NUM_HEADS 8        // Nombre de têtes d'attention
#define JARVIS_NUM_LAYERS 6       // Nombre de couches transformer
#define JARVIS_FF_DIM 2048        // Dimension feed-forward (4x embed)
#define JARVIS_MAX_SEQ_LEN 512    // Longueur max de séquence
#define JARVIS_HEAD_DIM 64        // Dimension par tête (EMBED_DIM / NUM_HEADS)

#define JARVIS_LEARNING_RATE 0.0001f
#define JARVIS_DROPOUT_RATE 0.1f
#define JARVIS_TEMPERATURE 0.8f
#define JARVIS_TOP_K 40
#define JARVIS_TOP_P 0.9f

/* ============================================================================
 * STRUCTURES DE DONNÉES PRO (AVEC GRADIENTS)
 * ============================================================================ */
typedef struct {
    float* data;      // Les poids/valeurs (Le savoir)
    float* grad;      // Le gradient (L'erreur mathématique à corriger)
    int rows;
    int cols;
    int size;
} Tensor;

typedef struct {
    char** vocab;
    int* vocab_lengths;
    int vocab_size;
    uint32_t* merges;
    int num_merges;
} Tokenizer;

typedef struct {
    Tensor* w_q;
    Tensor* w_k;
    Tensor* w_v;
    Tensor* w_o;
    Tensor* b_q;
    Tensor* b_k;
    Tensor* b_v;
    Tensor* b_o;
} AttentionLayer;

typedef struct {
    Tensor* w1;
    Tensor* w2;
    Tensor* b1;
    Tensor* b2;
} FFNLayer;

typedef struct {
    Tensor* gamma;
    Tensor* beta;
    float epsilon;
} LayerNorm;

typedef struct {
    AttentionLayer* attn;
    FFNLayer* ffn;
    LayerNorm* norm1;
    LayerNorm* norm2;
} TransformerBlock;

typedef struct {
    Tensor* token_embedding;
    Tensor* position_embedding;
    TransformerBlock** blocks;
    LayerNorm* final_norm;
    Tensor* lm_head;
    Tokenizer* tokenizer;
    int vocab_size;
    int embed_dim;
    int num_heads;
    int num_layers;
    int ff_dim;
    int max_seq_len;
    int head_dim;
} JarvisModel;

typedef struct {
    Tensor** k_cache;
    Tensor** v_cache;
    int cache_len;
} KVCache;

/* ============================================================================
 * FONCTIONS DE GESTION DES TENSORS
 * ============================================================================ */
Tensor* tensor_create(int rows, int cols);
void tensor_free(Tensor* t);
void tensor_fill(Tensor* t, float value);
void tensor_random_init(Tensor* t, float scale);
void tensor_zeros(Tensor* t);
void tensor_copy(Tensor* dst, const Tensor* src);
void tensor_print(const Tensor* t, const char* name);
void tensor_zero_grad(Tensor* t);

static inline float tensor_get(const Tensor* t, int row, int col) {
    return t->data[row * t->cols + col];
}
static inline void tensor_set(Tensor* t, int row, int col, float value) {
    t->data[row * t->cols + col] = value;
}

/* ============================================================================
 * OPÉRATIONS MATRICIELLES ET AUTOGRAD
 * ============================================================================ */
void matmul(const Tensor* A, const Tensor* B, Tensor* C);
void matmul_add_bias(const Tensor* A, const Tensor* B, const Tensor* bias, Tensor* C);
void matmul_transposed_b(const Tensor* A, const Tensor* B, Tensor* C);
void matmul_transposed_a(const Tensor* A, const Tensor* B, Tensor* C);
void matmul_backward(const Tensor* A, const Tensor* B, const Tensor* dC, Tensor* dA, Tensor* dB);
void optimizer_step(Tensor* t, float learning_rate);

void softmax(Tensor* x, int axis);
void softmax_inplace(float* x, int size);
void layer_norm(const Tensor* x, const LayerNorm* ln, Tensor* out);

float gelu(float x);
void gelu_tensor(Tensor* x);
float swish(float x);
void swish_tensor(Tensor* x);

/* ============================================================================
 * COUCHES DU TRANSFORMER
 * ============================================================================ */
AttentionLayer* attention_create(int embed_dim, int num_heads);
void attention_free(AttentionLayer* attn);
void attention_forward(const AttentionLayer* attn, const Tensor* x, const Tensor* mask, Tensor* output, KVCache* cache, int layer_idx, int pos);

FFNLayer* ffn_create(int embed_dim, int ff_dim);
void ffn_free(FFNLayer* ffn);
void ffn_forward(const FFNLayer* ffn, const Tensor* x, Tensor* output);

TransformerBlock* transformer_block_create(int embed_dim, int num_heads, int ff_dim);
void transformer_block_free(TransformerBlock* block);
void transformer_block_forward(const TransformerBlock* block, const Tensor* x, const Tensor* mask, Tensor* output, KVCache* cache, int layer_idx, int pos);

/* ============================================================================
 * TOKENIZER ET MODÈLE
 * ============================================================================ */
Tokenizer* tokenizer_create(int vocab_size);
void tokenizer_free(Tokenizer* tok);
void tokenizer_init_basic(Tokenizer* tok);
int* tokenizer_encode(Tokenizer* tok, const char* text, int* num_tokens);
char* tokenizer_decode(Tokenizer* tok, const int* tokens, int num_tokens);
int tokenizer_get_token_id(Tokenizer* tok, const char* token);

JarvisModel* jarvis_create(void);
void jarvis_free(JarvisModel* model);
void jarvis_init_weights(JarvisModel* model);
void jarvis_forward(JarvisModel* model, const int* tokens, int seq_len, Tensor* logits, KVCache* cache);

KVCache* kv_cache_create(int num_layers, int max_seq_len, int embed_dim);
void kv_cache_free(KVCache* cache);
void kv_cache_clear(KVCache* cache);

char* jarvis_generate(JarvisModel* model, const char* prompt, int max_new_tokens, float temperature, int top_k, float top_p);

/* ============================================================================
 * UTILITAIRES ET ENTRAÎNEMENT
 * ============================================================================ */
void jarvis_print_info(const JarvisModel* model);
float jarvis_get_memory_usage(const JarvisModel* model);
void jarvis_save_weights(JarvisModel* model, const char* filename);
bool jarvis_load_weights(JarvisModel* model, const char* filename);
void jarvis_learn_from_text(JarvisModel* model, const char* text, float learning_rate);

static inline uint32_t fast_rand(uint32_t* seed) {
    *seed ^= *seed << 13;
    *seed ^= *seed >> 17;
    *seed ^= *seed << 5;
    return *seed;
}
static inline float rand_uniform(uint32_t* seed) {
    return (float)fast_rand(seed) / 4294967296.0f;
}
static inline float rand_normal(uint32_t* seed) {
    float u1 = rand_uniform(seed);
    float u2 = rand_uniform(seed);
    if (u1 < 1e-7f) u1 = 1e-7f;
    return sqrtf(-2.0f * logf(u1)) * cosf(2.0f * M_PI * u2);
}

#endif // JARVIS_H
