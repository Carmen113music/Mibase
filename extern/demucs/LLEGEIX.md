# demucs.cpp dins de Mibase

Còpia de `src/` i `cli-apps/threaded_inference.hpp` de https://github.com/sevagh/demucs.cpp
(commit 4edae497a114de1ccb17ac9b4a2b8fc0144714d7), de Sevag Hanssian, amb llicència MIT (vegeu `LICENSE`).
Fa la inferència de Demucs v4 (Meta, MIT) en C++ amb Eigen. La fa servir `separador/MibaseSeparador.cpp`.

Únic canvi: `model_load.cpp` obre el model amb un camí UTF-8 també a Windows (`mibase_fopen_utf8`).

Els pesos (`ggml-model-htdemucs-6s-f16.bin`, MIT) no són al repositori: Mibase els baixa de
https://huggingface.co/datasets/Retrobear/demucs.cpp quan l'usuari ho demana.
