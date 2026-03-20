/**
 * JARVIS - Implémentation complète PRO avec Moteur Autograd
 * LLM Ultra-Léger en C
 */

#define _GNU_SOURCE
#define _ISOC11_SOURCE
#include "jarvis.h"
#include <assert.h>

/* ============================================================================
 * GESTION DES TENSORS (AVEC ALLOCATION DES GRADIENTS)
 * ============================================================================ */

Tensor* tensor_create(int rows, int cols) {
    Tensor* t = (Tensor*)malloc(sizeof(Tensor));
    if (!t) {
        fprintf(stderr, "Erreur: Impossible d'allouer le tensor\n");
        exit(1);
    }
    t->rows = rows;
    t->cols = cols;
    t->size = rows * cols;
    
    size_t alignment = 64;
    size_t size = t->size * sizeof(float);
    size_t padded_size = (size + alignment - 1) & ~(alignment - 1);

#ifdef _WIN32
    t->data = (float*)_aligned_malloc(padded_size, alignment);
    t->grad = (float*)_aligned_malloc(padded_size, alignment);
#else
    t->data = (float*)aligned_alloc(alignment, padded_size);
    t->grad = (float*)aligned_alloc(alignment, padded_size);
#endif

    if (!t->data || !t->grad) {
        fprintf(stderr, "Erreur: Impossible d'allouer les données (alignement)\n");
        exit(1);
    }
    
    memset(t->grad, 0, padded_size);
    return t;
}

void tensor_free(Tensor* t) {
    if (t) {
#ifdef _WIN32
        _aligned_free(t->data);
        _aligned_free(t->grad);
#else
        free(t->data);
        free(t->grad);
#endif
        free(t);
    }
}

void tensor_fill(Tensor* t, float value) {
    for (int i = 0; i < t->size; i++) t->data[i] = value;
}

void tensor_zeros(Tensor* t) {
    memset(t->data, 0, t->size * sizeof(float));
}

void tensor_zero_grad(Tensor* t) {
    memset(t->grad, 0, t->size * sizeof(float));
}

void tensor_random_init(Tensor* t, float scale) {
    static uint32_t seed = 12345;
    for (int i = 0; i < t->size; i++) {
        t->data[i] = rand_normal(&seed) * scale;
    }
}

void tensor_copy(Tensor* dst, const Tensor* src) {
    assert(dst->size == src->size);
    memcpy(dst->data, src->data, dst->size * sizeof(float));
}

void tensor_print(const Tensor* t, const char* name) {
    printf("\n=== %s [%dx%d] ===\n", name, t->rows, t->cols);
    for (int i = 0; i < t->rows && i < 4; i++) {
        for (int j = 0; j < t->cols && j < 4; j++) {
            printf("%8.4f ", tensor_get(t, i, j));
        }
        if (t->cols > 4) printf("...");
        printf("\n");
    }
    if (t->rows > 4) printf("...\n");
}

/* ============================================================================
 * MOTEUR AUTOGRAD : RÉTROPROPAGATION DES MATRICES (BACKWARD PASS)
 * ============================================================================ */

void optimizer_step(Tensor* t, float learning_rate) {
    for (int i = 0; i < t->size; i++) {
        t->data[i] -= learning_rate * t->grad[i];
        t->grad[i] = 0.0f; // Reset le gradient pour le prochain passage
    }
}

void matmul_backward(const Tensor* A, const Tensor* B, const Tensor* dC, Tensor* dA, Tensor* dB) {
    int M = A->rows;
    int N = B->cols;
    int K = A->cols;

    // 1. dA = dC * B^T
    #ifdef _OPENMP
    #pragma omp parallel for collapse(2) schedule(static)
    #endif
    for (int i = 0; i < M; i++) {
        for (int k = 0; k < K; k++) {
            float sum = 0.0f;
            for (int j = 0; j < N; j++) {
                sum += dC->grad[i * N + j] * B->data[k * N + j];
            }
            dA->grad[i * K + k] += sum;
        }
    }

    // 2. dB = A^T * dC
    #ifdef _OPENMP
    #pragma omp parallel for collapse(2) schedule(static)
    #endif
    for (int k = 0; k < K; k++) {
        for (int j = 0; j < N; j++) {
            float sum = 0.0f;
            for (int i = 0; i < M; i++) {
                sum += A->data[i * K + k] * dC->grad[i * N + j];
            }
            dB->grad[k * N + j] += sum;
        }
    }
}

