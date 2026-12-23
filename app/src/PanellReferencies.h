#pragma once

#include <memory>
#include <juce_gui_basics/juce_gui_basics.h>
#include <mibase/Rack.h>
#include "FeinaAnalisi.h"

/** 1.01: les referències del Mastering Studio.
    - `carregaReferencia`: llegeix una cançó (WAV, AIFF, FLAC, MP3, OGG), la passa a estèreo i n'analitza tota la cançó
      (espectre, loudness, estèreo). Es guarda en memòria: tornar-la a demanar no la rellegeix.
    - `carregaReferenciaActiva`: posa al rack l'àudio de la referència activa (si encara no el té).
    - `creaFinestraReferencies`: la finestra (llista, habituals, inici, volum igualat, comparació i EQ matching). */
/** 1.12: «fsDesti» (la del projecte): la referència es converteix a aquesta freqüència en carregar-la, amb un bon convertidor
    (abans es reproduïa amb interpolació lineal i, si les freqüències no coincidien, sonava més apagada). 0 = no la converteix. */
/** 1.132: en segon pla, amb la finestra que diu què fa (i «Atura»). «feina» ha de ser un membre de «sobre»: si es tanca, la
    càrrega es talla i «fi» no es crida. Si ja era a la memòria, «fi» es crida a l'instant. */
using FiReferencia = std::function<void (std::shared_ptr<const mibase::rack::Referencia>, const juce::String& error)>;
void carregaReferencia (std::unique_ptr<FeinaAnalisi>& feina, juce::Component& sobre, const juce::File& f, double fsDesti, FiReferencia fi);
void carregaReferenciaActiva (std::unique_ptr<FeinaAnalisi>& feina, juce::Component& sobre, std::shared_ptr<mibase::rack::Rack> r, std::function<void()> fi);
std::unique_ptr<juce::DocumentWindow> creaFinestraReferencies (std::shared_ptr<mibase::rack::Rack> rk, std::function<void()> enTancar);
