// 1.81: músics il·limitats per part i el Creador entén frases llargues («què he entès»).
namespace
{
    void proves181()
    {
        using namespace mibase;
        prova ("1.81 Creador: la frase llarga d'en Roger, part per part", []
        {
            cancons::Biblioteca b;
            const auto p = creador::interpreta ("a la intro només pads i veu. A l'estrofa entra la bateria suau i una guitarra arpegiada i piano fent els acords. "
                                                "A la tornada guitarra amb acords oberts un pad amb un so greu i un sinte lead acompanyant la veu", b);
            auto te = [] (const std::vector<std::string>& v, const char* x) { return std::find (v.begin(), v.end(), x) != v.end(); };
            comprova (p.parts.count ("Intro") && p.parts.at ("Intro").nomes && te (p.parts.at ("Intro").instruments, "pads") && te (p.parts.at ("Intro").instruments, "veus"), "intro: només pads i veu");
            if (p.parts.count ("Estrofa"))
            {
                const auto& e = p.parts.at ("Estrofa");
                comprova (te (e.instruments, "bateria") && te (e.entren, "bateria") && e.com.count ("bateria") && e.com.at ("bateria") == "suau", "estrofa: entra la bateria, suau");
                comprova (te (e.instruments, "guitarra arpegiada") && te (e.instruments, "piano"), "estrofa: guitarra arpegiada i piano");
                comprova (std::abs (e.intensitat) < 0.01, "«suau» és de la bateria, no de tota l'estrofa");
            }
            else comprova (false, "hi ha estrofa");
            if (p.parts.count ("Tornada"))
            {
                const auto& t = p.parts.at ("Tornada");
                comprova (te (t.instruments, "guitarra rasguejada") && ! te (t.instruments, "guitarres"), "tornada: acords oberts = guitarra rasguejada");
                comprova (te (t.instruments, "pads") && t.com.count ("pads") && t.com.at ("pads") == "greu", "tornada: pad greu");
                comprova (te (t.instruments, "sinte lead") && te (t.instruments, "veus"), "tornada: sinte lead i veu");
            }
            else comprova (false, "hi ha tornada");
            // «no vull»
            const auto p2 = creador::interpreta ("a la intro no vull guitarra, només pads", b);
            comprova (p2.parts.count ("Intro") && te (p2.parts.at ("Intro").sense, "guitarres") && ! te (p2.parts.at ("Intro").instruments, "guitarres"), "«no vull guitarra»");
        });

        prova ("1.81 Creador: cada instrument demanat, el seu músic (i «què he entès»)", []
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
            afegeix (musics::Rol::Bateria, "Drummer", { { 0, 36, 100, 20, 0x40 } });
            afegeix (musics::Rol::Baix, "Bass", { { 0, 36, 90, 400, 0x70 } });
            afegeix (musics::Rol::Ritme, "Guitar Picking", { { 60, 64, 80, 50, 0x70 } });
            afegeix (musics::Rol::Ritme, "Acoustic Grand Piano", { { 120, 60, 80, 50, 0x70 } });
            afegeix (musics::Rol::Ritme, "Acoustic Guitar Strum", { { 180, 55, 80, 50, 0x70 } });
            afegeix (musics::Rol::Ritme, "Rock Organ", { { 300, 48, 80, 50, 0x70 } });
            musics::posaActual (bib);
            cancons::Biblioteca b;
            const auto p = creador::interpreta ("a la intro només pads i veu. A l'estrofa entra la bateria suau i una guitarra arpegiada, piano i orgue. "
                                                "A la tornada guitarra amb acords oberts i un pad amb un so greu", b);
            std::mt19937 at (2);
            const auto r = creador::proposa (b, p, at);
            comprova (r.banda == "Pop|Gran", "la banda");
            comprova (creador::numMusics (r) == 6, "bateria, baix, acords, acords 2, orgue i pad (" + std::to_string (creador::numMusics (r)) + ")");
            const auto notes = creador::notesPerPaper (r, -1);
            std::vector<std::pair<int64_t, int64_t>> llocs;
            int64_t t = 0;
            for (auto& pt : r.parts) { llocs.push_back ({ t, t + (int64_t) pt.compassos * musics::ticksCompas }); t += (int64_t) pt.compassos * musics::ticksCompas; }
            auto quants = [&] (int paper, const char* part, int tick)
            {
                int c = 0;
                if (paper >= (int) notes.size()) return -1;
                for (auto& x : notes[(size_t) paper])
                    for (size_t i = 0; i < r.parts.size(); ++i)
                        if (r.parts[i].nom == part && x.tick >= llocs[i].first && x.tick < llocs[i].second && (tick < 0 || x.tick % 480 == tick)) ++c;
                return c;
            };
            comprova (quants (creador::PaperBateria, "Intro", -1) == 0 && quants (creador::PaperBaix, "Intro", -1) == 0, "intro: ni bateria ni baix");
            comprova (quants (creador::PaperAcords, "Intro", -1) == 0, "intro: cap guitarra");
            int pad = -1, orgue = -1;
            for (int k = creador::numPapers; k < creador::numMusics (r); ++k)
            {
                if (r.extres[(size_t) (k - creador::numPapers)].rol == 1) pad = k;
                else if (r.extres[(size_t) (k - creador::numPapers)].demanat == "orgue") orgue = k;
            }
            comprova (pad >= 0 && quants (pad, "Intro", -1) > 0 && quants (pad, "Estrofa", -1) == 0 && quants (pad, "Tornada", -1) > 0, "el pad: intro i tornada");
            comprova (pad >= 0 && r.extres[(size_t) (pad - creador::numPapers)].greu && r.extres[(size_t) (pad - creador::numPapers)].so.instrument == "sinte:atmos", "el pad greu, amb l'ATMOS");
            comprova (quants (creador::PaperAcords, "Estrofa", 60) > 0, "estrofa: la guitarra arpegiada (Acords)");
            comprova (quants (creador::PaperAcords2, "Estrofa", 120) > 0, "estrofa: el piano (Acords 2)");
            comprova (orgue >= 0 && quants (orgue, "Estrofa", 300) > 0 && quants (orgue, "Tornada", -1) == 0, "estrofa: l'orgue (un músic de més), només aquí");
            comprova (quants (creador::PaperAcords, "Tornada", 180) > 0 && quants (creador::PaperAcords2, "Tornada", -1) == 0, "tornada: la guitarra rasguejada, sense piano");
            comprova (quants (creador::PaperBateria, "Estrofa", -1) > 0 && r.parts.size() > 1, "la bateria entra a l'estrofa");
            for (auto& pt : r.parts) if (pt.nom == "Estrofa") comprova (pt.intensitatPaper[creador::PaperBateria] == 0, "la bateria, suau a l'estrofa");
            const auto e = creador::entes (r, p);
            std::string tot;
            for (auto& l : e) tot += l + "\n";
            comprova (tot.find ("Intro: pad") != std::string::npos && tot.find ("veu (aviat)") != std::string::npos, "què he entès: la intro (" + tot + ")");
            comprova (tot.find ("bateria suau") != std::string::npos && tot.find ("guitarra arpegiada (guitar picking)") != std::string::npos
                      && tot.find ("piano (acoustic grand piano)") != std::string::npos, "què he entès: l'estrofa");
            comprova (tot.find ("pad greu") != std::string::npos, "què he entès: el pad greu");
            // passa a pistes: una pista per músic
            Projecte pr;
            const auto res = creador::passaAPistes (pr, r, 1.0, std::vector<Pista> ((size_t) creador::numMusics (r)), true);
            bool hiHaOrgue = false, hiHaPad = false;
            for (auto& tr : pr.pistes) { hiHaOrgue = hiHaOrgue || tr.nom == "Orgue"; hiHaPad = hiHaPad || tr.nom == "Pad"; }
            comprova (res.pistes == 6 && hiHaOrgue && hiHaPad, "sis pistes, amb «Orgue» i «Pad»");
            musics::posaActual (nullptr);
        });
    }
}