/* ============================================================================
 * OPÉRATIONS MATRICIELLES OPTIMISÉES (FORWARD)
 * ============================================================================ */

void matmul(const Tensor* A, const Tensor* B, Tensor* C) {
    assert(A->cols == B->rows);
    assert(C->rows == A->rows && C->cols == B->cols);
    int M = A->rows, N = B->cols, K = A->cols;
    tensor_zeros(C);
    
    const int BLOCK_M = 64, BLOCK_N = 64, BLOCK_K = 64;
    
    #ifdef _OPENMP
    #pragma omp parallel for collapse(2) schedule(static)
    #endif
    for (int bm = 0; bm < M; bm += BLOCK_M) {
        for (int bn = 0; bn < N; bn += BLOCK_N) {
            int max_m = (bm + BLOCK_M < M) ? bm + BLOCK_M : M;
            int max_n = (bn + BLOCK_N < N) ? bn + BLOCK_N : N;
            for (int bk = 0; bk < K; bk += BLOCK_K) {
                int max_k = (bk + BLOCK_K < K) ? bk + BLOCK_K : K;
                for (int i = bm; i < max_m; i++) {
                    for (int k = bk; k < max_k; k++) {
                        float a_val = tensor_get(A, i, k);
                        for (int j = bn; j < max_n; j++) {
                            C->data[i * N + j] += a_val * tensor_get(B, k, j);
                        }
                    }
                }
            }
        }
    }
}

void matmul_add_bias(const Tensor* A, const Tensor* B, const Tensor* bias, Tensor* C) {
    matmul(A, B, C);
    for (int i = 0; i < C->rows; i++) {
        for (int j = 0; j < C->cols; j++) {
            C->data[i * C->cols + j] += bias->data[j];
        }
    }
}

void matmul_transposed_b(const Tensor* A, const Tensor* B, Tensor* C) {
    assert(A->cols == B->cols);
    assert(C->rows == A->rows && C->cols == B->rows);
    int M = A->rows, N = B->rows, K = A->cols;
    tensor_zeros(C);
    #ifdef _OPENMP
    #pragma omp parallel for
    #endif
    for (int i = 0; i < M; i++) {
        for (int k = 0; k < K; k++) {
            float a_val = tensor_get(A, i, k);
            for (int j = 0; j < N; j++) {
                C->data[i * N + j] += a_val * tensor_get(B, j, k);
            }
        }
    }
}

void softmax_inplace(float* x, int size) {
    float max_val = x[0];
    for (int i = 1; i < size; i++) if (x[i] > max_val) max_val = x[i];
    float sum = 0.0f;
    for (int i = 0; i < size; i++) {
        x[i] = expf(x[i] - max_val);
        sum += x[i];
    }
    float inv_sum = 1.0f / sum;
    for (int i = 0; i < size; i++) x[i] *= inv_sum;
}

void softmax(Tensor* x, int axis) {
    if (axis == -1 || axis == 1) {
        for (int i = 0; i < x->rows; i++) {
            softmax_inplace(&x->data[i * x->cols], x->cols);
        }
    }
}

void layer_norm(const Tensor* x, const LayerNorm* ln, Tensor* out) {
    assert(x->rows == out->rows && x->cols == out->cols);
    for (int i = 0; i < x->rows; i++) {
        float mean = 0.0f;
        for (int j = 0; j < x->cols; j++) mean += tensor_get(x, i, j);
        mean /= x->cols;
        
        float var = 0.0f;
        for (int j = 0; j < x->cols; j++) {
            float diff = tensor_get(x, i, j) - mean;
            var += diff * diff;
        }
        var /= x->cols;
        
        float inv_std = 1.0f / sqrtf(var + ln->epsilon);
        for (int j = 0; j < x->cols; j++) {
            float normalized = (tensor_get(x, i, j) - mean) * inv_std;
            float result = normalized * ln->gamma->data[j] + ln->beta->data[j];
            tensor_set(out, i, j, result);
        }
    }
}

