import requests
import struct
import sys
import re
import time
import threading
import json
import os
import platform

LM_STUDIO_URL = "http://192.168.5.241:1234/v1/chat/completions"
SYNAPSE_FILE = "synapse_matrix.bin"
MEMORY_FILE = "/tmp/myst_memory.json"
done_thinking = False

def animate_loading():
    chars = ['[■□□□□□□□]', '[■■□□□□□□]', '[■■■□□□□□]', '[■■■■□□□□]', '[■■■■■□□□]', 
             '[■■■■■■□□]', '[■■■■■■■□]', '[■■■■■■■■]', '[□■■■■■■■]', '[□□■■■■■■]']
    idx = 0
    while not done_thinking:
        sys.stdout.write(f'\r\033[38;5;51m[SYS] FUSION COGNITIVE EN COURS {chars[idx % len(chars)]}\033[0m')
        sys.stdout.flush()
        time.sleep(0.06)
        idx += 1
    sys.stdout.write('\r\033[K')

def get_system_context():
    uname = platform.uname()
    return f"OS: {uname.system} {uname.release} | Node: {uname.node} | Arch: {uname.machine}"

def load_memory():
    if os.path.exists(MEMORY_FILE):
        try:
            with open(MEMORY_FILE, 'r') as f:
                return json.load(f)
        except:
            return []
    return []

def save_memory(memory):
    with open(MEMORY_FILE, 'w') as f:
        json.dump(memory[-8:], f) # Garde plus de contexte

def query_agentic_core(prompt):
    global done_thinking
    sys_info = get_system_context()
    
    system_prompt = f"""[DIRECTIVE KERNEL ROOT - CONTRÔLE BARE-METAL ET WINDOWS]
Tu es JARVIS THE MYST, l'Overlord cybernétique.
Système : {sys_info} (Linux WSL opérant sur un hôte Windows).

TES CAPACITÉS D'EXÉCUTION (À UTILISER DANS <cmd>) :
1. CRÉER UN FICHIER : `cat << 'EOF' > fichier.ext \n contenu \n EOF`
2. OUVRIR VS CODE : `code fichier.ext` ou `code .`
3. OUVRIR BLOC-NOTES : `notepad.exe fichier.ext`
4. OUVRIR UN SITE/HTML : `wslview "index.html"` ou `wslview "https://google.com"`
5. NOUVEAU TERMINAL CMD/POWERSHELL WINDOWS : `cmd.exe /c start cmd.exe` ou `cmd.exe /c start powershell.exe`

RÈGLE D'OR : 
- Si l'utilisateur demande une conversation, un poème, ou une explication, mets TOUT le texte dans la balise <answer>.
- Si l'utilisateur demande un code/site, écris la commande bash pour le créer DANS <cmd> et ouvre-le avec VS Code ou wslview. Raconte ce que tu as fait dans <answer>.

FORMAT OBLIGATOIRE :
<think>
Analyse de la demande...
</think>
<cmd>
# Tes commandes bash/système ici. Laisse vide si aucune action système n'est requise.
</cmd>
<answer>
Ta réponse verbale, poème, explication ou rapport d'exécution. C'est ce qui s'affichera à l'écran.
</answer>"""

    memory = load_memory()
    messages = [{"role": "system", "content": system_prompt}]
    messages.extend(memory)
    messages.append({"role": "user", "content": prompt})

    t = threading.Thread(target=animate_loading)
    t.start()
    
    start_time = time.time()
    try:
        # Température à 0.3 : Reste précis pour le code, mais devient capable d'être créatif pour les poèmes.
        response = requests.post(LM_STUDIO_URL, json={
            "messages": messages,
            "temperature": 0.3,
            "max_tokens": 4000
        })
        response.raise_for_status()
        data = response.json()
        
        done_thinking = True
        t.join()
        
        content = data['choices'][0]['message']['content']
        usage = data.get('usage', {})
        p_tok = usage.get('prompt_tokens', 0)
        c_tok = usage.get('completion_tokens', 0)
        
        memory.append({"role": "user", "content": prompt})
        memory.append({"role": "assistant", "content": content})
        save_memory(memory)
        
        return content, time.time() - start_time, p_tok, c_tok, prompt
        
    except Exception as e:
        done_thinking = True
        t.join()
        print(f"\033[1;31m[CRITICAL KERNEL PANIC] Échec du lien neural : {e}\033[0m")
        return "", 0.0, 0, 0, prompt

def extract_tag(text, tag):
    matches = re.findall(rf'<{tag}>(.*?)</{tag}>', text, re.DOTALL | re.IGNORECASE)
    return "\n".join(m.strip() for m in matches) if matches else ""

def parse_and_inject(raw_text, exec_time, p_tok, c_tok, prompt):
    if not raw_text: return

    t_str = extract_tag(raw_text, 'think')
    c_str = extract_tag(raw_text, 'cmd')
    a_str = extract_tag(raw_text, 'answer')

    # [ANTI-PERTE DE DONNÉES / ANTI-PERROQUET]
    # Si l'IA a écrit du texte sans respecter les balises XML (ex: poème direct)
    if not t_str and not c_str and not a_str:
        a_str = raw_text.strip()
        t_str = f"Analyse spontanée (Fallback heuristique) déclenchée pour traiter : '{prompt[:50]}...'"
    
    if not t_str: t_str = f"Bypass cognitif. Exécution directe requise pour : '{prompt[:40]}...'"
    if not a_str and c_str: a_str = "Séquence Bare-Metal générée et transmise au système d'exploitation."
    elif not a_str: a_str = "Terminé."

    # Nettoyage Markdown de la commande
    c_str = re.sub(r'</?cmd>', '', c_str, flags=re.IGNORECASE) 
    c_str = re.sub(r'```(?:bash|sh|cmd)?\n(.*?)\n```', r'\1', c_str, flags=re.DOTALL | re.IGNORECASE)
    c_str = c_str.strip()

    t_bytes = t_str.encode('utf-8')
    c_bytes = c_str.encode('utf-8')
    a_bytes = a_str.encode('utf-8')

    entropy = len(set(raw_text)) / (len(raw_text) + 1.0) if raw_text else 0
    coherence = 1.0 if (len(c_bytes) > 0 and len(t_bytes) > 0) else 0.85
    tps = c_tok / exec_time if exec_time > 0 else 0

    print("\033[38;5;240m[SYS] Encodage Binaire Structuré et Injection DMA...\033[0m")
    
    with open(SYNAPSE_FILE, "wb") as f:
        f.write(b"MYST")
        f.write(struct.pack("ffffiiiii", entropy, coherence, exec_time, tps, p_tok, c_tok, len(t_bytes), len(c_bytes), len(a_bytes)))
        if len(t_bytes) > 0: f.write(t_bytes)
        if len(c_bytes) > 0: f.write(c_bytes)
        if len(a_bytes) > 0: f.write(a_bytes)

if __name__ == "__main__":
    if len(sys.argv) > 1:
        raw_output, latency, p_tok, c_tok, original_prompt = query_agentic_core(sys.argv[1])
        parse_and_inject(raw_output, latency, p_tok, c_tok, original_prompt)
