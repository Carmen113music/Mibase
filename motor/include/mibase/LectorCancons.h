#pragma once

#include <array>
#include <cstddef>
#include <functional>
#include <string>
#include <memory>
#include <vector>

/** 1.33: el Lector de cançons del Song Creator. Escolta una cançó sencera (ja descodificada, en mono) i en treu:
    el tempo, el compàs (suposat de 4 temps), la tonalitat, els acords per mitjos compassos (en nom i en grau),
    l'estructura (parts que es repeteixen: A, B, C… amb un nom suposat) i la corba d'energia.
    No necessita interfície ni Windows: es prova sol. No demana res al fil d'àudio (es fa en un fil a part).

    Com ho fa (resum):
      - Tempo: l'envolupant d'atacs (on «comença» alguna cosa) i quin període s'hi repeteix més (preferint 70–180 BPM).
      - Temps: seguiment dels cops (programació dinàmica) i el primer temps de cada compàs on canvien més els acords i el baix.
      - Acords: el cromagrama (quanta energia té cada nota) de cada mig compàs, comparat amb acords majors i menors;
        es prefereix no canviar d'acord a cada moment (Viterbi).
      - Tonalitat: el perfil de notes de tota la cançó (Krumhansl) + quina tríada hi fa de casa (major o relativa menor).
      - Estructura (1.36): per frases de 4 compassos, comparades sobretot pels acords (i per l'energia i el timbre);
        les frases iguals reben la mateixa lletra, les que sempre van juntes fan una sola part, i la intro o el final
        molt més fluixos van a part. Els noms (Intro, Estrofa, Pont, Tornada, C, Final) són una suposició. */
namespace mibase::lector
{
    struct Acord
    {
        double compas = 0.0;     // on comença, en compassos des del primer compàs (0, 0.5, 1…)
        double durada = 0.5;     // en compassos
        int arrel = 0;           // classe de to (0 = C)
        bool menor = false;
        int baix = -1;           // 1.35: nota del baix si no és l'arrel (inversió: «C/E»); -1 = l'arrel
        std::string nom;         // «Am», «F#», «C/E»… (amb bemolls o sostinguts segons la tonalitat)
        std::string grau;        // «vi», «IV», «bVII»… respecte de la tonalitat
        float seguretat = 0.0f;  // 0..1
    };

    struct Seccio
    {
        char lletra = 'A';
        std::string nom;         // «Intro», «Estrofa», «Pont» (abans de la tornada), «Tornada», «C», «Final», «Part C»…
        int compasIni = 0, compasFi = 0;   // [ini, fi) en compassos
        float energia = 0.0f;    // 0..1 (mitjana dels compassos)
        std::vector<std::string> graus;   // la progressió que es repeteix a la part («vi IV I V»)
    };

    struct Escoltat;   // 1.66: vegeu més avall

    struct Analisi
    {
        bool correcte = false;
        std::string error;
        double durada = 0.0;               // segons

        double bpm = 0.0;
        double bpmAlternatiu = 0.0;        // el doble o la meitat (l'error típic)
        float seguretatBpm = 0.0f;
        int tempsPerCompas = 4;            // 1.99: 4 (4/4, 12/8), 3 (3/4) o 2 (6/8 amb el temps a la negra amb punt)
        bool ternari = false;              // 1.99: el temps es divideix en 3 (6/8, 12/8)
        float seguretatCompas = 0.0f;      // 1.99: com de clar és el compàs trobat (0..1)
        std::string nomCompas = "4/4";     // 1.99: «4/4», «3/4», «6/8», «12/8»
        double iniciCompas = 0.0;          // segons del primer temps fort
        double afinacio = 0.0;             // 1.64: semitons respecte de La 440 (−0,5..0,5; +0,2 = 20 cèntims amunt)
        std::vector<double> temps;         // els cops, en segons

        int to = 0;                        // classe de to de la tònica
        bool menor = false;
        float seguretatTon = 0.0f;
        int toAlternatiu = 0;              // la segona opció (sovint la relativa)
        bool menorAlternatiu = false;