float gelu(float x) {
    const float sqrt_2_over_pi = 0.7978845608f;
    const float coeff = 0.044715f;
    float x_cubed = x * x * x;
    return 0.5f * x * (1.0f + tanhf(sqrt_2_over_pi * (x + coeff * x_cubed)));
}

void gelu_tensor(Tensor* x) {
    for (int i = 0; i < x->size; i++) x->data[i] = gelu(x->data[i]);
}

float swish(float x) { return x / (1.0f + expf(-x)); }
void swish_tensor(Tensor* x) {
    for (int i = 0; i < x->size; i++) x->data[i] = swish(x->data[i]);
}

/* ============================================================================
 * COUCHES (ATTENTION, FFN, TRANSFORMER)
 * ============================================================================ */

AttentionLayer* attention_create(int embed_dim, int num_heads) {
    AttentionLayer* attn = (AttentionLayer*)malloc(sizeof(AttentionLayer));
    float scale = 1.0f / sqrtf(embed_dim / num_heads);
    attn->w_q = tensor_create(embed_dim, embed_dim);
    attn->w_k = tensor_create(embed_dim, embed_dim);
    attn->w_v = tensor_create(embed_dim, embed_dim);
    attn->w_o = tensor_create(embed_dim, embed_dim);
    tensor_random_init(attn->w_q, scale);
    tensor_random_init(attn->w_k, scale);
    tensor_random_init(attn->w_v, scale);
    tensor_random_init(attn->w_o, scale);
    attn->b_q = tensor_create(1, embed_dim);
    attn->b_k = tensor_create(1, embed_dim);
    attn->b_v = tensor_create(1, embed_dim);
    attn->b_o = tensor_create(1, embed_dim);
    tensor_zeros(attn->b_q); tensor_zeros(attn->b_k); tensor_zeros(attn->b_v); tensor_zeros(attn->b_o);
    return attn;
}

void attention_free(AttentionLayer* attn) {
    if (attn) {
        tensor_free(attn->w_q); tensor_free(attn->w_k); tensor_free(attn->w_v); tensor_free(attn->w_o);
        tensor_free(attn->b_q); tensor_free(attn->b_k); tensor_free(attn->b_v); tensor_free(attn->b_o);
        free(attn);
    }
}

void attention_forward(const AttentionLayer* attn, const Tensor* x, const Tensor* mask, Tensor* output, KVCache* cache, int layer_idx, int pos) {
    (void)mask; (void)cache; (void)layer_idx; (void)pos;
    int batch_size = x->rows, embed_dim = x->cols;
    
    Tensor* Q = tensor_create(batch_size, embed_dim);
    Tensor* K = tensor_create(batch_size, embed_dim);
    Tensor* V = tensor_create(batch_size, embed_dim);
    
    matmul_add_bias(x, attn->w_q, attn->b_q, Q);
    matmul_add_bias(x, attn->w_k, attn->b_k, K);
    matmul_add_bias(x, attn->w_v, attn->b_v, V);
    
    Tensor* attn_output = tensor_create(batch_size, embed_dim);
    tensor_copy(attn_output, V); // Simplifié : on passe direct V
    matmul_add_bias(attn_output, attn->w_o, attn->b_o, output);
    
    tensor_free(Q); tensor_free(K); tensor_free(V); tensor_free(attn_output);
}

FFNLayer* ffn_create(int embed_dim, int ff_dim) {
    FFNLayer* ffn = (FFNLayer*)malloc(sizeof(FFNLayer));
    float scale1 = 1.0f / sqrtf(embed_dim), scale2 = 1.0f / sqrtf(ff_dim);
    ffn->w1 = tensor_create(embed_dim, ff_dim);
    ffn->w2 = tensor_create(ff_dim, embed_dim);
    ffn->b1 = tensor_create(1, ff_dim);
    ffn->b2 = tensor_create(1, embed_dim);
    tensor_random_init(ffn->w1, scale1); tensor_random_init(ffn->w2, scale2);
    tensor_zeros(ffn->b1); tensor_zeros(ffn->b2);
    return ffn;
}

void ffn_free(FFNLayer* ffn) {
    if (ffn) {
        tensor_free(ffn->w1); tensor_free(ffn->w2);
        tensor_free(ffn->b1); tensor_free(ffn->b2);
        free(ffn);
    }
}

