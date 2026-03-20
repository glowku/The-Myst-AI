/**
 * JARVIS : THE MYST - APEX OVERLORD CORE (V10)
 * Architecture : Bare-Metal C / Neural Bridge Python / WSL Execution
 */

#include "jarvis.h"
#include "myst_core.h"
#include <signal.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <time.h>
#include <ctype.h>

static volatile int running = 1;

#pragma pack(push, 1)
typedef struct {
    char magic[4];
    float entropy;
    float coherence;
    float latency;
    float tps;       
    int p_tok;       
    int c_tok;       
    int t_len; 
    int c_len; 
    int a_len; 
} CognitiveHeader;
#pragma pack(pop)

void signal_handler(int sig) {
    (void)sig; running = 0;
    printf("\n\n\033[1;31m[KERNEL FATAL] SIGNAL INTERCEPTÉ. DUMP DE L'ARENA L3. EXTINCTION.\033[0m\n");
}

void print_timestamp() {
    struct timeval tv; gettimeofday(&tv, NULL);
    struct tm *tm_info = localtime(&tv.tv_sec);
    printf("\033[38;5;239m[%02d:%02d:%02d.%03d]\033[0m ", 
           tm_info->tm_hour, tm_info->tm_min, tm_info->tm_sec, (int)(tv.tv_usec/1000));
}

void stream_text(const char* text, const char* color, int speed_us) {
    printf("%s", color);
    for (int i = 0; text[i] != '\0'; i++) {
        putchar(text[i]); 
        if (text[i] == '\n') usleep(speed_us * 10); // Pause plus longue aux sauts de ligne
        else usleep(speed_us); 
        fflush(stdout); 
    }
    printf("\033[0m\n");
}

void render_progress_bar(const char* label, const char* color, int ms_delay) {
    printf("\033[38;5;250m%s \033[0m", label);
    printf("%s[", color);
    for (int i = 1; i <= 40; i++) {
        printf("█"); fflush(stdout); usleep(ms_delay);
    }
    printf("] 100%%\033[0m\n");
}

void hex_dump_memory(const char* data, int length) {
    print_timestamp(); printf("\033[1;36m[MEMORY HEX DUMP] Adresse de base : %p\033[0m\n", (void*)data);
    int dump_len = (length > 160) ? 160 : length; // 10 lignes max pour rester clean
    for (int i = 0; i < dump_len; i += 16) {
        printf("\033[38;5;240m0x%08X  \033[0m", i);
        for (int j = 0; j < 16; j++) {
            if (i + j < dump_len) printf("%02X ", (unsigned char)data[i+j]);
            else printf("   ");
        }
        printf(" |");
        for (int j = 0; j < 16; j++) {
            if (i + j < dump_len) {
                unsigned char c = data[i+j];
                printf("%c", isprint(c) ? c : '.');
            }
        }
        printf("|\n");
    }
    if (length > 160) printf("\033[38;5;240m... (%d octets tronqués)\033[0m\n", length - 160);
}

void process_cognitive_matrix(MystCore* m_core) {
    FILE* f = fopen("synapse_matrix.bin", "rb");
    if (!f) return;

    CognitiveHeader h;
    if (fread(&h, sizeof(CognitiveHeader), 1, f) != 1 || strncmp(h.magic, "MYST", 4) != 0) {
        printf("\033[1;31m[KERNEL ERROR] Matrice corrompue ou signature invalide.\033[0m\n");
        fclose(f); return;
    }

    char* thought = (h.t_len > 0) ? (char*)calloc(1, h.t_len + 1) : NULL;
    char* cmd     = (h.c_len > 0) ? (char*)calloc(1, h.c_len + 1) : NULL;
    char* answer  = (h.a_len > 0) ? (char*)calloc(1, h.a_len + 1) : NULL;

    if (thought) fread(thought, 1, h.t_len, f);
    if (cmd)     fread(cmd, 1, h.c_len, f);
    if (answer)  fread(answer, 1, h.a_len, f);
    fclose(f);

    printf("\n");
    printf("\033[38;5;51m"); 
    printf("╔══════════════════════════════════════════════════════════════════╗\n");
    printf("║ TELEMETRIE DU CORTEX & DIAGNOSTIC MATRICIEL                      ║\n");
    printf("╠══════════════════════════════════════════════════════════════════╣\n");
    printf("║ Vitesse d'Inference   : %-6.2f Tokens/sec                        ║\n", h.tps);
    printf("║ Latence Reseau        : %-6.3f Secondes                          ║\n", h.latency);
    printf("║ Charge Cognitive      : %d IN / %d OUT (Total: %d)           ║\n", h.p_tok, h.c_tok, h.p_tok + h.c_tok);
    printf("║ Allocation Memoire    : %-6.2f KB VRAM/L3                        ║\n", (float)(h.t_len + h.c_len + h.a_len) / 1024.0f);
    printf("║ Coherence Structurale : %-6.2f %%                                ║\n", h.coherence * 100.0f);
    printf("╚══════════════════════════════════════════════════════════════════╝\n\033[0m\n");

    print_timestamp(); printf("\033[1;35m[POLYMORPHISME SYNAPTIQUE]\033[0m Alignement des poids en cours...\n");
    render_progress_bar("Shift Tensoriel", "\033[38;5;129m", 15000);
    
    print_timestamp(); printf("\033[1;30m[DECRYPTAGE DE LA PENSEE PROFONDE]\033[0m\n");
    if (thought) {
        hex_dump_memory(thought, h.t_len);
        stream_text(thought, "\033[38;5;246m", 800);
    }
    printf("\n");

    if (cmd && strlen(cmd) > 2) {
        print_timestamp(); printf("\033[1;31m[EXECUTION BARE-METAL - DIRECT ROOT ACCESS]\033[0m\n");
        
        printf("\033[38;5;240m┌─────────────────────────[ SCRIPT INJECTE ]─────────────────────────┐\033[0m\n");
        printf("\033[38;5;214m%s\033[0m\n", cmd);
        printf("\033[38;5;240m└────────────────────────────────────────────────────────────────────┘\033[0m\n");
        
        render_progress_bar("Compilation Binaire et Injection OS", "\033[1;31m", 25000);

        FILE* script = fopen("/tmp/myst_overlord.sh", "w");
        if(script) {
            // "set -e" enlevé pour éviter de faire planter le script si une commande wsl/windows met du temps
            fprintf(script, "#!/bin/bash\n%s\n", cmd); 
            fclose(script);
            
            system("chmod +x /tmp/myst_overlord.sh");
            int sys_ret = system("/tmp/myst_overlord.sh"); 
            
            print_timestamp(); 
            if (sys_ret == 0) {
                printf("\033[1;32m[SYS] Exit code 0. Action système déployée.\033[0m\n\n");
            } else {
                printf("\033[1;33m[SYS] Exit code %d. Exécution partiellement complétée.\033[0m\n\n", sys_ret);
            }
            remove("/tmp/myst_overlord.sh"); 
        }
    }

    print_timestamp(); printf("\033[1;37m[JARVIS : THE MYST CORE]\033[0m\n");
    if (answer) stream_text(answer, "\033[1;37m", 1500); // Vitesse optimisée pour la lecture
    printf("\n");

    if (thought) free(thought);
    if (cmd)     free(cmd);
    if (answer)  free(answer);
    remove("synapse_matrix.bin");
}

