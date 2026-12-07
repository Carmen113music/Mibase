// 1.76: barrejar la biblioteca i els músics per instrument, formes d'acord de Jammer i transicions del baix.
namespace
{
    // Un .vt mínim: el bloc 1 (major) i el 2 (menor), una posició cadascun
    std::vector<uint8_t> vtDeProva()
    {
        std::vector<uint8_t> d;
        auto bloc = [&] (int tag, const std::vector<uint8_t>& v)
        {
            d.push_back (0x79); d.push_back ((uint8_t) (tag & 0xFF)); d.push_back ((uint8_t) (tag >> 8)); d.push_back (0x79);
            const uint32_t n = (uint32_t) v.size();
            for (int k = 0; k < 4; ++k) d.push_back ((uint8_t) (n >> (8 * k)));
            d.insert (d.end(), v.begin(), v.end());
        };
        auto veu = [&] (int prio, int marge, int base, std::vector<uint8_t> iv)
        {
            bloc (4500, { 'B', 'v', 'o', 0 });
            bloc (4502, { (uint8_t) prio });
            bloc (4503, { (uint8_t) marge });
            bloc (4504, { (uint8_t) iv.size() });
            iv.resize (8, 0);
            bloc (4505, iv);
            bloc (4507, { (uint8_t) base });
            bloc (4501, { 'E', 'v', 'o', 0 });
        };
        bloc (3500, { 'B', 'v', 't', 0 });
        bloc (3504, { 40 });
        bloc (4002, { 6, 1, 2, 1, 0, 7, 0, 3, 0, 1, 1, 1 });
        veu (3, 12, 36, { 0, 7, 12, 16, 19, 24 });    // la de Mi (arrel a la 6a corda)
        veu (1, 24, 48, { 0, 4, 7, 12 });             // una de més amunt
        bloc (4002, { 1, 1, 2, 1, 0, 0, 0, 0, 0, 1, 1, 1 });
        veu (3, 12, 36, { 0, 7, 12, 15, 19, 24 });
        bloc (4002, { 255, 255 });
        veu (3, 12, 36, { 0, 7, 12 });
        return d;
    }

