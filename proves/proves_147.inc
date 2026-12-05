// 1.47: el Song Creator (primera versió): entendre la frase i proposar l'esquelet.
#include "mibase/Creador.h"

namespace
{
    namespace creador147
    {
        mibase::cancons::Biblioteca biblioteca()
        {
            using namespace mibase;
            cancons::Biblioteca b;
            b.estils = { "Indie espa\xC3\xB1ol", "Hard rock" };
            auto canco = [&] (const std::string& nom, const std::string& estil, std::vector<std::string> etiq, double bpm, int to, bool menor,
                              std::vector<std::tuple<std::string, int, std::string>> parts)
            {
                cancons::Fitxa f;
                f.fitxer = "C:/M/" + nom + ".mp3";
                f.estils = { estil };
                f.etiquetes = etiq;
                f.analitzada = true;
                f.revisada = true;
                f.bpm = bpm; f.to = to; f.menor = menor;
                int c = 0;
                for (auto& [n, llarg, graus] : parts)
                {
                    lector::Seccio s;
                    s.nom = n; s.compasIni = c; s.compasFi = c + llarg; c += llarg;
                    size_t a = 0;
                    while (a < graus.size())
                    {
                        size_t e = graus.find (' ', a);
                        if (e == std::string::npos) e = graus.size();
                        if (e > a) s.graus.push_back (graus.substr (a, e - a));
                        a = e + 1;
                    }
                    f.seccions.push_back (s);
                }
                b.cancons.push_back (f);
            };
            for (int i = 0; i < 4; ++i)
                canco ("himne" + std::to_string (i), "Indie espa\xC3\xB1ol", { "canyera", "himne" }, 150 + i * 4, 2, false,
                       { { "Intro", 8, "I V" }, { "Estrofa", 16, "I V vi IV" }, { "Pont", 2, "IV" }, { "Pont", 8, "ii IV" }, { "Tornada", 16, "IV I V vi" }, { "Final", 4, "I" } });
            for (int i = 0; i < 4; ++i)
                canco ("balada" + std::to_string (i), "Indie espa\xC3\xB1ol", { "intima", "balada" }, 76 + i * 3, 9, true,
                       { { "Estrofa", 16, "i bVI bIII bVII" }, { "Tornada", 16, "bVI bVII i" } });
            canco ("rock", "Hard rock", { "canyera" }, 130, 4, true, { { "Estrofa", 16, "i bVII" }, { "Tornada", 8, "bVI bVII" } });
            return b;
        }
    }

