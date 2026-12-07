// 1.75: els músics (estils de Jammer) al Creador. Les proves fan servir un .msty fet a mà (cap patró de veritat).
namespace
{
    // Un fitxer .msty mínim: un patró d'un compàs escrit sobre «arrel», amb les notes donades
    struct NotaMsty { int tick, nota, vel, dur, flag; };
    std::vector<uint8_t> mstyDeProva (int arrel, int llargada, const std::vector<NotaMsty>& notes, const char* so = "Fingered Bass")
    {
        std::vector<uint8_t> d;
        auto bloc = [&] (int tag, const std::vector<uint8_t>& v)
        {
            d.push_back (0x79); d.push_back ((uint8_t) (tag & 0xFF)); d.push_back ((uint8_t) (tag >> 8)); d.push_back (0x79);
            const uint32_t n = (uint32_t) v.size();
            for (int k = 0; k < 4; ++k) d.push_back ((uint8_t) (n >> (8 * k)));
            d.insert (d.end(), v.begin(), v.end());
        };
        auto u32 = [] (uint32_t x) { return std::vector<uint8_t> { (uint8_t) x, (uint8_t) (x >> 8), (uint8_t) (x >> 16), (uint8_t) (x >> 24) }; };
        bloc (1006, { 1, 0 });
        std::string s (so);
        bloc (1504, std::vector<uint8_t> (s.begin(), s.end()));
        bloc (2502, { 'R', 'i', 'f', 'f', 0 });
        bloc (2503, { 20 });
        bloc (2505, u32 ((uint32_t) llargada));
        bloc (2512, { (uint8_t) arrel });
        std::vector<uint8_t> ev;
        for (auto& x : notes)
        {
            auto t = u32 ((uint32_t) x.tick);
            ev.insert (ev.end(), t.begin(), t.end());
            ev.push_back (0x90); ev.push_back ((uint8_t) x.nota); ev.push_back ((uint8_t) x.vel);
            ev.push_back ((uint8_t) (x.dur & 0xFF)); ev.push_back ((uint8_t) (x.dur >> 8));
            ev.push_back ((uint8_t) x.flag); ev.push_back (0); ev.push_back (0); ev.push_back (0x24);
            for (int k = 0; k < 3; ++k) ev.push_back (0);
        }
        auto fi = u32 ((uint32_t) llargada);   // el final del patró (no és una nota)
        ev.insert (ev.end(), fi.begin(), fi.end());
        ev.push_back (0xFC); for (int k = 0; k < 11; ++k) ev.push_back (k == 2 ? 1 : 0);
        bloc (2560, ev);
        return d;
    }

