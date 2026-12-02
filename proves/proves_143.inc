// 1.43: com canta la veu (estadístiques, no la melodia) i la biblioteca més petita.
#include "mibase/LectorVeu.h"

namespace
{
    namespace veu143
    {
        // Una veu sintètica: notes amb harmònics, vibrato i atac/caiguda suaus.
        struct Nota { double ini, dur; int midi; };
        std::vector<float> canta (const std::vector<Nota>& notes, double fs, double total)
        {
            std::vector<float> so ((size_t) (total * fs), 0.0f);
            for (auto& n : notes)
            {
                const double f = 440.0 * std::pow (2.0, (n.midi - 69) / 12.0);
                const size_t i0 = (size_t) (n.ini * fs), i1 = std::min (so.size(), (size_t) ((n.ini + n.dur) * fs));
                double fase = 0.0;
                for (size_t i = i0; i < i1; ++i)
                {
                    const double t = (double) (i - i0) / fs;
                    const double fi = f * (1.0 + 0.006 * std::sin (6.283185307 * 5.5 * t));   // vibrato
                    fase += 6.283185307 * fi / fs;
                    double v = 0.0;
                    for (int h = 1; h <= 6; ++h) v += std::sin (fase * h) / (h * h);
                    const double env = std::min (1.0, t / 0.02) * std::min (1.0, (n.dur - t) / 0.03);
                    so[i] += (float) (0.3 * env * v);
                }
            }
            return so;
        }
    }