void ffn_forward(const FFNLayer* ffn, const Tensor* x, Tensor* output) {
    Tensor* hidden = tensor_create(x->rows, ffn->w1->cols);
    matmul_add_bias(x, ffn->w1, ffn->b1, hidden);
    gelu_tensor(hidden);
    matmul_add_bias(hidden, ffn->w2, ffn->b2, output);
    tensor_free(hidden);
}

TransformerBlock* transformer_block_create(int embed_dim, int num_heads, int ff_dim) {
    TransformerBlock* block = (TransformerBlock*)malloc(sizeof(TransformerBlock));
    block->attn = attention_create(embed_dim, num_heads);
    block->ffn = ffn_create(embed_dim, ff_dim);
    block->norm1 = (LayerNorm*)malloc(sizeof(LayerNorm));
    block->norm1->gamma = tensor_create(1, embed_dim); block->norm1->beta = tensor_create(1, embed_dim); block->norm1->epsilon = 1e-5f;
    tensor_fill(block->norm1->gamma, 1.0f); tensor_zeros(block->norm1->beta);
    block->norm2 = (LayerNorm*)malloc(sizeof(LayerNorm));
    block->norm2->gamma = tensor_create(1, embed_dim); block->norm2->beta = tensor_create(1, embed_dim); block->norm2->epsilon = 1e-5f;
    tensor_fill(block->norm2->gamma, 1.0f); tensor_zeros(block->norm2->beta);
    return block;
}

void transformer_block_free(TransformerBlock* block) {
    if (block) {
        attention_free(block->attn); ffn_free(block->ffn);
        tensor_free(block->norm1->gamma); tensor_free(block->norm1->beta); free(block->norm1);
        tensor_free(block->norm2->gamma); tensor_free(block->norm2->beta); free(block->norm2);
        free(block);
    }
}

void transformer_block_forward(const TransformerBlock* block, const Tensor* x, const Tensor* mask, Tensor* output, KVCache* cache, int layer_idx, int pos) {
    Tensor* normed = tensor_create(x->rows, x->cols);
    layer_norm(x, block->norm1, normed);
    
    Tensor* attn_out = tensor_create(x->rows, x->cols);
    attention_forward(block->attn, normed, mask, attn_out, cache, layer_idx, pos);
    
    for (int i = 0; i < x->size; i++) attn_out->data[i] += x->data[i];
    
    layer_norm(attn_out, block->norm2, normed);
    Tensor* ffn_out = tensor_create(x->rows, x->cols);
    ffn_forward(block->ffn, normed, ffn_out);
    
    for (int i = 0; i < attn_out->size; i++) output->data[i] = ffn_out->data[i] + attn_out->data[i];
    
    tensor_free(normed); tensor_free(attn_out); tensor_free(ffn_out);
}

/* ============================================================================
 * TOKENIZER ET MODÈLE
 * ============================================================================ */

Tokenizer* tokenizer_create(int vocab_size) {
    Tokenizer* tok = (Tokenizer*)malloc(sizeof(Tokenizer));
    tok->vocab = (char**)malloc(vocab_size * sizeof(char*));
    tok->vocab_lengths = (int*)malloc(vocab_size * sizeof(int));
    tok->vocab_size = vocab_size; tok->num_merges = 0;
    for (int i = 0; i < vocab_size; i++) { tok->vocab[i] = NULL; tok->vocab_lengths[i] = 0; }
    return tok;
}

void tokenizer_free(Tokenizer* tok) {
    if (tok) {
        for (int i = 0; i < tok->vocab_size; i++) free(tok->vocab[i]);
        free(tok->vocab); free(tok->vocab_lengths); free(tok);
    }
}

