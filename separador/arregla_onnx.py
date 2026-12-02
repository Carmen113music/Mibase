# Mibase: arregla htdemucs.onnx perquè DirectML (targeta gràfica) doni el mateix que el processador.
# DirectML té un error conegut amb el node Split en aquest model (onnxruntime #21007): canviem cada Split
# per uns quants Slice equivalents (amb l'eix positiu). Després comprova, amb el processador, que el model
# arreglat dona exactament el mateix que l'original.
# Ús: python arregla_onnx.py <htdemucs.onnx> <sortida.onnx>
import sys
import numpy as np
import onnx
from onnx import helper, numpy_helper, shape_inference

entrada, sortida = sys.argv[1], sys.argv[2]
model = onnx.load(entrada)
inferit = shape_inference.infer_shapes(model)
formes = {}
for vi in list(inferit.graph.value_info) + list(inferit.graph.input) + list(inferit.graph.output):
    t = vi.type.tensor_type
    if t.HasField("shape"):
        formes[vi.name] = [d.dim_value if d.HasField("dim_value") else None for d in t.shape.dim]
inicials = {i.name: numpy_helper.to_array(i) for i in model.graph.initializer}
constants = {}
for n in model.graph.node:
    if n.op_type == "Constant":
        for a in n.attribute:
            if a.name == "value":
                constants[n.output[0]] = numpy_helper.to_array(a.t)

g = model.graph
nous = []
canviats = 0
comptador = [0]

def constant(valors):
    comptador[0] += 1
    nom = "mibase_slice_%d" % comptador[0]
    g.initializer.append(numpy_helper.from_array(np.array(valors, dtype=np.int64), nom))
    return nom

for n in g.node:
    if n.op_type != "Split":
        nous.append(n)
        continue
    attrs = {a.name: helper.get_attribute_value(a) for a in n.attribute}
    eix = int(attrs.get("axis", 0))
    forma = formes.get(n.input[0])
    if forma is None or any(d is None for d in forma):
        print("No es pot arreglar (forma desconeguda):", n.name, forma)
        nous.append(n)
        continue
    rang = len(forma)
    if eix < 0:
        eix += rang
    mida = forma[eix]
    trossos = None
    if len(n.input) > 1 and n.input[1]:
        nom = n.input[1]
        trossos = (inicials.get(nom) if nom in inicials else constants.get(nom))
        if trossos is not None:
            trossos = [int(x) for x in np.array(trossos).reshape(-1)]
    elif "split" in attrs:
        trossos = [int(x) for x in attrs["split"]]
    if trossos is None:
        k = len(n.output)
        pas = -(-mida // k)
        trossos = [min(pas, mida - i * pas) for i in range(k)]
    if sum(trossos) != mida or len(trossos) != len(n.output):
        print("No es pot arreglar (trossos):", n.name, trossos, mida)
        nous.append(n)
        continue
    ini = 0
    for i, sor in enumerate(n.output):
        nous.append(helper.make_node("Slice", [n.input[0], constant([ini]), constant([ini + trossos[i]]), constant([eix])],
                                     [sor], name="mibase_slice_node_%d_%d" % (canviats, i)))
        ini += trossos[i]
    canviats += 1

del g.node[:]
g.node.extend(nous)
print("Split canviats per Slice:", canviats, "· en queden:", sum(1 for n in g.node if n.op_type == "Split"))
onnx.save(model, sortida)

# Comprovació amb el processador: el mateix resultat que l'original
import onnxruntime as ort
rng = np.random.default_rng(1)
mix = (rng.standard_normal((1, 2, 343980)) * 0.1).astype(np.float32)
mag = (rng.standard_normal((1, 4, 2048, 336)) * 0.5).astype(np.float32)
noms = [i.name for i in ort.InferenceSession(entrada, providers=["CPUExecutionProvider"]).get_inputs()]
ent = dict(zip(noms, [mix, mag]))
a = ort.InferenceSession(entrada, providers=["CPUExecutionProvider"]).run(None, ent)
b = ort.InferenceSession(sortida, providers=["CPUExecutionProvider"]).run(None, ent)
dif = max(float(np.max(np.abs(x - y))) for x, y in zip(a, b))
print("Diferència màxima entre l'original i l'arreglat:", dif)
if dif > 1e-4:
    print("FALLA: el model arreglat no dona el mateix")
    sys.exit(1)
