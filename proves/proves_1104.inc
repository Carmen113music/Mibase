// 1.104: què fa l'acompanyament (la pista «altres» del separador) a cada compàs: rasgueig, sostingut, arpegi, riff,
// riff de powerchords o lead; les notes de la línia d'un sol instrument; desar-ho i les etiquetes que proposa.
namespace
{
    // una nota amb harmònics (com una corda), que s'apaga amb «tau» segons
    void nota1104 (std::vector<float>& x, double fs, double t0, double dur, int midi, float a, double tau, int nh = 10)
    {
        const double f = 440.0 * std::pow (2.0, (midi - 69) / 12.0);
        const size_t i0 = (size_t) (t0 * fs), n = (size_t) ((dur + 0.1) * fs);
        for (size_t i = 0; i < n && i0 + i < x.size(); ++i)
        {
            const double t = (double) i / fs;
            double env = std::min (1.0, t / 0.005) * std::exp (-t / tau);
            if (t > dur) env *= std::exp (-(t - dur) / 0.03);
            double s = 0.0;
            for (int h = 1; h <= nh; ++h) s += std::sin (2.0 * 3.14159265358979 * f * h * t) / h;
            x[i0 + i] += (float) (a * env * s);
        }
    }

    // 8 compassos a 120 bpm (2 s): rasgueig distorsionat, pad, arpegi, powerchords distorsionats, riff greu, lead, silenci, rasgueig
    std::vector<float> canco1104 (double fs)
    {
        std::vector<float> x ((size_t) (16.0 * fs) + 1, 0.0f);
        for (int k = 0; k < 8; ++k) for (int m : { 48, 52, 55, 60, 64 }) nota1104 (x, fs, k * 0.25 + (m - 48) * 0.002, 0.25, m, 0.1f, 0.4);
        for (int m : { 57, 60, 64 }) nota1104 (x, fs, 2.0, 2.0, m, 0.15f, 50.0);
        { const int a[8] = { 48, 55, 60, 64, 67, 64, 60, 55 }; for (int k = 0; k < 8; ++k) nota1104 (x, fs, 4.0 + k * 0.25, 0.6, a[k], 0.25f, 0.8); }
        { const int r[8] = { 40, 40, 43, 40, 45, 40, 43, 40 };
          for (int k = 0; k < 8; ++k) { nota1104 (x, fs, 6.0 + k * 0.25, 0.22, r[k], 0.2f, 1.0); nota1104 (x, fs, 6.0 + k * 0.25, 0.22, r[k] + 7, 0.2f, 1.0); } }
        { const int r[8] = { 40, 43, 45, 40, 47, 45, 43, 40 }; for (int k = 0; k < 8; ++k) nota1104 (x, fs, 8.0 + k * 0.25, 0.22, r[k], 0.3f, 1.0); }
        { const int r[3] = { 76, 79, 74 }; const double d[3] = { 0.5, 0.5, 1.0 }; double t = 10.0;
          for (int k = 0; k < 3; ++k) { nota1104 (x, fs, t, d[k], r[k], 0.3f, 3.0, 6); t += d[k]; } }
        for (int k = 0; k < 4; ++k) for (int m : { 43, 47, 50, 55, 59, 67 }) nota1104 (x, fs, 14.0 + k * 0.5 + (m - 43) * 0.002, 0.5, m, 0.1f, 0.4);
        // distorsió al rasgueig del primer compàs i als powerchords; i una mica de soroll de fons
        for (size_t i = 0; i < (size_t) (2.0 * fs); ++i) x[i] = 0.4f * (float) std::tanh (6.0 * x[i]);
        for (size_t i = (size_t) (6.0 * fs); i < (size_t) (8.0 * fs); ++i) x[i] = 0.4f * (float) std::tanh (6.0 * x[i]);
        unsigned r = 1;
        for (auto& v : x) { r = r * 1103515245u + 12345u; v += 0.01f * (float) ((int) ((r >> 16) % 2001u) - 1000) / 1000.0f; }
        return x;
    }

