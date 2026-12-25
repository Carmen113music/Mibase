// 1.134 (rasgueig cop a cop) i 1.135 (aprendre només d'un sol instrument)
#include "mibase/RitmesClars.h"
namespace
{
    // un instrument que toca acords: cops (compàs, setzena, força) amb les notes de l'acord i un atac
    struct CopProva { int compas, setzena; double forca; };
    void tocaAcords (std::vector<float>& x, double fs, const std::vector<CopProva>& cops, const std::vector<int>& notes, double decau, unsigned llavor)
    {
        std::mt19937 at (llavor);
        std::normal_distribution<double> soroll (0.0, 1.0);
        const double st = 0.125;   // 120 bpm
        for (size_t i = 0; i < cops.size(); ++i)
        {
            const double t0 = (cops[i].compas * 16 + cops[i].setzena) * st;
            const double t1 = i + 1 < cops.size() ? (cops[i + 1].compas * 16 + cops[i + 1].setzena) * st : t0 + 2.0;
            for (size_t n = (size_t) (t0 * fs); n < x.size() && (double) n / fs < t1; ++n)
            {
                const double t = (double) n / fs - t0;
                double s = 0.0;
                for (size_t q = 0; q < notes.size(); ++q)
                {
                    const double tq = t - 0.004 * (double) q;
                    if (tq < 0) continue;
                    const double f = 440.0 * std::pow (2.0, (notes[q] - 69) / 12.0);
                    for (int h = 1; h <= 5; ++h) s += std::sin (6.283185307 * f * h * tq) / h * std::exp (-tq * (decau + h));
                }
                s = s * 0.06 + soroll (at) * 0.08 * std::exp (-t * 120.0);
                x[n] += (float) (s * cops[i].forca);
            }
        }
    }
    mibase::lector::DadesCanco dadesDeProva (const std::vector<float>& guitarra, const std::vector<float>& piano, const std::vector<float>& resta, double fs, int compassos)
    {
        namespace lt = mibase::lector;
        lt::DadesCanco d;
        for (int i = 0; i <= compassos * 4; ++i) d.escoltat.temps.push_back (i * 0.5);
        d.escoltat.perTemps.resize ((size_t) compassos * 4);
        d.escoltat.bpm = 120.0; d.escoltat.durada = compassos * 2.0;
        std::vector<float> tot = resta;
        auto posa = [&] (const std::vector<float>& x, int f)
        {
            if (x.empty()) return;
            if (tot.empty()) tot.assign (x.size(), 0.0f);
            if (&x != &resta) for (size_t i = 0; i < x.size(); ++i) tot[i] += x[i];
            d.font16[(size_t) f] = lt::nivellPerSetzenes (x.data(), x.size(), fs, d.escoltat.temps);
        };
        posa (resta, lt::PResta); posa (guitarra, lt::PGuitarra); posa (piano, lt::PPiano);
        lt::acompPerSetzenes (tot.data(), tot.size(), fs, d.escoltat.temps, d.acompAtac, d.acompNivell);
        d.acompValid.assign ((size_t) compassos * 4, 1);
        d.fontValid = d.acompValid;
        d.altres = lt::escoltaAltres (tot.data(), tot.size(), fs);
        d.separada = true;
        return d;
    }