int main() {
    signal(SIGINT, signal_handler);
    printf("\033[2J\033[H");
    printf("\033[1;36m");
    printf("   ██╗ █████╗ ██████╗ ██╗   ██╗██╗███████╗ \n");
    printf("   ██║██╔══██╗██╔══██╗██║   ██║██║██╔════╝ \n");
    printf("   ██║███████║██████╔╝██║   ██║██║███████╗ \n");
    printf("   ██║██╔══██║██╔══██╗╚██╗ ██╔╝██║╚════██║ \n");
    printf("   ██║██║  ██║██║  ██║ ╚████╔╝ ██║███████║ \n");
    printf("   ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝  ╚═══╝  ╚═╝╚══════╝ \n");
    printf("   ████████╗██╗  ██╗███████╗    ███╗   ███╗██╗   ██╗███████╗████████╗\n");
    printf("   ╚══██╔══╝██║  ██║██╔════╝    ████╗ ████║╚██╗ ██╔╝██╔════╝╚══██╔══╝\n");
    printf("      ██║   ███████║█████╗      ██╔████╔██║ ╚████╔╝ ███████╗   ██║   \n");
    printf("      ██║   ██╔══██║██╔══╝      ██║╚██╔╝██║  ╚██╔╝  ╚════██║   ██║   \n");
    printf("      ██║   ██║  ██║███████╗    ██║ ╚═╝ ██║   ██║   ███████║   ██║   \n");
    printf("      ╚═╝   ╚═╝  ╚═╝╚══════╝    ╚═╝     ╚═╝   ╚═╝   ╚══════╝   ╚═╝   \n");
    printf("\033[0m");
    printf("\033[38;5;240m   :: V10 APEX CORE :: ROOT ACCESS GRANTED :: CONTEXT MEMORY ONLINE ::\033[0m\n\n");

    MystCore* m_core = myst_boot_sequence();
    
    char input[8192], command_bridge[10000];
    
    while (running) {
        print_timestamp();
        printf("\033[1;31mOVERLORD\033[0m:\033[1;36m~#\033[0m ");
        fflush(stdout);
        
        if (!fgets(input, sizeof(input), stdin)) break;
        input[strcspn(input, "\n")] = '\0';
        
        if (input[0] == '/') { 
            if (strcmp(input, "/q") == 0 || strcmp(input, "/quit") == 0) break; 
            if (strcmp(input, "/clear") == 0) { system("clear"); continue; }
            if (strcmp(input, "/memory") == 0) { system("cat /tmp/myst_memory.json"); printf("\n"); continue; }
            continue; 
        }
        
        if (strlen(input) == 0) continue;

        for(int i=0; input[i]; i++) { if(input[i] == '"') input[i] = '\''; }

        snprintf(command_bridge, sizeof(command_bridge), "python3 neural_bridge.py \"%s\"", input);
        
        if (system(command_bridge) == 0) {
            process_cognitive_matrix(m_core);
        } else {
            printf("\033[1;31m[KERNEL ERROR] Le pont neural Python a craché.\033[0m\n");
        }
    }
    
    myst_shutdown(m_core);
    return 0;
}
