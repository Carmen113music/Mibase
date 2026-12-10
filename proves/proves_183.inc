// 1.83: «He entès» per tocar (encendre i apagar instruments a cada part) i duplicar pistes.
namespace
{
    void proves183()
    {
        using namespace mibase;
        prova ("1.83 Creador: «He entès» encén i apaga instruments a cada part", []
        {
            auto bib = std::make_shared<musics::Biblioteca>();
            auto afegeix = [&] (musics::Rol rol, const char* instrument, std::vector<NotaMsty> notes)
            {
                for (auto* part : { "Intro", "Groove 1", "Groove 2" })
                {
                    musics::Music m;
                    const auto d = mstyDeProva (0, 480, notes);
                    musics::llegeixMsty (d.data(), d.size(), m, true);
                    m.rol = rol; m.estil = "Pop"; m.variant = "Gran"; m.part = part; m.instrument = instrument;
                    bib->musics.push_back (m);
                }
            };
            afegeix (musics::Rol::Bateria, "Drummer", { { 0, 36, 100, 20, 0x40 }, { 240, 38, 100, 20, 0x40 } });
            afegeix (musics::Rol::Baix, "Bass", { { 0, 36, 90, 400, 0x70 } });
            afegeix (musics::Rol::Ritme, "Electric Piano", { { 0, 60, 80, 400, 0x70 } });
            afegeix (musics::Rol::Ritme, "Acoustic Guitar Strum", { { 180, 55, 80, 50, 0x70 } });
            musics::posaActual (bib);
            cancons::Biblioteca b;
            auto p = creador::interpreta ("Una can\xC3\xA7\xC3\xB3 pop amb intro, estrofa i tornada", b);
            std::mt19937 at (5);
            auto r = creador::proposa (b, p, at);
            auto fila = [&] (const char* part) -> creador::FilaEntes
            { for (auto& f : creador::filesEntes (r, p)) if (f.part == part) return f; return {}; };
            auto xip = [&] (const char* part, const char* clau) -> creador::XipEntes
            { for (auto& x : fila (part).xips) if (x.clau == clau) return x; return {}; };
            const auto intro = fila ("Intro");
            std::set<std::string> noms;
            for (auto& x : intro.xips) noms.insert (x.nom);
            comprova (noms.count ("Bateria") && noms.count ("Baix") && noms.count ("Pad") && noms.count ("Piano") && noms.count ("Guitarra") && noms.count ("Cordes"),
                      "a cada part: Bateria, Baix, Pad, Piano, Guitarra i Cordes");
            comprova (xip ("Intro", "bateria").actiu && ! xip ("Intro", "guitarra").actiu, "abans: hi ha bateria, no guitarra");
            comprova (xip ("Intro", "acords").actiu && (xip ("Intro", "acords").nom == "Piano el\xC3\xA8" "ctric" || xip ("Intro", "acords").nom == "Guitarra rasguejada"),
                      "el músic d'acords es diu com el seu instrument (" + xip ("Intro", "acords").nom + ")");
            // a la intro: fora la bateria; el piano elèctric, per una guitarra
            creador::commutaEntes (p, r, "Intro", "bateria", false);
            creador::commutaEntes (p, r, "Intro", "acords", false);
            creador::commutaEntes (p, r, "Intro", "guitarra", true);
            creador::aplicaInstruments (r, p);
            comprova (! xip ("Intro", "bateria").actiu && xip ("Estrofa", "bateria").actiu, "la intro sense bateria; l'estrofa, amb");
            comprova (! xip ("Intro", "acords").actiu && xip ("Intro", "guitarra").actiu, "a la intro, la guitarra en lloc del piano elèctric");
            comprova (! xip ("Estrofa", "guitarra").actiu && xip ("Estrofa", "acords").actiu, "a l'estrofa no canvia res");
            int guitarra = -1;
            for (size_t k = 0; k < r.extres.size(); ++k) if (r.extres[k].nom == "Guitarra") guitarra = (int) k + creador::numPapers;
            comprova (guitarra > 0 && creador::nomMusic (r, guitarra) == "Guitarra", "un músic «Guitarra» (i la seva pista)");
            // el so triat a mà es conserva en tornar a aplicar
            if (guitarra > 0) r.extres[(size_t) (guitarra - creador::numPapers)].so.nom = "El meu so";
            creador::commutaEntes (p, r, "Tornada", "pads", true);
            creador::aplicaInstruments (r, p);
            bool so = false;
            for (auto& e : r.extres) so = so || (e.nom == "Guitarra" && e.so.nom == "El meu so");
            comprova (so && xip ("Tornada", "pads").actiu, "el so triat de la guitarra es queda; el pad entra a la tornada");
            // la bateria torna a la intro
            creador::commutaEntes (p, r, "Intro", "bateria", true);
            creador::aplicaInstruments (r, p);
            comprova (xip ("Intro", "bateria").actiu, "la bateria torna a la intro");
            musics::posaActual (nullptr);
        });

        prova ("1.83 Creador: encendre a una part el que la frase treia de tota la cançó", []
        {
            cancons::Biblioteca b;
            auto p = creador::interpreta ("Una can\xC3\xA7\xC3\xB3 sense bateria.", b);
            std::mt19937 at (2);
            auto r = creador::proposa (b, p, at);
            std::string g;
            for (auto& x : p.global.sense) g += x + ",";
            for (auto& [n, pp] : p.parts) { g += " " + n + ":"; for (auto& x : pp.sense) g += x + ","; }
            creador::commutaEntes (p, r, "Tornada", "bateria", true);
            for (auto& [n, pp] : p.parts) { g += " " + n + ":"; for (auto& x : pp.sense) g += x + ","; }
            creador::aplicaInstruments (r, p);
            bool intro = true, tornada = false;
            for (auto& pt : r.parts)
            {
                if (pt.nom == "Intro") intro = creador::tocaALaPart (r, creador::PaperBateria, pt) && ! creador::calla (r, creador::PaperBateria);
                if (pt.nom == "Tornada") tornada = creador::tocaALaPart (r, creador::PaperBateria, pt) && ! creador::calla (r, creador::PaperBateria);
            }
            std::string parts;
            for (auto& pt : r.parts) parts += pt.nom + (pt.calla[creador::PaperBateria] ? "(x) " : " ");
            comprova (! intro && tornada, "bateria només a la tornada (" + parts + "; font " + r.fonts[creador::PaperBateria] + "; " + g + ")");
        });

        prova ("1.83 Edició: duplicar una pista (ids nous)", []
        {
            Projecte p;
            auto& t = edicio::afegeixPista (p, "Guitarra", "audio");
            Insert ins; ins.id = edicio::idNou (p, 'i'); ins.nom = "Reverb";
            t.inserts.push_back (ins);
            Automatitzacio a; a.id = edicio::idNou (p, 'a'); a.objectiu = "insert:" + ins.id + ":mix";
            t.autos.push_back (a);
            const int c = edicio::duplicaPista (p, 0);
            comprova (c == 1 && p.pistes.size() == 2, "la còpia, just a sota");
            const auto& d = p.pistes[1];
            comprova (d.id != p.pistes[0].id && d.nom == "Guitarra (c\xC3\xB2pia)", "id i nom nous");
            comprova (d.inserts.size() == 1 && d.inserts[0].id != ins.id && d.autos[0].objectiu == "insert:" + d.inserts[0].id + ":mix", "l'efecte, amb id nou, i l'automatització el segueix");
        });
    }
}
