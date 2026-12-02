# 1.37: el separador amb ONNX Runtime (HTDemucs de 4 fonts) ha de donar una bateria i un baix que s'assemblin molt
# als de demucs.cpp (HTDemucs de 6 fonts, que ja ha fet prova_ci.py a la carpeta «ref»). No són el mateix model, per
# això es mira la correlació (> 0,9) i no la igualtat.
import array, math, os, subprocess, sys, time

exeGpu, onnx, ref, carpeta = sys.argv[1:5]
os.makedirs(carpeta, exist_ok=True)
# la mateixa «cançó» que prova_ci.py
fs, seg, n = 44100, 20, 44100 * 20
import random
random.seed(1)
L = [0.0] * n
for b in range(int(seg * 2)):
    t0 = int(b * fs / 2)
    for i in range(int(0.25 * fs)):
        if t0 + i < n:
            t = i / fs
            L[t0 + i] += 0.6 * math.exp(-t * 12) * math.sin(2 * math.pi * (50 + 70 * math.exp(-t * 25)) * t)
    if b % 2 == 1:
        for i in range(int(0.15 * fs)):
            if t0 + i < n:
                L[t0 + i] += 0.3 * math.exp(-i / fs * 20) * (random.random() * 2 - 1)
for i in range(n):
    t = i / fs
    L[i] += 0.15 * math.sin(2 * math.pi * 55 * t) + 0.05 * (math.sin(2 * math.pi * 220 * t) + math.sin(2 * math.pi * 277.2 * t) + math.sin(2 * math.pi * 329.6 * t))
inter = array.array('f')
for v in L:
    inter.append(v); inter.append(v)
entrada = os.path.join(carpeta, "entrada.f32")
open(entrada, "wb").write(inter.tobytes())

def separa(programa, model, sortida):
    t = time.time()
    env = dict(os.environ, MIBASE_VERIFICA="1")   # la comprovació de la targeta, aquí processador contra processador
    p = subprocess.run([programa, model, entrada, sortida, "2"], capture_output=True, text=True, env=env)
    print("\n".join(l for l in p.stdout.splitlines() if not l.startswith("PROGRES")))
    print(p.stderr[-600:])
    print("Codi %d, %.1f s" % (p.returncode, time.time() - t))
    if p.returncode != 0:
        sys.exit(1)
    a = [l for l in p.stdout.splitlines() if l.startswith("ARRANJAMENT ")]
    if not a or int(a[0].split()[1]) != 48:
        print("FALLA: s'esperaven 48 Split canviats per Slice")
        sys.exit(1)
    v = [l for l in p.stdout.splitlines() if l.startswith("VERIFICACIO ")]
    if not v or float(v[0].split()[1]) < 0.999:
        print("FALLA: la comprovacio de la targeta no surt o no dona 1")
        sys.exit(1)

separa(exeGpu, onnx, os.path.join(carpeta, "onnx"))

def llegeix(c, nom):
    cami = os.path.join(ref, nom + ".f32") if c == "ref" else os.path.join(carpeta, c, nom + ".f32")
    a = array.array('f'); a.frombytes(open(cami, "rb").read()); return a

ok = True
for nom in ("drums", "bass", "other", "vocals"):
    x, y = llegeix("onnx", nom), llegeix("ref", nom)
    m = min(len(x), len(y))
    sxy = sum(x[i] * y[i] for i in range(0, m, 3)); sxx = sum(x[i] * x[i] for i in range(0, m, 3)); syy = sum(y[i] * y[i] for i in range(0, m, 3))
    corr = sxy / math.sqrt(sxx * syy + 1e-20)
    rms = math.sqrt(sxx / max(1, m // 3))
    print("%-7s correlació %.4f  rms %.4f" % (nom, corr, rms))
    if nom in ("drums", "bass") and corr < 0.9:
        ok = False
print("ONNX: bé" if ok else "ONNX: no coincideix amb demucs.cpp")
sys.exit(0 if ok else 1)
