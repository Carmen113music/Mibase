// 1.55: Mibase Vocal Melody (veu sintetitzada per formants que taral·leja les melodies).
#include "mibase/VocalMelody.h"
#include <set>
namespace
{
    std::unique_ptr<mibase::vocal::VocalMelody> vocalDe (const std::string& canvis, bool net = true)
    {
        auto s = std::make_unique<mibase::vocal::VocalMelody>();
        s->posaEstat (mibase::vocal::construeix (canvis));
        if (net) for (int p : { (int) mibase::vocal::RvMix, (int) mibase::vocal::DlMix }) s->posa (p, 0.0f);
        s->prepara (48000, 256);
        return s;
    }
    struct SonVM { std::vector<float> L, R; };
    // events: (mostra, estat, nota, velocitat), en blocs de 256 a 48 kHz
    SonVM sonaVM (mibase::vocal::VocalMelody& s, std::vector<std::array<int, 4>> ev, int total, int bloc = 256)
    {
        SonVM r;
        r.L.assign ((size_t) total, 0.0f);
        r.R.assign ((size_t) total, 0.0f);
        for (int a = 0; a < total; a += bloc)
        {
            const int n = std::min (bloc, total - a);
            std::vector<mibase::EventInstrument> e;
            for (auto& x : ev) if (x[0] >= a && x[0] < a + n) e.push_back ({ x[0] - a, (std::uint8_t) x[1], (std::uint8_t) x[2], (std::uint8_t) x[3] });
            s.processa (e.data(), (int) e.size(), r.L.data() + a, r.R.data() + a, n);
        }
        return r;
    }
    double rmsVM (const std::vector<float>& v, int a, int b)
    {
        double e = 0.0;
        a = std::max (0, a); b = std::min ((int) v.size(), b);
        for (int i = a; i < b; ++i) e += (double) v[(size_t) i] * v[(size_t) i];
        return std::sqrt (e / std::max (1, b - a));
    }
    /** Clics: mostres on la forma d'ona es trenca (segona diferència molt més gran que la del voltant). La veu no en
        té mai; un tall o un salt de to sense rampa sí. */
    int clics (const std::vector<float>& v)
    {
        const int n = (int) v.size(), w = 480;
        if (n < 3 * w) return 0;
        std::vector<double> d2 ((size_t) n, 0.0);
        for (int i = 1; i + 1 < n; ++i) d2[(size_t) i] = std::abs ((double) v[(size_t) i + 1] - 2.0 * v[(size_t) i] + v[(size_t) i - 1]);
        double suma = 0;
        for (int i = 0; i < w; ++i) suma += d2[(size_t) i];
        int c = 0;
        for (int i = w / 2; i + w / 2 < n; ++i)
        {
            const double mitjana = suma / w;
            if (d2[(size_t) i] > 0.02 && d2[(size_t) i] > 10.0 * mitjana) ++c;
            if (i + w / 2 < n && i - w / 2 >= 0) { suma += d2[(size_t) (i + w / 2)] - d2[(size_t) (i - w / 2)]; }
        }
        return c;
    }
    // una melodia: (nota, inici en negres, durada en negres) a 100 bpm
    std::vector<std::array<int, 4>> melodia (std::vector<std::array<double, 3>> notes, double bpm = 100.0, int vel = 100)
    {
        std::vector<std::array<int, 4>> ev;
        const double neg = 48000.0 * 60.0 / bpm;
        for (auto& n : notes)
        {
            ev.push_back ({ (int) (n[1] * neg) + 4800, 0x90, (int) n[0], vel });
            ev.push_back ({ (int) ((n[1] + n[2]) * neg) + 4800, 0x80, (int) n[0], 0 });
        }
        std::sort (ev.begin(), ev.end(), [] (auto& a, auto& b) { return a[0] < b[0] || (a[0] == b[0] && a[1] < b[1]); });
        return ev;
    }

