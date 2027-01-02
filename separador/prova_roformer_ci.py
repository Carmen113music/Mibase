# 1.147: prova de MibaseSeparadorRoformer a GitHub Actions (allà sí que es pot baixar el model).
# Una «cançó» sintètica: mira que la bateria vagi al seu lloc (la resta de sons són massa artificials per jutjar-los; amb
# instruments de debò es va comprovar a la 1.147).
import os, random, subprocess, sys, time
import numpy as np
sys.stdout.reconfigure(encoding="utf-8")

exe, model, carpeta, seg = sys.argv[1], sys.argv[2], sys.argv[3], int(sys.argv[4]) if len(sys.argv) > 4 else 12
fs = 44100
n = fs * seg
rng = np.random.default_rng(1)
bat, baix, gui = np.zeros(n), np.zeros(n), np.zeros(n)

def posa(pista, t, so):
    a = int(t * fs)
    b = min(n, a + len(so))
    if b > a:
        pista[a:b] += so[:b - a]

def corda(f, durada, brillant=0.5):      # Karplus-Strong
    p = int(fs / f)
    buf = list(rng.uniform(-1, 1, p))
    y = np.zeros(int(durada * fs))
    for i in range(len(y)):
        y[i] = buf[i % p]
        buf[i % p] = 0.996 * (brillant * buf[i % p] + (1 - brillant) * buf[(i + 1) % p])
    return y

t = np.arange(int(0.3 * fs)) / fs
bombo = 0.7 * np.exp(-t * 12) * np.sin(2 * np.pi * (50 * t + 3 * (1 - np.exp(-t * 25))))
caixa = 0.35 * np.exp(-t * 20) * rng.uniform(-1, 1, len(t)) + 0.2 * np.exp(-t * 18) * np.sin(2 * np.pi * 190 * t)
charles = 0.12 * np.exp(-t * 60) * np.diff(rng.uniform(-1, 1, len(t) + 1))
acords = [(55.0, [220.0, 277.2, 329.6, 440.0]), (43.65, [174.6, 220.0, 261.6, 349.2]), (65.4, [196.0, 261.6, 329.6, 392.0]), (49.0, [196.0, 246.9, 293.7, 392.0])]
for b in range(seg * 2):                  # 120 bpm
    posa(bat, b / 2, bombo if b % 2 == 0 else caixa)
    posa(bat, b / 2, charles); posa(bat, b / 2 + 0.25, charles)
    f, notes = acords[(b // 4) % 4]
    posa(baix, b / 2, 0.35 * corda(f, 0.48, 0.2))
    for k in range(2):
        posa(gui, b / 2 + k / 4, 0.25 * corda(notes[(b * 2 + k) % 4], 0.9))
mix = bat + baix + gui
mix *= 0.8 / max(1e-9, np.abs(mix).max())
os.makedirs(carpeta, exist_ok=True)
entrada = os.path.join(carpeta, "entrada.f32")
np.repeat(mix.astype("<f4"), 2).tofile(entrada)

t0 = time.time()
p = subprocess.run([exe, model, entrada, carpeta, "2", "bateria44"], capture_output=True, text=True)
dur = time.time() - t0
linies = []
def diu(t):
    print(t)
    linies.append(t)

diu("\n".join(l for l in p.stdout.splitlines() if not l.startswith("PROGRES")))
diu("\n".join(l for l in p.stderr.splitlines() if "ggml_vulkan: 0" in l or "Graph" in l or "rror" in l or "Warning" in l or "no " in l.lower())[-1500:])
diu("Codi %d, %.1f s per a %d s d'àudio" % (p.returncode, dur, seg))
def acaba(codi):
    # també com a avís de GitHub, que es pot llegir sense entrar al registre
    print("::notice title=BS-RoFormer::" + "\n".join(linies).replace("%", "%25").replace("\n", "%0A"))
    sys.exit(codi)
if p.returncode != 0:
    acaba(1)

def pista(nom):
    return np.fromfile(os.path.join(carpeta, nom + ".f32"), dtype="<f4")

be = True
for nom in ("drums", "bass", "other", "vocals", "guitar", "piano"):
    x = pista(nom)
    be = be and abs(len(x) - n // 2) <= 4
    cor = {q: float(np.corrcoef(x[:n // 2], y[::2][:len(x)])[0, 1]) for q, y in (("bateria", bat), ("baix", baix), ("guitarra", gui))}
    diu("%-7s rms %.4f  %s" % (nom, np.sqrt(np.mean(x * x)), "  ".join("%s %.2f" % i for i in cor.items())))
    if nom == "drums": be = be and cor["bateria"] > 0.8
be = be and len(pista("drums44")) == n
diu("Separador BS-RoFormer: " + ("bé" if be else "MALAMENT"))
acaba(0 if be else 1)
