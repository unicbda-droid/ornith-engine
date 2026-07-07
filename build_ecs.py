"""Einmal-Aufgabe: Fehlende ECS-Dateien für die Engine schreiben."""
import ollama, subprocess, json, os

MODEL = "ornith:9b"
TOOLS = [
    {"type":"function","function":{"name":"read_file","description":"Liest Datei","parameters":{"type":"object","properties":{"path":{"type":"string"}},"required":["path"]}}},
    {"type":"function","function":{"name":"write_file","description":"Schreibt Datei","parameters":{"type":"object","properties":{"path":{"type":"string"},"content":{"type":"string"}},"required":["path","content"]}}},
    {"type":"function","function":{"name":"run_command","description":"Führt Befehl aus","parameters":{"type":"object","properties":{"command":{"type":"string"},"timeout":{"type":"number"}},"required":["command"]}}},
]

SYSTEM = """Du bist Ornith Coder. Schreibe C++/OpenGL-Code.
KEINE Erklärungen, nur Code schreiben.
Lese zuerst die existierende Entity.h, dann schreibe die fehlenden Dateien.

Projekt: C:\\Users\\ionco\\engine\\
Entity.h ist in C:\\Users\\ionco\\engine\\include\\engine\\Entity.h
Schreibe:
1. C:\\Users\\ionco\\engine\\include\\engine\\Component.h - Basisklasse Component
2. C:\\Users\\ionco\\engine\\include\\engine\\System.h - Basisklasse System
3. C:\\Users\\ionco\\engine\\include\\engine\\ECS.h - ECS-Koordinator (EntityManager, SystemManager)
4. C:\\Users\\ionco\\engine\\src\\ECS.cpp - Implementation

Binde es in C:\\Users\\ionco\\engine\\src\\CMakeLists.txt ein.
Lese die existierenden Dateien, orientiere dich am Stil."""

msg = [{"role":"system","content": SYSTEM}]

def handle(tc):
    fn = tc["function"]["name"]
    args = tc["function"].get("arguments","{}")
    if isinstance(args, str): args = json.loads(args)
    try:
        if fn == "read_file":
            with open(args["path"],"r",encoding="utf-8") as f: return f.read()[:5000]
        elif fn == "write_file":
            with open(args["path"],"w",encoding="utf-8") as f: f.write(args["content"])
            return f"OK: {args['path']}"
        elif fn == "run_command":
            r = subprocess.run(args["command"],shell=True,capture_output=True,text=True,timeout=int(args.get("timeout",60)))
            return (r.stdout+"\n"+r.stderr)[:3000]
    except Exception as e: return f"Fehler: {e}"
    return ""

print("Ornith: ECS bauen...\n")
msg.append({"role":"user","content":"Lies Entity.h, dann schreibe Component.h, System.h, ECS.h, ECS.cpp und update CMakeLists.txt."})

for turn in range(20):
    resp = ollama.chat(model=MODEL, messages=msg, tools=TOOLS)
    m = resp["message"]
    msg.append(m)
    if m.get("content"): print(m["content"][:500])
    if not m.get("tool_calls"): break
    for tc in m["tool_calls"]:
        out = handle(tc)
        print(f"  -> {tc['function']['name']}: {out[:200]}")
        msg.append({"role":"tool","content":out,"name":tc['function']['name']})

print("\n--- Fertig ---")
