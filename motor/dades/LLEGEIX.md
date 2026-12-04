# Dades del motor

## adtof_bateria.bin

Pesos de la xarxa de transcripció de bateria **ADTOF** (Frame_RNN, 5 classes: bombo, caixa, toms, charles, plats), convertits al format de Mibase («MBAD», versió 1: floats en l'ordre que llegeix `motor/src/XarxaBateria.cpp`).

- Model i pesos originals: M. Zehren, M. Alunno i P. Bientinesi, *ADTOF* (https://github.com/MZehren/ADTOF).
  - «ADTOF: A large dataset of non-synthetic music for automatic drum transcription», ISMIR 2021.
  - «High-Quality and Reproducible Automatic Drum Transcription from Crowdsourced Data», Signals 2023.
- Port a PyTorch d'on surten aquests pesos: X. Riley, https://github.com/xavriley/ADTOF-pytorch
- Llicència: **Creative Commons Attribution-NonCommercial-ShareAlike 4.0** (CC BY-NC-SA 4.0). Ús personal i no comercial.

## essentia_ambient.bin (1.63)

MusiCNN entrenat amb el Million Song Dataset (`msd-musicnn-1`) i els classificadors d'ambient (agressiva, alegre,
trista, relaxada, festiva, acústica, electrònica, ballable, veu/instrumental) d'**Essentia**, del Music Technology
Group de la Universitat Pompeu Fabra (https://essentia.upf.edu/models.html). Llicència **CC BY-NC-SA 4.0**: ús
personal, no comercial. Els pesos s'han passat del format de TensorFlow (.pb) al format propi de Mibase (MBMN v1:
tensors amb nom) sense canviar-ne cap valor; el resultat en C++ és el mateix que el d'Essentia (vegeu proves_163).
Cita: Alonso-Jiménez, Bogdanov, Pons i Serra, «Tensorflow Audio Models in Essentia», ICASSP 2020.
