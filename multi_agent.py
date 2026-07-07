import ollama
import subprocess
import json
import os
import sys
import threading
import time

MODEL = "ornith:9b"
TOOL_TIMEOUT = 60

TOOLS = [
    {
        "type": "function",
        "function": {
            "name": "run_command",
            "description": "Fuehrt einen Windows-Befehl aus (CMD, PowerShell, Compiler, CMake, etc.)",
            "parameters": {
                "type": "object",
                "properties": {
                    "command": {"type": "string", "description": "Der auszufuehrende Befehl"},
                    "timeout": {"type": "number", "description": "Timeout in Sekunden (default 60)"}
                },
                "required": ["command"]
            }
        }
    },
    {
        "type": "function",
        "function": {
            "name": "read_file",
            "description": "Liest den Inhalt einer Datei",
            "parameters": {
                "type": "object",
                "properties": {
                    "path": {"type": "string", "description": "Absoluter Pfad zur Datei"}
                },
                "required": ["path"]
            }
        }
    },
    {
        "type": "function",
        "function": {
            "name": "write_file",
            "description": "Schreibt Inhalt in eine Datei (ueberschreibt existierende)",
            "parameters": {
                "type": "object",
                "properties": {
                    "path": {"type": "string", "description": "Absoluter Pfad zur Datei"},
                    "content": {"type": "string", "description": "Der zu schreibende Inhalt"}
                },
                "required": ["path", "content"]
            }
        }
    },
    {
        "type": "function",
        "function": {
            "name": "edit_file",
            "description": "Ersetzt Text in einer Datei (gezielte Aenderung)",
            "parameters": {
                "type": "object",
                "properties": {
                    "path": {"type": "string", "description": "Absoluter Pfad zur Datei"},
                    "old_string": {"type": "string", "description": "Zu ersetzender Text (muss eindeutig sein)"},
                    "new_string": {"type": "string", "description": "Neuer Text"}
                },
                "required": ["path", "old_string", "new_string"]
            }
        }
    },
    {
        "type": "function",
        "function": {
            "name": "list_directory",
            "description": "Listet Dateien und Ordner in einem Verzeichnis",
            "parameters": {
                "type": "object",
                "properties": {
                    "path": {"type": "string", "description": "Absoluter Pfad zum Verzeichnis"}
                },
                "required": ["path"]
            }
        }
    },
    {
        "type": "function",
        "function": {
            "name": "grep_search",
            "description": "Sucht nach Text in Dateien",
            "parameters": {
                "type": "object",
                "properties": {
                    "pattern": {"type": "string", "description": "Suchmuster"},
                    "path": {"type": "string", "description": "Startverzeichnis (optional)"},
                    "file_pattern": {"type": "string", "description": "Dateimuster, z.B. *.cpp (optional)"}
                },
                "required": ["pattern"]
            }
        }
    }
]


def exec_tool(fn, args):
    if isinstance(args, str):
        try: args = json.loads(args)
        except: args = {}
    try:
        if fn == "run_command":
            cmd = args["command"]
            timeout = int(args.get("timeout", TOOL_TIMEOUT))
            r = subprocess.run(cmd, shell=True, capture_output=True, text=True, timeout=timeout)
            out = (r.stdout or "")[:3000]
            err = (r.stderr or "")[:1000]
            return f"Exit: {r.returncode}\n{out}\n{err}"
        elif fn == "read_file":
            with open(args["path"], "r", encoding="utf-8") as f:
                return f.read()[:5000]
        elif fn == "write_file":
            with open(args["path"], "w", encoding="utf-8") as f:
                f.write(args["content"])
            return f"OK: {args['path']}"
        elif fn == "edit_file":
            p = args["path"]
            with open(p, "r", encoding="utf-8") as f:
                c = f.read()
            n = c.count(args["old_string"])
            if n == 0: return f"Fehler: Text nicht gefunden"
            if n > 1:  return f"Fehler: {n}-mal gefunden, mehr Kontext"
            c = c.replace(args["old_string"], args["new_string"], 1)
            with open(p, "w", encoding="utf-8") as f:
                f.write(c)
            return f"OK: {p}"
        elif fn == "list_directory":
            items = os.listdir(args["path"])
            return "\n".join(
                d + "/" if os.path.isdir(os.path.join(args["path"], d)) else d
                for d in items
            )[:3000]
        elif fn == "grep_search":
            pat = args["pattern"]
            path = args.get("path", "C:\\Users\\ionco")
            fp = args.get("file_pattern", "")
            cmd = f'Get-ChildItem -Path "{path}" -Recurse -ErrorAction SilentlyContinue'
            if fp: cmd += f' -Filter "{fp}"'
            cmd += ' | Select-String -Pattern "' + pat.replace('"', '\\"') + '" -SimpleMatch'
            cmd += ' | Select-Object -First 40 | Format-Table -AutoSize'
            r = subprocess.run(cmd, shell=True, capture_output=True, text=True, timeout=30)
            return r.stdout[:3000] or "(nichts)"
    except subprocess.TimeoutExpired:
        return f"Timeout nach {args.get('timeout', TOOL_TIMEOUT)}s"
    except Exception as e:
        return f"Fehler: {e}"
    return ""


