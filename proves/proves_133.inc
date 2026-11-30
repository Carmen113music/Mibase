// 1.33: el Lector de cançons (Song Creator). Es fan cançons sintètiques amb bateria, baix i acords i s'han de
// trobar el tempo, la tonalitat, els acords i l'estructura.
namespace
{
    namespace canco133
    {
        struct Part { const char* nom; std::vector<std::pair<int, bool>> acords; int compassos; float energia; bool bateria; };

        struct Canco
        {
            std::vector<float> so;
            std::vector<std::pair<int, bool>> acordPerMig;   // la veritat: (arrel, menor) per mig compàs
            std::vector<int> limits;                         // compassos on comença cada part
            std::vector<std::string> noms;
        };

        // Una cançó: cada part repeteix els seus acords (un per compàs) tantes vegades com calgui.
        Canco fes (double fs, double bpm, const std::vector<Part>& parts, double silenciInicial = 0.37, unsigned llavor = 7)
        {
            Canco c;
            const double temps = 60.0 / bpm, compas = 4.0 * temps;
            int total = 0;
            for (auto& p : parts) total += p.compassos;
            const size_t n = (size_t) ((silenciInicial + total * compas + 1.0) * fs);
            c.so.assign (n, 0.0f);
            unsigned s = llavor;
            auto soroll = [&s] { s = s * 1664525u + 1013904223u; return (float) ((s >> 8) & 0xffff) / 32768.0f - 1.0f; };
            auto afegeix = [&] (double t0, double dur, const std::function<float (double)>& f)
            {
                const size_t i0 = (size_t) (t0 * fs), i1 = std::min (n, (size_t) ((t0 + dur) * fs));
                for (size_t i = i0; i < i1; ++i) c.so[i] += f ((double) (i - i0) / fs);
            };
            auto hz = [] (int midi) { return 440.0 * std::pow (2.0, (midi - 69) / 12.0); };
            const double pi2 = 6.283185307179586;
            int bar = 0;
            for (auto& p : parts)
            {
                c.limits.push_back (bar);
                c.noms.push_back (p.nom);
                for (int k = 0; k < p.compassos; ++k, ++bar)
                {
                    const auto ac = p.acords[(size_t) k % p.acords.size()];
                    c.acordPerMig.push_back (ac);
                    c.acordPerMig.push_back (ac);
                    const double t0 = silenciInicial + bar * compas;
                    const int arrel = ac.first;
                    // Acord: tríada a l'octava 4 amb harmònics (tipus orgue/pad), tot el compàs
                    const int notes[3] = { 57 + ((arrel - 9) % 12 + 12) % 12, 0, 0 };
                    const int n0 = notes[0];
                    const int ns[3] = { n0, n0 + (ac.second ? 3 : 4), n0 + 7 };
                    for (int nn : ns)
                    {
                        const double f = hz (nn);
                        const float g = 0.05f * p.energia;
                        afegeix (t0, compas, [=] (double t)
                        {
                            const double env = std::min (1.0, t / 0.02) * std::min (1.0, (compas - t) / 0.03);
                            double v = 0.0;
                            for (int h = 1; h <= 5; ++h) v += std::sin (pi2 * f * h * t) / h;
                            return (float) (g * env * v);
                        });
                    }
                    // Baix: la fonamental a l'octava 2, en corxeres
                    const double fb = hz (33 + ((arrel - 9) % 12 + 12) % 12 + 12);
                    for (int e = 0; e < 8; ++e)
                    {
                        const float g = 0.12f * p.energia;
                        afegeix (t0 + e * temps / 2, temps / 2 * 0.9, [=] (double t)
                        {
                            const double env = std::exp (-t * 4.0) * std::min (1.0, t / 0.005);
                            return (float) (g * env * (std::sin (pi2 * fb * t) + 0.4 * std::sin (pi2 * 2 * fb * t)));
                        });
                    }
                    if (! p.bateria) continue;
                    for (int b = 0; b < 4; ++b)
                    {
                        const double tb = t0 + b * temps;
                        // bombo a 1 i 3 (i a tots a les parts fortes)
                        if (b % 2 == 0 || p.energia > 0.9f)
                            afegeix (tb, 0.25, [=] (double t)
                            {
                                const double f = 50.0 + 90.0 * std::exp (-t * 30.0);
                                return (float) (0.5 * p.energia * std::exp (-t * 14.0) * std::sin (pi2 * f * t));
                            });
                        if (b % 2 == 1)
                            afegeix (tb, 0.15, [&, e = p.energia] (double t) { return 0.25f * e * (float) std::exp (-t * 25.0) * soroll(); });
                        for (int h = 0; h < 2; ++h)
                            afegeix (tb + h * temps / 2, 0.04, [&, e = p.energia] (double t) { return 0.06f * e * (float) std::exp (-t * 90.0) * soroll(); });
                    }
                }
            }
            return c;
        }

