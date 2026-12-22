// 1.92: l'acompanyament separat (pista d'altres instruments) i la guitarra del Creador amb els patrons de Mibase.
namespace
{
    void proves192()
    {
        using namespace mibase;

        // Un «acompanyament» de prova a 22 050 Hz i 120 bpm: o cops curts a les corxeres, o un acord que s'allarga.
        auto acompDeProva = [] (bool sostingut, double segons)
        {
            const double fs = 22050.0;
            std::vector<float> x ((size_t) (segons * fs), 0.0f);
            std::mt19937 at (1);
            std::uniform_real_distribution<float> u (-1.0f, 1.0f);
            for (double t = 0.0; t < segons; t += 0.25)   // corxeres a 120 bpm
            {
                const size_t a = (size_t) (t * fs);
                for (size_t i = 0; i < (size_t) (0.25 * fs) && a + i < x.size(); ++i)
                {
                    const double env = sostingut ? 0.6 + 0.4 * std::exp (-(double) i / fs / 0.05) : std::exp (-(double) i / fs / 0.02);
                    x[a + i] = (float) (0.3 * env * (0.6 * std::sin (2.0 * 3.14159265358979 * 220.0 * i / fs) + 0.4 * u (at)));
                }
            }
            std::vector<double> temps;
            for (double t = 0.0; t <= segons + 1e-9; t += 0.5) temps.push_back (t);
            return std::make_pair (x, temps);
        };

        prova ("1.92 Lector: de l'acompanyament separat en surt el ritme (corxeres) i si és tallat o sostingut", [&]
        {
            for (bool sost : { false, true })
            {
                auto [x, temps] = acompDeProva (sost, 16.0);
                std::vector<uint8_t> atac, nivell;
                lector::acompPerSetzenes (x.data(), x.size(), 22050.0, temps, atac, nivell);
                comprova (atac.size() == (temps.size() - 1) * 4 && nivell.size() == atac.size(), "una dada per setzena");
                double parells = 0.0, senars = 0.0;
                for (size_t i = 0; i < atac.size(); ++i) (i % 2 == 0 ? parells : senars) += atac[i];
                comprova (parells > 4.0 * senars, std::string (sost ? "sostingut" : "tallat") + ": els cops, a les corxeres");
                std::vector<lector::CompasAcomp> cc (atac.size() / 16);
                for (size_t k = 0; k < cc.size(); ++k)
                    for (size_t j = 0; j < 16; ++j) { cc[k].atac[j] = atac[k * 16 + j]; cc[k].nivell[j] = nivell[k * 16 + j]; cc[k].valid = true; }
                const auto e = lector::estadistiquesAcomp (cc, { { "Estrofa", { 0, (int) cc.size() } } });
                comprova (e.count ("Estrofa") && e.at ("Estrofa").ambSo == (int) cc.size(), "sona a tots els compassos");
                if (sost) comprova (e.at ("Estrofa").sostingutMig() > 0.75, "sostingut (" + std::to_string (e.at ("Estrofa").sostingutMig()) + ")");
                else comprova (e.at ("Estrofa").sostingutMig() < 0.6, "tallat (" + std::to_string (e.at ("Estrofa").sostingutMig()) + ")");
            }
        });

        prova ("1.92 Lector: les dades de la cançó guarden l'acompanyament (i les d'abans es continuen llegint)", []
        {
            lector::DadesCanco d;
            d.escoltat.temps = { 0.0, 0.5, 1.0, 1.5, 2.0, 2.5, 3.0, 3.5, 4.0 };
            d.escoltat.perTemps.assign (8, {});
            d.acompAtac.assign (32, 0); d.acompNivell.assign (32, 150);
            for (size_t i = 0; i < 32; i += 2) d.acompAtac[i] = 200;
            const auto bytes = lector::desa (d);
            const auto l = lector::llegeixDades (bytes);
            comprova (l.has_value() && l->acompAtac == d.acompAtac && l->acompNivell == d.acompNivell, "es llegeix igual");
            lector::DadesCanco vella = d;
            vella.acompAtac.clear(); vella.acompNivell.clear();
            auto b2 = lector::desa (vella);
            b2.resize (b2.size() - 4);   // un fitxer d'abans: sense el tros de l'acompanyament
            const auto l2 = lector::llegeixDades (b2);
            comprova (l2.has_value() && l2->acompAtac.empty(), "un fitxer d'abans es llegeix (sense acompanyament)");
        });

        prova ("1.92 Lector: l'acompanyament de cada part va amb les parts de la fitxa (les corregides a mà)", []
        {
            cancons::Fitxa f;
            f.fitxer = "c.wav"; f.analitzada = true;
            f.seccions.push_back ({}); f.seccions.back().nom = "Estrofa"; f.seccions.back().compasIni = 0; f.seccions.back().compasFi = 2;
            f.seccions.push_back ({}); f.seccions.back().nom = "Tornada"; f.seccions.back().compasIni = 2; f.seccions.back().compasFi = 4;
            std::vector<lector::CompasAcomp> c (4);
            for (int k = 0; k < 4; ++k) { c[(size_t) k].valid = true; for (int j = 0; j < 16; ++j) c[(size_t) k].nivell[(size_t) j] = k < 2 ? 0 : 180; }
            cancons::aplicaAcomp (f, c);
            comprova (f.acomp.count ("Estrofa") && f.acomp.at ("Estrofa").presencia() < 0.01, "a l'estrofa l'acompanyament calla");
            comprova (f.acomp.count ("Tornada") && f.acomp.at ("Tornada").presencia() > 0.99, "a la tornada sona");
            cancons::Biblioteca b;
            b.cancons.push_back (f);
            const auto b2 = cancons::llegeix (cancons::desa (b));
            comprova (b2.has_value() && ! b2->cancons.empty() && b2->cancons[0].acomp.count ("Tornada")
                      && b2->cancons[0].acomp.at ("Tornada").ambSo == 2, "es desa amb la biblioteca");
        });

        prova ("1.92 Creador: les guitarres de Jammer ja no són a cap banda", []
        {
            musics::Biblioteca b;
            for (const char* ins : { "Drummer", "Bass", "Acoustic Guitar Strum", "Piano", "Electric Gtr" })
            {
                musics::Music m;
                m.estil = "Pop"; m.variant = "X"; m.part = "Groove 1"; m.instrument = ins;
                m.rol = std::string (ins) == "Drummer" ? musics::Rol::Bateria : std::string (ins) == "Bass" ? musics::Rol::Baix : musics::Rol::Ritme;
                b.musics.push_back (m);
            }
            const auto bd = musics::bandes (b);
            comprova (bd.size() == 1 && bd[0].musics.size() == 3, "la banda: bateria, baix i piano");
        });

        // una banda sense instrument d'acords (com quan la guitarra era de Jammer) i una biblioteca amb l'acompanyament après
        auto bandaSenseAcords = []
        {
            auto bib = std::make_shared<musics::Biblioteca>();
            for (auto [rol, ins] : { std::pair { musics::Rol::Bateria, "Drummer" }, std::pair { musics::Rol::Baix, "Bass" }, std::pair { musics::Rol::Ritme, "Acoustic Guitar" } })
                for (const char* part : { "Intro", "Groove 1", "Groove 2", "Ending" })
                {
                    musics::Music m;
                    const auto d = mstyDeProva (0, 480, { { 0, 36, 90, 40, rol == musics::Rol::Bateria ? 0x40 : 0x70 } }, "x");
                    musics::llegeixMsty (d.data(), d.size(), m, true);
                    m.rol = rol; m.estil = "Pop"; m.variant = "Senzill"; m.part = part; m.instrument = ins;
                    bib->musics.push_back (m);
                }
            return bib;
        };
        auto biblioAcomp = [] (int n, bool contratemps)
        {
            cancons::Biblioteca b;
            for (int i = 0; i < n; ++i)
            {
                cancons::Fitxa f;
                f.fitxer = "a" + std::to_string (i) + ".wav"; f.analitzada = true; f.revisada = true; f.bpm = 100; f.to = 0;
                f.seccions.push_back ({});
                for (const char* part : { "Estrofa", "Tornada" })
                {
                    lector::EstadistiquesAcomp e;
                    e.compassos = 8; e.ambSo = 8; e.sostingut = contratemps ? 2.0 : 6.0; e.nivell = 6.0;
                    for (int s = 0; s < 16; ++s) e.atac[(size_t) s] = contratemps ? (s % 4 == 2 ? 8.0 : 0.2) : (s % 2 == 0 ? 6.0 : 0.3);
                    f.acomp[part] = e;
                }
                b.cancons.push_back (f);
            }
            return b;
        };

        prova ("1.92 Creador: la guitarra toca un patró de Mibase, el mateix a tota la cançó (amb la variació de cada part)", [&]
        {
            musics::posaActual (bandaSenseAcords());
            auto b = biblioAcomp (0, false);
            auto p = creador::interpreta ("Una can\xC3\xA7\xC3\xB3 pop", b);
            std::mt19937 at (6);
            auto r = creador::proposa (b, p, at);
            comprova (! r.banda.empty() && creador::esGuitarraMibase (r, creador::PaperAcords), "la banda no té acords: la guitarra és de Mibase");
            comprova (creador::nomMusic (r, creador::PaperAcords) == "Guitarra", "es diu Guitarra");
            const auto id = creador::patroGuitarra (r, creador::PaperAcords);
            const auto* pt = guitarra::patro (id);
            comprova (pt != nullptr && pt->compas == "4/4" && ! pt->piano, "un patró de guitarra de 4/4 (" + id + ")");
            comprova (creador::soDe (r, creador::PaperAcords).instrument.rfind ("gm:", 0) == 0, "amb un so de guitarra");
            const auto notes = creador::notesPerPaper (r, -1)[(size_t) creador::PaperAcords];
            comprova (notes.size() > 50, "toca (" + std::to_string (notes.size()) + " notes)");
            // la variació de cada part: l'estrofa i la tornada no fan exactament el mateix
            int e = -1, t = -1;
            for (int i = 0; i < (int) r.parts.size(); ++i) { if (r.parts[(size_t) i].nom == "Estrofa" && e < 0) e = i; if (r.parts[(size_t) i].nom == "Tornada" && t < 0) t = i; }
            if (e >= 0 && t >= 0)
            {
                auto ritme = [&] (int part)   // el que toca al primer compàs: moment, nota, força i durada
                {
                    std::set<std::array<int, 4>> s;
                    const auto nn = creador::notesPerPaper (r, part)[(size_t) creador::PaperAcords];
                    const int64_t t0 = nn.empty() ? 0 : nn.front().tick - nn.front().tick % musics::ticksCompas;
                    for (auto& x : nn) if (x.tick - t0 < musics::ticksCompas) s.insert ({ (int) (x.tick - t0), x.nota, x.vel, x.durada });
                    return s;
                };
                // (si el patró té variacions diferents per a l'estrofa i la tornada, se senten; n'hi ha que no en tenen)
                const auto ve = guitarra::variacioPart (*pt, PartCanco::Estrofa), vt = guitarra::variacioPart (*pt, PartCanco::Tornada);
                const bool diferents = guitarra::textPassos (ve.passos) != guitarra::textPassos (vt.passos) || ve.pasTicks != vt.pasTicks;
                comprova (! ritme (e).empty() && ! ritme (t).empty() && (! diferents || ritme (e) != ritme (t)), "l'estrofa i la tornada fan la seva variació (" + pt->id + ")");
            }
            // «un altre patró» d'una part el canvia a tota la cançó
            creador::unAltrePatro (r, e >= 0 ? e : 0, creador::PaperAcords);
            const auto id2 = creador::patroGuitarra (r, creador::PaperAcords);
            comprova (id2 != id && ! id2.empty(), "un altre patró (" + id2 + ")");
            const auto e2 = creador::entes (r, p);
            std::string tot;
            for (auto& l : e2) tot += l + "\n";
            comprova (tot.find ("guitarra (patr\xC3\xB3 " + guitarra::patro (id2)->nom + ")") != std::string::npos, "«He entès» diu el patró");
            // passa a pistes: blocs de patró que segueixen la pista d'Acords
            Projecte pr;
            creador::passaAPistes (pr, r, 1.0, std::vector<Pista> ((size_t) creador::numMusics (r)), true);
            const Pista* g = nullptr;
            for (auto& tr : pr.pistes) if (tr.nom == "Guitarra") g = &tr;
            comprova (g != nullptr && g->segueixAcords && ! g->clips.empty() && g->clips[0].blocs.size() >= 2, "pista Guitarra amb blocs que segueixen la pista d'Acords");
            if (g != nullptr && ! g->clips.empty())
            {
                comprova (g->clips[0].notes.size() > 50, "amb les notes escrites (" + std::to_string (g->clips[0].notes.size()) + ")");
                std::set<std::string> arrels;
                for (auto& bl : g->clips[0].blocs) if (! bl.patro.empty()) arrels.insert (guitarra::arrelDe (bl.patro));   // 1.123: el final, sense patró
                comprova (arrels.size() == 1 && *arrels.begin() == guitarra::arrelDe (id2), "tots els blocs, del mateix patró");
            }
            musics::posaActual (nullptr);
        });

        prova ("1.92 Creador: «guitarra arpegiada» tria arpegis; el ritme après de les cançons canvia la tria", [&]
        {
            musics::posaActual (bandaSenseAcords());
            auto b = biblioAcomp (0, false);
            auto p = creador::interpreta ("Una can\xC3\xA7\xC3\xB3 amb guitarra arpegiada", b);
            std::mt19937 at (6);
            auto r = creador::proposa (b, p, at);
            int arp = -1;
            for (size_t k = 0; k < r.extres.size(); ++k) if (r.extres[k].nom == "Guitarra arpegiada") arp = (int) k + creador::numPapers;
            comprova (arp > 0 && creador::esGuitarraMibase (r, arp), "la guitarra arpegiada és de Mibase");
            if (arp > 0)
            {
                const auto* pt = guitarra::patro (creador::patroGuitarra (r, arp));
                comprova (pt != nullptr && pt->grup.find ("Fingerpicking") != std::string::npos, "un patró d'arpegis (" + (pt ? pt->grup : std::string()) + ")");
            }
            // el mateix estil, amb i sense el que s'ha après: el que s'ha après (cops a contratemps, tallat) canvia la tria
            auto p2 = creador::interpreta ("Una can\xC3\xA7\xC3\xB3 pop", b);
            std::mt19937 a1 (8), a2 (8);
            auto r1 = creador::proposa (b, p2, a1);
            auto bc = biblioAcomp (30, true);
            auto r2 = creador::proposa (bc, creador::interpreta ("Una can\xC3\xA7\xC3\xB3 pop", bc), a2);
            comprova (r2.canconsAcomp == 30 && r2.acomp.count ("Estrofa"), "30 cançons amb l'acompanyament après");
            const auto v1 = creador::patronsGuitarra (r1, creador::PaperAcords), v2 = creador::patronsGuitarra (r2, creador::PaperAcords);
            comprova (! v1.empty() && ! v2.empty() && v1.front().first != v2.front().first, "amb el que s'ha après, un altre patró (" + v1.front().first + " → " + v2.front().first + ")");
            // i el triat s'assembla més al ritme après (cops a la setzena 2 de cada temps)
            auto aContratemps = [] (const std::string& id)
            {
                const auto* pt = guitarra::patro (id);
                if (pt == nullptr || pt->pasTicks <= 0) return 0.0;
                double a = 0.0, tot = 0.0;
                for (long long t = 0, i = 0; t < 4 * ticksPerNegra; t += pt->pasTicks, ++i)
                {
                    const auto& ps = pt->passos[(size_t) (i % (long long) pt->passos.size())];
                    if (ps.cop == guitarra::Cop::Res || ps.cop == guitarra::Cop::Silenci) continue;
                    tot += 1.0;
                    if ((t / (ticksPerNegra / 4)) % 4 == 2) a += 1.0;
                }
                return tot > 0.0 ? a / tot : 0.0;
            };
            comprova (aContratemps (v2.front().first) > aContratemps (v1.front().first), "el triat fa més contratemps");
            musics::posaActual (nullptr);
        });
    }
}
