// 1.128: «a l'estil de…», «semblant a…»: les cançons i grups de referència, amb fidelitat
namespace
{
    void proves1128()
    {
        prova ("Creador: cançons i grups de referència a la frase, amb fidelitat (1.128)", []
        {
            namespace cr = mibase::creador;
            mibase::cancons::Biblioteca b;
            auto fitxa = [] (const std::string& fitxer, const std::string& grup, const std::string& titol, double bpm,
                             std::vector<std::pair<std::string, int>> parts)
            {
                mibase::cancons::Fitxa f;
                f.fitxer = fitxer; f.meta.grup = grup; f.meta.titol = titol; f.analitzada = true; f.bpm = bpm; f.revisada = true;
                int c = 0;
                for (auto& [n, k] : parts) { mibase::lector::Seccio s; s.nom = n; s.compasIni = c; s.compasFi = c + k; c += k; s.graus = { "I", "V", "vi", "IV" }; f.seccions.push_back (s); }
                return f;
            };
            const std::vector<std::pair<std::string, int>> normal { { "Intro", 4 }, { "Estrofa", 16 }, { "Tornada", 16 }, { "Final", 4 } };
            for (int i = 0; i < 12; ++i)
                b.cancons.push_back (fitxa ("D:/M/a" + std::to_string (i) + ".mp3", "Altres", "Tema " + std::to_string (i), 90.0 + i, normal));
            b.cancons.push_back (fitxa ("D:/M/clicks.mp3", "Carmen 113", "Clicks", 142.0, { { "Intro", 8 }, { "Estrofa", 12 }, { "C", 6 }, { "Tornada", 8 }, { "Final", 8 } }));
            b.cancons.push_back (fitxa ("D:/M/cp1.mp3", "Coldplay", "Yellow", 87.0, normal));
            b.cancons.push_back (fitxa ("D:/M/cp2.mp3", "Coldplay", "Clocks", 131.0, normal));
            auto vals = fitxa ("D:/M/vals.mp3", "Coldplay", "Vals Trist", 100.0, normal); vals.tempsPerCompas = 3; b.cancons.push_back (vals);

            auto p = cr::interpreta ("una cançó a l'estil de Coldplay i semblant a Clicks, o billie eilish", b);
            comprova (p.referencies.size() == 3, "Coldplay (2 de 4/4) i Clicks: " + std::to_string (p.referencies.size()));
            comprova (std::find (p.referencies.begin(), p.referencies.end(), "D:/M/vals.mp3") == p.referencies.end(), "la de 3/4 no hi va");
            bool billie = false;
            for (auto& x : p.noTrobades) billie = billie || x == "billie eilish";
            comprova (billie, "avisa que «billie eilish» no hi és");
            comprova (cr::interpreta ("una balada estil indie amb la tornada canyera", b).noTrobades.empty(), "una frase sense noms no avisa de res");
            comprova (cr::interpreta ("una cancó molt clicks", b).referencies.empty(), "una paraula sola sense «estil de» no és referència");

            // fidelitat al màxim: el tempo i l'estructura de Clicks
            auto q = cr::interpreta ("semblant a Clicks", b);
            q.fidelitat = 1.0;
            const auto w = cr::pesos (b, q);
            double altres = 0.0;
            for (size_t i = 0; i < 12; ++i) altres += w[i];
            comprova (altres == 0.0 && w[12] > 0.0, "fidel al 100 %: només compta Clicks");
            std::mt19937 at (7);
            const auto r = cr::proposa (b, q, at, nullptr);
            comprova (std::abs (r.bpm - 142.0) <= 1.0, "el tempo de Clicks: " + std::to_string (r.bpm));
            bool tecC = false;
            for (auto& pt : r.parts) tecC = tecC || pt.nom == "C";
            comprova (tecC, "l'estructura de Clicks (amb la C)");
            q.fidelitat = 0.0;
            const auto w0 = cr::pesos (b, q);
            comprova (w0[0] > 0.0 && w0[12] > w0[0], "fidelitat 0: totes compten, Clicks una mica més");
        });
    }
}
namespace
{
    void proves1129()
    {
        prova ("Creador: tria instruments sol, amb constància; guitarres rítmica, arpegiada i power; efectes a les pistes (1.129)", []
        {
            using namespace mibase;
            cancons::Biblioteca b;
            int ambAuto = 0, constants = 0, total = 0, power = 0, senseFrase = 0;
            bool pistesBe = true, padsMal = false, nomesMal = false;
            for (unsigned s = 1; s <= 30; ++s)
            {
                std::mt19937 at (s);
                const auto r = creador::proposa (b, creador::interpreta (s % 2 ? "una canco canyera de rock" : "una balada intima", b), at);
                int n = 0;
                for (size_t k = 0; k < r.extres.size(); ++k)
                {
                    const auto& e = r.extres[k];
                    if (! e.autom) continue;
                    ++n; ++total;
                    // constància: o a totes, o a 2 o més parts amb l'estrofa o la tornada
                    int vegades = 0; bool principal = false;
                    for (auto& pt : r.parts)
                        if (e.parts.empty() || std::find (e.parts.begin(), e.parts.end(), pt.nom) != e.parts.end())
                            { ++vegades; principal = principal || pt.nom == "Estrofa" || pt.nom == "Tornada"; }
                    if (vegades >= 2 && principal) ++constants;
                    if (creador::tipusGuitarra (r, creador::numPapers + (int) k) == 2) ++power;
                }
                if (n > 0) ++ambAuto;
                if (s <= 6 && n > 0)
                {
                    Projecte p;
                    creador::passaAPistes (p, r, 1.0, std::vector<Pista> ((size_t) creador::numMusics (r)), true);
                    for (size_t k = 0; k < r.extres.size(); ++k)
                    {
                        if (! r.extres[k].autom) continue;
                        const int paper = creador::numPapers + (int) k;
                        for (auto& t : p.pistes)
                        {
                            if (t.nom != creador::nomMusic (r, paper)) continue;
                            pistesBe = pistesBe && ! t.inserts.empty();
                            if (creador::tipusGuitarra (r, paper) == 2)
                            {
                                bool rackOk = false, formaOk = true;
                                for (auto& x : t.inserts) rackOk = rackOk || x.plugin == guitarrack::idPlugin;
                                for (auto& cl : t.clips) for (auto& bl : cl.blocs) if (! bl.patro.empty()) formaOk = formaOk && bl.forma == "power";
                                pistesBe = pistesBe && rackOk && formaOk;
                            }
                        }
                    }
                }
                std::mt19937 a2 (s);
                for (auto& e : creador::proposa (b, creador::interpreta ("una balada sense pads", b), a2).extres) padsMal = padsMal || (e.autom && e.rol == 1);
                std::mt19937 a3 (s);
                for (auto& e : creador::proposa (b, creador::interpreta ("una cancó només amb baix i bateria", b), a3).extres) nomesMal = nomesMal || e.autom;
                (void) senseFrase;
            }
            comprova (ambAuto >= 15, "sovint hi afegeix instruments sense demanar-los: " + std::to_string (ambAuto) + " de 30");
            comprova (constants == total, "cap instrument que surti només un moment: " + std::to_string (constants) + "/" + std::to_string (total));
            comprova (power >= 3, "a les canyeres, guitarres de power chords: " + std::to_string (power));
            comprova (pistesBe, "a les pistes: amb efectes; la power, amb Guitar Rack i blocs en power chords");
            comprova (! padsMal, "«sense pads»: cap pad");
            comprova (! nomesMal, "«només amb...»: no hi afegeix res");
        });
    }
}