        // Quina part (índex) cau a cada compàs.
        int partDe (const std::vector<int>& limits, int bar)
        {
            int p = 0;
            for (size_t i = 0; i < limits.size(); ++i) if (bar >= limits[i]) p = (int) i;
            return p;
        }
    }

    void proves133()
    {
        using namespace mibase;
        using namespace canco133;

        prova ("1.33 Lector: graus i noms dels acords", []
        {
            comprova (lector::grau (9, true, 0) == "vi", "Am en C major: vi");
            comprova (lector::grau (10, false, 0) == "bVII", "Bb en C: bVII");
            comprova (lector::grau (5, false, 9) == "bVI", "F en A menor: bVI");
            comprova (lector::grau (9, true, 9) == "i", "Am en A menor: i");
            comprova (lector::grau (2, true, 9) == "iv", "Dm en A menor: iv");
            comprova (lector::nomAcord (10, false, 5, false) == "Bb", "en F major s'escriu Bb");
            comprova (lector::nomTonalitat (9, true) == "A menor", "A menor");
        });

        prova ("1.33 Lector: baixar la freqüència de mostreig", []
        {
            const double fs = 44100.0;
            std::vector<float> x ((size_t) fs * 2);
            for (size_t i = 0; i < x.size(); ++i)
                x[i] = (float) (0.5 * std::sin (6.283185307 * 440.0 * i / fs) + 0.5 * std::sin (6.283185307 * 9000.0 * i / fs));
            double fsN = 0.0;
            const auto y = lector::redueix (x.data(), x.size(), fs, fsN);
            comprova (std::abs (fsN - 11025.0) < 1.0 && std::abs ((double) y.size() - x.size() / 4.0) < 2.0, "44,1 kHz passa a 11 025 Hz");
            // el 440 queda; el 9000 (que no hi cap) ha de desaparèixer, no tornar com a soroll
            double e440 = 0.0, eTot = 0.0;
            for (size_t i = 2000; i < y.size() - 2000; ++i)
            {
                const double ref = 0.5 * std::sin (6.283185307 * 440.0 * (i * 4.0) / fs);
                e440 += ref * ref;
                eTot += (y[i] - ref) * (y[i] - ref);
            }
            comprova (eTot < e440 * 0.01, "el 440 es manté i el 9000 desapareix (error " + std::to_string (eTot / e440) + ")");
        });

        auto provaCanco = [] (const char* nom, double fs, double bpm, int to, bool menor, const std::vector<Part>& parts,
                              const std::vector<std::string>& nomsEsperats)
        {
            prova (nom, [=]
            {
                const auto c = fes (fs, bpm, parts);
                const auto t0 = std::chrono::steady_clock::now();
                std::vector<float> so = c.so;
                double fsA = fs;
                if (fs > 20000.0) so = lector::redueix (c.so.data(), c.so.size(), fs, fsA);
                const auto a = lector::analitza (so.data(), so.size(), fsA);
                const double ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count();
                comprova (a.correcte, std::string ("s'analitza: ") + a.error);
                if (! a.correcte) return;
                std::printf ("      bpm %.1f (alt %.1f, seg %.2f), %s (seg %.2f), %d compassos, %.0f ms\n      %s\n", a.bpm, a.bpmAlternatiu,
                             a.seguretatBpm, lector::nomTonalitat (a.to, a.menor).c_str(), a.seguretatTon, a.numCompassos(), ms,
                             lector::textEstructura (a).c_str());
                comprova (std::abs (a.bpm - bpm) < 1.5, "tempo " + std::to_string (a.bpm) + " (ha de ser " + std::to_string (bpm) + ")");
                comprova (a.to == to && a.menor == menor, "tonalitat " + lector::nomTonalitat (a.to, a.menor));
                // primer compàs: on comença la música (0,37 s)
                comprova (std::abs (a.iniciCompas - 0.37) < 0.06, "el primer compàs comença a " + std::to_string (a.iniciCompas));
                // acords per mig compàs
                int encerts = 0, total = 0;
                for (auto& ac : a.acords)
                    for (double m = ac.compas; m < ac.compas + ac.durada - 1e-6; m += 0.5)
                    {
                        const size_t i = (size_t) std::lround (m * 2.0);
                        if (i >= c.acordPerMig.size()) continue;
                        ++total;
                        if (c.acordPerMig[i].first == ac.arrel && c.acordPerMig[i].second == ac.menor) ++encerts;
                    }
                const double pct = total > 0 ? 100.0 * encerts / total : 0.0;
                comprova (pct >= 85.0 && total >= (int) c.acordPerMig.size() * 9 / 10, "acords encertats: " + std::to_string ((int) pct) + " %");
                // límits de les parts (±1 compàs)
                int limitsOk = 0;
                for (size_t i = 1; i < c.limits.size(); ++i)
                    for (auto& s : a.seccions) if (std::abs (s.compasIni - c.limits[i]) <= 1) { ++limitsOk; break; }
                comprova (limitsOk >= (int) (c.limits.size() - 1) * 3 / 4,
                          "canvis de part trobats: " + std::to_string (limitsOk) + " de " + std::to_string (c.limits.size() - 1));
                // noms: a cada compàs, el nom de la part trobada ha de ser l'esperat (almenys el 75 % dels compassos)
                int nomsOk = 0;
                for (int bar = 0; bar < a.numCompassos(); ++bar)
                {
                    const auto esperat = nomsEsperats[(size_t) partDe (c.limits, bar)];
                    for (auto& s : a.seccions)
                        if (bar >= s.compasIni && bar < s.compasFi && s.nom == esperat) { ++nomsOk; break; }
                }
                comprova (nomsOk >= a.numCompassos() * 3 / 4, "noms de les parts encertats: " + std::to_string (nomsOk) + " de " + std::to_string (a.numCompassos()));
            });
        };

        // A menor, 124 bpm: Intro · Estrofa · Tornada · Estrofa · Tornada · Pont · Tornada · Final
        const std::pair<int, bool> Am { 9, true }, F { 5, false }, Cc { 0, false }, G { 7, false }, Dm { 2, true }, E { 4, false };
        const Part intro { "Intro", { Am, F, Cc, G }, 4, 0.35f, false };
        const Part estrofa { "Estrofa", { Am, F, Cc, G }, 8, 0.6f, true };
        const Part tornada { "Tornada", { F, G, Am, Am }, 8, 1.0f, true };
        const Part pont { "Pont", { Dm, Dm, E, E }, 4, 0.7f, true };
        const Part final { "Final", { Am }, 4, 0.4f, false };
        provaCanco ("1.33 Lector: cançó en A menor a 124 bpm (11 kHz)", 11025.0, 124.0, 9, true,
                    { intro, estrofa, tornada, estrofa, tornada, pont, tornada, final },
                    { "Intro", "Estrofa", "Tornada", "Estrofa", "Tornada", "Pont", "Tornada", "Final" });

        Part finalIgual = intro;
        finalIgual.nom = "Final";
        provaCanco ("1.33 Lector: a 44,1 kHz i amb el final igual que la intro", 44100.0, 124.0, 9, true,
                    { intro, estrofa, tornada, estrofa, tornada, pont, tornada, finalIgual },
                    { "Intro", "Estrofa", "Tornada", "Estrofa", "Tornada", "Pont", "Tornada", "Final" });

        // G major, 92 bpm, a 44,1 kHz: Estrofa · Tornada · Estrofa · Tornada · Tornada
        const std::pair<int, bool> Gm { 7, false }, D { 2, false }, Em { 4, true }, Cm { 0, false };
        const Part e2 { "Estrofa", { Gm, D, Em, Cm }, 8, 0.55f, true };
        const Part t2 { "Tornada", { Cm, D, Gm, Gm }, 8, 1.0f, true };
        provaCanco ("1.33 Lector: cançó en G major a 92 bpm (44,1 kHz)", 44100.0, 92.0, 7, false,
                    { e2, t2, e2, t2, t2 }, { "Estrofa", "Tornada", "Estrofa", "Tornada", "Tornada" });

        // Rock ràpid en E major a 168 bpm
        const std::pair<int, bool> Ee { 4, false }, B { 11, false }, Csm { 1, true }, A { 9, false };
        const Part e3 { "Estrofa", { Ee, Ee, A, B }, 8, 0.6f, true };
        const Part t3 { "Tornada", { Csm, A, Ee, B }, 8, 1.0f, true };
        const Part i3 { "Intro", { Ee }, 4, 0.5f, true };
        provaCanco ("1.33 Lector: rock en E major a 168 bpm", 11025.0, 168.0, 4, false,
                    { i3, e3, t3, e3, t3, t3 }, { "Intro", "Estrofa", "Tornada", "Estrofa", "Tornada", "Tornada" });

        prova ("1.33 Lector: silenci o massa curt no peten", []
        {
            std::vector<float> zero (11025 * 30, 0.0f);
            const auto a = lector::analitza (zero.data(), zero.size(), 11025.0);
            comprova (! a.correcte && ! a.error.empty(), "silenci: no correcte, amb missatge");
            std::vector<float> curt (11025 * 5, 0.1f);
            comprova (! lector::analitza (curt.data(), curt.size(), 11025.0).correcte, "5 segons: massa curta");
            bool aturat = false;
            const auto c = canco133::fes (11025.0, 120.0, { { "x", { { 0, false } }, 16, 1.0f, true } });
            const auto b = lector::analitza (c.so.data(), c.so.size(), 11025.0, [&] (float p) { if (p > 0.2f) { aturat = true; return false; } return true; });
            comprova (aturat && ! b.correcte, "es pot aturar a mitges");
        });
    }
}

