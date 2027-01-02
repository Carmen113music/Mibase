// 1.147: la guitarra i el piano separats de debò (BS-RoFormer): cadascun s'aprèn pel seu compte
namespace
{
    void proves1147()
    {
        namespace lt = mibase::lector;
        namespace cn = mibase::cancons;
        const double fs = 22050.0;
        const int nC = 12;
        const size_t N = (size_t) (nC * 2 * fs);
        auto tocat = [&] (std::vector<std::pair<int, double>> cops, const std::vector<int>& notes, unsigned ll, double guany = 1.0)
        {
            std::vector<CopProva> v;
            for (int k = 0; k < nC; ++k) for (auto [s, f] : cops) v.push_back ({ k, s, f });
            std::vector<float> x (N, 0.0f);
            tocaAcords (x, fs, v, notes, 3.0, ll);
            for (auto& y : x) y *= (float) guany;
            return x;
        };
        auto ambSols = [&] (const std::vector<float>& g, const std::vector<float>& p)
        {
            auto d = dadesDeProva (g, p, std::vector<float> (N, 0.0f), fs, nC);
            d.separador = lt::SepRoformer;
            for (auto [x, q] : { std::pair { &g, lt::SolGuitarra }, std::pair { &p, lt::SolPiano } })
            {
                auto& s = d.sols[(size_t) q];
                lt::acompPerSetzenes (x->data(), x->size(), fs, d.escoltat.temps, s.atac, s.nivell);
                s.escolta = lt::escoltaAltres (x->data(), x->size(), fs);
            }
            return d;
        };
        auto fitxaDe = [&] (const lt::DadesCanco& d)
        {
            cn::Fitxa f;
            f.fitxer = "a.wav"; f.meta.titol = "Prova"; f.analitzada = true;
            lt::Seccio s; s.nom = "Estrofa"; s.compasIni = 0; s.compasFi = nC;
            f.seccions.push_back (s);
            const auto r = lt::reconstrueix (d, 0);
            cn::aplicaClars (f, d, r);
            cn::aplicaSols (f, d, r);
            return f;
        };
        auto cops = [] (const lt::EstadistiquesAcomp& e) { std::string s; for (size_t i = 0; i < 16; ++i) if (e.atac[i] > 0) s += std::to_string (i) + " "; return s; };
        const std::vector<int> mi { 40, 47, 52, 56, 59, 64 }, agut { 64, 68, 71, 76 };
        const auto gui = tocat ({ { 0, 1.0 }, { 6, 0.8 }, { 10, 0.8 }, { 14, 0.7 } }, mi, 1);
        const auto pia = tocat ({ { 2, 1.0 }, { 8, 1.0 }, { 12, 0.9 } }, agut, 2);

        prova ("1.147 La guitarra i el piano que toquen alhora: cadascun amb el seu ritme", [&]
        {
            auto dem = dadesDeProva (gui, pia, std::vector<float> (N, 0.0f), fs, nC);
            auto fd = fitxaDe (dem);
            comprova (fd.clars.empty() && fd.separador.empty() && fd.sols[0].acomp.empty(), "amb el Demucs, com fins ara: barrejats, res");
            const auto d = ambSols (gui, pia);
            auto f = fitxaDe (d);
            comprova (f.separador == "bsroformer", "la fitxa diu amb quin separador s'ha fet");
            comprova (f.clars.count ("Estrofa") && f.clars["Estrofa"].instrument == 'g' && cops (f.clars["Estrofa"].e) == "0 6 10 14 ", "la guitarra: " + cops (f.clars["Estrofa"].e));
            comprova (f.clarsPiano.count ("Estrofa") && f.clarsPiano["Estrofa"].instrument == 'p' && cops (f.clarsPiano["Estrofa"].e) == "2 8 12 ", "el piano: " + cops (f.clarsPiano["Estrofa"].e));
            comprova (f.sols[lt::SolGuitarra].acomp["Estrofa"].presencia() > 0.9 && f.sols[lt::SolPiano].acomp["Estrofa"].presencia() > 0.9, "tots dos sonen a l'estrofa");
            comprova (f.sols[lt::SolGuitarra].papers["Estrofa"].rasgueig >= nC / 2, "la guitarra rasgueja (" + std::to_string (f.sols[lt::SolGuitarra].papers["Estrofa"].rasgueig) + " compassos)");
            cn::Biblioteca b;
            b.cancons.push_back (f);
            const auto ap = mibase::apres::dela (b);
            comprova (ap.guitarra.size() == 1 && ap.piano.size() == 1, "un patró de guitarra i un de piano de la mateixa cançó");
            const auto b2 = cn::llegeix (cn::desa (b));
            comprova (b2 && b2->cancons.size() == 1 && b2->cancons[0].separador == "bsroformer" && b2->cancons[0].clarsPiano.size() == 1
                      && b2->cancons[0].sols[lt::SolPiano].acomp.at ("Estrofa").ambSo == f.sols[lt::SolPiano].acomp["Estrofa"].ambSo
                      && b2->cancons[0].sols[lt::SolGuitarra].papers.at ("Estrofa").rasgueig == f.sols[lt::SolGuitarra].papers["Estrofa"].rasgueig, "es desa amb la biblioteca");
        });

        prova ("1.147 El que queda d'un altre instrument no compta com a piano", [&]
        {
            const auto f = fitxaDe (ambSols (gui, tocat ({ { 0, 1.0 }, { 6, 0.8 }, { 10, 0.8 }, { 14, 0.7 } }, mi, 1, 0.01)));
            const auto& e = f.sols[lt::SolPiano].acomp.at ("Estrofa");
            comprova (e.ambSo == 0 && f.clarsPiano.empty(), "40 dB per sota de la guitarra: calla");
            comprova (f.clars.size() == 1, "i la guitarra s'aprèn");
        });

        prova ("1.147 Les dades es desen, i les d'abans es llegeixen igual", [&]
        {
            auto d = ambSols (gui, pia);
            lt::arrodoneix (d);
            const auto t = lt::desa (d);
            const auto l = lt::llegeixDades (t);
            comprova (l && l->separador == lt::SepRoformer && l->sols[0].atac == d.sols[0].atac && l->sols[1].nivell == d.sols[1].nivell
                      && l->sols[0].escolta.trames.size() == d.sols[0].escolta.trames.size() && l->sols[1].escolta.notes.size() == d.sols[1].escolta.notes.size()
                      && lt::desa (*l) == t, "anada i tornada");
            auto v = d;
            v.separador = lt::SepDemucs; v.sols = {};
            const auto lv = lt::llegeixDades (lt::desa (v));
            comprova (lv && lv->separador == lt::SepDemucs && lv->sols[0].buida(), "de Demucs");
            comprova (! lt::llegeixDades (t.substr (0, t.size() - 3)).has_value(), "un fitxer tallat no es dona per bo");
            auto doble = d;
            lt::canviaTempo (doble, 2.0);
            comprova (doble.sols[0].atac.size() == doble.acompAtac.size(), "amb el tempo doblat, també");
        });

        prova ("1.147 Creador: fa servir el que fan la guitarra i el piano de les teves cançons", [&]
        {
            auto biblio = [&] (bool ambPiano, bool arpegis)
            {
                cn::Biblioteca b;
                for (int i = 0; i < 20; ++i)
                {
                    cn::Fitxa f;
                    f.fitxer = "a" + std::to_string (i) + ".wav"; f.analitzada = true; f.revisada = true; f.bpm = 100; f.to = 0; f.separador = "bsroformer";
                    f.seccions.push_back ({});
                    for (const char* part : { "Estrofa", "Tornada" })
                        for (size_t q = 0; q < lt::numSols; ++q)
                        {
                            lt::EstadistiquesAcomp e;
                            e.compassos = 8; e.ambSo = q == lt::SolGuitarra || ambPiano ? 8 : 0; e.sostingut = 6.0; e.nivell = 6.0;
                            for (size_t s = 0; s < 16; s += 2) e.atac[s] = e.ambSo > 0 ? 6.0 : 0.0;
                            lt::PapersPart pp;
                            for (int k = 0; k < 8; ++k) pp.afegeix (e.ambSo == 0 ? lt::paperCalla : arpegis ? lt::paperArpegi : lt::paperRasgueig);
                            f.sols[q].acomp[part] = e; f.sols[q].papers[part] = pp;
                        }
                    b.cancons.push_back (f);
                }
                return b;
            };
            auto compta = [&] (const cn::Biblioteca& b, const std::string& demanat)
            {
                int n = 0;
                for (unsigned ll = 1; ll <= 60; ++ll)
                {
                    std::mt19937 at (ll);
                    const auto r = creador::proposa (b, creador::interpreta ("Una can\xC3\xA7\xC3\xB3 pop", b), at);
                    for (auto& e : r.extres) if (e.autom && e.demanat == demanat) { ++n; break; }
                }
                return n;
            };
            const auto si = biblio (true, true), no = biblio (false, false);
            {
                std::mt19937 at (3);
                const auto p = creador::interpreta ("Una can\xC3\xA7\xC3\xB3 pop", si);
                const auto r = creador::proposa (si, p, at);
                comprova (r.canconsSols == 20 && r.sols[lt::SolPiano].cancons == 20 && r.sols[lt::SolGuitarra].papers.arpegi > 0, "20 cançons, amb piano i arpegis");
                std::string frase; creador::Peticio p2; creador::Proposta r2;
                comprova (creador::sessioDeText (creador::sessioAText ("x", p, r), frase, p2, r2) && r2.canconsSols == 20
                          && r2.sols[lt::SolGuitarra].papers.arpegi == r.sols[lt::SolGuitarra].papers.arpegi && r2.sols[lt::SolPiano].acomp.size() == r.sols[lt::SolPiano].acomp.size(),
                          "es desa amb la sessió");
            }
            const int aSi = compta (si, "guitarra arpegiada"), aNo = compta (no, "guitarra arpegiada");
            comprova (aSi > aNo + 10, "arpegis si les teves cançons en tenen (" + std::to_string (aSi) + " de 60 contra " + std::to_string (aNo) + ")");
        });
    }
}