    void proves1104()
    {
        using namespace mibase;
        using namespace mibase::lector;

        prova ("1.104 Altres: el paper de l'acompanyament a cada compàs", []
        {
            const double fs = 22050.0;
            const auto x = canco1104 (fs);
            const auto e = escoltaAltres (x.data(), x.size(), fs, 440.0);
            comprova (e.trames.size() >= 640, "una trama cada 25 ms");
            const char esperat[8] = { paperRasgueig, paperSostingut, paperArpegi, paperPower, paperRiff, paperLead, paperCalla, paperRasgueig };
            for (int c = 0; c < 8; ++c)
            {
                const char p = paperAltres (e, {}, c * 2.0, c * 2.0 + 2.0, 4);
                comprova (p == esperat[c], "compàs " + std::to_string (c + 1) + ": " + nomPaper (esperat[c]) + " (ha trobat «" + nomPaper (p) + "»)");
            }
            // la línia del riff greu (compàs 5): les notes que s'hi toquen, en ordre
            std::vector<int> m;
            for (auto& n : e.notes) if (n.ini >= 8.0 && n.ini < 10.0) m.push_back (n.midi);
            comprova (m == std::vector<int> ({ 40, 43, 45, 40, 47, 45, 43, 40 }), "les notes del riff: Mi Sol La Mi Si La Sol Mi (" + std::to_string (m.size()) + " notes)");
            // el lead: Mi5, Sol5 i Re5
            m.clear();
            for (auto& n : e.notes) if (n.ini >= 10.0 && n.ini < 12.0) m.push_back (n.midi);
            comprova (m == std::vector<int> ({ 76, 79, 74 }), "les notes del lead");
        });

        prova ("1.104 Altres: un riff agut que dobla el baix és un riff, no un lead", []
        {
            const double fs = 22050.0;
            std::vector<float> x ((size_t) (2.0 * fs) + 1, 0.0f);
            const int r[4] = { 64, 67, 69, 67 };
            std::vector<NotaBaix> baix;
            for (int k = 0; k < 4; ++k) { nota1104 (x, fs, k * 0.5, 0.45, r[k], 0.3f, 2.0, 6); baix.push_back ({ k * 0.5, k * 0.5 + 0.45, r[k] - 24 }); }
            const auto e = escoltaAltres (x.data(), x.size(), fs);
            comprova (paperAltres (e, {}, 0.0, 2.0, 4) == paperLead, "sense baix, agut i llarg: lead");
            comprova (paperAltres (e, baix, 0.0, 2.0, 4) == paperRiff, "doblant el baix: riff");
        });

        prova ("1.104 Altres: el mapa, el text i les etiquetes", []
        {
            const double fs = 22050.0;
            const auto x = canco1104 (fs);
            const auto e = escoltaAltres (x.data(), x.size(), fs);
            std::vector<double> temps;
            for (int i = 0; i <= 32; ++i) temps.push_back (i * 0.5);
            std::vector<CompasPresencia> mapa (8);
            for (auto& c : mapa) { c.valid = true; c.nivell = { 3, 3, 0, presenciaDesconeguda, presenciaDesconeguda, 3 }; }
            mapa[6].nivell[PResta] = 0;
            mapa[7].valid = false;
            posaPapers (mapa, e, {}, temps, 0, 4);
            comprova (mapa[3].paper == paperPower && mapa[4].paper == paperRiff, "posa el paper a cada compàs");
            comprova (mapa[6].paper == paperCalla, "on el mapa diu que l'acompanyament calla, calla");
            comprova (mapa[7].paper == 0, "un compàs no separat no té paper");
            const auto t = codificaPresencia (mapa[3]);
            comprova (t.size() >= 2 && t.substr (t.size() - 2) == "/p", "el text del compàs porta «/p» (" + t + ")");
            CompasPresencia d;
            comprova (descodificaPresencia (t, d) && d.paper == paperPower, "es torna a llegir");
            mapa[2].veu = 0x0f0f;
            comprova (descodificaPresencia (codificaPresencia (mapa[2]), d) && d.veu == 0x0f0f && d.paper == mapa[2].paper, "amb la veu i el paper");
            comprova (descodificaPresencia ("330--3:00ff", d) && d.paper == 0 && d.veu == 0x00ff, "el text d'abans (sense paper) es llegeix igual");
            comprova (! descodificaPresencia ("330--3/pp", d), "un text mal fet no es llegeix");
            // etiquetes: una cançó amb riffs de powerchords a la meitat dels compassos
            std::vector<CompasPresencia> m2 (20);
            for (size_t k = 0; k < m2.size(); ++k) { m2[k].valid = true; m2[k].paper = k % 2 ? paperPower : paperRasgueig; }
            const auto et = etiquetesAltres (m2);
            comprova (std::find (et.begin(), et.end(), "riff") != et.end() && std::find (et.begin(), et.end(), "powerchords") != et.end(),
                      "proposa «riff» i «powerchords»");
            comprova (std::find (et.begin(), et.end(), "arpegis") == et.end(), "no proposa «arpegis»");
            comprova (etiquetesAltres (std::vector<CompasPresencia> (5)).empty(), "amb pocs compassos, cap etiqueta");
            const auto pp = papersDe (m2, 0, 10);
            comprova (pp.compassos == 10 && pp.power == 5 && pp.rasgueig == 5, "els papers d'una part");
        });

        prova ("1.104 Altres: es desa amb les dades de la cançó", []
        {
            const double fs = 22050.0;
            const auto x = canco1104 (fs);
            lector::DadesCanco d;
            d.escoltat.temps = { 0.0, 0.5 };
            d.escoltat.perTemps.resize (1);
            d.altres = escoltaAltres (x.data(), x.size(), fs);
            const auto l = llegeixDades (desa (d));
            comprova (l.has_value(), "es llegeix");
            if (! l) return;
            bool igual = l->altres.trames.size() == d.altres.trames.size() && l->altres.notes.size() == d.altres.notes.size();
            for (size_t i = 0; igual && i < d.altres.trames.size(); ++i)
            {
                const auto &a = d.altres.trames[i], &b = l->altres.trames[i];
                igual = a.notes == b.notes && a.quinta == b.quinta && a.midi == b.midi && a.nivell == b.nivell;
            }
            for (size_t i = 0; igual && i < d.altres.notes.size(); ++i)
                igual = l->altres.notes[i].midi == d.altres.notes[i].midi && std::abs (l->altres.notes[i].ini - d.altres.notes[i].ini) < 1e-4;
            comprova (igual, "les trames i les notes, iguals");
            auto curt = desa (d);
            curt.resize (curt.size() - 3);
            comprova (! llegeixDades (curt).has_value(), "un fitxer tallat no es llegeix");
            lector::DadesCanco v;
            v.escoltat.temps = { 0.0, 0.5 };
            v.escoltat.perTemps.resize (1);
            const auto lv = llegeixDades (desa (v));
            comprova (lv.has_value() && lv->altres.buida(), "sense acompanyament, no s'hi escriu res");
        });
    }
}
