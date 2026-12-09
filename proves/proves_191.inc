// 1.91: la melodia de la veu al Song Creator.
namespace
{
    void proves191()
    {
        using namespace mibase;

        // Una biblioteca de «n» cançons en Do major amb la veu: a l'Estrofa i a la Tornada, només notes repetides i
        // passos de 2 semitons, sempre a les negres.
        auto biblio = [] (int n)
        {
            cancons::Biblioteca b;
            for (int i = 0; i < n; ++i)
            {
                cancons::Fitxa f;
                f.fitxer = "c" + std::to_string (i) + ".wav"; f.analitzada = true; f.revisada = true; f.bpm = 110; f.to = 0; f.menor = false;
                f.seccions.push_back ({});
                for (const char* part : { "Estrofa", "Tornada" })
                {
                    lector::EstadistiquesVeu e;
                    e.notes = 40; e.compassos = 8; e.frases = 6; e.setzenesFrases = 96;
                    e.intervals[12] = 15; e.intervals[14] = 12; e.intervals[10] = 12;
                    for (int g : { 0, 2, 4, 5, 7, 9, 11 }) e.graus[(size_t) g] = g == 0 || g == 4 || g == 7 ? 20 : 8;
                    for (int s : { 0, 4, 8, 12 }) e.posicio[(size_t) s] = 10;
                    e.registre[12] = 30; e.registre[14] = 10; e.registre[10] = 10;
                    e.notaMin = 57; e.notaMax = 67;
                    f.veu[part] = e;
                }
                b.cancons.push_back (f);
            }
            return b;
        };
        auto veuDe = [] (const creador::Proposta& r, int part)
        {
            const int v = creador::musicVeu (r);
            if (v < 0) return std::vector<musics::NotaSona> {};
            return creador::notesPerPaper (r, part)[(size_t) v];
        };
        auto busca = [] (const creador::Proposta& r, const char* nom)
        {
            for (size_t i = 0; i < r.parts.size(); ++i) if (r.parts[i].nom == nom) return (int) i;
            return -1;
        };

        prova ("1.91 Creador: la veu canta a les parts de cantar i aprèn de les cançons", [&]
        {
            auto b = biblio (60);
            auto p = creador::interpreta ("Una can\xC3\xA7\xC3\xB3", b);
            std::mt19937 at (3);
            auto r = creador::proposa (b, p, at);
            comprova (r.veu.cancons == 60 && r.veu.biblioteca == 60, "60 cançons amb veu");
            const int v = creador::musicVeu (r);
            comprova (v >= creador::numPapers, "hi ha el músic Veu");
            if (v < 0) return;
            const auto& ex = r.extres[(size_t) (v - creador::numPapers)];
            comprova (ex.nom == "Veu" && ex.so.instrument == vocal::idInstrument, "es diu Veu i sona amb el Vocal Melody");
            const int e = busca (r, "Estrofa"), t = busca (r, "Tornada"), in = busca (r, "Intro");
            comprova (e >= 0 && t >= 0, "la proposta té estrofa i tornada");
            if (e < 0 || t < 0) return;
            const auto ne = veuDe (r, e), nt = veuDe (r, t);
            comprova (ne.size() >= (size_t) r.parts[(size_t) e].compassos && ! nt.empty(), "canta a l'estrofa i a la tornada");
            if (in >= 0) comprova (veuDe (r, in).empty(), "a la intro no canta");
            // apresa: gairebé tot són notes repetides o passos petits, i a les negres
            int petits = 0, total = 0, aNegra = 0, aEscala = 0, notes = 0;
            for (auto* nn : { &ne, &nt })
            {
                for (size_t i = 0; i < nn->size(); ++i)
                {
                    const auto& x = (*nn)[i];
                    ++notes;
                    aNegra += x.tick % musics::ticksTemps == 0;
                    const int g = ((x.nota - r.to) % 12 + 12) % 12;
                    const bool esc = r.menor ? (g == 0 || g == 2 || g == 3 || g == 5 || g == 7 || g == 8 || g == 10) : (g == 0 || g == 2 || g == 4 || g == 5 || g == 7 || g == 9 || g == 11);
                    aEscala += esc;
                    if (i > 0) { ++total; petits += std::abs (x.nota - (*nn)[i - 1].nota) <= 2; }
                }
            }
            comprova (total > 0 && petits * 100 / total >= 70, "passos petits: " + std::to_string (petits) + "/" + std::to_string (total));
            comprova (notes > 0 && aNegra * 100 / notes >= 85, "a les negres: " + std::to_string (aNegra) + "/" + std::to_string (notes));
            comprova (notes > 0 && aEscala * 100 / notes >= 95, "notes de l'escala: " + std::to_string (aEscala) + "/" + std::to_string (notes));
            bool registre = true, mono = true;
            for (auto* nn : { &ne, &nt })
                for (size_t i = 0; i < nn->size(); ++i)
                {
                    registre = registre && (*nn)[i].nota >= 48 && (*nn)[i].nota <= 76;
                    if (i > 0) mono = mono && (*nn)[i - 1].tick + (*nn)[i - 1].durada <= (*nn)[i].tick;
                }
            comprova (registre, "dins del registre d'una veu");
            comprova (mono, "una nota alhora (no es trepitgen)");
            const auto info = creador::infoVeu (r, "Tornada");
            comprova (info.cancons == 60 && ! info.ambRegles, "60 cançons: sense regles");
        });

        prova ("1.91 Creador: les parts iguals canten el mateix; «un altre patró» canvia la melodia", [&]
        {
            auto b = biblio (30);
            auto p = creador::interpreta ("Una can\xC3\xA7\xC3\xB3", b);
            std::mt19937 at (5);
            auto r = creador::proposa (b, p, at);
            std::vector<int> tornades;
            for (size_t i = 0; i < r.parts.size(); ++i) if (r.parts[i].nom == "Tornada") tornades.push_back ((int) i);
            comprova (tornades.size() >= 2, "hi ha dues tornades");
            if (tornades.size() < 2) return;
            auto alturesDe = [&] (int part) { std::vector<int> v; for (auto& x : veuDe (r, part)) v.push_back (x.nota); return v; };
            const auto a = alturesDe (tornades[0]), c = alturesDe (tornades[1]);
            bool iguals = a == c;
            if (! iguals && r.parts[(size_t) tornades[0]].graus == r.parts[(size_t) tornades[1]].graus) iguals = false;
            comprova (r.parts[(size_t) tornades[0]].graus != r.parts[(size_t) tornades[1]].graus || iguals, "les dues tornades canten igual");
            const int v = creador::musicVeu (r);
            creador::unAltrePatro (r, tornades[0], v);
            comprova (alturesDe (tornades[0]) != a, "un altre patró: una altra melodia");
            comprova (alturesDe (tornades[1]) == alturesDe (tornades[0]), "i a totes les tornades");
        });

        prova ("1.91 Creador: amb poques cançons, regles; «sense veu» i «He entès»", [&]
        {
            cancons::Biblioteca b = biblio (3);
            auto p = creador::interpreta ("Una can\xC3\xA7\xC3\xB3", b);
            std::mt19937 at (7);
            auto r = creador::proposa (b, p, at);
            comprova (creador::infoVeu (r, "Estrofa").ambRegles, "3 cançons: es completa amb regles");
            const int e = busca (r, "Estrofa");
            comprova (e >= 0 && ! veuDe (r, e).empty(), "i canta igualment");
            // «He entès»: la veu és un xip que es pot apagar
            bool xip = false;
            for (auto& f : creador::filesEntes (r, p))
                for (auto& x : f.xips) if (x.clau == "veus" && x.clicable && (f.part != "Estrofa" || x.actiu)) xip = true;
            comprova (xip, "a «He entès» la veu es pot tocar");
            if (e >= 0)
            {
                creador::commutaEntes (p, r, "Estrofa", "veus", false);
                creador::aplicaInstruments (r, p);
                comprova (veuDe (r, e).empty(), "apagada a l'estrofa, no hi canta");
            }
            auto p2 = creador::interpreta ("Una can\xC3\xA7\xC3\xB3 sense veu", b);
            std::mt19937 at2 (7);
            auto r2 = creador::proposa (b, p2, at2);
            bool cap = true;
            for (size_t i = 0; i < r2.parts.size(); ++i) cap = cap && veuDe (r2, (int) i).empty();
            comprova (cap, "«sense veu»: no canta enlloc");
        });

        prova ("1.91 Creador: «Passa a pistes» crea la pista de la Veu amb el Vocal Melody", [&]
        {
            auto b = biblio (25);
            auto p = creador::interpreta ("Una can\xC3\xA7\xC3\xB3", b);
            std::mt19937 at (9);
            auto r = creador::proposa (b, p, at);
            std::vector<Pista> plantilles;
            for (int k = 0; k < creador::numMusics (r); ++k)
            {
                Pista t; t.tipus = "midi"; t.instrument = creador::soDe (r, k).instrument; t.estatInstrument = creador::soDe (r, k).estat;
                plantilles.push_back (t);
            }
            Projecte pr;
            creador::passaAPistes (pr, r, 1.0, plantilles, true);
            const Pista* veu = nullptr;
            for (auto& t : pr.pistes) if (t.nom == "Veu") veu = &t;
            comprova (veu != nullptr && veu->instrument == vocal::idInstrument, "pista «Veu» amb el Vocal Melody");
            int notes = 0;
            if (veu != nullptr) for (auto& c : veu->clips) notes += (int) c.notes.size();
            comprova (notes > 10, "amb la melodia (" + std::to_string (notes) + " notes)");
        });

        prova ("1.91.1 Creador: el dau de la tonalitat, si canvia de major a menor, canvia també els acords", []
        {
            cancons::Biblioteca b;
            for (int i = 0; i < 20; ++i)
            {
                cancons::Fitxa f;
                f.fitxer = "t" + std::to_string (i) + ".wav"; f.analitzada = true; f.revisada = true; f.bpm = 100;
                f.to = 4; f.menor = i % 2 == 1;   // Mi major i Mi menor
                f.seccions.push_back ({});
                b.cancons.push_back (f);
            }
            auto p = creador::interpreta ("Una can\xC3\xA7\xC3\xB3", b);
            std::mt19937 at (2);
            auto r = creador::proposa (b, p, at);
            auto coherent = [] (const creador::Proposta& x)
            {
                // en menor, cap acord major a la tònica («I»); en major, cap acord menor a la tònica («i»)
                for (auto& pt : x.parts)
                    for (auto& g : pt.graus)
                        if ((x.menor && g == "I") || (! x.menor && g == "i")) return false;
                return true;
            };
            int canvis = 0;
            bool tot = coherent (r);
            for (int k = 0; k < 30; ++k)
            {
                const bool abans = r.menor;
                creador::dauTonalitat (r, b, p, at);
                canvis += r.menor != abans;
                tot = tot && coherent (r);
            }
            comprova (canvis > 0, "el dau ha canviat de mode alguna vegada");
            comprova (tot, "els acords sempre són del mode de la tonalitat");
            // amb una part amb cadenat, el mode no canvia
            r.parts[0].cadenat = true;
            if (r.parts[0].graus.empty()) r.parts[0].graus = { r.menor ? "i" : "I", "V" };
            const bool mode = r.menor;
            bool igual = true;
            for (int k = 0; k < 20; ++k) { creador::dauTonalitat (r, b, p, at); igual = igual && r.menor == mode; }
            comprova (igual, "amb acords amb cadenat, el mode es queda");
        });

        prova ("1.91.2 Creador: escoltar mentre es prepara (a trossos i amb diversos fils)", [&]
        {
            auto b = biblio (25);
            auto p = creador::interpreta ("Una can\xC3\xA7\xC3\xB3", b);
            std::mt19937 at (4);
            auto r = creador::proposa (b, p, at);
            r.sons[creador::PaperBaix] = { subbass::idInstrument, {}, {}, "SUB" };
            const double fs = 22050.0;
            creador::CreaInstrument crea = [&] (int paper) -> creador::InstrumentPaper
            {
                std::shared_ptr<Instrument> ins;
                if (paper == creador::PaperBaix) ins = std::make_shared<subbass::SubBass>();
                else if (paper == creador::musicVeu (r)) ins = std::make_shared<vocal::VocalMelody>();
                if (ins) ins->prepara (fs, 256);
                return { ins, {} };
            };
            // el mateix so que sonaProposta (sense normalitzar): comparem la forma, no el volum
            const auto t0 = std::chrono::steady_clock::now();
            const auto tot = creador::sonaProposta (r, -1, fs, crea);
            const double tTot = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
            std::shared_ptr<bateria::Mostra> viva;
            double tLlest = -1.0;
            size_t preparatAlLlest = 0;
            const auto t1 = std::chrono::steady_clock::now();
            creador::sonaPropostaViva (r, -1, fs, crea, [&] (std::shared_ptr<bateria::Mostra> m)
            {
                viva = m;
                tLlest = std::chrono::duration<double> (std::chrono::steady_clock::now() - t1).count();
                if (m && m->preparat) preparatAlLlest = m->preparat->load();
            }, nullptr, 3, 1.5);
            const double tViva = std::chrono::duration<double> (std::chrono::steady_clock::now() - t1).count();
            std::printf ("        (tota: %.2f s; viva: sona als %.2f s, acaba als %.2f s)\n", tTot, tLlest, tViva);
            comprova (tot != nullptr && viva != nullptr && viva->preparat != nullptr, "sona");
            if (! tot || ! viva) return;
            comprova (viva->L.size() == tot->L.size() && viva->preparat->load() == viva->L.size(), "al final, tota preparada");
            comprova (preparatAlLlest >= (size_t) (1.5 * fs) && preparatAlLlest < viva->L.size(), "comença a sonar abans d'acabar (amb 1,5 s a punt)");
            comprova (tLlest < tTot * 0.6, "comença molt abans que la manera d'abans");
            // la mateixa música: correlació alta entre les dues versions
            double sxy = 0, sxx = 0, syy = 0;
            for (size_t i = 0; i < tot->L.size(); ++i) { sxy += tot->L[i] * viva->L[i]; sxx += tot->L[i] * tot->L[i]; syy += viva->L[i] * viva->L[i]; }
            const double corr = sxy / std::sqrt (std::max (1e-12, sxx * syy));
            comprova (corr > 0.97, "el mateix so (correlació " + std::to_string (corr) + ")");
            float pic = 0.0f;
            for (auto x : viva->L) pic = std::max (pic, std::abs (x));
            comprova (pic <= 1.0f && totFinit (viva->L), "no satura");
            // aturar a mig fer
            std::atomic<bool> para { false };
            bool cridat = false;
            const auto t2 = std::chrono::steady_clock::now();
            creador::sonaPropostaViva (r, -1, fs, crea, [&] (std::shared_ptr<bateria::Mostra>) { cridat = true; para.store (true); }, &para, 3, 0.5);
            const double tPara = std::chrono::duration<double> (std::chrono::steady_clock::now() - t2).count();
            comprova (cridat && tPara < tViva * 0.6, "si s'atura, plega aviat");
        });
    }
}
