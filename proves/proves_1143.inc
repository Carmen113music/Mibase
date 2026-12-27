// 1.143: Re obert, celleta i cordes que ressonen
namespace
{
    void proves1143()
    {
        namespace gt = mibase::guitarra;
        namespace hm = mibase::harmonia;
        namespace ed = mibase::edicio;
        const bool mostra = std::getenv ("MIBASE_MOSTRA") != nullptr;
        prova ("Re obert: posicions dels acords (1.143)", [mostra]
        {
            const gt::Afinat re { 1, 0, false }, reE { 1, 0, true };
            auto pos = [] (const char* a, const gt::Afinat& af) { return gt::posicioPas (hm::llegeixAcord (a), gt::Forma::Oberts, 0, af).pos.text(); };
            comprova (pos ("D", re) == "000000" && pos ("G", re) == "020120" && pos ("Bm", re) == "x20020" && pos ("Em", re) == "222120", "D, G, Bm i Em amb cordes a l'aire");
            comprova (pos ("Em", reE) == "222122", "Em exacte: " + pos ("Em", reE));
            comprova (gt::notes (hm::llegeixAcord ("D"), gt::Forma::Oberts, re) == std::vector<int> { 38, 45, 50, 54, 57, 62 }, "les notes de les cordes a l'aire");
            static const char* const arrels[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
            int sense = 0, noExacta = 0, dolentes = 0, ambAire = 0, tots = 0;
            for (auto* r : arrels)
                for (auto* t : { "", "m", "7", "m7", "maj7", "sus2", "sus4" })
                {
                    const auto nom = std::string (r) + t;
                    const auto a = hm::llegeixAcord (nom);
                    ++tots;
                    int e = 0;
                    const auto v = gt::posicions (a, gt::Forma::Oberts, re, &e);
                    if (v.empty()) { ++sense; std::printf ("      sense: %s\n", nom.c_str()); continue; }
                    const auto x = gt::posicioPas (a, gt::Forma::Oberts, 0, reE).pos;
                    if (! gt::esExacta (a, x, reE)) { ++noExacta; std::printf ("      no exacta: %s %s\n", nom.c_str(), x.text().c_str()); }
                    ambAire += std::count (v[(size_t) e].pos.trast.begin(), v[(size_t) e].pos.trast.end(), 0) > 0;
                    for (auto& q : v)
                    {
                        // la d'entrada ha de tenir la fonamental i la tercera (si l'acord en té), i cap fa un salt impossible
                        int mn = 99, mx = 0;
                        for (int z : q.pos.trast) if (z > 0) { mn = std::min (mn, z); mx = std::max (mx, z); }
                        if (mx > 0 && mx - mn > 3) ++dolentes;
                        bool arrel = false;
                        for (int n : gt::notes (q.pos, re)) arrel = arrel || n % 12 == a.arrel;
                        if (! arrel) ++dolentes;
                    }
                    if (mostra) std::printf ("  %-6s %-14s exacte %-14s de %zu\n", nom.c_str(), v[(size_t) e].pos.text().c_str(), x.text().c_str(), v.size());
                }
            comprova (sense == 0 && noExacta == 0 && dolentes == 0, "els " + std::to_string (tots) + " acords tenen posició, i exacta");
            comprova (ambAire >= tots / 2, "amb cordes a l'aire d'entrada: " + std::to_string (ambAire));
            const auto pw = gt::notes (hm::llegeixAcord ("E"), gt::Forma::Power, re), oc = gt::notes (hm::llegeixAcord ("E"), gt::Forma::OctavesGreus, re);
            comprova (pw == std::vector<int> { 40, 47 } && oc == std::vector<int> { 40, 52 }, "powerchords i octaves");
        });
        prova ("Celleta i afinació normal (1.143)", []
        {
            const gt::Afinat normal, c2 { 0, 2, false }, re2 { 1, 2, false };
            for (auto* a : { "C", "Am7", "F#m", "G/B", "Bb", "Dsus4" })
                for (int pas : { -2, 0, 1, 3 })
                {
                    const auto x = hm::llegeixAcord (a);
                    const auto abans = pas == 0 ? gt::notes (x, gt::Forma::Oberts) : gt::posicioCaged (x, gt::Forma::Oberts, pas).pos.notes();
                    comprova (gt::notes (x, gt::Forma::Oberts, normal, pas) == abans, std::string ("la normal no canvia: ") + a);
                }
            comprova (gt::posicioPas (hm::llegeixAcord ("D"), gt::Forma::Oberts, 0, c2).pos.text() == "x32010", "D amb celleta al 2: posició de C");
            comprova (gt::notes (hm::llegeixAcord ("E"), gt::Forma::Oberts, re2) == std::vector<int> { 40, 47, 52, 56, 59, 64 }, "Mi amb celleta al 2, tot a l'aire");
            comprova (gt::celletaProposada (2, false, 1) == 0 && gt::celletaProposada (4, false, 1) == 2 && gt::celletaProposada (9, false, 1) == 2 && gt::celletaProposada (11, true, 1) == 0, "celleta proposada");
            const auto l = gt::alMastil ({ 38, 45, 50, 54, 57, 62 }, { 1, 0, false });
            comprova (l.size() == 6 && std::all_of (l.begin(), l.end(), [] (auto& x) { return x.trast == 0; }), "el màstil: tot a l'aire");
        });
        prova ("Re obert: les cordes a l'aire ressonen entre acords (1.143)", []
        {
            mibase::Projecte p;
            p.nom = "Re";
            ed::afegeixPista (p, "Guitarra", "midi");
            auto& t = p.pistes.back();
            mibase::Clip c;
            c.midi = true;
            c.fi = 8.0;
            const long long q = 4 * mibase::ticksPerNegra;
            gt::posaAcord (c, { 0, q, "D" });
            gt::posaAcord (c, { q, q, "G" });
            gt::posaAcord (c, { 2 * q, q, "Bm" });
            gt::posaBloc (c, gt::blocDe (gt::patro ("f01"), 0, 3 * q, 0.0, 1, 90));
            t.clips.push_back (c);
            gt::actualitza (p);
            const auto normal = p.pistes.back().clips.back().notes;
            p.pistes.back().guitarra.afinacio = 1;
            comprova (gt::actualitza (p), "canviar l'afinació reescriu les notes");
            const auto v = p.pistes.back().clips.back().notes;
            comprova (! normal.empty() && normal != v, "i en surten unes altres");
            bool passa = false, tapada = false, forassenyada = false;
            for (size_t i = 0; i < v.size(); ++i)
            {
                passa = passa || (v[i].ini < q && v[i].ini + v[i].dur > q + 10);
                forassenyada = forassenyada || v[i].ini + v[i].dur > 3 * q || v[i].dur < 1;
                for (size_t j = i + 1; j < v.size(); ++j) tapada = tapada || (v[i].to == v[j].to && v[j].ini < v[i].ini + v[i].dur);
            }
            comprova (passa, "una corda a l'aire passa d'un acord a l'altre");
            comprova (! tapada && ! forassenyada, "cap nota en tapa una altra d'igual ni surt del bloc");
            gt::Posicio pos;
            std::string ac;
            comprova (gt::posicioA (p, p.pistes.back(), p.pistes.back().clips.back(), q + 50, pos, ac) && ac == "G" && pos.text() == "020120", "la posició que toca");
            const auto dir = std::filesystem::temp_directory_path() / "mibase_1143";
            std::filesystem::remove_all (dir);
            std::filesystem::create_directories (dir);
            p.pistes.back().guitarra.celleta = 3;
            p.pistes.back().guitarra.exacte = true;
            const auto r = mibase::disc::creaProjecte (dir, p, "2026-12-27T09:00:00", "27/12");
            const auto ll = mibase::disc::llegeix (r.fitxer).value_or (mibase::Projecte {});
            comprova (! ll.pistes.empty() && ll.pistes.back().guitarra == p.pistes.back().guitarra, "es desa i es torna a llegir");
            std::filesystem::remove_all (dir);
        });
    }
}
