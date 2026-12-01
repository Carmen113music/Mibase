# 1.34: prova del separador a GitHub Actions (allà sí que es pot baixar el model).
# Fa 20 s d'una «cançó» sintètica (bateria + baix + acord), la separa i mira que la bateria hagi anat a drums.f32.
import array, math, os, random, subprocess, sys, time

exe, model, carpeta = sys.argv[1:4]
fs, seg = 44100, 20
n = fs * seg
random.seed(1)
L = [0.0] * n
for b in range(int(seg * 2)):            # 120 bpm
    t0 = int(b * fs / 2)
    for i in range(int(0.25 * fs)):      # bombo a cada temps
        if t0 + i < n:
            t = i / fs
            L[t0 + i] += 0.6 * math.exp(-t * 12) * math.sin(2 * math.pi * (50 + 70 * math.exp(-t * 25)) * t)
    if b % 2 == 1:
        for i in range(int(0.15 * fs)):  # caixa al 2 i al 4
            if t0 + i < n:
                L[t0 + i] += 0.3 * math.exp(-i / fs * 20) * (random.random() * 2 - 1)
for i in range(n):                        # baix i acord continus
    t = i / fs
    L[i] += 0.15 * math.sin(2 * math.pi * 55 * t) + 0.05 * (math.sin(2 * math.pi * 220 * t) + math.sin(2 * math.pi * 277.2 * t) + math.sin(2 * math.pi * 329.6 * t))
inter = array.array('f')
for v in L:
    inter.append(v); inter.append(v)
os.makedirs(carpeta, exist_ok=True)
entrada = os.path.join(carpeta, "entrada.f32")
open(entrada, "wb").write(inter.tobytes())

t = time.time()
p = subprocess.run([exe, model, entrada, carpeta, "2"], capture_output=True, text=True)
dur = time.time() - t
print(p.stdout[-400:])
print(p.stderr[-400:])
print("Codi %d, %.1f s per a %d s d'àudio (%.2f× el temps real, 2 fils)" % (p.returncode, dur, seg, dur / seg))
if p.returncode != 0:
    sys.exit(1)

def rms(nom):
    a = array.array('f'); a.frombytes(open(os.path.join(carpeta, nom + ".f32"), "rb").read())
    return len(a), math.sqrt(sum(x * x for x in a) / max(1, len(a)))

for nom in ("drums", "bass", "other", "vocals", "guitar", "piano"):
    m, r = rms(nom)
    print("%-7s %8d mostres  rms %.4f" % (nom, m, r))
m, rb = rms("drums")
if abs(m - n // 2) > 4 or rb < 0.02:
    print("La bateria no ha sortit bé")
    sys.exit(1)
print("Separador: bé")