        std::vector<float> energiaCompas;  // 0..1 per compàs
        std::vector<Acord> acords;         // els iguals seguits ja s'han ajuntat
        std::vector<Seccio> seccions;

        // Per tornar a triar els acords més tard (amb el baix separat): la puntuació dels 24 acords a cada mig compàs.
        std::vector<std::array<float, 24>> puntsMig;
        std::vector<float> energiaMig;
        std::vector<uint16_t> senseTercera;      // 1.71: per mig compàs, les arrels (bit 0..11) que sonen sense tercera (power chords)
        std::array<float, 12> perfilNotes {};   // 1.70: quant sona cada nota a tota la cançó (per a la tonalitat)

        // 1.41: el timbre de cada compàs (vegeu LectorEstructura.h), amb què es calcula l'estructura.
        std::vector<std::array<double, 11>> tretsCompas;

        int numCompassos() const { return (int) energiaCompas.size(); }

        // 1.66: el que s'ha sentit a cada temps (per tornar a fer els compassos sense tornar a escoltar la cançó)
        std::shared_ptr<const Escoltat> escoltat;
    };

    /** 1.66: el que el Lector ha sentit a cada temps de la cançó. Amb això es poden tornar a fer els compassos (per
        exemple, si en Roger mou l'u) en un moment i exactament igual que si s'hagués tornat a analitzar. */
    struct TempsSentit
    {
        std::array<float, 12> croma {}, baix {};   // notes que sonen (tot i només els greus), sense normalitzar
        float e = 0.0f, eb = 0.0f, em = 0.0f, ea = 0.0f;   // energia: total, greus, mitjos, aguts
        float atacBaix = 0.0f;                     // com pica el baix just al temps
        std::array<float, 11> timbre {};           // sumes del timbre de les trames del temps (vegeu LectorEstructura)
        float tramesTimbre = 0.0f;
    };
    struct Escoltat
    {
        double durada = 0.0, bpm = 0.0, bpmAlternatiu = 0.0, afinacio = 0.0;
        float seguretatBpm = 0.0f;
        std::vector<double> temps;                 // un més que perTemps (on acaba l'últim)
        std::vector<TempsSentit> perTemps;
        int fase = 0;                              // el primer u que s'ha trobat (0..3), sense moure'l
        // 1.99: el compàs. No es desa amb les dades: el posa qui crida (de la fitxa o de detectaMetrica)
        int tempsPerCompas = 4;
        int faseN = -1;                            // el primer u amb aquest compàs (si no és de 4); -1: es calcula
        bool ternari = false;
        float seguretatCompas = 0.0f;
        std::string nomCompas = "4/4";
    };

    /** 1.107: quants mitjos compassos fa el cicle d'acords que es repeteix a una part (tots els acords importants hi són). */
    int periodeProgressio (const std::vector<int>& acordPerMig);
    /** 1.102: on cau l'u (0..3) segons on canvien els acords i pica el baix (com a la primera anàlisi). */
    int faseDelsAcords (const Escoltat& e);
    /** 1.99: el primer u (0..tempsPerCompas-1) amb el compàs d'«e», sense moure'l. */
    int faseDeCompas (const Escoltat& e);
    /** 1.99: quants temps fa el compàs «nom» («4/4», «3/4», «6/8», «12/8»). En 6/8, si el temps no és ternari i és ràpid
        (el seguiment ha agafat dues corxeres), el compàs fa 3 temps; si no, 2 (negra amb punt). */
    int tempsDelCompas (const std::string& nom, bool ternari, double bpm);
    /** 1.99: posa el compàs «nom» a «e» (temps per compàs i fase). */
    void posaCompas (Escoltat& e, const std::string& nom, bool ternari, float seguretat, int fase = -1);

    /** 1.66: els compassos, els acords, la tonalitat i l'estructura a partir del que s'ha sentit, amb l'u mogut
        «desplacament» temps. analitza() fa servir això mateix, així que el resultat és idèntic. */
    Analisi reagrupa (const Escoltat& e, int desplacament, const std::function<bool (float)>& progres = {});