    void proves1135()
    {
        namespace gt = mibase::guitarra;
        namespace lt = mibase::lector;
        const long long tc = 3840;

        prova ("Rasgueig cop a cop: només el compàs tocat (1.134)", [tc]
        {
            Clip c = mibase::midi::clipNou (0.0, 16.0);
            gt::posaBloc (c, gt::blocDe (gt::patro ("folk"), 0, 8 * tc, 0.5, 7, 88));   // D> . D U . U D U
            const auto original = c.blocs[0].passos;
            comprova (gt::canviaCop (c, 0, 2 * tc, tc, 2 * tc + 2 * 480, gt::Pas {}) == 1 && c.blocs.size() == 3, "treure un cop parteix el bloc");
            comprova (c.blocs[0].passos == original && c.blocs[2].passos == original && ! c.blocs[0].retocat && ! c.blocs[2].retocat, "els altres compassos no canvien");
            const auto v = gt::llegeixPassos (c.blocs[1].passos);
            comprova (v.size() == 8 && v[2].cop == gt::Cop::Res && v[3].cop == gt::Cop::Amunt && c.blocs[1].retocat, "només falta aquell cop: " + c.blocs[1].passos);
            // un cop entre dues corxeres: el compàs passa a semicorxeres i la resta sona igual
            gt::Pas u; u.cop = gt::Cop::Amunt;
            comprova (gt::canviaCop (c, 1, 2 * tc, tc, 2 * tc + 720, u) == 1 && c.blocs.size() == 3, "el mateix bloc, sense partir-lo més");
            const auto w = gt::llegeixPassos (c.blocs[1].passos);
            comprova (c.blocs[1].pasTicks == 240 && c.blocs[1].pasSo == 480 && w.size() == 16 && w[3].cop == gt::Cop::Amunt && w[0] == v[0] && w[6] == v[3], "semicorxeres: " + c.blocs[1].passos);
            // sona exactament el que hi ha dibuixat, també amb la variació al màxim
            bool be = true;
            for (unsigned ll = 1; ll < 40; ++ll)
            {
                gt::Patro p; p.pasTicks = 240; p.passos = w;
                gt::Opcions o; o.variacio = 1.0; o.llavor = ll; o.exacte = true; o.pasSo = 480;
                std::set<long long> on;
                for (auto& n : gt::rasgueja ({ 40, 47, 52, 56, 59, 64 }, p, tc, o)) on.insert ((n.ini + 60) / 240);
                std::set<long long> vol;
                for (size_t i = 0; i < w.size(); ++i) if (w[i].cop != gt::Cop::Res) vol.insert ((long long) i);
                be = be && on == vol;
            }
            comprova (be, "cap cop de més ni de menys");
            // amb cadenat, res; l'acord sencer també es pot retocar
            c.blocs[1].fix = true;
            comprova (gt::canviaCop (c, 1, 2 * tc, tc, 2 * tc, u) == -1, "amb cadenat, no");
            Clip s = mibase::midi::clipNou (0.0, 8.0);
            gt::posaBloc (s, gt::blocDe (nullptr, 0, tc, 0.0, 1, 88));
            comprova (gt::canviaCop (s, 0, 0, tc, 1920, u) == 0 && gt::llegeixPassos (s.blocs[0].passos).size() == 8 && gt::llegeixPassos (s.blocs[0].passos)[0].cop == gt::Cop::Avall
                      && gt::llegeixPassos (s.blocs[0].passos)[4].cop == gt::Cop::Amunt, "l'acord sencer: " + s.blocs[0].passos);
            // es desa
            Projecte p;
            mibase::edicio::afegeixPista (p, "G", "midi");
            p.pistes.back().clips.push_back (c);
            const auto fp = std::filesystem::temp_directory_path() / "mibase_1134.mibase";
            mibase::disc::desa (fp, p, "2026-12-24T08:00:00", "2026-12-24 080000", false);
            const auto q = mibase::disc::llegeix (fp);
            std::filesystem::remove (fp);
            comprova (q && q->pistes.back().clips.back().blocs == c.blocs, "es desa amb el projecte");
        });

        prova ("Aprendre només si toca un sol instrument (1.135)", []
        {
            const double fs = 22050.0;
            const int nC = 12;
            const size_t N = (size_t) (nC * 2 * fs);
            const std::vector<std::pair<std::string, std::pair<int, int>>> sc = { { "Estrofa", { 0, nC } } };
            const std::vector<int> mi { 40, 47, 52, 56, 59, 64 }, agut { 64, 68, 71, 76 };
            auto tocat = [&] (std::vector<std::pair<int, double>> cops, const std::vector<int>& notes, double decau, unsigned ll)
            {
                std::vector<CopProva> v;
                for (int k = 0; k < nC; ++k) for (auto [s, f] : cops) v.push_back ({ k, s, f });
                std::vector<float> x (N, 0.0f);
                tocaAcords (x, fs, v, notes, decau, ll);
                return x;
            };
            auto mira = [&] (const std::vector<float>& g, const std::vector<float>& p, const std::vector<float>& r)
            {
                const auto d = dadesDeProva (g, p, r, fs, nC);
                const auto rc = lt::reconstrueix (d, 0);
                return lt::ritmesClars (d, rc, sc);
            };
            const auto sincopa = tocat ({ { 0, 1.0 }, { 6, 0.8 }, { 10, 0.8 }, { 14, 0.7 } }, mi, 3.0, 1);
            const auto contra = tocat ({ { 2, 1.0 }, { 4, 0.9 }, { 8, 1.0 }, { 12, 0.9 } }, agut, 3.0, 2);

            // la targeta gràfica: tot a «altres»
            auto r = mira ({}, {}, sincopa);
            comprova (r.size() == 1 && r["Estrofa"].instrument == '?', "una guitarra sola: s'aprèn");
            if (r.size() == 1)
            {
                std::string s;
                for (size_t i = 0; i < 16; ++i) if (r["Estrofa"].e.atac[i] > 0) s += std::to_string (i) + " ";
                comprova (s == "0 6 10 14 ", "i amb els seus cops: " + s);
            }
            auto suma = sincopa;
            for (size_t i = 0; i < N; ++i) suma[i] += contra[i];
            comprova (mira ({}, {}, suma).empty(), "guitarra i teclat que es reparteixen els cops: res");
            {
                auto x = tocat ({ { 0, 1.0 }, { 6, 0.9 } }, mi, 3.0, 6);
                const auto y = tocat ({ { 4, 1.0 }, { 10, 0.9 } }, agut, 3.0, 7);
                for (size_t i = 0; i < N; ++i) x[i] += y[i];
                comprova (mira ({}, {}, x).empty(), "dos instruments de registres diferents que s'alternen, encara que es repeteixi: res");
            }
            // cada compàs diferent: no es repeteix
            {
                std::mt19937 at (5);
                std::vector<CopProva> v;
                for (int k = 0; k < nC; ++k) for (int s = 0; s < 16; s += 2) if (s == 0 || at() % 2) v.push_back ({ k, s, 0.8 });
                std::vector<float> x (N, 0.0f);
                tocaAcords (x, fs, v, mi, 3.0, 3);
                comprova (mira ({}, {}, x).empty(), "si no es repeteix, res");
            }
            comprova (mira ({}, {}, tocat ({ { 0, 1 }, { 2, 1 }, { 4, 1 }, { 6, 1 }, { 8, 1 }, { 10, 1 }, { 12, 1 }, { 14, 1 } }, mi, 3.0, 4)).empty(), "corxeres seguides: res (ja hi són)");
            comprova (mira ({}, {}, std::vector<float> (N, 0.0f)).empty(), "silenci: res");

            // 1.137: en una part curta n'hi ha prou amb dos compassos, si són la meitat
            {
                const std::vector<std::vector<int>> fig { { 0, 6, 10, 14 }, { 0, 4, 6, 12 }, { 0, 2, 8, 14 }, { 0, 3, 8, 11 }, { 0, 6, 8, 10, 12 }, { 0, 4, 10, 12, 14 } };
                auto parts = [&] (std::vector<int> quins, unsigned soroll)
                {
                    std::vector<CopProva> v;
                    for (int k = 0; k < nC; ++k) for (int s : fig[(size_t) quins[(size_t) k % quins.size()]]) v.push_back ({ k, s, s == 0 ? 1.0 : 0.8 });
                    std::vector<float> x (N, 0.0f);
                    tocaAcords (x, fs, v, mi, 3.0, soroll);
                    const auto d = dadesDeProva ({}, {}, x, fs, nC);
                    return lt::ritmesClars (d, lt::reconstrueix (d, 0), { { "Estrofa", { (int) quins.size(), 2 * (int) quins.size() } } }).size();   // la segona volta: el primer cop de l'àudio queda tallat
                };
                int tres = 0, dos = 0, cap = 0, sis = 0;
                for (unsigned q = 1; q <= 10; ++q)
                {
                    tres += (int) parts ({ 0, 0, 0, 1 }, q);
                    dos += (int) parts ({ 0, 0, 1, 2 }, q);
                    cap += (int) parts ({ 0, 1, 2, 3 }, q);
                    sis += (int) parts ({ 0, 0, 1, 2, 3, 4 }, q);
                }
                comprova (tres == 10, "quatre compassos i l'últim canvia: s'aprèn (" + std::to_string (tres) + " de 10)");
                comprova (dos >= 9, "dos de quatre: s'aprèn (" + std::to_string (dos) + " de 10)");
                comprova (cap == 0, "tots quatre diferents: res (" + std::to_string (cap) + " de 10)");
                comprova (sis == 0, "dos de sis: poc clar, res (" + std::to_string (sis) + " de 10)");
            }

            // el processador (6 instruments)
            const std::vector<float> res (N, 0.0f);
            r = mira (sincopa, res, res);
            comprova (r.size() == 1 && r["Estrofa"].instrument == 'g', "només guitarra: de guitarra");
            r = mira (res, sincopa, res);
            comprova (r.size() == 1 && r["Estrofa"].instrument == 'p', "només piano: de piano");
            comprova (mira (sincopa, sincopa, res).empty(), "tots dos alhora: res");
            comprova (mira (res, res, sincopa).empty(), "només la resta (un sinte): res");

            // a la biblioteca: es desa, i els d'abans ja no hi surten
            mibase::cancons::Biblioteca b;
            mibase::cancons::Fitxa f;
            f.fitxer = "D:/M/a.mp3"; f.meta.titol = "Alfa"; f.analitzada = true;
            f.acomp["Estrofa"] = acompDeProva ({ { 0, 1.0 }, { 2, 1.0 }, { 4, 1.0 } }, 0.8);
            b.cancons.push_back (f);
            comprova (mibase::apres::dela (b).guitarra.empty(), "els apresos d'abans, fora");
            const auto d = dadesDeProva ({}, {}, sincopa, fs, nC);
            b.cancons[0].seccions.push_back ({});
            b.cancons[0].seccions[0].nom = "Estrofa"; b.cancons[0].seccions[0].compasIni = 0; b.cancons[0].seccions[0].compasFi = nC;
            mibase::cancons::aplicaClars (b.cancons[0], d, lt::reconstrueix (d, 0));
            auto q = mibase::cancons::llegeix (mibase::cancons::desa (b));
            comprova (q && q->cancons[0].versioClars == lt::versioRitmesClars && q->cancons[0].clars.size() == 1, "es desa a la biblioteca");
            if (! q) return;
            auto a = mibase::apres::dela (*q);
            comprova (a.guitarra.size() == 1 && a.piano.empty(), "de guitarra i prou");
            if (! a.guitarra.empty()) comprova (gt::textPassos (a.guitarra[0].passos).size() > 0 && a.guitarra[0].passos[1].cop != gt::Cop::Avall && a.guitarra[0].passos[1].cop != gt::Cop::Amunt,
                                                "el rasgueig: " + gt::textPassos (a.guitarra[0].passos));
            q->cancons[0].etiquetes.push_back ("piano");
            a = mibase::apres::dela (*q);
            comprova (a.guitarra.empty() && a.piano.size() == 1, "amb l'etiqueta «piano», al piano");
        });
    }
}