    void proves176()
    {
        using namespace mibase;
        prova ("1.76 Músics: les formes d'acord de Jammer", []
        {
            const auto d = vtDeProva();
            musics::JocVeus j;
            comprova (musics::llegeixVt (d.data(), d.size(), "Guitar (root+chord)", j), "es llegeix");
            comprova (j.major.size() == 2 && j.menor.size() == 1, "dues posicions de major i una de menor (el bloc 3 no compta)");
            musics::Biblioteca b;
            b.veus.push_back (j);
            const auto la = musics::notesAcord (b, "Guitar (root+chord)", 9, false);   // La: arrel a 45 (6a corda, 5è trast)
            comprova (la.size() == 6 && la[0] == 45 && la[3] == 61, "La major com una guitarra");
            const auto dom = musics::notesAcord (b, "guitar (ROOT+chord)", 0, false);   // Do: 48 no hi cap a 36+12 → la de dalt
            comprova (dom.size() == 4 && dom[0] == 48 && dom[1] == 52, "Do major, la posició de dalt");
            const auto mim = musics::notesAcord (b, "Guitar (root+chord)", 4, true);
            comprova (mim.size() == 6 && mim[0] == 40 && mim[3] == 55, "Mi menor");
            comprova (musics::notesAcord (b, "Keyboard (small)", 4, true).empty(), "sense aquell joc ni el de per defecte: res");
            // es desa i es torna a llegir (format 2), i el músic recorda el seu joc
            musics::Music m;
            m.estil = "Rock"; m.variant = "X"; m.part = "Groove 1"; m.instrument = "Guitar"; m.veus = "Guitar (root+chord)";
            m.patrons.push_back ({});
            m.patrons[0].notes.push_back ({});
            b.musics.push_back (m);
            musics::Biblioteca b2;
            comprova (musics::llegeix (musics::desa (b), b2) && b2.veus.size() == 1 && b2.veus[0].major.size() == 2 && b2.veus[0].minima == 40
                      && b2.musics.size() == 1 && b2.musics[0].veus == "Guitar (root+chord)", "format propi 2");
            // «la tria el músic» d'una guitarra fa servir la forma
            musics::Nota n;
            n.tipus = musics::Tipus::Lliure; n.nota = 48;
            musics::Context c;
            c.bib = &b;
            std::vector<int> v;
            musics::adapta (n, 0, musics::Rol::Ritme, { 9, false }, c, v, "Guitar (root+chord)");
            comprova (v.size() == 6 && v[0] == 45, "la guitarra toca el La de la 6a corda");
        });

        prova ("1.76 Músics: les transicions del baix pel nom", []
        {
            std::string vel;
            bool sw = true;
            comprova (musics::esTransicio ("-- Bass Medium Transitions.jsty", vel, sw) && vel == "Medium" && ! sw, "Medium recte");
            comprova (musics::esTransicio ("C:/x/-- Bass Slow Sync Transitions.swing.jsty", vel, sw) && vel == "Slow Sync" && sw, "Slow Sync amb swing");
            comprova (! musics::esTransicio ("-- Bass Fast Transitions.swing 6-8.jsty", vel, sw), "6/8: no");
            comprova (! musics::esTransicio ("Rock.Upbeat.Groove.Bass.01.jsty", vel, sw), "un groove no és una transició");
        });

        prova ("1.76 Creador: bateria de la biblioteca i baix d'una banda (i a l'inrevés)", []
        {
            auto bib = std::make_shared<musics::Biblioteca>();
            auto afegeix = [&] (musics::Rol rol, const char* variant, const char* part, std::vector<NotaMsty> notes)
            {
                musics::Music m;
                const auto d = mstyDeProva (0, 480, notes);
                musics::llegeixMsty (d.data(), d.size(), m, true);
                m.rol = rol; m.estil = "Rock"; m.variant = variant; m.part = part; m.instrument = rol == musics::Rol::Baix ? "Bass" : rol == musics::Rol::Ritme ? "Guitar" : "Drummer";
                bib->musics.push_back (m);
            };
            for (auto* part : { "Groove 1", "Groove 2" })
            {
                afegeix (musics::Rol::Bateria, "A", part, { { 0, 36, 100, 20, 0x40 }, { 240, 38, 100, 20, 0x40 }, { 360, 36, 100, 20, 0x40 } });
                afegeix (musics::Rol::Baix, "A", part, { { 0, 36, 90, 100, 0x70 }, { 120, 36, 90, 100, 0x70 }, { 240, 36, 90, 100, 0x70 }, { 360, 36, 90, 100, 0x70 } });
                afegeix (musics::Rol::Ritme, "B", part, { { 0, 48, 80, 200, 0xB0 } });
                afegeix (musics::Rol::Bateria, "B", part, { { 0, 36, 100, 20, 0x40 } });
                afegeix (musics::Rol::Baix, "B", part, { { 0, 36, 90, 400, 0x70 } });
            }
            musics::posaActual (bib);
            creador::Proposta r;
            r.bpm = 110.0; r.to = 0;
            creador::Part pt; pt.nom = "Estrofa"; pt.compassos = 8; pt.graus = { "I", "IV", "V", "I" }; pt.intensitat = 1;
            r.parts = { pt };
            r.banda = "Rock|A";
            // tot de la banda A: bateria i baix (i res d'acords: A no en té)
            auto n = creador::notesDeBanda (r, -1);
            int bat = 0, baix = 0, ac = 0;
            for (auto& x : n) { bat += x.rol == musics::Rol::Bateria; baix += x.rol == musics::Rol::Baix; ac += x.rol == musics::Rol::Ritme; }
            comprova (bat > 0 && baix > 0 && ac == 0, "la banda A: bateria i baix");
            // la bateria de la biblioteca, el baix de A i els acords de B
            r.fonts = { "-", "", "Rock|B" };
            n = creador::notesDeBanda (r, -1);
            bat = baix = ac = 0;
            for (auto& x : n) { bat += x.rol == musics::Rol::Bateria; baix += x.rol == musics::Rol::Baix; ac += x.rol == musics::Rol::Ritme; }
            comprova (bat == 0 && baix > 0 && ac > 0, "biblioteca + baix de A + acords de B");
            comprova (creador::fontDe (r, creador::PaperBateria).empty() && creador::fontDe (r, creador::PaperAcords) == "Rock|B", "d'on ve cada cosa");
            comprova (creador::descripcioBanda (r).find ("Bateria: biblioteca") != std::string::npos, "la descripció ho diu");
            // sona (la bateria de la biblioteca és el groove bàsic si no hi ha cançons)
            cancons::Biblioteca cb;
            creador::Peticio p;
            std::mt19937 at (1);
            creador::dauGroove (r, cb, p, at);
            auto so = creador::sonaProposta (r, -1, 22050.0);
            float pic = 0.0f;
            if (so != nullptr) for (float v : so->L) pic = std::max (pic, std::abs (v));
            comprova (so != nullptr && pic > 0.05f, "sona la barreja");
            // la bateria de B i el baix de la biblioteca: el baix segueix el bombo de B (només a l'1)
            r.fonts = { "Rock|B", "-", "-" };
            n = creador::notesDeBanda (r, -1);
            baix = 0;
            for (auto& x : n) baix += x.rol == musics::Rol::Baix;
            comprova (baix == 0, "el baix no ve de cap banda");
            const auto bx = creador::baixDePart (r, 0, nullptr);
            lector::Graella g {};
            g[lector::Bombo][0] = 100;
            std::vector<lector::Graella> bombos (8, g);
            const auto bx2 = creador::baixDePart (r, 0, &bombos);
            int atacs = 0;
            for (auto& c : bx2) for (int st = 1; st < 14; ++st) atacs += c.second[(size_t) st];
            comprova (atacs == 0, "amb el bombo només a l'1, el baix aguanta la nota");
            musics::posaActual (nullptr);
        });

        prova ("1.76 Creador: transicions del baix abans dels canvis d'acord", []
        {
            auto bib = std::make_shared<musics::Biblioteca>();
            musics::Music m;
            const auto d = mstyDeProva (0, 480, { { 0, 36, 90, 400, 0x70 } });
            musics::llegeixMsty (d.data(), d.size(), m, true);
            m.rol = musics::Rol::Baix; m.estil = "Rock"; m.variant = "A"; m.part = "Groove 1"; m.instrument = "Bass";
            bib->musics.push_back (m);
            musics::Music t;
            const auto dt = mstyDeProva (0, 180, { { 0, 36, 90, 59, 0xB0 }, { 60, 36, 90, 59, 0xB0 }, { 120, 36, 90, 59, 0xB0 } });
            musics::llegeixMsty (dt.data(), dt.size(), t, true);
            t.rol = musics::Rol::Baix; t.estil = "--"; t.variant = "Medium"; t.part = "Transicio"; t.instrument = "recte";
            bib->musics.push_back (t);
            musics::posaActual (bib);
            comprova (musics::bandes (*bib).size() == 1, "les transicions no són una banda");
            creador::Proposta r;
            r.bpm = 110.0; r.to = 0;
            creador::Part pt; pt.nom = "Estrofa"; pt.compassos = 16; pt.graus = { "I", "IV", "V", "vi" }; pt.intensitat = 1;
            r.parts = { pt };
            r.banda = "Rock|A";
            const auto n = creador::notesDeBanda (r, -1);
            int camins = 0, bons = 0;
            for (size_t i = 0; i < n.size(); ++i)
            {
                const auto& x = n[i];
                if (x.rol != musics::Rol::Baix || x.tick % 480 != 420) continue;   // l'última nota d'una transició
                ++camins;
                const int compas = (int) (x.tick / 480);
                // l'acord següent: I IV V vi (un per compàs) → Do Fa Sol La; la nota és mig to per sota o per sobre
                static const int arrels[4] = { 0, 5, 7, 9 };
                const int seg = arrels[(compas + 1) % 4];
                const int d1 = ((x.nota - seg) % 12 + 12) % 12;
                bons += (d1 == 1 || d1 == 11);
            }
            comprova (camins >= 2, "hi ha transicions (" + std::to_string (camins) + ")");
            comprova (bons == camins, "acaben a mig to de l'acord següent");
            for (auto& x : n) comprova (x.nota >= 28 && x.nota <= 64, "dins del registre del baix");
            musics::posaActual (nullptr);
        });
    }
}