    /** Analitza una cançó. «mono» a «fs» Hz (qualsevol; va més ràpid a ~11 kHz: vegeu redueix()).
        «progres» (si n'hi ha) rep 0..1; si torna false, s'atura i el resultat queda sense «correcte». */
    /** 1.54: uns temps i un inici de compàs que vénen de fora (de la bateria): si n'hi ha, l'anàlisi els fa servir en lloc
        de buscar-los ella mateixa. «fase»: quin dels temps és el primer d'un compàs (0..3). */
    struct GraellaExterna
    {
        std::vector<double> temps;
        int fase = 0;
        int desplacament = 0;   // 1.62: en Roger mou el primer temps del compàs (en temps; amb «temps» buit, només això)
    };

    Analisi analitza (const float* mono, size_t n, double fs, const std::function<bool (float)>& progres = {},
                      const GraellaExterna* graella = nullptr);

    /** 1.35: torna a triar els acords sabent quina nota toca el baix a cada mig compàs (classe de to, o -1 si no se
        sap). La nota del baix pesa molt per a l'arrel; si és la tercera o la quinta de l'acord tota l'estona, és una
        inversió («C/E»). També torna a escriure les progressions de cada part. */
    void milloraAmbBaix (Analisi& a, const std::vector<int>& baixPerMig);

    /** 1.62: torna a puntuar els acords amb l'instrument d'acompanyament separat («other»: guitarres, sintes, teclats),
        que és qui fa els acords; la mescla queda com a ajuda. «valids»: per compàs, si el tros és separat de debò
        (els compassos copiats no es toquen). S'ha de cridar abans de milloraAmbBaix. */
    void milloraAmbHarmonia (Analisi& a, const float* altres, size_t n, double fs, const std::vector<bool>& valids);

    /** 1.66: les notes que sonen a cada temps (12 + l'energia a la posició 12), per guardar-les i fer-les servir després. */
    std::vector<std::array<float, 13>> cromaPerTemps (const float* x, size_t n, double fs, const std::vector<double>& temps, double afinacio);
    /** 1.66: el mateix que l'altra, a partir de cromaPerTemps. «valids»: per temps (els copiats, 0). */
    void milloraAmbHarmonia (Analisi& a, const std::vector<std::array<float, 13>>& perTemps, const std::vector<uint8_t>& valids);
    /** 1.70: la tonalitat a partir dels acords, com ho faria un músic: quins acords hi caben (diatònics, manllevats
        o fora), on reposa la música (finals de frase i de part, l'últim acord), les cadències que hi van (V→I, IV→I,
        bVII→I) i, poc, quines notes sonen més. «cami»: l'acord de cada mig compàs (0..11 majors, 12..23 menors). */
    void triaTonalitat (Analisi& a, const std::vector<int>& cami, const std::vector<int>* baixPerMig = nullptr);

    /** 1.74: torna a fer la progressió (graus) de cada part a partir dels acords. */
    void calculaGrausSeccions (Analisi& a);

    /** 1.66: quin dels temps és l'u del primer compàs. */
    int temps1 (const Analisi& a);

    /** Baixa la freqüència de mostreig a la més propera a ~11 kHz (divisió entera), amb filtre per no fer soroll.
        Torna les mostres noves i posa a «fsNova» la freqüència resultant. */
    std::vector<float> redueix (const float* mono, size_t n, double fs, double& fsNova);

    /** El grau d'un acord respecte de la tònica: «I», «ii», «bVII», «#IV»… (majúscules = major, minúscules = menor). */
    std::string grau (int arrel, bool menorAcord, int tonica);
    /** El nom d'un acord escrit segons la tonalitat («Bb» en F major, «A#» en B major). */
    std::string nomAcord (int arrel, bool menorAcord, int tonica, bool tonMenor);
    /** «A menor», «C major». */
    std::string nomTonalitat (int to, bool menor);
    /** Text curt de l'estructura: «Intro 4 · Estrofa 8 · Tornada 8 …». */
    std::string textEstructura (const Analisi& a);
}