    void proves175()
    {
        using namespace mibase;
        prova ("1.75 Músics: el nom del fitxer", []
        {
            musics::Music m;
            comprova (musics::llegeixNom ("C:/x/Rock.70's Rock 'n Roll.Groove 1.Guitar.01.msty", m), "s'entén");
            comprova (m.estil == "Rock" && m.variant == "70's Rock 'n Roll" && m.part == "Groove 1" && m.instrument == "Guitar" && m.numero == 1, "les parts del nom");
            comprova (! musics::llegeixNom ("-- Default Drummer.msty", m), "els de per defecte no");
            musics::Rol r;
            comprova (musics::rolDeCarpeta ("Bass Players", r) && r == musics::Rol::Baix, "la carpeta del baix");
        });

        prova ("1.75 Músics: llegeix un .msty (patró, arrel, notes i tipus)", []
        {
            const auto d = mstyDeProva (9, 960, { { 0, 33, 92, 56, 0x70 }, { 120, 40, 90, 50, 0x70 }, { 240, 36, 80, 40, 0x71 }, { 360, 36, 70, 30, 0xB0 }, { 2000, 33, 90, 10, 0x70 } });
            musics::Music m;
            comprova (musics::llegeixMsty (d.data(), d.size(), m, false), "es llegeix");
            comprova (m.rol == musics::Rol::Baix, "és un baix (pel so)");
            comprova (m.patrons.size() == 1 && m.patrons[0].llargada == 960 && m.patrons[0].arrel == 9, "un patró de 2 compassos sobre La");
            comprova (m.patrons[0].notes.size() == 4, "4 notes (la de fora del patró i el final no compten)");
            comprova (m.patrons[0].notes[0].tipus == musics::Tipus::Grau && m.patrons[0].notes[2].tipus == musics::Tipus::Cromatica
                      && m.patrons[0].notes[3].tipus == musics::Tipus::Lliure, "els tipus de nota");
            // desar i tornar a llegir
            musics::Biblioteca b;
            musics::llegeixNom ("Rock.Prova.Groove 1.Bass.01.msty", m);
            b.musics.push_back (m);
            musics::Biblioteca b2;
            comprova (musics::llegeix (musics::desa (b), b2), "el format propi es llegeix");
            comprova (b2.musics.size() == 1 && b2.musics[0].variant == "Prova" && b2.musics[0].patrons[0].notes.size() == 4
                      && b2.musics[0].patrons[0].notes[1].nota == 40 && b2.musics[0].rol == musics::Rol::Baix, "igual que abans");
        });

        prova ("1.75 Músics: les notes segueixen l'acord", []
        {
            musics::Context c;   // Do major
            std::vector<int> v;
            musics::Nota n;
            // un patró escrit sobre La: la quinta (Mi2) damunt de Re → La2 o La1 (a prop)
            n.nota = 40; n.tipus = musics::Tipus::Grau;
            musics::adapta (n, 9, musics::Rol::Baix, { 2, false }, c, v);
            comprova (v.size() == 1 && v[0] % 12 == 9 && std::abs (v[0] - 40) <= 6, "la quinta de Re, a prop");
            // la tercera major (Do#3 sobre La) damunt d'un acord menor (Rem) → Fa
            n.nota = 49;
            musics::adapta (n, 9, musics::Rol::Ritme, { 2, true }, c, v);
            comprova (v.size() == 1 && v[0] % 12 == 5, "la tercera menor de Rem");
            // la setena: sobre Sol (V de Do) és la menor (Fa); sobre Do, la major (Si); amb blues, sempre la menor
            n.nota = 59;   // Si3 escrit sobre Do
            musics::adapta (n, 0, musics::Rol::Ritme, { 7, false }, c, v);
            comprova (v[0] % 12 == 5, "Sol7: Fa");
            musics::adapta (n, 0, musics::Rol::Ritme, { 0, false }, c, v);
            comprova (v[0] % 12 == 11, "Do maj7: Si");
            c.dominant = true;
            musics::adapta (n, 0, musics::Rol::Ritme, { 0, false }, c, v);
            comprova (v[0] % 12 == 10, "blues: Do7 (Sib)");
            // la bateria no es mou; «la tria el músic» en un instrument d'acords fa l'acord sencer
            n.tipus = musics::Tipus::Fixa; n.nota = 42;
            musics::adapta (n, 0, musics::Rol::Bateria, { 5, true }, c, v);
            comprova (v.size() == 1 && v[0] == 42, "el charles, igual");
            n.tipus = musics::Tipus::Lliure; n.nota = 48;
            musics::adapta (n, 0, musics::Rol::Ritme, { 9, true }, c, v);
            comprova (v.size() == 4 && v[0] % 12 == 9 && v[1] % 12 == 0 && v[2] % 12 == 4, "Lam sencer");
            // el baix no baixa de Mi1
            n.tipus = musics::Tipus::Grau; n.nota = 28;
            musics::adapta (n, 4, musics::Rol::Baix, { 10, false }, c, v);
            comprova (v[0] >= 28 && v[0] % 12 == 10, "Sib, dins del registre del baix");
        });

        prova ("1.75 Creador: la banda toca la proposta (intro, grooves, redobles i final)", []
        {
            // una banda de prova: bateria i baix amb Intro, Groove 1, Groove 2, Fill 1 i Ending
            auto bib = std::make_shared<musics::Biblioteca>();
            auto afegeix = [&] (musics::Rol rol, const char* part, std::vector<NotaMsty> notes, int llarg, const char* so)
            {
                musics::Music m;
                const auto d = mstyDeProva (0, llarg, notes, so);
                musics::llegeixMsty (d.data(), d.size(), m, true);
                m.rol = rol; m.estil = "Rock"; m.variant = "Prova"; m.part = part; m.instrument = rol == musics::Rol::Baix ? "Bass" : "Drummer";
                bib->musics.push_back (m);
            };
            const std::vector<NotaMsty> bat { { 0, 36, 100, 20, 0x40 }, { 240, 38, 100, 20, 0x40 } };
            const std::vector<NotaMsty> fill { { 0, 45, 100, 20, 0x40 }, { 240, 47, 100, 20, 0x40 } };
            const std::vector<NotaMsty> baix { { 0, 36, 90, 200, 0x70 }, { 240, 43, 90, 200, 0x70 } };
            for (auto* part : { "Intro", "Groove 1", "Groove 2", "Ending" })
            {
                afegeix (musics::Rol::Bateria, part, bat, 480, "Standard Drum Kit");
                afegeix (musics::Rol::Baix, part, baix, 480, "Fingered Bass");
            }
            afegeix (musics::Rol::Bateria, "Fill 1", fill, 480, "Standard Drum Kit");
            musics::posaActual (bib);

            creador::Proposta r;
            r.bpm = 120.0; r.to = 0; r.menor = false;
            r.banda = "Rock|Prova";
            auto part = [] (const char* nom, int c, std::vector<std::string> g, int niv)
            { creador::Part p; p.nom = nom; p.compassos = c; p.graus = g; p.intensitat = niv; return p; };
            r.parts = { part ("Intro", 4, { "I" }, 0), part ("Estrofa", 8, { "I", "V", "vi", "IV" }, 1), part ("Final", 2, { "I" }, 1) };
            const auto n = creador::notesDeBanda (r, -1);
            comprova (! n.empty(), "toca");
            int toms = 0, baixos = 0, fora = 0;
            bool laMenor = false;
            for (auto& x : n)
            {
                if (x.rol == musics::Rol::Bateria && (x.nota == 45 || x.nota == 47)) { ++toms; comprova (x.tick >= 11 * 480 && x.tick < 12 * 480, "el redoble, a l'últim compàs de l'estrofa (abans del final)"); }
                if (x.rol == musics::Rol::Baix)
                {
                    ++baixos;
                    const int compas = (int) (x.tick / 480);
                    if ((compas == 6 || compas == 10) && x.tick % 480 == 0) laMenor = laMenor || x.nota % 12 == 9;   // el «vi» (Lam) de l'estrofa
                }
                if (x.tick >= 14 * 480 + 480) ++fora;
            }
            comprova (toms == 2, "un sol redoble (" + std::to_string (toms) + " cops)");
            comprova (baixos > 20, "el baix toca");
            comprova (laMenor, "el baix fa La sobre Lam");
            comprova (fora == 0, "res després del final");
            // la descripció i el so
            comprova (creador::descripcioBanda (r).find ("Rock") != std::string::npos, "la descripció");
            const auto so = creador::sonaProposta (r, 1, 22050.0);
            float pic = 0.0f;
            if (so != nullptr) for (float v : so->L) pic = std::max (pic, std::abs (v));
            comprova (so != nullptr && pic > 0.05f && pic <= 0.951f, "sona (i no satura)");
            // la tria: amb una petició de rock, aquesta banda; sense músics, cap
            creador::Peticio p;
            p.estils = { "Indie" };
            std::mt19937 at (3);
            creador::Proposta q;
            q.bpm = 120.0;
            creador::dauBanda (q, p, at);
            comprova (q.banda == "Rock|Prova", "tria la banda de rock");
            q.senseBanda = true;
            creador::dauBanda (q, p, at);
            comprova (q.banda.empty(), "«sense banda» es respecta");
            musics::posaActual (nullptr);
            q.senseBanda = false;
            creador::dauBanda (q, p, at);
            comprova (q.banda.empty(), "sense músics importats, cap banda");
        });
    }
}