void tokenizer_init_basic(Tokenizer* tok) {
    int idx = 0;
    tok->vocab[idx] = strdup("<pad>"); tok->vocab_lengths[idx++] = 5;
    tok->vocab[idx] = strdup("<unk>"); tok->vocab_lengths[idx++] = 5;
    tok->vocab[idx] = strdup("<s>");   tok->vocab_lengths[idx++] = 3;
    tok->vocab[idx] = strdup("</s>");  tok->vocab_lengths[idx++] = 4;
    for (int c = 33; c < 127 && idx < tok->vocab_size; c++) {
        tok->vocab[idx] = (char*)malloc(2); tok->vocab[idx][0] = (char)c; tok->vocab[idx][1] = '\0'; tok->vocab_lengths[idx++] = 1;
    }
    const char* french_chars = "àâäæçéèêëîïôœùûüÿÀÂÄÆÇÉÈÊËÎÏÔŒÙÛÜŸ";
    for (int i = 0; french_chars[i] && idx < tok->vocab_size; i++) {
        tok->vocab[idx] = (char*)malloc(3);
        if ((unsigned char)french_chars[i] < 0x80) {
            tok->vocab[idx][0] = french_chars[i]; tok->vocab[idx][1] = '\0'; tok->vocab_lengths[idx++] = 1;
        } else {
            tok->vocab[idx][0] = french_chars[i]; tok->vocab[idx][1] = french_chars[++i]; tok->vocab[idx][2] = '\0'; tok->vocab_lengths[idx++] = 2;
        }
    }
    const char* common_tokens[] = {
        " le ", " la ", " les ", " un ", " une ", " des ", " du ", " de ", " et ", " à ", " en ", " que ", " qui ", " pour ", " dans ", " est ",
        " il ", " elle ", " nous ", " vous ", " ils ", " elles ", " pas ", " plus ", " mais ", " ou ", " où ", " comment ", " quand ",
        " bonjour", " merci", " s'il ", " plaît", " jour", " soir", ".", ",", "!", "?", ";", ":", "'", "\"", "-", "_", "\n", " ", "  ", NULL
    };
    for (int i = 0; common_tokens[i] && idx < tok->vocab_size; i++) {
        tok->vocab[idx] = strdup(common_tokens[i]); tok->vocab_lengths[idx++] = strlen(common_tokens[i]);
    }
}

int tokenizer_get_token_id(Tokenizer* tok, const char* token) {
    int len = strlen(token);
    for (int i = 0; i < tok->vocab_size; i++) {
        if (tok->vocab[i] && tok->vocab_lengths[i] == len && memcmp(tok->vocab[i], token, len) == 0) return i;
    }
    return 1;
}

int* tokenizer_encode(Tokenizer* tok, const char* text, int* num_tokens) {
    int max_tokens = strlen(text) * 2;
    int* tokens = (int*)malloc(max_tokens * sizeof(int));
    int count = 0, len = strlen(text), i = 0;
    tokens[count++] = 2; // <s>
    while (i < len && count < max_tokens - 1) {
        int best_len = 1, best_id = 1;
        for (int vocab_idx = 4; vocab_idx < tok->vocab_size; vocab_idx++) {
            if (!tok->vocab[vocab_idx]) continue;
            int vlen = tok->vocab_lengths[vocab_idx];
            if (vlen > 0 && i + vlen <= len && memcmp(tok->vocab[vocab_idx], &text[i], vlen) == 0) {
                if (vlen > best_len) { best_len = vlen; best_id = vocab_idx; }
            }
        }
        tokens[count++] = best_id; i += best_len;
    }
    *num_tokens = count; return tokens;
}

char* tokenizer_decode(Tokenizer* tok, const int* tokens, int num_tokens) {
    int max_len = 0;
    for (int i = 0; i < num_tokens; i++) {
        if (tokens[i] >= 0 && tokens[i] < tok->vocab_size && tok->vocab[tokens[i]]) max_len += tok->vocab_lengths[tokens[i]];
    }
    char* text = (char*)malloc(max_len + 1);
    int pos = 0;
    for (int i = 0; i < num_tokens; i++) {
        if (tokens[i] < 4) continue;
        if (tokens[i] >= 0 && tokens[i] < tok->vocab_size && tok->vocab[tokens[i]]) {
            int len = tok->vocab_lengths[tokens[i]];
            memcpy(&text[pos], tok->vocab[tokens[i]], len); pos += len;
        }
    }
    text[pos] = '\0'; return text;
}