namespace
{
    std::vector<unsigned char> id3Marc (int versio, const std::string& id, int codi, const std::vector<unsigned char>& text)
    {
        std::vector<unsigned char> m (id.begin(), id.end());
        const size_t n = text.size() + 1;
        if (versio == 4) { m.push_back ((unsigned char) ((n >> 21) & 0x7F)); m.push_back ((unsigned char) ((n >> 14) & 0x7F)); m.push_back ((unsigned char) ((n >> 7) & 0x7F)); m.push_back ((unsigned char) (n & 0x7F)); }
        else { m.push_back (0); m.push_back (0); m.push_back ((unsigned char) (n >> 8)); m.push_back ((unsigned char) (n & 0xFF)); }
        m.push_back (0); m.push_back (0);
        m.push_back ((unsigned char) codi);
        m.insert (m.end(), text.begin(), text.end());
        return m;
    }
    std::vector<unsigned char> id3 (int versio, const std::vector<std::vector<unsigned char>>& marcs)
    {
        std::vector<unsigned char> cos;
        for (auto& m : marcs) cos.insert (cos.end(), m.begin(), m.end());
        for (int i = 0; i < 20; ++i) cos.push_back (0);   // farciment
        const size_t n = cos.size();
        std::vector<unsigned char> t { 'I', 'D', '3', (unsigned char) versio, 0, 0,
                                       (unsigned char) ((n >> 21) & 0x7F), (unsigned char) ((n >> 14) & 0x7F), (unsigned char) ((n >> 7) & 0x7F), (unsigned char) (n & 0x7F) };
        t.insert (t.end(), cos.begin(), cos.end());
        for (int i = 0; i < 100; ++i) t.push_back (0xFF);   // «àudio»
        return t;
    }
    std::vector<unsigned char> bytes (const std::string& s) { return { s.begin(), s.end() }; }

