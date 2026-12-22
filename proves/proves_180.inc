// 1.80: el que es demana per a cada part (intro només amb pads i guitarra arpegiada), el músic semblant, 2:30 mínim.
namespace
{
    void proves180()
    {
        using namespace mibase;
        prova ("1.80 Creador: el músic que s'assembla al que es demana", []
        {
            const std::vector<std::string> m { "Acoustic Grand Piano", "Guitar", "Guitar Picking", "Acoustic Guitar steel", "Rock Organ" };
            comprova (creador::musicSemblant (m, "guitarra arpegiada") == "Guitar Picking", "arpegiada → Guitar Picking");
            comprova (creador::musicSemblant (m, "guitarra distorsionada") == "Guitar", "distorsionada → Guitar (no l'acústica)");
            comprova (creador::musicSemblant (m, "guitarra ac\xC3\xBAstica") == "Acoustic Guitar steel", "acústica");
            comprova (creador::musicSemblant (m, "orgue") == "Rock Organ" && creador::musicSemblant (m, "piano") == "Acoustic Grand Piano", "orgue i piano");
            comprova (creador::musicSemblant (m, "banjo").empty(), "cap banjo");
        });

        prova ("1.80 Creador: «una intro, només amb pads i una guitarra arpegiada; a la tornada, guitarres distorsionades»", []
        {
            auto bib = std::make_shared<musics::Biblioteca>();
            auto afegeix = [&] (musics::Rol rol, const char* instrument, const char* part, std::vector<NotaMsty> notes)
            {
                musics::Music m;
                const auto d = mstyDeProva (0, 480, notes);
                musics::llegeixMsty (d.data(), d.size(), m, true);
                m.rol = rol; m.estil = "Pop"; m.variant = "Prova"; m.part = part; m.instrument = instrument;
                bib->musics.push_back (m);
            };
            for (auto* part : { "Intro", "Groove 1", "Groove 2" })
            {
                afegeix (musics::Rol::Bateria, "Drummer", part, { { 0, 36, 100, 20, 0x40 } });
                afegeix (musics::Rol::Baix, "Bass", part, { { 0, 36, 90, 400, 0x70 } });
                afegeix (musics::Rol::Ritme, "Acoustic Grand Piano", part, { { 0, 60, 80, 100, 0x70 } });       // Do4
                afegeix (musics::Rol::Ritme, "Guitar", part, { { 120, 55, 80, 100, 0x70 } });                   // al 2n temps
                afegeix (musics::Rol::Ritme, "Guitar Picking", part, { { 240, 64, 80, 100, 0x70 } });           // al 3r temps
            }
            musics::posaActual (bib);
            cancons::Biblioteca b;
            const auto p = creador::interpreta ("Una canço indiepop, amb una intro, només amb pads i una guitarra arpegiada. Després estrofa i a la tornada s'anima amb guitarres distorsionades", b);
            comprova (p.parts.count ("Intro") && p.parts.at ("Intro").nomes, "intro: només");
            if (p.parts.count ("Intro"))
            {
                const auto& in = p.parts.at ("Intro").instruments;
                comprova (std::find (in.begin(), in.end(), "pads") != in.end() && std::find (in.begin(), in.end(), "guitarra arpegiada") != in.end(), "intro: pads i guitarra arpegiada");
            }
            comprova (! p.nomes && p.global.instruments.empty(), "res per a tota la cançó");
            comprova (p.parts.count ("Tornada") && p.parts.at ("Tornada").intensitat > 0.3, "la tornada s'anima");
            std::mt19937 at (5);
            auto r = creador::proposa (b, p, at);
            comprova (creador::duradaSegons (r) >= creador::duradaMinima, "com a mínim 2:30 (" + std::to_string ((int) creador::duradaSegons (r)) + " s)");
            bool despresFinal = false, final = false;
            for (auto& pt : r.parts) { despresFinal = despresFinal || final; final = final || pt.nom == "Final"; }
            comprova (! despresFinal, "res després del final");
            comprova (r.banda == "Pop|Prova", "la banda");
            // on comença i acaba cada part (en ticks)
            std::vector<std::pair<int64_t, int64_t>> llocs;
            int64_t t = 0;
            for (auto& pt : r.parts) { llocs.push_back ({ t, t + (int64_t) pt.compassos * musics::ticksCompas }); t += (int64_t) pt.compassos * musics::ticksCompas; }
            const auto notes = creador::notesPerPaper (r, -1);
            auto aLaPart = [&] (const musics::NotaSona& x, const char* nom)
            {
                for (size_t i = 0; i < r.parts.size(); ++i) if (r.parts[i].nom == nom && x.tick >= llocs[i].first && x.tick < llocs[i].second) return true;
                return false;
            };
            int batIntro = 0, baixIntro = 0, padIntro = 0, arpegiIntro = 0, arpegiFora = 0, distTornada = 0, pianoTornada = 0;
            // 1.123: als dos últims temps de la intro, el break per entrar la bateria
            for (auto& x : notes[creador::PaperBateria])
            {
                auto y = x;
                y.tick += musics::ticksCompas / 2;   // la nota és als dos últims temps de la intro si mig compàs després ja no hi és
                batIntro += aLaPart (x, "Intro") && aLaPart (y, "Intro");
            }
            for (auto& x : notes[creador::PaperBaix]) baixIntro += aLaPart (x, "Intro");
            // 1.82: cada instrument demanat és un músic amb el seu nom: «Guitarra arpegiada», «Guitarra distorsionada», «Pad»
            auto extra = [&] (const char* nom) { for (size_t k = 0; k < r.extres.size(); ++k) if (r.extres[k].nom == nom) return (int) k + creador::numPapers; return -1; };
            const int arp = extra ("Guitarra arpegiada"), dist = extra ("Guitarra distorsionada"), pad = extra ("Pad");
            comprova (r.extres.size() == 4 && arp > 0 && dist > 0 && pad > 0 && notes.size() == 8, "tres músics amb nom: guitarra arpegiada, guitarra distorsionada i pad");
            if (arp > 0) for (auto& x : notes[(size_t) arp]) { if (aLaPart (x, "Intro")) arpegiIntro += x.tick % 480 == 240; else ++arpegiFora; }
            if (dist > 0) for (auto& x : notes[(size_t) dist]) distTornada += aLaPart (x, "Tornada") && x.tick % 480 == 120;
            for (auto& x : notes[creador::PaperAcords]) pianoTornada += aLaPart (x, "Tornada") || aLaPart (x, "Intro");
            if (pad > 0) for (auto& x : notes[(size_t) pad]) padIntro += aLaPart (x, "Intro");
            comprova (arpegiFora == 0, "la guitarra arpegiada, només a la intro");
            for (auto& x : notes[creador::PaperAcords2]) arpegiFora += aLaPart (x, "Intro") ? 0 : 0;
            comprova (batIntro == 0 && baixIntro == 0, "a la intro, ni bateria ni baix");
            comprova (padIntro > 0, "a la intro, el pad");
            comprova (arpegiIntro > 0, "la guitarra arpegiada, a la intro (" + std::to_string (arpegiIntro) + ")");
            comprova (distTornada > 0 && pianoTornada == 0, "a la tornada, la guitarra distorsionada; l'Acords genèric no hi toca (ni a la intro)");
            bool batFora = false;
            for (auto& x : notes[creador::PaperBateria]) batFora = batFora || aLaPart (x, "Tornada");
            comprova (batFora, "fora de la intro, la bateria toca");
            // una frase nova sense res d'això: l'Acords 2 que havia posat la frase s'apaga
            const auto p2 = creador::interpreta ("una cançó pop", b);
            const auto r2 = creador::proposa (b, p2, at, &r);
            comprova (creador::fontDe (r2, creador::PaperAcords2).empty() && std::count_if (r2.extres.begin(), r2.extres.end(), [] (const creador::Extra& e) { return ! e.autom; }) == 1
                      && std::any_of (r2.extres.begin(), r2.extres.end(), [] (const creador::Extra& e) { return ! e.autom && e.rol == 2; }),
                      "els músics de la frase d'abans se'n van (1.129: els que tria el Creador sol no compten)");
            musics::posaActual (nullptr);
        });
    }
}