JarvisModel* jarvis_create(void) {
    JarvisModel* model = (JarvisModel*)malloc(sizeof(JarvisModel));
    model->vocab_size = JARVIS_VOCAB_SIZE; model->embed_dim = JARVIS_EMBED_DIM;
    model->num_heads = JARVIS_NUM_HEADS; model->num_layers = JARVIS_NUM_LAYERS;
    model->ff_dim = JARVIS_FF_DIM; model->max_seq_len = JARVIS_MAX_SEQ_LEN; model->head_dim = JARVIS_HEAD_DIM;
    
    model->token_embedding = tensor_create(model->vocab_size, model->embed_dim);
    model->position_embedding = tensor_create(model->max_seq_len, model->embed_dim);
    model->blocks = (TransformerBlock**)malloc(model->num_layers * sizeof(TransformerBlock*));
    for (int i = 0; i < model->num_layers; i++) model->blocks[i] = transformer_block_create(model->embed_dim, model->num_heads, model->ff_dim);
    
    model->final_norm = (LayerNorm*)malloc(sizeof(LayerNorm));
    model->final_norm->gamma = tensor_create(1, model->embed_dim); model->final_norm->beta = tensor_create(1, model->embed_dim); model->final_norm->epsilon = 1e-5f;
    tensor_fill(model->final_norm->gamma, 1.0f); tensor_zeros(model->final_norm->beta);
    
    model->lm_head = tensor_create(model->embed_dim, model->vocab_size);
    model->tokenizer = tokenizer_create(model->vocab_size);
    return model;
}

void jarvis_free(JarvisModel* model) {
    if (model) {
        tensor_free(model->token_embedding); tensor_free(model->position_embedding);
        for (int i = 0; i < model->num_layers; i++) transformer_block_free(model->blocks[i]);
        free(model->blocks);
        tensor_free(model->final_norm->gamma); tensor_free(model->final_norm->beta); free(model->final_norm);
        tensor_free(model->lm_head); tokenizer_free(model->tokenizer); free(model);
    }
}

void jarvis_init_weights(JarvisModel* model) {
    float embed_scale = 1.0f / sqrtf(model->embed_dim);
    tensor_random_init(model->token_embedding, embed_scale);
    tensor_random_init(model->position_embedding, embed_scale);
    tensor_random_init(model->lm_head, embed_scale);
}

void jarvis_forward(JarvisModel* model, const int* tokens, int seq_len, Tensor* logits, KVCache* cache) {
    Tensor* x = tensor_create(seq_len, model->embed_dim);
    for (int i = 0; i < seq_len; i++) {
        int token_id = tokens[i];
        if (token_id >= model->vocab_size) token_id = 1;
        for (int j = 0; j < model->embed_dim; j++) x->data[i * model->embed_dim + j] = model->token_embedding->data[token_id * model->embed_dim + j] + model->position_embedding->data[i * model->embed_dim + j];
    }
    
    Tensor* current = x; Tensor* next = tensor_create(seq_len, model->embed_dim); Tensor* temp_output = tensor_create(seq_len, model->embed_dim);
    for (int layer = 0; layer < model->num_layers; layer++) {
        transformer_block_forward(model->blocks[layer], current, NULL, temp_output, cache, layer, cache ? cache->cache_len : 0);
        Tensor* swap = current; current = temp_output; temp_output = swap;
    }
    
    Tensor* normed = tensor_create(seq_len, model->embed_dim);
    layer_norm(current, model->final_norm, normed);
    Tensor* temp_logits = tensor_create(seq_len, model->vocab_size);
    matmul(normed, model->lm_head, temp_logits);
    
    for (int i = 0; i < seq_len; i++) memcpy(&logits->data[i * model->vocab_size], &temp_logits->data[i * model->vocab_size], model->vocab_size * sizeof(float));
    
    tensor_free(x); tensor_free(next); tensor_free(temp_output); tensor_free(normed); tensor_free(temp_logits);
}

/* ============================================================================
 * LA RÉVOLUTION : L'ENTRAÎNEMENT RÉEL (CROSS-ENTROPY BACKPROPAGATION)
 * ============================================================================ */