    void proves133b()
    {
        using namespace mibase;
        prova ("1.33 Biblioteca: etiquetes ID3 (2.3 i 2.4, ISO, UTF-16 i UTF-8)", []
        {
            // 2.3: títol en ISO-8859-1 amb accent («Càntic»), artista en UTF-16 amb BOM, pista «3/11», any
            std::vector<unsigned char> u16 { 0xFF, 0xFE };
            for (char c : std::string ("Els Pets")) { u16.push_back ((unsigned char) c); u16.push_back (0); }
            const auto t = id3 (3, { id3Marc (3, "TIT2", 0, { 'C', 0xE0, 'n', 't', 'i', 'c' }), id3Marc (3, "TPE1", 1, u16),
                                     id3Marc (3, "TALB", 0, bytes ("Fruita del temps")), id3Marc (3, "TRCK", 0, bytes ("3/11")),
                                     id3Marc (3, "TYER", 0, bytes ("1994")) });
            const auto m = cancons::llegeixId3 (t.data(), t.size());
            comprova (m.titol == "C\xC3\xA0ntic", "títol amb accent: " + m.titol);
            comprova (m.grup == "Els Pets", "artista en UTF-16: " + m.grup);
            comprova (m.disc == "Fruita del temps" && m.pista == 3 && m.any == 1994, "disc, pista i any");
            // 2.4 amb UTF-8 i l'artista del disc (TPE2) que mana sobre el de la cançó
            const auto t4 = id3 (4, { id3Marc (4, "TIT2", 3, bytes ("Ciutat d'Est\xC3\xADu")), id3Marc (4, "TPE1", 3, bytes ("Grup feat. Algú")),
                                      id3Marc (4, "TPE2", 3, bytes ("Grup")), id3Marc (4, "TDRC", 3, bytes ("2015-04-01")) });
            const auto m4 = cancons::llegeixId3 (t4.data(), t4.size());
            comprova (m4.titol == "Ciutat d'Est\xC3\xADu" && m4.grup == "Grup" && m4.any == 2015, "2.4 en UTF-8, TPE2 i TDRC");
            const unsigned char res[4] = { 0xFF, 0xFB, 0x90, 0x00 };
            comprova (cancons::llegeixId3 (res, 4).titol.empty(), "sense etiqueta: buit");
            auto trencat = t4;
            trencat.resize (24);
            const auto mt = cancons::llegeixId3 (trencat.data(), trencat.size());
            comprova (mt.grup.empty(), "etiqueta tallada: no peta");
        });

        prova ("1.33 Biblioteca: grup, disc i títol a partir del camí", []
        {
            auto m = cancons::deCami ("D:\\M\xC3\xBAsica\\Coldplay\\2008 - Viva la Vida\\03 - Viva la Vida.mp3");
            comprova (m.grup == "Coldplay" && m.disc == "Viva la Vida" && m.any == 2008 && m.pista == 3 && m.titol == "Viva la Vida",
                      "Coldplay / 2008 - Viva la Vida / 03 - …: " + m.grup + " | " + m.disc + " | " + m.titol);
            m = cancons::deCami ("/home/r/Musica/Love of Lesbian/1999 (2009)/1-07 Club de fans de John Boy.mp3");
            comprova (m.disc == "1999" && m.any == 2009 && m.pista == 7 && m.titol == "Club de fans de John Boy", "disc «1999 (2009)» i pista 1-07: " + m.disc);
            m = cancons::deCami ("C:/x/Vetusta Morla/Mapas/Vetusta Morla - Copenhague.mp3");
            comprova (m.titol == "Copenhague" && m.pista == 0, "«Grup - Títol»: " + m.titol);
            m = cancons::deCami ("C:/x/Grup/Disc/7 Seconds.mp3");
            comprova (m.titol == "Seconds" && m.pista == 7, "un número és pista (com fan els reproductors)");
            const auto c = cancons::combina ({ "", "", "Títol ID3", 0, 0 }, m);
            comprova (c.titol == "Títol ID3" && c.grup == "Grup" && c.pista == 7, "l'ID3 mana i el camí omple");
        });

        prova ("1.33 Biblioteca: desar, llegir i corregir", []
        {
            const auto c = canco133::fes (11025.0, 120.0, { { "Estrofa", { { 9, true }, { 5, false }, { 0, false }, { 7, false } }, 8, 0.6f, true },
                                                           { "Tornada", { { 5, false }, { 7, false }, { 0, false }, { 0, false } }, 8, 1.0f, true },
                                                           { "Estrofa", { { 9, true }, { 5, false }, { 0, false }, { 7, false } }, 8, 0.6f, true },
                                                           { "Tornada", { { 5, false }, { 7, false }, { 0, false }, { 0, false } }, 8, 1.0f, true } });
            const auto a = lector::analitza (c.so.data(), c.so.size(), 11025.0);
            cancons::Biblioteca b;
            b.estils = { "Indie", "Rock" };
            b.estilsDeGrup["Grup"] = { "Indie" };
            cancons::Fitxa f;
            f.fitxer = "C:/M/Grup/Disc/01 - Prova.mp3";
            f.meta = cancons::deCami (f.fitxer);
            f.estils = { "Indie" };
            f.etiquetes = { cancons::netejaEtiqueta ("#\xC3\x8Dntima ") };
            comprova (f.etiquetes[0] == "\xC3\xADntima", "#Íntima → íntima");
            cancons::aplicaAnalisi (f, a);
            comprova (f.analitzada && ! f.seccions.empty() && ! f.acords.empty(), "l'anàlisi passa a la fitxa");
            b.cancons.push_back (f);
            const auto text = cancons::desa (b);
            const auto l = cancons::llegeix (text);
            comprova (l.has_value() && l->cancons.size() == 1, "es torna a llegir");
            if (! l) return;
            const auto& g = l->cancons[0];
            comprova (g.meta.titol == "Prova" && g.estils == f.estils && g.etiquetes == f.etiquetes && std::abs (g.bpm - f.bpm) < 1e-9
                      && g.to == f.to && g.menor == f.menor && g.acords.size() == f.acords.size() && g.seccions.size() == f.seccions.size()
                      && g.seccions[0].graus == f.seccions[0].graus && l->estilsDeGrup.at ("Grup") == b.estilsDeGrup.at ("Grup"),
                      "tot igual després de desar i llegir");
            comprova (! cancons::llegeix ("no és json").has_value(), "un fitxer malmès no peta");
            // Corregir la tonalitat: C major (relativa) → els graus canvien
            auto h = g;
            cancons::corregeixTonalitat (h, 9, true);
            const auto enLa = h.seccions[0].graus;
            cancons::corregeixTonalitat (h, 0, false);
            comprova (h.tonCorregida && ! enLa.empty() && enLa[0] == "i" && h.seccions[0].graus[0] == "vi",
                      "Am passa de i (A menor) a vi (C major)");
            cancons::corregeixTonalitat (h, 9, true);
            cancons::aplicaAnalisi (h, a);
            comprova (h.to == 9 && h.menor, "tornar a analitzar no esborra la correcció");
            cancons::corregeixBpm (h, h.bpm * 2.0);
            comprova (h.bpmCorregit && std::abs (h.bpm - 240.0) < 0.5 && std::abs (h.bpmAlternatiu - 120.0) < 0.5, "doble del tempo");
            const auto r = cancons::resum (g);
            comprova (r.find ("Prova") != std::string::npos && r.find ("Tempo: 120") != std::string::npos && r.find (g.nomTonalitat()) != std::string::npos
                      && r.find ("Estrofa:") != std::string::npos && r.find ("#\xC3\xADntima") != std::string::npos, "el resum ho porta tot");
            std::printf ("%s\n", r.c_str());
            const auto d = b.discs();
            comprova (d.size() == 1 && d[0].cancons == 1 && d[0].revisades == 0, "llista de discs");
            comprova (b.comptaEstils().at ("Indie") == 1 && b.comptaEstils().at ("Rock") == 0, "compte d'estils");
            // Estadístiques de l'estil: una segona cançó, revisada i de referència, pesa més
            auto f2 = g;
            f2.fitxer = "C:/M/Grup/Disc/02 - Dos.mp3";
            f2.revisada = f2.referencia = true;
            cancons::corregeixBpm (f2, 100.0);
            f2.etiquetes = { "canyera" };
            b.cancons.push_back (f2);
            const auto e = cancons::estadistiques (b, "Indie");
            comprova (e.cancons == 2 && e.analitzades == 2 && e.revisades == 1 && e.referencies == 1, "comptes de l'estil");
            comprova (std::abs (e.bpmMin - 100.0) < 0.5 && std::abs (e.bpmMax - 120.0) < 0.5 && std::abs (e.bpmMitja - 104.0) < 0.5,
                      "tempo mínim, màxim i mitjana amb pesos (" + std::to_string (e.bpmMitja) + ")");
            comprova (! e.etiquetes.empty() && e.etiquetes[0].first == "canyera" && std::abs (e.etiquetes[0].second - 2.0) < 1e-9, "etiqueta de més pes primer");
            comprova (e.progressions.count ("Estrofa") && e.progressions.at ("Estrofa")[0].second > 2.4, "la progressió de l'estrofa suma les dues");
            comprova (! e.estructures.empty() && e.estructures[0].first.find ("Estrofa") != std::string::npos, "estructura típica");
            comprova (cancons::estadistiques (b, "Rock").cancons == 0, "estil buit");
        });
    }
}
