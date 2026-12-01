# demucs.cpp dins de Mibase

Còpia de `src/` i `cli-apps/threaded_inference.hpp` de https://github.com/sevagh/demucs.cpp
(commit 4edae497a114de1ccb17ac9b4a2b8fc0144714d7), de Sevag Hanssian, amb llicència MIT (vegeu `LICENSE`).
Fa la inferència de Demucs v4 (Meta, MIT) en C++ amb Eigen. La fa servir `separador/MibaseSeparador.cpp`.

Canvis:
- `model_load.cpp` obre el model amb un camí UTF-8 també a Windows (`mibase_fopen_utf8`).
- 1.37: `model_inference.cpp` té `demucscpp::xarxa_externa` (declarada a `model.hpp`): si s'hi posa una funció, la xarxa
  la fa ella (ONNX Runtime amb DirectML) i demucs.cpp només fa l'STFT, els trossos, la màscara i la iSTFT. La part final
  s'ha mogut a `mibase_postprocessa` sense canviar-la.

Els pesos (`ggml-model-htdemucs-6s-f16.bin`; per a la targeta gràfica, `htdemucs.onnx` de huggingface.co/Ghilda/htdemucs-onnx) no són al repositori: Mibase els baixa de
https://huggingface.co/datasets/Retrobear/demucs.cpp quan l'usuari ho demana.
