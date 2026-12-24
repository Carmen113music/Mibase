// 1.138: la línia de patrons de la bateria, els ritmes propis i els del Lector
namespace
{
    void proves1138()
    {
        namespace bt = mibase::bateria;
        namespace gt = mibase::guitarra;
        const long long tc = 3840;
        std::vector<mibase::FilaBateria> files;
        for (auto& t : bt::tipus()) { mibase::FilaBateria f; f.tipus = t.id; f.nota = t.nota; files.push_back (f); }

        prova ("Bateria: blocs de patró i cops fets a mà (1.138)", [&]
        {
            const auto& a = *bt::patroBat (1);
            const auto& b = *bt::patroBat (46);
            Clip c = mibase::midi::clipNou (0.0, 16.0);
            c.notes.push_back ({ 100, 240, 42, 90, 0 });   // un cop solt d'abans
            comprova (bt::posaBloc (c, a, bt::Variacio::Estrofa, bt::CapaTot, files, tc, 0, 4 * tc) > 0 && c.blocsBat.size() == 1 && c.blocsBat[0].variacio == 1, "posat");
            comprova (std::all_of (c.notes.begin(), c.notes.end(), [] (const Nota& n) { return n.patro; }), "on no hi havia patró, substitueix com sempre");
            // un cop a mà (una palma i un hihat) i canviar de ritme
            c.notes.push_back ({ 333, 120, 42, 77, 0 });
            c.notes.push_back ({ 5 * 240, 120, 56, 99, 0 });
            bt::posaBloc (c, b, bt::Variacio::Original, bt::CapaTot, files, tc, 0, 4 * tc);
            const auto aMa = std::count_if (c.notes.begin(), c.notes.end(), [] (const Nota& n) { return ! n.patro; });
            comprova (aMa == 2 && c.blocsBat.size() == 1 && c.blocsBat[0].num == 46, "els fets a mà es queden");
            Clip net = mibase::midi::clipNou (0.0, 16.0);
            bt::posaBloc (net, b, bt::Variacio::Original, bt::CapaTot, files, tc, 0, 4 * tc);
            comprova ((int) c.notes.size() - 2 == (int) net.notes.size(), "i del ritme d'abans no en queda res");
            // un compàs al mig: el bloc es parteix i els altres compassos no es toquen
            auto fora = [&] (const Clip& k) { std::vector<Nota> v; for (auto& n : k.notes) if (n.ini < tc || n.ini >= 2 * tc) v.push_back (n); return v; };
            const auto abans = fora (net);
            bt::posaBloc (net, a, bt::Variacio::Original, bt::CapaTot, files, tc, tc, 2 * tc);
            comprova (net.blocsBat.size() == 3 && net.blocsBat[1].num == 1 && net.blocsBat[2].ini == 2 * tc && fora (net) == abans, "un sol compàs");
            // només el hihat: el bombo i la caixa continuen
            auto quantes = [&] (const Clip& k, int to) { return std::count_if (k.notes.begin(), k.notes.end(), [to] (const Nota& n) { return n.to == to; }); };
            const auto bombos = quantes (net, 36);
            bt::posaBloc (net, *bt::patroBat (3), bt::Variacio::Original, bt::CapaHihat, files, tc, 0, 4 * tc);
            comprova (quantes (net, 36) == bombos && net.blocsBat.size() == 1 && net.blocsBat[0].nom.find (" + ") != std::string::npos && net.blocsBat[0].capes == bt::CapaTot, "capes: " + net.blocsBat[0].nom);
            bt::treuBloc (c, 0);
            comprova (c.blocsBat.empty() && c.notes.size() == 2, "treure'l deixa els fets a mà");
            // es desa
            Projecte p;
            mibase::edicio::afegeixPista (p, "B", "midi");
            net.notes.push_back ({ 10, 20, 56, 99, 0 });
            p.pistes.back().clips.push_back (net);
            const auto fp = std::filesystem::temp_directory_path() / "mibase_1138.mibase";
            mibase::disc::desa (fp, p, "2026-12-24T08:00:00", "2026-12-24 080000", false);
            const auto q = mibase::disc::llegeix (fp);
            std::filesystem::remove (fp);
            comprova (q && q->pistes.back().clips.back().blocsBat == net.blocsBat && q->pistes.back().clips.back().notes == net.notes, "es desa amb el projecte");
        });

        prova ("Bateria: a cada part, la seva variació (1.138)", [&]
        {
            Projecte p;
            p.tempo = 120.0;
            mibase::edicio::afegeixPista (p, "B", "midi");
            auto& t = p.pistes.back();
            t.clips.push_back (mibase::midi::clipNou (0.0, 8.0));
            p.parts.push_back ({ "a", "Estrofa", 0, 4 });
            p.parts.push_back ({ "b", "Tornada", 4, 12 });
            const auto v = gt::trossosPerParts (p, t, t.clips[0]);
            auto c = t.clips[0];
            const int n = gt::posaPerParts (p, c, v, [&] (Clip& k, mibase::PartCanco x, long long ini, long long fi)
                                            { return bt::posaBloc (k, *bt::patroBat (1), (bt::Variacio) (int) x, bt::CapaTot, files, tc, ini, fi); });
            comprova (n == 2 && c.blocsBat.size() == 2 && c.blocsBat[0].variacio == (int) bt::Variacio::Estrofa && c.blocsBat[1].variacio == (int) bt::Variacio::Tornada
                      && std::abs (c.fiVisible() - 24.0) < 1e-6, "estrofa i tornada, i el clip s'allarga");
            comprova (std::string (bt::nomVariacio (bt::Variacio::PreTornada)) == mibase::nomPart (mibase::PartCanco::PreTornada)
                      && std::string (bt::nomVariacio (bt::Variacio::Pont)) == mibase::nomPart (mibase::PartCanco::Pont), "els noms quadren");
        });

        prova ("Bateria: ritmes propis (1.138)", [&]
        {
            const auto& a = *bt::patroBat (1);
            const auto notes = bt::notesDePatro (a, bt::Variacio::Original, bt::CapaTot, 4, tc, files, 2 * tc);
            bt::PatroPropi x;
            x.num = bt::primerPropi; x.nom = "El meu"; x.grup = "Els meus ritmes";
            x.g = bt::graellaDeNotes (notes, files, 2 * tc, 4, tc);
            bt::posaPropis ({ x });
            const auto* p = bt::patroBat (bt::primerPropi);
            comprova (p != nullptr && std::string (p->nom) == "El meu" && bt::patronsBatTots().size() == bt::patronsBat().size() + 1, "surt a la llista");
            if (p == nullptr) return;
            auto on = [] (const std::vector<Nota>& v, long long d) { std::set<std::pair<long long, int>> s; for (auto& n : v) s.insert ({ n.ini - d, n.to }); return s; };
            comprova (on (bt::notesDePatro (*p, bt::Variacio::Original, bt::CapaTot, 4, tc, files, 0), 0) == on (notes, 2 * tc), "els mateixos cops");
            comprova (bt::graella (*p, bt::Variacio::Tornada) != bt::graella (*p, bt::Variacio::Original), "i té variacions");
            // un sol compàs, una mica fora de la graella: es repeteix quatre cops
            const auto g = bt::graellaDeNotes ({ { 30, 100, 36, 110, 0 }, { 960 - 40, 100, 38, 40, 0 }, { 3820, 100, 36, 110, 0 } }, files, 0, 1, tc);
            comprova (g.p[bt::PKK][0] == 'X' && g.p[bt::PKK][48] == 'X' && g.p[bt::PSN][4] == 'g' && std::count (g.p[bt::PKK].begin(), g.p[bt::PKK].end(), 'X') == 4, "un compàs, a setzenes");
            bt::posaPropis ({});
            comprova (bt::patroBat (bt::primerPropi) == nullptr, "esborrat");
        });

        prova ("Bateria: els ritmes del Lector, amb les correccions (1.138)", [&]
        {
            namespace lt = mibase::lector;
            mibase::cancons::Biblioteca b;
            mibase::cancons::Fitxa f;
            f.fitxer = "D:/M/a.mp3"; f.meta.titol = "Alfa"; f.analitzada = true;
            lt::Graella e {}, t {};
            for (int x : { 0, 8 }) e[lt::Bombo][(size_t) x] = 110;
            for (int x : { 4, 12 }) e[lt::Caixa][(size_t) x] = 110;
            for (int x = 0; x < 16; x += 2) e[lt::Charles][(size_t) x] = 90;
            t = e; t[lt::Charles] = {}; for (int x = 0; x < 16; x += 2) t[lt::Plat][(size_t) x] = 90;
            for (int k = 0; k < 8; ++k) f.bateria.push_back (e);
            for (int k = 0; k < 8; ++k) f.bateria.push_back (t);
            f.seccions.resize (2);
            f.seccions[0].nom = "Estrofa"; f.seccions[0].compasIni = 0; f.seccions[0].compasFi = 8;
            f.seccions[1].nom = "Tornada"; f.seccions[1].compasIni = 8; f.seccions[1].compasFi = 16;
            b.cancons.push_back (f);
            auto r = mibase::apres::dela (b);
            comprova (r.bateria.size() == 1 && r.bateria[0].nom == "Alfa" && r.bateria[0].num >= bt::primerApres, "una cançó, un ritme");
            if (r.bateria.empty()) return;
            const int num = r.bateria[0].num;
            mibase::apres::posa (r);
            const auto* p = bt::patroBat (num);
            comprova (p != nullptr && bt::graella (*p).p[bt::PHH][2] == 'x' && bt::graella (*p, bt::Variacio::Tornada).p[bt::PRD][2] == 'x'
                      && bt::graella (*p, bt::Variacio::Tornada).p[bt::PHH][2] == '-', "la tornada és la de la cançó");
            // el que es corregeix al mini editor hi arriba
            auto despres = mibase::cancons::patroBateria (b.cancons[0], b.cancons[0].seccions[0]);
            for (auto& q : despres.compassos) q[lt::Bombo][10] = 110;
            comprova (mibase::cancons::corregeixBateria (b.cancons[0], b.cancons[0].seccions[0], despres) > 0, "corregit");
            r = mibase::apres::dela (b);
            mibase::apres::posa (r);
            p = bt::patroBat (num);
            comprova (p != nullptr && bt::graella (*p).p[bt::PKK][10] == 'X' && std::string (p->ajuda).find ("correccions") != std::string::npos, "amb el mateix número i la correcció");
            mibase::apres::posa ({});
        });
    }
}