    void proves147()
    {
        using namespace mibase;

        prova ("1.47 Creador: entén la frase (estil, etiquetes, part concreta, tempo)", []
        {
            const auto b = creador147::biblioteca();
            const auto p = creador::interpreta ("Vull una can\xC3\xA7\xC3\xB3 rollo indie espa\xC3\xB1ol, for\xC3\xA7" "a canyera, que soni a himne d'estadi, "
                                                "per\xC3\xB2 alhora amb una intro \xC3\xADntima de piano i veus", b);
            comprova (p.estils.size() == 1 && p.estils[0] == "Indie espa\xC3\xB1ol", "estil: Indie español");
            auto valor = [&] (const std::string& t) { for (auto& [x, v] : p.etiquetes) if (x == t) return v; return -9.0; };
            comprova (valor ("canyera") > 0.8, "#canyera, «força»");
            comprova (valor ("himne") > 0.5 && valor ("estadi") > 0.5, "#himne i #estadi (encara que #estadi no sigui a la biblioteca)");
            comprova (valor ("intima") == -9.0, "«íntima» és de la intro, no de tota la cançó");
            comprova (p.parts.count ("Intro") && p.parts.at ("Intro").intensitat < 0.0, "intro íntima");
            if (p.parts.count ("Intro"))
            {
                const auto& ins = p.parts.at ("Intro").instruments;
                comprova (std::find (ins.begin(), ins.end(), "piano") != ins.end() && std::find (ins.begin(), ins.end(), "veus") != ins.end(), "piano i veus a la intro");
            }
            const auto q = creador::interpreta ("una balada lenta, gens canyera, i una tornada sense bateria", b);
            auto v2 = [&] (const std::string& t) { for (auto& [x, v] : q.etiquetes) if (x == t) return v; return -9.0; };
            comprova (v2 ("balada") > 0.0 && v2 ("canyera") < 0.0, "balada sí, gens canyera");
            comprova (q.tempo < 0.3, "lenta");
            comprova (q.parts.count ("Tornada") && q.parts.at ("Tornada").sense == std::vector<std::string> { "bateria" }, "tornada sense bateria");
            comprova (creador::quantesAmb (b, "canyera") == 5 && creador::quantesAmb (b, "estadi") == 0, "quantes cançons té cada etiqueta");
        });

        prova ("1.47 Creador: la proposta segueix les cançons que encaixen", []
        {
            const auto b = creador147::biblioteca();
            std::mt19937 atzar (7);
            auto p = creador::interpreta ("indie espa\xC3\xB1ol molt canyera, himne", b);
            const auto r = creador::proposa (b, p, atzar);
            comprova (r.cancons == 9 && r.avis.empty(), "9 cançons hi compten");
            comprova (r.bpm >= 120.0 && r.bpm <= 170.0, "tempo de les canyeres: " + std::to_string (r.bpm));
            comprova (! r.menor && r.to == 2, "tonalitat de les canyeres (D major)");
            bool hiHaTornada = false, curta = false;
            for (auto& pt : r.parts) { hiHaTornada = hiHaTornada || pt.nom == "Tornada"; curta = curta || pt.compassos <= 2; }
            comprova (hiHaTornada && ! curta, "estructura sense trossets de 2 compassos");
            for (auto& pt : r.parts)
                if (pt.nom == "Tornada") comprova (pt.acords == std::vector<std::string> { "G", "D", "A", "Bm" }, "tornada: IV I V vi en D = G D A Bm");
            // més lenta / més ràpida
            p.tempo = 0.0;
            creador::Proposta lenta = r; creador::tornaTempo (lenta, b, p);
            p.tempo = 1.0;
            creador::Proposta rapida = r; creador::tornaTempo (rapida, b, p);
            comprova (lenta.bpm < rapida.bpm, "el control de tempo va de més lenta a més ràpida");
            // íntima: les balades
            std::mt19937 a2 (3);
            const auto pi = creador::interpreta ("indie espa\xC3\xB1ol molt \xC3\xADntima, gens canyera", b);
            const auto ri = creador::proposa (b, pi, a2);
            comprova (ri.menor && ri.bpm < 100.0, "íntima: menor i lenta (" + std::to_string (ri.bpm) + (ri.menor ? " menor" : " major") + ")");
        });

        prova ("1.47 Biblioteca: un valor estrany no fa perdre la biblioteca", []
        {
            // un número que no és un número (NaN) es desa com a «null»: abans, en tornar-lo a llegir es perdia tota la biblioteca
            cancons::Biblioteca b;
            b.estils = { "Rock" };
            for (int i = 0; i < 3; ++i)
            {
                cancons::Fitxa f;
                f.fitxer = "C:/M/" + std::to_string (i) + ".mp3";
                f.estils = { "Rock" };
                f.etiquetes = { "canyera" };
                f.revisada = true;
                f.analitzada = true;
                f.bpm = i == 1 ? std::nan ("") : 120.0;
                f.seguretatBpm = std::nanf ("");
                f.energia = { 0.5f, std::nanf (""), 0.7f };
                f.acords.push_back ({ 0.0, 0.5, 2, false, std::nanf (""), -1 });
                lector::Seccio sc; sc.nom = "Estrofa"; sc.compasIni = 0; sc.compasFi = 8; sc.energia = std::nanf ("");
                f.seccions = { sc };
                b.cancons.push_back (f);
            }
            const auto text = cancons::desa (b);
            comprova (text.find ("null") != std::string::npos, "els NaN es desen com a null");
            const auto l = cancons::llegeix (text);
            comprova (l.has_value() && l->cancons.size() == 3, "es llegeixen totes les cançons");
            if (l)
            {
                comprova (l->cancons[1].analitzada && l->cancons[1].bpm == 0.0 && l->cancons[1].revisada && l->cancons[1].etiquetes.size() == 1, "el valor estrany passa a 0 i la resta es manté");
                comprova (l->cancons[0].energia.size() == 3 && l->cancons[0].seccions.size() == 1, "energia i parts");
            }
            // un camp d'un tipus inesperat
            const auto rar = cancons::llegeix ("{\"cancons\":[{\"fitxer\":\"a.mp3\",\"analitzada\":true,\"bpm\":\"cent\",\"etiquetes\":[\"x\",3],\"seccions\":[{\"nom\":\"Estrofa\",\"ini\":null,\"fi\":8}],"
                                               "\"veu\":{\"Estrofa\":[1,null,2,3,4,5,[1,2],[],[],[]]}},{\"fitxer\":\"b.mp3\"}]}");
            comprova (rar.has_value() && rar->cancons.size() == 2 && rar->cancons[0].etiquetes == std::vector<std::string> { "x" }, "tipus estranys: es llegeix igualment");
            // un text mal codificat (UTF-8 trencat) no impedeix desar
            cancons::Biblioteca m;
            cancons::Fitxa f;
            f.fitxer = "C:/M/Mal\xE9s.mp3";   // Latin-1, no UTF-8
            f.meta.titol = "Can\xE7\xF3";
            m.cancons.push_back (f);
            bool desat = true;
            std::string t2;
            try { t2 = cancons::desa (m); } catch (...) { desat = false; }
            comprova (desat && cancons::llegeix (t2).has_value(), "un nom mal codificat es desa igualment");
            comprova (! cancons::llegeix ("{ aixo no es json").has_value(), "un fitxer que no és JSON es rebutja");
        });

        prova ("1.47 Creador: cadenats, dau, preferències i acords en una tonalitat", []
        {
            auto b = creador147::biblioteca();
            std::mt19937 atzar (11);
            auto p = creador::interpreta ("indie espa\xC3\xB1ol canyera", b);
            auto r = creador::proposa (b, p, atzar);
            r.cadenatTempo = true; r.bpm = 99.0;
            r.cadenatTon = true; r.to = 7; r.menor = false;
            creador::reescriuAcords (r);
            r.cadenatEstructura = true;
            const auto partsAbans = r.parts.size();
            const auto r2 = creador::proposa (b, p, atzar, &r);
            comprova (r2.bpm == 99.0 && r2.to == 7 && r2.parts.size() == partsAbans, "el que té cadenat no es toca");
            comprova (creador::acordDeGrau ("bVII", 2, false) == "C" && creador::acordDeGrau ("vi", 2, false) == "Bm" && creador::acordDeGrau ("i", 9, true) == "Am"
                      && creador::acordDeGrau ("bIII", 9, true) == "C" && creador::acordDeGrau ("x", 0, false).empty(), "graus a acords");
            // si a l'estil marquen «no» la progressió de la tornada, no surt mai
            cancons::marcaPreferencia (b, "Indie espa\xC3\xB1ol", "Progressi\xC3\xB3|Tornada|IV I V vi", -1);
            bool surt = false;
            for (int i = 0; i < 20; ++i)
            {
                const auto x = creador::proposa (b, p, atzar);
                for (auto& pt : x.parts)
                    if (pt.nom == "Tornada" && pt.graus == std::vector<std::string> { "IV", "I", "V", "vi" }) surt = true;
            }
            comprova (! surt, "la progressió marcada amb «no» no surt");
            // sense biblioteca: proposta genèrica amb avís
            cancons::Biblioteca buida;
            const auto g = creador::proposa (buida, creador::interpreta ("rock", buida), atzar);
            comprova (! g.parts.empty() && ! g.avis.empty(), "sense cançons: proposta genèrica amb avís");
        });
    }
}
