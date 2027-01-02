// 1.148: en analitzar una cançó s'aprenen sols el rasgueig o l'arpegi de la guitarra de cada part
namespace
{
    void proves1148()
    {
        namespace lt = mibase::lector;
        namespace cn = mibase::cancons;
        namespace gt = mibase::guitarra;
        const double fs = 22050.0;   // com deixa la guitarra el separador
        const int nC = 24;
        const std::vector<std::string> acords { "Am", "F", "C", "G" };
        struct Tros { const char* patro; int ini, fi; double forca; };
        // una guitarra (cordes pinçades) a 120 bpm amb un patró a cada part, i una mica de restes de la bateria
        auto guitarra = [&] (const std::vector<Tros>& trossos, double restes = 0.01)
        {
            const double fo = 2.0 * fs;
            std::vector<float> gran ((size_t) (nC * 2 * fo), 0.0f);
            std::mt19937 as (9);
            std::normal_distribution<double> ns (0.0, 1.0);
            for (auto& t : trossos)
                for (int k = t.ini; k < t.fi; ++k)
                {
                    gt::Opcions o;
                    o.tempo = 120.0;
                    for (auto& n : gt::rasgueja (gt::notes (mibase::harmonia::llegeixAcord (acords[(size_t) k % 4]), gt::Forma::Oberts), *gt::patro (t.patro), 3840, o))
                    {
                        std::vector<float> l ((size_t) (fo / (440.0 * std::pow (2.0, (n.to - 69) / 12.0))));
                        for (size_t z = 0; z < l.size(); ++z)
                        {
                            const double u = (double) z / (double) l.size();
                            l[z] = (float) (((u < 0.18 ? u / 0.18 : (1.0 - u) / 0.82) - 0.5 + 0.08 * ns (as)) * 0.006 * n.vel * t.forca);
                        }
                        const double ini = k * 2.0 + (double) n.ini / 1920.0, fi = ini + (double) n.dur / 1920.0;
                        size_t q = 0;
                        for (auto z = (size_t) (std::max (0.0, ini) * fo); z < gran.size() && (double) z < fi * fo; ++z, q = (q + 1) % l.size())
                        {
                            gran[z] += l[q];
                            l[q] = 0.4982f * (l[q] + l[(q + 1) % l.size()]);
                        }
                    }
                }
            std::vector<float> x (gran.size() / 2);
            for (size_t z = 0; z < x.size(); ++z) x[z] = 0.5f * (gran[2 * z] + gran[2 * z + 1]);
            float pic = 0.0f;
            for (float v : x) pic = std::max (pic, std::abs (v));
            std::mt19937 at (4);
            std::normal_distribution<double> nd (0.0, 1.0);
            for (int c = 0; c < nC * 8; ++c)
                for (size_t z = 0; z < 800; ++z) if (const size_t q = (size_t) (c * 0.25 * fs) + z; q < x.size()) x[q] += (float) (restes * pic * nd (at) * std::exp (-(double) z / 300.0));
            return x;
        };
        auto dades = [&] (const std::vector<float>& g)
        {
            const std::vector<float> res (g.size(), 0.0f);
            auto d = dadesDeProva (g, res, res, fs, nC);
            d.separador = lt::SepRoformer;
            auto& s = d.sols[lt::SolGuitarra];
            lt::acompPerSetzenes (g.data(), g.size(), fs, d.escoltat.temps, s.atac, s.nivell);
            s.escolta = lt::escoltaAltres (g.data(), g.size(), fs);
            lt::acompPerSetzenes (res.data(), res.size(), fs, d.escoltat.temps, d.sols[lt::SolPiano].atac, d.sols[lt::SolPiano].nivell);
            d.copsGuitarra = gt::escoltaCanco (g.data(), g.size(), fs);
            return d;
        };
        auto fitxa = [&] (std::vector<std::tuple<const char*, int, int>> parts)
        {
            cn::Fitxa f;
            f.fitxer = "a.wav"; f.meta.titol = "Prova"; f.analitzada = true;
            for (auto [nom, a, b] : parts) { lt::Seccio s; s.nom = nom; s.compasIni = a; s.compasFi = b; f.seccions.push_back (s); }
            return f;
        };
        auto apren = [] (cn::Fitxa& f, const lt::DadesCanco& d) { const auto r = lt::reconstrueix (d, 0); cn::aplicaClars (f, d, r); cn::aplicaSols (f, d, r); cn::aplicaGuitarra (f, d, r); };
        auto copsDe = [] (const gt::Patro& p)
        {
            std::string s;
            const int salt = (int) (p.pasTicks / 240);
            for (size_t i = 0; i < p.passos.size(); ++i) if (p.passos[i].cop != gt::Cop::Res && p.passos[i].cop != gt::Cop::Silenci) s += std::to_string ((int) i * salt) + " ";
            return s;
        };

        // l'estrofa, un arpegi fluix; la tornada, un rasgueig fort; el final, res
        const auto g = guitarra ({ { "f01", 0, 8, 0.25 }, { "folk", 8, 20, 1.0 } });
        const auto d0 = dades (g);
        const auto parts = std::vector<std::tuple<const char*, int, int>> { { "Estrofa", 0, 8 }, { "Tornada", 8, 20 }, { "Final", 20, 24 } };

        prova ("1.148 S'aprèn sol: l'arpegi de l'estrofa i el rasgueig de la tornada", [&]
        {
            auto f = fitxa (parts);
            apren (f, d0);
            const bool e = f.guitarraApresa.count ("Estrofa") > 0, t = f.guitarraApresa.count ("Tornada") > 0;
            comprova (e && f.guitarraApresa["Estrofa"].arpegi, "l'estrofa, un arpegi");
            comprova (e && copsDe (f.guitarraApresa["Estrofa"].patro) == copsDe (*gt::patro ("f01")), "amb els seus cops: " + (e ? gt::textPassos (f.guitarraApresa["Estrofa"].patro.passos) : std::string()));
            comprova (t && ! f.guitarraApresa["Tornada"].arpegi, "la tornada, un rasgueig");
            comprova (f.sols[lt::SolGuitarra].papers["Estrofa"].arpegi == 8 && f.sols[lt::SolGuitarra].papers["Tornada"].rasgueig == 12, "i els papers hi coincideixen");
            comprova (t && copsDe (f.guitarraApresa["Tornada"].patro) == copsDe (*gt::patro ("folk")), "amb els seus cops: " + (t ? gt::textPassos (f.guitarraApresa["Tornada"].patro.passos) : std::string()));
            comprova (f.guitarraApresa.count ("Final") == 0, "al final no toca: res");

            cn::Biblioteca b;
            b.cancons.push_back (f);
            const auto ap = mibase::apres::dela (b);
            comprova (ap.guitarra.size() == 1 && ap.guitarra[0].grup.find ("arpegis") != std::string::npos && ap.guitarra[0].nom == "Prova", "surt a «Après per Mibase: arpegis»");
            comprova (std::any_of (ap.variacionsGuitarra.begin(), ap.variacionsGuitarra.end(), [&] (const gt::Patro& p) { return copsDe (p) == copsDe (*gt::patro ("folk")); }), "amb el rasgueig a la tornada");
            const auto b2 = cn::llegeix (cn::desa (b));
            comprova (b2 && b2->cancons[0].guitarraApresa.size() == 2 && b2->cancons[0].guitarraApresa.at ("Estrofa").patro.passos == f.guitarraApresa["Estrofa"].patro.passos
                      && b2->cancons[0].versioGuitarra == 1 && b2->cancons[0].clauGuitarra == f.clauGuitarra, "es desa amb la biblioteca");
        });

        prova ("1.148 Si es canvien les parts, es torna a aprendre; el corregit o tret a mà es queda", [&]
        {
            auto f = fitxa (parts);
            apren (f, d0);
            f.guitarraApresa["Estrofa"].estat = cn::Fitxa::GuitarraApresa::AMa;
            f.guitarraApresa["Estrofa"].patro = *gt::patro ("f02");
            f.guitarraApresa["Tornada"].estat = cn::Fitxa::GuitarraApresa::Treta;
            f.seccions.clear();
            for (auto [nom, a, b] : std::vector<std::tuple<const char*, int, int>> { { "Estrofa", 0, 8 }, { "Pont", 8, 14 }, { "Tornada", 14, 20 } }) { lt::Seccio s; s.nom = nom; s.compasIni = a; s.compasFi = b; f.seccions.push_back (s); }
            apren (f, d0);
            comprova (f.guitarraApresa.count ("Pont") > 0 && copsDe (f.guitarraApresa["Pont"].patro) == copsDe (*gt::patro ("folk")), "la part nova s'aprèn");
            comprova (f.guitarraApresa["Estrofa"].patro.passos == gt::patro ("f02")->passos, "el corregit no es toca");
            cn::Biblioteca b;
            b.cancons.push_back (f);
            const auto ap = mibase::apres::dela (b);
            comprova (std::none_of (ap.variacionsGuitarra.begin(), ap.variacionsGuitarra.end(), [] (const gt::Patro& p) { return p.id.find ("~tornada") != std::string::npos; }), "el tret no surt als menús");
        });

        prova ("1.148 Les dades es desen (i se'n torna a aprendre el mateix)", [&]
        {
            auto d = d0;
            lt::arrodoneix (d);
            const auto t = lt::desa (d);
            const auto l = lt::llegeixDades (t);
            comprova (l && l->copsGuitarra.cops.size() == d.copsGuitarra.cops.size() && lt::desa (*l) == t, "anada i tornada");
            auto f1 = fitxa (parts), f2 = fitxa (parts);
            apren (f1, d); apren (f2, *l);
            comprova (f1.clauGuitarra == f2.clauGuitarra && f1.guitarraApresa.size() == f2.guitarraApresa.size()
                      && f1.guitarraApresa["Estrofa"].patro.passos == f2.guitarraApresa["Estrofa"].patro.passos, "igual");
            comprova (! lt::llegeixDades (t.substr (0, t.size() - 2)).has_value(), "un fitxer tallat no es dona per bo");
        });

        prova ("1.148 Si no és clar, res", [&]
        {
            // cada compàs, un patró diferent
            std::vector<Tros> v;
            const char* ids[] = { "f01", "folk", "f11", "f06", "f22", "f04", "f13", "f02" };
            for (int k = 0; k < nC; ++k) v.push_back ({ ids[(k * 5 + k / 8) % 8], k, k + 1, 1.0 });
            auto f = fitxa ({ { "Estrofa", 0, 8 }, { "Tornada", 8, 16 }, { "C", 16, 24 } });
            apren (f, dades (guitarra (v)));
            comprova (f.guitarraApresa.empty() && f.versioGuitarra == 1, "toca lliure: no se n'aprèn cap (" + std::to_string (f.guitarraApresa.size()) + ")");
            auto dem = d0;
            dem.separador = lt::SepDemucs; dem.sols = {}; dem.copsGuitarra = {};
            auto fd = fitxa (parts);
            apren (fd, dem);
            comprova (fd.guitarraApresa.empty() && fd.versioGuitarra == 0, "amb el Demucs, com fins ara");
        });

        prova ("1.148 Amb més restes de bateria a la guitarra", [&]
        {
            int be = 0, dolents = 0, total = 0;
            std::string mal;
            for (double restes : { 0.02, 0.05 })
                for (const char* id : { "f01", "f02", "f04", "f11", "f13", "folk", "r2", "pop", "indie" })
                {
                    if (gt::patro (id) == nullptr) continue;
                    auto f = fitxa ({ { "Estrofa", 0, 12 } });
                    apren (f, dades (guitarra ({ { id, 0, 12, 1.0 } }, restes)));
                    ++total;
                    const bool hi = f.guitarraApresa.count ("Estrofa") > 0;
                    const bool ok = hi && copsDe (f.guitarraApresa["Estrofa"].patro) == copsDe (*gt::patro (id));
                    be += ok; dolents += hi && ! ok;
                    if (! ok) mal += std::string (" ") + id + (hi ? ":" + gt::textPassos (f.guitarraApresa["Estrofa"].patro.passos) : std::string (":res"));
                }
            comprova (total >= 10 && be * 10 >= total * 7 && dolents * 10 <= total * 2, std::to_string (be) + " de " + std::to_string (total) + " bons, " + std::to_string (dolents) + " amb algun cop de més o de menys:" + mal);
            std::printf ("  amb restes: %d de %d bons, %d amb errors:%s\n", be, total, dolents, mal.c_str());
        });

        prova ("1.148 Creador: pot triar els patrons apresos de les cançons de l'estil", [&]
        {
            auto f = fitxa (parts);
            apren (f, d0);
            cn::Biblioteca b;
            for (int i = 0; i < 6; ++i)
            {
                auto x = f;
                x.fitxer = "a" + std::to_string (i) + ".wav"; x.meta.titol = "Prova " + std::to_string (i); x.revisada = true; x.bpm = 100;
                x.guitarraApresa["Estrofa"].patro = *gt::patro ((std::vector<const char*> { "f01", "f02", "f04", "f06", "f11", "f13" })[(size_t) i]);
                x.estils = { i < 3 ? "Folk" : "Metal" };
                b.cancons.push_back (x);
            }
            b.estils = { "Folk", "Metal" };
            const auto abans = gt::apresos();
            mibase::apres::posa (mibase::apres::dela (b));
            std::mt19937 at (3);
            const auto p = creador::interpreta ("Una can\xC3\xA7\xC3\xB3 folk amb guitarra arpegiada", b);
            const auto r = creador::proposa (b, p, at);
            int fortes = 0;
            for (auto& [id, w] : r.guitarresApreses) fortes += w > 0.5;
            comprova (fortes == 3, "les de l'estil (" + std::to_string (fortes) + ")");
            int arp = -1;
            for (size_t k = 0; k < r.extres.size(); ++k) if (r.extres[k].demanat == "guitarra arpegiada") arp = (int) k + creador::numPapers;
            comprova (arp > 0, "hi ha la guitarra arpegiada");
            if (arp > 0)
            {
                const auto v = creador::patronsGuitarra (r, arp);
                int apresos = 0;
                for (size_t i = 0; i < v.size() && i < 5; ++i) apresos += v[i].first.rfind ("apres:", 0) == 0;
                comprova (apresos > 0, "els arpegis apresos surten entre els primers (" + std::to_string (apresos) + ")");
            }
            std::string frase; creador::Peticio p2; creador::Proposta r2;
            comprova (creador::sessioDeText (creador::sessioAText ("x", p, r), frase, p2, r2) && r2.guitarresApreses == r.guitarresApreses, "es desa amb la sessió");
            gt::posaApresos (abans);
        });

        {
            // quant triga: una cançó de 4 minuts
            std::vector<float> x;
            while ((double) x.size() < 240.0 * fs) x.insert (x.end(), g.begin(), g.end());
            const auto t0 = std::chrono::steady_clock::now();
            const auto e = gt::escoltaCanco (x.data(), x.size(), fs);
            const auto t1 = std::chrono::steady_clock::now();
            auto f = fitxa (parts);
            apren (f, d0);
            std::printf ("  escoltar 4 minuts: %.1f s (%d cops); aprendre 24 compassos: %.0f ms\n", std::chrono::duration<double> (t1 - t0).count(), (int) e.cops.size(),
                         1000.0 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t1).count());
        }
    }
}