    void proves143()
    {
        using namespace mibase;
        using namespace mibase::lector;

        prova ("1.43 Veu: les notes de la veu i les estadístiques de cada part", []
        {
            const double fs = 22050.0, bpm = 100.0, ini = 0.29, temps = 60.0 / bpm;
            const int compassos = 8;
            auto a = baix135::graella (bpm, compassos, ini);
            a.to = 9; a.menor = true;   // A menor
            Seccio e; e.nom = "Estrofa"; e.compasIni = 0; e.compasFi = 4;
            Seccio t; t.nom = "Tornada"; t.compasIni = 4; t.compasFi = 8;
            a.seccions = { e, t };
            // Estrofa: notes repetides i graus petits a negres, registre estret (A3–C4)
            // Tornada: més amunt (A4), salts de quinta i a contratemps
            std::vector<veu143::Nota> notes;
            const int estrofa[8] = { 57, 57, 59, 60, 60, 59, 57, 57 };
            for (int c = 0; c < 4; ++c)
                for (int k = 0; k < 4; ++k)
                    notes.push_back ({ ini + (c * 4 + k) * temps, temps * 0.85, estrofa[(c * 4 + k) % 8] });
            const int tornada[4] = { 69, 76, 69, 64 };
            for (int c = 4; c < 8; ++c)
                for (int k = 0; k < 4; ++k)
                    notes.push_back ({ ini + (c * 4 + k) * temps + temps / 2.0, temps * 0.42, tornada[k] });   // a contratemps
            const auto so = veu143::canta (notes, fs, ini + compassos * 4 * temps + 1.0);
            const auto tr = transcriuVeu (so.data(), so.size(), fs, a);
            int bones = 0;
            for (auto& n : notes)
                for (auto& x : tr)
                    if (x.midi == n.midi && std::abs (x.ini - n.ini) < 0.06) { ++bones; break; }
            comprova (bones * 10 >= (int) notes.size() * 9, "notes trobades: " + std::to_string (bones) + " de " + std::to_string (notes.size()));
            comprova (tr.size() <= notes.size() + 3, "no s'inventa notes: " + std::to_string (tr.size()));
            const auto est = estadistiquesVeu (tr, a);
            comprova (est.count ("Estrofa") && est.count ("Tornada"), "estadístiques de l'estrofa i de la tornada");
            if (! est.count ("Estrofa") || ! est.count ("Tornada")) return;
            const auto& ve = est.at ("Estrofa");
            const auto& vt = est.at ("Tornada");
            std::printf ("      Estrofa: %s\n      Tornada: %s\n", textVeu (ve, true).c_str(), textVeu (vt, true).c_str());
            comprova (ve.repetides() > 0.3 && ve.salts() < 0.1, "l'estrofa: notes repetides i sense salts");
            comprova (vt.salts() > 0.6, "la tornada: salts (quintes i quartes)");
            comprova (vt.contratemps() > 0.8 && ve.contratemps() < 0.2, "la tornada va a contratemps i l'estrofa no");
            comprova (vt.alcadaMitja() > ve.alcadaMitja() + 6.0, "la tornada és més aguda");
            comprova (ve.amplada() <= 4 && vt.amplada() >= 7, "registre estret a l'estrofa i ample a la tornada");
            comprova (ve.graus[0] > 0 && ve.graus[0] >= ve.graus[3], "a l'estrofa la tònica (A) hi sona molt");
            comprova (ve.compassos == 4 && vt.compassos == 4, "4 compassos amb veu a cada part");
            EstadistiquesVeu s = ve;
            s.suma (vt);
            comprova (s.notes == ve.notes + vt.notes && s.notaMin == ve.notaMin && s.notaMax == vt.notaMax, "es poden sumar");
        });

        prova ("1.43 Veu: silenci i dades buides no peten", []
        {
            auto a = baix135::graella (120.0, 4);
            std::vector<float> res (22050 * 10, 0.0f);
            comprova (transcriuVeu (res.data(), res.size(), 22050.0, a).empty(), "silenci: cap nota");
            comprova (transcriuVeu (nullptr, 0, 22050.0, a).empty(), "res: cap nota");
            comprova (estadistiquesVeu ({}, a).empty() && textVeu (EstadistiquesVeu {}, false).empty(), "sense notes, res");
        });

        prova ("1.43 Biblioteca: la veu es desa, i els compassos repetits ocupen poc", []
        {
            cancons::Biblioteca b;
            cancons::Fitxa f;
            f.fitxer = "C:/M/Grup/Disc/01 - Veu.mp3";
            f.meta.grup = "Grup";
            f.estils = { "Indie" };
            f.analitzada = true;
            f.bpm = 120; f.energia.assign (64, 0.123456f);
            lector::Seccio sc; sc.nom = "Estrofa"; sc.lletra = 'A'; sc.compasIni = 0; sc.compasFi = 64;
            f.seccions = { sc };
            lector::Graella g {};
            g[0][0] = 1; g[1][4] = 1;
            f.bateria.assign (64, g);
            f.bateria[10][2][3] = 1;   // un de diferent
            lector::CompasBaix bx;
            bx.nota[0] = 33; bx.atac[0] = 1;
            f.baix.assign (64, bx);
            lector::EstadistiquesVeu v;
            v.notes = 12; v.frases = 3; v.compassos = 4; v.notaMin = 57; v.notaMax = 64; v.intervals[12] = 5; v.graus[0] = 9; v.posicio[2] = 4; v.registre[12] = 7;
            cancons::aplicaVeu (f, { { "Estrofa", v } });
            b.cancons.push_back (f);
            const auto text = cancons::desa (b);
            comprova (text.find ("\"@0\"") != std::string::npos, "els compassos repetits es desen com a referència");
            comprova (text.find ('\n') == std::string::npos, "sense sagnats");
            comprova (text.size() < 6000, "64 compassos amb bateria i baix ocupen poc: " + std::to_string (text.size()) + " bytes");
            const auto l = cancons::llegeix (text);
            comprova (l.has_value() && l->cancons.size() == 1, "es torna a llegir");
            if (! l) return;
            const auto& h = l->cancons[0];
            comprova (h.bateria.size() == 64 && h.bateria[0] == f.bateria[0] && h.bateria[10] == f.bateria[10] && h.bateria[63] == f.bateria[63], "la bateria torna igual");
            comprova (h.baix.size() == 64 && h.baix[5] == f.baix[5], "el baix torna igual");
            comprova (h.veu.count ("Estrofa") && h.veu.at ("Estrofa").notes == 12 && h.veu.at ("Estrofa").intervals[12] == 5
                      && h.veu.at ("Estrofa").graus[0] == 9 && h.veu.at ("Estrofa").registre[12] == 7, "la veu torna igual");
            comprova (std::abs (h.energia[0] - 0.123f) < 1e-6, "l'energia amb 3 decimals");
            comprova (cancons::resum (h).find ("Veu: ") != std::string::npos, "la veu surt al resum");
            const auto e = cancons::estadistiques (*l, "Indie");
            comprova (e.ambVeu == 1 && e.veu.count ("Estrofa") && e.veu.at ("Estrofa").notes == 12, "i a l'estil");
            comprova (cancons::veuDelGrup (*l, "Grup").at ("Estrofa").notes == 12, "i al grup");
            // un fitxer de la versió d'abans (amb sagnats i sense referències) es continua llegint
            comprova (cancons::llegeix ("{\n \"versio\": 1,\n \"cancons\": [ { \"fitxer\": \"x.mp3\", \"analitzada\": true, \"bpm\": 100,\n \"bateria\": [] } ]\n}").has_value(), "el format antic es llegeix");
        });
    }
}
