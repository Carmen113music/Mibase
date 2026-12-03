// 1.57: el ritme de cada part de la proposta i la proposta sonant.
#include "mibase/Creador.h"

namespace
{
    void proves157()
    {
        using namespace mibase;
        auto biblioteca = []
        {
            cancons::Biblioteca b;
            b.estils = { "Rock" };
            cancons::Fitxa f;
            f.fitxer = "a.mp3"; f.analitzada = true; f.bpm = 120; f.to = 4; f.menor = false; f.estils = { "Rock" };
            f.meta.titol = "Gun"; f.meta.grup = "Soundgarden";
            lector::Seccio t; t.nom = "Tornada"; t.lletra = 'B'; t.compasIni = 0; t.compasFi = 4; t.graus = { "I" };
            f.seccions = { t };
            lector::Graella groove {}, redoble {};
            groove[lector::Bombo][0] = 100; groove[lector::Caixa][4] = 100; groove[lector::Caixa][12] = 100;
            for (int s = 0; s < 16; s += 2) groove[lector::Charles][(size_t) s] = 80;
            for (int s = 0; s < 16; ++s) redoble[lector::Caixa][(size_t) s] = 90;
            f.bateria = { groove, groove, groove, redoble };
            lector::CompasBaix cb;
            cb.nota[0] = 40; cb.atac[0] = 1;   // E2 sobre l'acord de Mi
            cb.nota[8] = 43; cb.atac[8] = 1;   // G2 (3 semitons)
            f.baix = { cb, cb, cb, cb };
            f.acords.push_back ({ 0.0, 4.0, 4, false, 0.8f, -1 });
            b.cancons.push_back (f);
            return b;
        };

        prova ("1.57 Graus: l'arrel i si és menor", []
        {
            int a = -1; bool m = true;
            comprova (creador::arrelDeGrau ("bVII", 2, a, m) && a == 0 && ! m, "bVII en Re = Do major");
            comprova (creador::arrelDeGrau ("vi", 0, a, m) && a == 9 && m, "vi en Do = La menor");
            comprova (! creador::arrelDeGrau ("xx", 0, a, m), "el que no s'entén, no");
            comprova (creador::grausPerTriar (false)[0] == "I" && creador::grausPerTriar (true)[0] == "i", "primer, els de la tonalitat");
        });

        prova ("1.57 El ritme d'una part ve d'una cançó de l'estil (el groove, no el redoble)", [=]
        {
            const auto b = biblioteca();
            creador::Peticio p; p.estils = { "Rock" };
            std::mt19937 atzar (3);
            auto r = creador::proposa (b, p, atzar);
            bool hiHaTornada = false;
            for (auto& pt : r.parts)
                if (pt.nom == "Tornada")
                {
                    hiHaTornada = true;
                    comprova (pt.ritme.hiHa && pt.ritme.bateria[lector::Caixa][4] > 0 && pt.ritme.bateria[lector::Caixa][2] == 0, "el groove (no el redoble)");
                    comprova (pt.ritme.baix[0] == 0 && pt.ritme.baix[8] == 3 && pt.ritme.atacBaix[8] == 1, "el baix, en semitons sobre l'arrel");
                    comprova (pt.ritme.origen.find ("Gun") != std::string::npos, "es diu d'on ve: " + pt.ritme.origen);
                }
            comprova (hiHaTornada, "la proposta té tornada");
            // el cadenat: una proposta nova manté el ritme
            for (auto& pt : r.parts) if (pt.nom == "Tornada") { pt.ritme.cadenat = true; pt.ritme.origen = "marca"; }
            auto r2 = creador::proposa (b, p, atzar, &r);
            for (auto& pt : r2.parts) if (pt.nom == "Tornada") comprova (pt.ritme.origen == "marca", "amb cadenat, es queda");
        });

        prova ("1.57 La proposta sona (bateria, baix i acords) i dura el que toca", [=]
        {
            creador::Proposta r;
            r.bpm = 120; r.to = 9; r.menor = false;
            creador::Part a; a.nom = "Estrofa"; a.compassos = 4; a.graus = { "I", "IV" };
            const auto b = biblioteca();
            creador::Peticio p; p.estils = { "Rock" };
            r.parts = { a, a };
            r.parts[1].nom = "Tornada";
            std::mt19937 atzar (1);
            creador::dauRitme (r, 1, b, p, atzar);
            const double fs = 22050.0;
            auto tot = creador::sonaProposta (r, -1, fs);
            comprova (tot != nullptr && std::abs ((double) tot->L.size() / fs - (8 * 2.0 + 1.5)) < 0.1, "8 compassos a 120 = 16 s (i una cua)");
            auto una = creador::sonaProposta (r, 1, fs);
            comprova (una != nullptr && std::abs ((double) una->L.size() / fs - (4 * 2.0 + 1.5)) < 0.1, "una part sola");
            double e = 0;
            for (float v : una->L) e += v * v;
            comprova (e > 10.0, "se sent");
            float pic = 0; for (float v : tot->L) pic = std::max (pic, std::abs (v));
            comprova (pic <= 0.951f, "sense saturar");
        });
    }
}
