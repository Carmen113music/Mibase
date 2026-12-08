// 1.85: retocs després de generar: un altre patró o un altre músic per part o a tota la cançó.
namespace
{
    void proves185()
    {
        using namespace mibase;
        prova ("1.85 Creador: un altre patró i un altre músic (per part i a tota la cançó)", []
        {
            auto bib = std::make_shared<musics::Biblioteca>();
            // cada músic: dos patrons (es distingeixen per on cau la primera nota)
            auto afegeix = [&] (musics::Rol rol, const char* instrument, int t1, int t2, const char* so)
            {
                for (auto* part : { "Intro", "Groove 1", "Groove 2", "Groove 3", "Groove 4", "Fill 1", "Ending" })
                {
                    musics::Music m;
                    const auto d = mstyDeProva (0, 480, { { t1, 36, 90, 40, rol == musics::Rol::Bateria ? 0x40 : 0x70 } }, so);
                    musics::llegeixMsty (d.data(), d.size(), m, true);
                    auto p2 = m.patrons[0];
                    for (auto& n : p2.notes) n.tick = t2;
                    m.patrons.push_back (p2);
                    m.rol = rol; m.estil = "Pop"; m.variant = "Gran"; m.part = part; m.instrument = instrument;
                    bib->musics.push_back (m);
                }
            };
            afegeix (musics::Rol::Bateria, "Drummer", 0, 60, "Drums");
            afegeix (musics::Rol::Baix, "Bass A", 0, 30, "Fingered Bass");
            afegeix (musics::Rol::Baix, "Bass B", 120, 150, "Fingered Bass");
            afegeix (musics::Rol::Ritme, "Guitar", 0, 30, "Steel Guitar");
            afegeix (musics::Rol::Ritme, "Piano", 240, 270, "Piano");
            musics::posaActual (bib);
            cancons::Biblioteca b;
            auto p = creador::interpreta ("Una can\xC3\xA7\xC3\xB3 pop", b);
            std::mt19937 at (4);
            auto r = creador::proposa (b, p, at);
            comprova (! r.banda.empty(), "hi ha banda");
            int estrofa = -1;
            for (int i = 0; i < (int) r.parts.size() && estrofa < 0; ++i) if (r.parts[(size_t) i].nom == "Estrofa") estrofa = i;
            comprova (estrofa >= 0, "hi ha estrofa");
            if (estrofa < 0) { musics::posaActual (nullptr); return; }
            std::vector<std::pair<int64_t, int64_t>> llocs;
            int64_t t = 0;
            for (auto& pt : r.parts) { llocs.push_back ({ t, t + (int64_t) pt.compassos * musics::ticksCompas }); t += (int64_t) pt.compassos * musics::ticksCompas; }
            auto notesA = [&] (int paper, const char* part)
            {
                std::vector<std::pair<int64_t, int>> v;
                const auto nn = creador::notesPerPaper (r, -1);
                for (auto& x : nn[(size_t) paper])
                    for (size_t i = 0; i < r.parts.size(); ++i)
                        if (r.parts[i].nom == part && x.tick >= llocs[i].first && x.tick < llocs[i].second) v.push_back ({ x.tick, x.nota });
                return v;
            };
            auto posicions = [&] (int paper, const char* part)
            {
                std::set<int> s;
                for (auto& [tk, n] : notesA (paper, part)) s.insert ((int) (tk % musics::ticksCompas) % 240);
                return s;
            };
            const auto baixEstrofa = notesA (creador::PaperBaix, "Estrofa"), baixTornada = notesA (creador::PaperBaix, "Tornada");
            comprova (! baixEstrofa.empty(), "el baix toca a l'estrofa");
            // un altre patró del baix, només a l'estrofa
            bool canvia = false;
            for (int k = 0; k < 6 && ! canvia; ++k)
            {
                creador::unAltrePatro (r, estrofa, creador::PaperBaix);
                canvia = notesA (creador::PaperBaix, "Estrofa") != baixEstrofa;
            }
            comprova (canvia, "el baix de l'estrofa canvia");
            comprova (notesA (creador::PaperBaix, "Tornada") == baixTornada, "el de la tornada, no");
            // un altre músic de baix a l'estrofa: Bass B (les notes cauen a 120 o 150)
            const auto nou = creador::unAltreMusic (r, estrofa, creador::PaperBaix);
            comprova (nou == "Bass B" || nou == "Bass A", "un altre baixista (" + nou + ")");
            const auto pos = posicions (creador::PaperBaix, "Estrofa");
            const bool esB = pos.count (120) || pos.count (150);
            comprova ((nou == "Bass B") == esB, "a l'estrofa toca el baixista nou");
            comprova (notesA (creador::PaperBaix, "Tornada") == baixTornada, "a la tornada continua l'altre");
            // a tota la cançó: el músic d'acords
            const auto abans = creador::musicALaPart (r, creador::PaperAcords, r.parts[(size_t) estrofa]);
            const auto nouA = creador::unAltreMusic (r, -1, creador::PaperAcords);
            comprova (! nouA.empty() && nouA != abans, "un altre músic d'acords (" + abans + " → " + nouA + ")");
            bool tots = true;
            for (auto& pt : r.parts) tots = tots && creador::musicALaPart (r, creador::PaperAcords, pt) == nouA;
            comprova (tots, "a totes les parts");
            musics::posaActual (nullptr);
        });
    }
}
