// 1.79: el Creador entén «sense bateria, només amb pads, relaxada» i no fa parts desmesurades.
namespace
{
    void proves179()
    {
        using namespace mibase;
        prova ("1.79 Creador: «íntima, sense bateria, només amb pads, relaxada»", []
        {
            cancons::Biblioteca b;
            const auto p = creador::interpreta ("Una cançó íntima, sense bateria, només amb pads, relaxada", b);
            comprova (std::find (p.global.sense.begin(), p.global.sense.end(), "bateria") != p.global.sense.end(), "sense bateria");
            comprova (p.nomes && std::find (p.global.instruments.begin(), p.global.instruments.end(), "pads") != p.global.instruments.end(), "només pads");
            comprova (p.global.intensitat < -0.3 && p.tempoDemanat && p.tempo <= 0.2, "íntima i lenta");
            std::mt19937 at (4);
            const auto r = creador::proposa (b, p, at);
            comprova (r.bpm <= 100.0, "tempo lent (" + std::to_string ((int) r.bpm) + ")");
            comprova (creador::calla (r, creador::PaperBateria) && creador::calla (r, creador::PaperBaix), "ni bateria ni baix");
            // 1.82: el pad és un músic amb el seu nom («Pad»); l'Acords genèric no toca
            comprova (r.extres.size() == 2 && r.extres[1].rol == 2 && r.extres[0].rol == 1 && r.extres[0].nom == "Pad" && r.extres[0].so.instrument == "sinte:atmos", "un músic «Pad», amb l'ATMOS");
            comprova (creador::calla (r, creador::PaperAcords), "l'Acords genèric no toca");
            for (auto& pt : r.parts) comprova (pt.intensitat <= 1, "tot suau (" + pt.nom + ")");
            // sona només el pad: la bateria i el baix de la biblioteca no hi són
            auto acords = std::make_shared<InstrumentComptador>();
            const auto so = creador::sonaProposta (r, 0, 22050.0, [&] (int paper) -> creador::InstrumentPaper
            { return paper == creador::numPapers ? creador::InstrumentPaper { acords, {} } : creador::InstrumentPaper {}; });
            float fora = 0.0f;   // sense el pad (que és el comptador i fa 0,2), no hi ha res més
            if (so != nullptr) for (size_t i = 0; i < so->L.size(); ++i) fora = std::max (fora, std::abs (so->L[i]) - 0.2f * 0.75f);
            comprova (so != nullptr && acords->notes > 0 && fora < 0.01f, "només sona el pad");
            // una frase nova sense res d'això: tornen a tocar
            const auto p2 = creador::interpreta ("una cançó canyera", b);
            const auto r2 = creador::proposa (b, p2, at, &r);
            comprova (! creador::calla (r2, creador::PaperBateria) && ! creador::calla (r2, creador::PaperBaix), "la frase nova torna la bateria i el baix");
        });

        prova ("1.79 Creador: «sense bateria i amb piano» (el piano no queda fora)", []
        {
            cancons::Biblioteca b;
            const auto p = creador::interpreta ("sense bateria i amb piano", b);
            comprova (p.global.sense.size() == 1 && p.global.instruments.size() == 1 && p.global.instruments[0] == "piano", "bateria fora, piano dins");
            comprova (! p.nomes, "no és «només»");
        });

        prova ("1.79 Creador: passa la proposta a pistes", []
        {
            auto bib = std::make_shared<musics::Biblioteca>();
            musics::Music m;
            const auto d = mstyDeProva (0, 480, { { 0, 35, 100, 20, 0x40 }, { 240, 40, 100, 20, 0x40 } });
            musics::llegeixMsty (d.data(), d.size(), m, true);
            m.rol = musics::Rol::Bateria; m.estil = "Rock"; m.variant = "P"; m.part = "Groove 1"; m.instrument = "Drummer";
            bib->musics.push_back (m);
            musics::posaActual (bib);
            creador::Proposta r;
            r.bpm = 96.0; r.to = 9; r.menor = true;
            creador::Part a; a.nom = "Estrofa"; a.compassos = 4; a.graus = { "i", "bVI", "bIII", "bVII" }; a.intensitat = 1;
            creador::Part b; b.nom = "Tornada"; b.compassos = 4; b.graus = { "bVI", "bVII", "i", "i" }; b.intensitat = 2;
            r.parts = { a, b };
            cancons::Biblioteca cb;
            creador::Peticio pt;
            std::mt19937 at (3);
            creador::dauGroove (r, cb, pt, at);
            r.fonts[creador::PaperBateria] = "Rock|P";   // la bateria de la banda; el baix i els acords, de la biblioteca
            std::vector<Pista> pl (4);
            pl[0].instrument = instrumentKit; pl[0].kit = "Intern";
            for (int n : { 36, 38, 42 }) { FilaBateria f; f.nota = n; pl[0].files.push_back (f); }
            pl[1].instrument = "sinte:subbass";
            pl[2].instrument = "sinte:vintage";
            Projecte p;
            p.tempo = 120.0;
            const auto res = creador::passaAPistes (p, r, 1.0, pl, true);
            comprova (p.tempo == 96.0 && p.tonalitat.to == 9 && p.tonalitat.escala == 1, "tempo i tonalitat (La menor)");
            comprova (res.pistes == 3, "bateria, baix i acords (no hi ha acords 2): " + std::to_string (res.pistes));
            comprova (res.parts == 2 && p.parts.size() == 2 && p.parts[0].nom == "Estrofa", "les parts a la regla");
            comprova (edicio::pistaAcords (p) >= 0 && res.acords >= 6, "la pista d'Acords (" + std::to_string (res.acords) + ")");
            comprova (edicio::acordA (p, edicio::segonsDeCompas (p, 1.5)) == "Am", "el primer acord, La menor");
            const Pista* bat = nullptr;
            for (auto& t : p.pistes) if (t.nom == "Bateria") bat = &t;
            comprova (bat != nullptr && bat->instrument == instrumentKit && bat->clips.size() == 1 && bat->clips[0].midi, "la bateria amb el kit");
            if (bat != nullptr && ! bat->clips.empty())
            {
                bool bones = ! bat->clips[0].notes.empty();
                for (auto& n : bat->clips[0].notes) if (n.ini < 8 * 4 * 960) bones = bones && (n.to == 36 || n.to == 38) && n.ini % 960 == 0;   // 1.123: el compàs final (bombo i plat) a part
                comprova (bones, "35 → 36, 40 → 38, a les negres (960 ticks)");
                comprova (std::abs (bat->clips[0].fiVisible() - edicio::segonsDeCompas (p, 10.0)) < 1e-6, "el clip fa els 8 compassos i el final (1.123)");
            }
            for (auto& t : p.pistes) if (t.nom == "Baix") comprova (t.instrument == "sinte:subbass" && ! t.clips[0].notes.empty(), "el baix (SUB & BASS)");
            musics::posaActual (nullptr);
        });

        prova ("1.79 Creador: cap part desmesurada", []
        {
            comprova (creador::maximCompassos ("Intro") == 8 && creador::maximCompassos ("Final") == 8 && creador::maximCompassos ("Tornada") == 24, "els màxims");
            // una cançó de la biblioteca amb una intro de 68 compassos
            cancons::Biblioteca b;
            cancons::Fitxa f;
            f.analitzada = true; f.bpm = 120; f.estils = { "Indie" };
            b.estils = { "Indie" };
            b.cancons.push_back (f);
            creador::Peticio p;
            std::mt19937 at (1);
            for (int k = 0; k < 5; ++k)
            {
                const auto r = creador::proposa (b, p, at);
                for (auto& pt : r.parts) comprova (pt.compassos <= creador::maximCompassos (pt.nom), pt.nom + " de " + std::to_string (pt.compassos));
            }
        });
    }
}