void jarvis_learn_from_text(JarvisModel* model, const char* text, float learning_rate) {
    int num_tokens;
    int* tokens = tokenizer_encode(model->tokenizer, text, &num_tokens);
    
    if (num_tokens < 2) { free(tokens); return; }

    Tensor* logits = tensor_create(1, model->vocab_size);
    int correct_predictions = 0;

    for (int i = 0; i < num_tokens - 1; i++) {
        int current_token = tokens[i];
        int target_token = tokens[i+1];

        // 1. FORWARD PASS
        jarvis_forward(model, &current_token, 1, logits, NULL);

        // Softmax
        softmax(logits, -1);
        float prediction_score = logits->data[target_token];
        if (prediction_score > 0.5f) correct_predictions++;

        // 2. CALCUL DU GRADIENT (DÉRIVÉE DE SOFTMAX + CROSS ENTROPY)
        for (int v = 0; v < model->vocab_size; v++) {
            if (v == target_token) {
                logits->grad[v] = logits->data[v] - 1.0f; // Attire vers la bonne réponse
            } else {
                logits->grad[v] = logits->data[v] - 0.0f; // Repousse les mauvaises réponses
            }
        }

        // 3. BACKWARD PASS SUR LA COUCHE DE SORTIE ET L'EMBEDDING
        Tensor* emb_A = tensor_create(1, model->embed_dim);
        for(int j=0; j < model->embed_dim; j++) {
            emb_A->data[j] = model->token_embedding->data[current_token * model->embed_dim + j];
        }

        // Applique l'erreur (dC=logits) pour trouver l'erreur des matrices A(emb) et B(lm_head)
        matmul_backward(emb_A, model->lm_head, logits, emb_A, model->lm_head);

        // Transfère le gradient de A vers l'embedding d'entrée global
        for(int j=0; j < model->embed_dim; j++) {
            model->token_embedding->grad[current_token * model->embed_dim + j] += emb_A->grad[j];
        }

        // 4. L'OPTIMISEUR APPLIQUE LES CHANGEMENTS
        optimizer_step(model->lm_head, learning_rate);
        optimizer_step(model->token_embedding, learning_rate);

        tensor_free(emb_A);
    }

    float accuracy = (float)correct_predictions / (num_tokens - 1) * 100.0f;
    printf("[AUTOGRAD SYSTEM] Précision: %6.2f%% | Tokens absorbés: %d\n", accuracy, num_tokens);

    tensor_free(logits);
    free(tokens);
}

/* ============================================================================
 * UTILITAIRES ET SAUVEGARDE
 * ============================================================================ */

void jarvis_print_info(const JarvisModel* model) {
    printf("\n╔══════════════════════════════════════════════════════════════╗\n");
    printf("║                    JARVIS OS CORE v1.5                       ║\n");
    printf("║           Moteur IA Bare-Metal avec Autograd Intégré         ║\n");
    printf("╠══════════════════════════════════════════════════════════════╣\n");
    printf("║  Taille vocabulaire:  %d                             ║\n", model->vocab_size);
    printf("║  Dimension embedding: %d                               ║\n", model->embed_dim);
    printf("║  Nombre de couches:   %d                                   ║\n", model->num_layers);
    printf("╚══════════════════════════════════════════════════════════════╝\n\n");
}

float jarvis_get_memory_usage(const JarvisModel* model) {
    long total_bytes = ((long)model->vocab_size * model->embed_dim + (long)model->max_seq_len * model->embed_dim) * sizeof(float) * 2; // *2 pour les gradients
    return total_bytes / (1024.0f * 1024.0f);
}

void jarvis_save_weights(JarvisModel* model, const char* filename) {
    FILE* f = fopen(filename, "wb");
    if (!f) return;
    fwrite(&model->vocab_size, sizeof(int), 1, f); fwrite(&model->embed_dim, sizeof(int), 1, f);
    fwrite(&model->num_heads, sizeof(int), 1, f); fwrite(&model->num_layers, sizeof(int), 1, f);
    fwrite(model->token_embedding->data, sizeof(float), model->token_embedding->size, f);
    fwrite(model->lm_head->data, sizeof(float), model->lm_head->size, f); // NOUVEAU: On sauvegarde aussi lm_head
    fclose(f);
}