class Agent:
    def __init__(self, name, system_prompt):
        self.name = name
        self.messages = [{"role": "system", "content": system_prompt}]

    def run(self, user_input, max_turns=15):
        self.messages.append({"role": "user", "content": user_input})
        turn = 0
        result = ""
        while turn < max_turns:
            resp = ollama.chat(model=MODEL, messages=self.messages, tools=TOOLS)
            msg = resp["message"]
            self.messages.append(msg)
            if msg.get("content"):
                result = msg["content"]
                print(f"  [{self.name}] {msg['content'][:400]}")
            if not msg.get("tool_calls"):
                return result
            for tc in msg["tool_calls"]:
                fn = tc["function"]["name"]
                out = exec_tool(fn, tc["function"].get("arguments", "{}"))
                if out[:300].strip():
                    print(f"    -> {fn}: {out[:200]}")
                self.messages.append({"role": "tool", "content": out, "name": fn})
            turn += 1
        return result


ARCHITECT_SYSTEM = (
    "Du bist Ornith Architekt. Deine Aufgabe: Zerlege Bauaufgaben in kleine, klare Schritte. "
    "Fuer jeden Schritt sagst du GENAU, welche Datei mit welchem Inhalt erstellt/geaendert werden soll. "
    "Nutze list_directory, read_file, grep_search um den aktuellen Code zu verstehen. "
    "Gib am Ende eine klare Liste: Datei -> Inhalt/Klasse -> Aenderung. "
    "Projekt: C:\\Users\\ionco\\engine\\ (Library) + C:\\Users\\ionco\\character7\\ (Viewer). "
    "Naechste Engine-Komponenten: ECS (Entity-Component-System), Physics, Particles, Audio."
)

CODER_SYSTEM = (
    "Du bist Ornith Coder/Builder. Du implementierst C++/OpenGL-Code, kompilierst und fixest Fehler. "
    "Deine Werkzeuge: write_file, edit_file, read_file, run_command, grep_search, list_directory. "
    "Kompilieren mit: cd C:\\Users\\ionco\\build && cmake --build . --config Release 2>&1 "
    "Oder einzelne Dateien mit cl.exe. "
    "Bei Fehlern: Error lesen, Datei fixen, neu kompilieren (max 3 Versuche). "
    "KEINE langen Erklaerungen. Nur Code schreiben, kompilieren, fixen."
)

REVIEWER_SYSTEM = (
    "Du bist Ornith Reviewer. Du prüfst C++/OpenGL-Code auf: "
    "1. Memory Leaks (new ohne delete, vergessene glDelete*) "
    "2. OpenGL-Fehler (falsche Enum-Werte, ungebundene VAOs/VBOs) "
    "3. Nullpointer / undefiniertes Verhalten "
    "4. Logikfehler "
    "Lies die relevanten Dateien mit read_file. "
    "Gib fuer jeden Fehler: Datei:Zeile -> Problem -> Fix-Vorschlag. "
    "Wenn alles OK ist, sag kurz 'OK'."
)


def run_pipeline(arch, coder, reviewer, task):
    # 1. Architekt plant
    print("\n[Architekt] Analysiere und plane...")
    plan = arch.run(task)

    # 2. Coder baut
    print(f"\n[Coder] Setze Plan um...")
    code_result = coder.run(
        "Setze diesen Plan um. Schreibe/editiere Dateien, kompiliere, fixe Fehler:\n\n" + plan[:2000]
    )

    # 3. Reviewer prüft
    print(f"\n[Reviewer] Prüfe den neuen Code...")
    review = reviewer.run(
        "Ueberpruefe den gerade geschriebenen/geaenderten Code. "
        "Lese die Dateien die der Coder erstellt oder geaendert hat. "
        "Suche nach Bugs, Memory Leaks, OpenGL-Fehlern."
    )

    if review.strip().upper() != "OK" and len(review) > 10:
        print(f"\n[Reviewer] Probleme gefunden, schicke zurueck an Coder...")
        fix_task = (
            "Der Reviewer hat diese Probleme gefunden:\n" + review[:2000] +
            "\n\nFixiere alle genannten Probleme. Lese die Dateien, korrigiere sie."
        )
        coder.run(fix_task)
        reviewer.run("Pruefe ob die Fixes korrekt sind.")

    print("\n--- Iteration fertig ---")


def main():
    print("Ornith Multi-Agent System (Architect + Coder + Reviewer)\n")
    arch = Agent("Architekt", ARCHITECT_SYSTEM)
    coder = Agent("Coder", CODER_SYSTEM)
    reviewer = Agent("Reviewer", REVIEWER_SYSTEM)

    tasks = sys.argv[1:] if len(sys.argv) > 1 else []
    if tasks:
        for task in tasks:
            print(f"\n>>> Aufgabe: {task}")
            run_pipeline(arch, coder, reviewer, task)
        return

    while True:
        try:
            task = input("\n>>> Aufgabe: ")
            if not task.strip(): continue
            if task.lower() in ("exit","quit","bye"): break
            run_pipeline(arch, coder, reviewer, task)
        except KeyboardInterrupt:
            print()
            break
        except Exception as e:
            print(f"Fehler: {e}")


if __name__ == "__main__":
    main()
