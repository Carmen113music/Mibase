#pragma once
#include <string>
#include <utility>
#include <vector>

namespace mibase::lector { struct DadesCanco; }

/** 1.145: el tempo d'una cançó picant-lo amb el dit (editor d'estructura del Lector). Els tocs diuen quin és el temps i on és
    l'u; els cops de la gravació ho acaben de clavar i ho porten fins a les dues puntes de la cançó. */
namespace mibase::tap
{
    /** On cau cada temps: (segons, número de temps). Entre dos nodes, tots els temps duren igual; fora, com al node del costat. */
    using Nodes = std::vector<std::pair<double, double>>;

    /** Com de fort comença alguna cosa a cada moment de la gravació. */
    struct Atacs { double salt = 0.005; std::vector<float> v; };
    Atacs atacs (const float* mono, size_t n, double fs);

    /** El tempo dels tocs que hi ha fins ara (0 si encara no n'hi ha prou). Aguanta un toc doble o un que s'ha escapat. */
    double bpmDeTocs (const std::vector<double>& tocs);

    struct Resultat
    {
        bool bo = false;
        bool enganxat = false;     // s'ha pogut quadrar amb els cops de la gravació (si no, són els tocs tal com són)
        bool fix = true;           // tota la cançó va al mateix tempo
        double bpm = 0.0;          // el tempo (si no és fix, el de mitjana)
        double u = 0.0;            // on cau el primer toc (l'u)
        Nodes nodes;
    };
    Resultat tempo (const std::vector<double>& tocs, const Atacs& a, double durada, double de = 0.0);   // 1.146: «de»: només a partir d'aquí

    /** 1.146: el mateix tempo a trams que no van seguits (hi ha mig compàs de més o un temps mort entremig). «inicis»: on és l'u de cada
        tram (en ordre; el primer pot no ser el començament). Torna el tempo afinat amb els cops de tots, i els inicis, també; 0 si no ho veu clar. */
    double afinaTrams (const Atacs& a, double bpm, std::vector<double>& inicis, double durada);

    /** El moment del temps «i» i els temps que cauen entre dos moments. */
    double tempsA (const Nodes& n, double i);
    std::vector<double> tempsEntre (const Nodes& n, double de, double fins);
    /** Posa aquests temps a les dades de la cançó: tot el que s'ha sentit s'hi torna a repartir. Buit: no fa res. */
    void posaTemps (lector::DadesCanco& d, const Nodes& n);
}