    void proves155()
    {
        using namespace mibase;
        using namespace mibase::vocal;
        sinte::tempo().store (100.0);

        prova ("1.55 Vocal Melody: llegeix síl·labes i seqüències", []
        {
            Sil s;
            comprova (llegeixSil ("Ta", s) && s.inici == CT && s.v1 == VA && s.coda == CCap, "Ta");
            comprova (llegeixSil ("pam", s) && s.inici == CP && s.v1 == VA && s.coda == CM, "pam");
            comprova (llegeixSil ("Yeah", s) && s.inici == CY && s.v1 == VE && s.v2 == VA, "Yeah");
            comprova (llegeixSil ("Ooh", s) && s.inici == CCap && s.v1 == VU, "Ooh");
            comprova (llegeixSil ("Mmm", s) && s.v1 == VM, "Mmm");
            comprova (llegeixSil ("Rè", s) && s.inici == CR && s.v1 == VE, "Rè (accent)");
            comprova (! llegeixSil ("---", s), "sense vocal");
            const auto q = llegeixSeq ("Tu-re ta ta-ra ti-tu-pam");
            comprova (q.size() == 8, "8 síl·labes: " + std::to_string (q.size()));
            comprova (q.size() == 8 && q[7].inici == CP && q[7].coda == CM, "l'última és «pam»");
            comprova (textSil (q.empty() ? Sil {} : q[0]) == "Tu", "text «Tu»: " + (q.empty() ? std::string() : textSil (q[0])));
            comprova (silabesFixes().size() == 20, "20 síl·labes fixes");
        });

        prova ("1.55 Vocal Melody: la seqüència es desa a l'estat i torna", []
        {
            VocalMelody a;
            a.posaSequencia ("Na na; la=la");
            const auto e = a.estat();
            comprova (e.find (";seq=Na na  la la") != std::string::npos, "seq dins l'estat: " + e.substr (e.find ("seq=")));
            VocalMelody b;
            b.posaEstat (e);
            comprova (b.sequencia() == a.sequencia(), "la mateixa seqüència");
            // un estat sense «seq» torna a la de fàbrica
            b.posaEstat ("mibase-vocal=1;vol=0");
            comprova (b.sequencia() == "Tu-re ta ta-ra ti-tu-pam", "sense seq: la de fàbrica");
        });

        prova ("1.55 Vocal Melody: declara 80 ms de retard (consonants abans) i 0 sense", []
        {
            auto s = vocalDe ("");
            sonaVM (*s, {}, 512);
            comprova (s->latencia() == 3840, "80 ms a 48 kHz: " + std::to_string (s->latencia()));
            s->posa (Anticipa, 0.0f);
            sonaVM (*s, {}, 512);
            comprova (s->latencia() == 0, "sense retard");
        });

        prova ("1.55 Vocal Melody: la vocal cau sobre el temps (amb el retard compensat) i la consonant abans", []
        {
            auto s = vocalDe ("veu=1 msil=0 sil=14 hum=0 var=0");   // «Ta»
            const int on = 48000;
            auto r = sonaVM (*s, { { on, 0x90, 57, 110 }, { on + 24000, 0x80, 57, 0 } }, 96000);
            const int lat = s->latencia();
            // abans de la consonant: res; la ràfega de la t uns 20 ms abans de la vocal; la vocal plena poc després del temps
            const double abans = rmsVM (r.L, on + lat - 4800, on + lat - 2400);
            const double vocal = rmsVM (r.L, on + lat + 1200, on + lat + 6000);
            comprova (abans < 1e-4, "silenci abans: " + std::to_string (abans));
            comprova (vocal > 0.02, "la vocal sona: " + std::to_string (vocal));
            int primer = -1;
            for (int i = on; i < on + lat + 4800; ++i) if (std::abs (r.L[(size_t) i]) > 0.003f) { primer = i; break; }
            const double msAbans = (on + lat - primer) / 48.0;
            comprova (primer > 0 && msAbans > 5.0 && msAbans < 50.0, "la consonant comença abans del temps: " + std::to_string (msAbans) + " ms");
        });

        prova ("1.55 Vocal Melody: sense clics en staccato, lligat, cor i notes encavalcades", []
        {
            const auto mel = melodia ({ { 57, 0, .45 }, { 57, .5, .45 }, { 59, 1, .45 }, { 60, 1.5, .9 }, { 59, 2.5, .45 }, { 57, 3, 1.5 },
                                        { 60, 5, .5 }, { 62, 5.5, .5 }, { 64, 6, .5 }, { 62, 6.5, .5 }, { 60, 7, 2 } });
            for (const char* c : { "veu=1 est=4 msil=2", "veu=0 est=1 msil=2", "veu=1 est=0 msil=2", "veu=0 est=2 msil=2",
                                    "veu=1 msil=1", "mode=1 msil=0 sil=11", "veu=1 est=4 msil=2 ant=0" })
            {
                auto s = vocalDe (c);
                auto r = sonaVM (*s, mel, 48000 * 7);
                const int clic = clics (r.L);
                comprova (clic == 0, std::string (c) + ": clics " + std::to_string (clic));
                float pic = 0; bool nan = false;
                for (float x : r.L) { pic = std::max (pic, std::abs (x)); nan |= ! std::isfinite (x); }
                comprova (! nan && pic > 0.05f && pic < 1.0f, std::string (c) + ": pic " + std::to_string (pic));
            }
            // lligat: notes que s'encavalquen i la mateixa nota repetida que s'encavalca
            auto s = vocalDe ("veu=1 est=4 msil=2");
            auto r = sonaVM (*s, { { 4800, 0x90, 57, 100 }, { 28000, 0x90, 59, 100 }, { 30000, 0x80, 57, 0 }, { 52000, 0x90, 59, 100 },
                                   { 53000, 0x80, 59, 0 }, { 76000, 0x80, 59, 0 } }, 120000);
            comprova (clics (r.L) == 0, "encavalcades: " + std::to_string (clics (r.L)));
            comprova (rmsVM (r.L, 70000, 76000) > 0.01, "la nota repetida encara sona fins al seu final");
            comprova (rmsVM (r.L, 110000, 120000) < 1e-3, "i després calla");
        });

        prova ("1.55 Vocal Melody: la primera nota no entra més forta del compte (la boca ja és a lloc)", []
        {
            for (const char* c : { "veu=0 msil=0 sil=11 hum=0 vib=0", "veu=1 msil=0 sil=11 hum=0 vib=0", "mode=1 veu=0 msil=0 sil=11 hum=0 vib=0" })
            {
                auto s = vocalDe (c);
                auto r = sonaVM (*s, { { 4800, 0x90, 60, 100 }, { 60000, 0x80, 60, 0 } }, 60000);
                const int t0 = 4800 + s->latencia();
                float atac = 0, despres = 0;
                for (int i = t0 - 2400; i < t0 + 384; ++i) atac = std::max (atac, std::abs (r.L[(size_t) i]));   // fins a 8 ms després de la vocal
                for (int i = t0 + 9600; i < t0 + 24000; ++i) despres = std::max (despres, std::abs (r.L[(size_t) i]));
                comprova (atac < 0.5f * despres, std::string (c) + ": atac " + std::to_string (atac) + " / després " + std::to_string (despres));
            }
        });

        prova ("1.55 Vocal Melody: el taral·leig és sempre el mateix amb la mateixa melodia i canvia amb «Combinació»", []
        {
            const auto mel = melodia ({ { 57, 0, .5 }, { 59, .5, .5 }, { 60, 1, .5 }, { 59, 1.5, .5 }, { 57, 2, 1 } });
            auto a = vocalDe ("veu=1 est=4 msil=2 comb=1");
            auto b = vocalDe ("veu=1 est=4 msil=2 comb=1");
            auto c = vocalDe ("veu=1 est=4 msil=2 comb=7");
            auto ra = sonaVM (*a, mel, 48000 * 3), rb = sonaVM (*b, mel, 48000 * 3), rc = sonaVM (*c, mel, 48000 * 3);
            double dif = 0, dif2 = 0;
            for (size_t i = 0; i < ra.L.size(); ++i) { dif = std::max (dif, (double) std::abs (ra.L[i] - rb.L[i])); dif2 = std::max (dif2, (double) std::abs (ra.L[i] - rc.L[i])); }
            comprova (dif < 1e-6, "igual: " + std::to_string (dif));
            comprova (dif2 > 1e-3, "una altra combinació sona diferent");
            comprova (a->comptador() == 5, "5 síl·labes cantades: " + std::to_string (a->comptador()));
        });

        prova ("1.55 Vocal Melody: la veu masculina i l'octava fan el to més greu; el cor sona a diverses veus", []
        {
            auto to = [] (const std::string& c, int nota)
            {
                auto s = vocalDe (c + " msil=0 sil=11 vib=0 hum=0 var=0");
                auto r = sonaVM (*s, { { 4800, 0x90, nota, 100 }, { 60000, 0x80, nota, 0 } }, 60000);
                // to per autocorrelació
                const int a = 30000, n = 8192;
                int millor = 0; double mx = -1;
                for (int lag = 40; lag < 900; ++lag)
                {
                    double e = 0;
                    for (int i = 0; i < n; ++i) e += (double) r.L[(size_t) (a + i)] * r.L[(size_t) (a + i + lag)];
                    if (e > mx) { mx = e; millor = lag; }
                }
                return 48000.0 / std::max (1, millor);
            };
            const double f57 = to ("veu=1", 57), fOct = to ("veu=1 oct=-1", 57);
            comprova (std::abs (f57 - 220.0) < 6.0, "La2 → 220 Hz: " + std::to_string (f57));
            comprova (std::abs (fOct - 110.0) < 4.0, "una octava avall → 110 Hz: " + std::to_string (fOct));
            auto s = vocalDe ("mode=1 msil=0 sil=11 cveu=4 amp=1");
            auto r = sonaVM (*s, { { 4800, 0x90, 60, 100 }, { 4800, 0x90, 64, 100 }, { 4800, 0x90, 67, 100 }, { 70000, 0x80, 60, 0 }, { 70000, 0x80, 64, 0 }, { 70000, 0x80, 67, 0 } }, 120000);
            double dLR = 0;
            for (int i = 30000; i < 60000; ++i) dLR += std::abs (r.L[(size_t) i] - r.R[(size_t) i]);
            comprova (dLR / 30000 > 0.005, "el cor és estèreo");
            comprova (rmsVM (r.L, 112000, 120000) < 2e-3, "i acaba (cua): " + std::to_string (rmsVM (r.L, 112000, 120000)));
        });

        prova ("1.55 Vocal Melody: presets de fàbrica (11, noms únics, totes les categories, tots sonen)", []
        {
            const auto& ps = presetsFabrica();
            comprova (ps.size() == 11, "presets: " + std::to_string (ps.size()));
            std::set<std::string> noms, cats;
            for (const auto& p : ps) { noms.insert (p.nom); cats.insert (p.categoria); }
            comprova (noms.size() == ps.size(), "noms únics");
            comprova (cats.size() == categories().size(), "totes les categories");
            for (const char* n : { "Female Pop Melody", "Male Pop Melody", "Scat Jazz", "Soul Vocal", "Soft Choir", "Ambient Voice", "Indie Vocal", "Dreamy Melody" })
                comprova (noms.count (n) == 1, std::string ("hi ha «") + n + "»");
            const auto mel = melodia ({ { 57, 0, .5 }, { 59, .5, .5 }, { 60, 1, 1 }, { 64, 2, 1.5 } });
            for (const auto& p : ps)
            {
                VocalMelody s;
                s.posaEstat (p.estat);
                s.prepara (48000, 256);
                auto r = sonaVM (s, mel, 48000 * 4);
                float pic = 0; bool nan = false;
                for (size_t i = 0; i < r.L.size(); ++i) { pic = std::max (pic, std::max (std::abs (r.L[i]), std::abs (r.R[i]))); nan |= ! std::isfinite (r.L[i]); }
                comprova (! nan && pic > 0.05f && pic < 1.0f, p.nom + ": pic " + std::to_string (pic));
            }
            VocalMelody a; a.posaEstat (aleatori (5)); a.prepara (48000, 256);
            comprova (rmsVM (sonaVM (a, mel, 48000 * 3).L, 0, 48000 * 3) > 1e-3, "un so a l'atzar sona");
        });

        prova ("1.55 Vocal Melody: blocs petits i grans donen el mateix so (temps exacte)", []
        {
            const auto mel = melodia ({ { 57, 0, .5 }, { 59, .5, .5 }, { 60, 1, 1 } });
            auto a = vocalDe ("veu=1 est=4 msil=2");
            auto b = vocalDe ("veu=1 est=4 msil=2");
            auto ra = sonaVM (*a, mel, 48000 * 2, 256), rb = sonaVM (*b, mel, 48000 * 2, 37);
            double dif = 0;
            for (size_t i = 0; i < ra.L.size(); ++i) dif = std::max (dif, (double) std::abs (ra.L[i] - rb.L[i]));
            comprova (dif < 1e-4, "diferència " + std::to_string (dif));
        });
    }
}
