# Dades del motor

## adtof_bateria.bin

Pesos de la xarxa de transcripció de bateria **ADTOF** (Frame_RNN, 5 classes: bombo, caixa, toms, charles, plats), convertits al format de Mibase («MBAD», versió 1: floats en l'ordre que llegeix `motor/src/XarxaBateria.cpp`).

- Model i pesos originals: M. Zehren, M. Alunno i P. Bientinesi, *ADTOF* (https://github.com/MZehren/ADTOF).
  - «ADTOF: A large dataset of non-synthetic music for automatic drum transcription», ISMIR 2021.
  - «High-Quality and Reproducible Automatic Drum Transcription from Crowdsourced Data», Signals 2023.
- Port a PyTorch d'on surten aquests pesos: X. Riley, https://github.com/xavriley/ADTOF-pytorch
- Llicència: **Creative Commons Attribution-NonCommercial-ShareAlike 4.0** (CC BY-NC-SA 4.0). Ús personal i no comercial.