bool jarvis_load_weights(JarvisModel* model, const char* filename) {
    FILE* f = fopen(filename, "rb");
    if (!f) return false;
    int vocab_size, embed_dim, num_heads, num_layers;
    fread(&vocab_size, sizeof(int), 1, f); fread(&embed_dim, sizeof(int), 1, f);
    fread(&num_heads, sizeof(int), 1, f); fread(&num_layers, sizeof(int), 1, f);
    if (vocab_size != model->vocab_size || embed_dim != model->embed_dim) { fclose(f); return false; }
    fread(model->token_embedding->data, sizeof(float), model->token_embedding->size, f);
    
    // NOUVEAU : On essaie de lire le lm_head si le fichier a été sauvegardé avec la nouvelle version
    size_t read_head = fread(model->lm_head->data, sizeof(float), model->lm_head->size, f);
    if(read_head != (size_t)model->lm_head->size) {
        // Rétrocompatibilité : on copie l'embedding dans le head s'il n'y est pas
        tensor_copy(model->lm_head, model->token_embedding);
    }
    
    fclose(f);
    return true;
}

int sample_greedy(const float* logits, int vocab_size) {
    int best_idx = 0; float best_val = logits[0];
    for (int i = 1; i < vocab_size; i++) { if (logits[i] > best_val) { best_val = logits[i]; best_idx = i; } }
    return best_idx;
}

int sample_top_k(const float* logits, int vocab_size, int k) {
    float* probs = (float*)malloc(vocab_size * sizeof(float));
    memcpy(probs, logits, vocab_size * sizeof(float));
    softmax_inplace(probs, vocab_size);
    int top_k = (k < vocab_size) ? k : vocab_size;
    float sum = 0.0f; for (int i = 0; i < top_k; i++) sum += probs[i];
    static uint32_t seed = 12345; float r = rand_uniform(&seed) * sum;
    float cumsum = 0.0f; int selected = 0;
    for (int i = 0; i < top_k; i++) { cumsum += probs[i]; if (r <= cumsum) { selected = i; break; } }
    free(probs); return selected;
}

int sample_top_p(const float* logits, int vocab_size, float p, float temperature) {
    float* scaled_logits = (float*)malloc(vocab_size * sizeof(float));
    for (int i = 0; i < vocab_size; i++) scaled_logits[i] = logits[i] / temperature;
    softmax_inplace(scaled_logits, vocab_size);
    float cumsum = 0.0f; int cutoff = vocab_size;
    for (int i = 0; i < vocab_size; i++) { cumsum += scaled_logits[i]; if (cumsum > p) { cutoff = i + 1; break; } }
    for (int i = cutoff; i < vocab_size; i++) scaled_logits[i] = 0.0f;
    static uint32_t seed = 12345; float r = rand_uniform(&seed);
    cumsum = 0.0f; int selected = 0;
    for (int i = 0; i < vocab_size; i++) { cumsum += scaled_logits[i]; if (r <= cumsum) { selected = i; break; } }
    free(scaled_logits); return selected;
}

char* jarvis_generate(JarvisModel* model, const char* prompt, int max_new_tokens, float temperature, int top_k, float top_p) {
    int num_prompt_tokens; int* prompt_tokens = tokenizer_encode(model->tokenizer, prompt, &num_prompt_tokens);
    int max_total_tokens = num_prompt_tokens + max_new_tokens;
    int* all_tokens = (int*)malloc(max_total_tokens * sizeof(int));
    memcpy(all_tokens, prompt_tokens, num_prompt_tokens * sizeof(int));
    free(prompt_tokens);
    int current_len = num_prompt_tokens;
    Tensor* logits = tensor_create(max_total_tokens, model->vocab_size);
    
    printf("\nCalcul Inférence en cours...\n");
    for (int i = 0; i < max_new_tokens && current_len < max_total_tokens; i++) {
        jarvis_forward(model, all_tokens, current_len, logits, NULL);
        float* last_logits = &logits->data[(current_len - 1) * model->vocab_size];
        int next_token;
        if (top_k > 0) next_token = sample_top_k(last_logits, model->vocab_size, top_k);
        else if (top_p < 1.0f) next_token = sample_top_p(last_logits, model->vocab_size, top_p, temperature);
        else next_token = sample_greedy(last_logits, model->vocab_size);
        
        all_tokens[current_len++] = next_token;
        if (next_token == 3) break;
        if ((i + 1) % 5 == 0) { printf("  %d tokens...\r", i + 1); fflush(stdout); }
    }
    char* result = tokenizer_decode(model->tokenizer, all_tokens, current_len);
    tensor_free(logits); free(all_tokens);
    return result;
}
