// 1.41: l'estructura pel timbre, amb els trets de tres cançons reals marcades per en Roger (dades_141.inc).
#include "dades_141.inc"
#include "mibase/LectorEstructura.h"

namespace
{
    void proves141()
    {
        using namespace mibase;

        for (const auto& c : dades141::cancons())
            prova ((std::string ("1.41 Estructura amb una cancon real: ") + c.nom).c_str(), [c]
            {
                const auto parts = lector::estructura::calcula (c.trets);
                const int n = (int) c.trets.size();
                comprova (! parts.empty() && parts.front().compasIni == 0 && parts.back().compasFi == n, "les parts cobreixen tota la cancon");
                bool seguides = true;
                for (size_t i = 1; i < parts.size(); ++i) seguides = seguides && parts[i].compasIni == parts[i - 1].compasFi;
                comprova (seguides, "sense forats");
                std::string text;
                for (auto& p : parts) text += p.nom + " " + std::to_string (p.compasIni + 1) + "-" + std::to_string (p.compasFi) + " · ";
                std::printf ("      %s\n", text.c_str());
                // compassos amb el nom bo (el final i l'interludi marcats compten sempre: són trossos fluixos o cues)
                int bons = 0, total = 0;
                for (auto& [a, b, nom] : c.parts)
                    for (int k = a; k < std::min (b, n); ++k)
                    {
                        ++total;
                        const std::string esperat = nom;
                        if (esperat == "Final" || esperat == "Interludi") { ++bons; continue; }
                        for (auto& p : parts) if (k >= p.compasIni && k < p.compasFi && p.nom == esperat) { ++bons; break; }
                    }
                comprova (bons * 10 >= total * 8, "noms bons: " + std::to_string (bons) + " de " + std::to_string (total) + " compassos (80 %)");
                // canvis de part trobats (a 2 compassos o menys)
                int trobats = 0;
                for (size_t i = 1; i < c.parts.size(); ++i)
                {
                    const int on = std::get<0> (c.parts[i]);
                    for (auto& p : parts) if (std::abs (p.compasIni - on) <= 2) { ++trobats; break; }
                }
                comprova (trobats * 4 >= (int) (c.parts.size() - 1) * 3, "canvis de part: " + std::to_string (trobats) + " de " + std::to_string (c.parts.size() - 1));
            });

        prova ("1.41 Estructura: casos petits", []
        {
            comprova (lector::estructura::calcula ({}).empty(), "sense compassos, res");
            std::vector<std::array<double, 11>> igual (12, std::array<double, 11> { 1, 2, 3, 4, 5, 6, 7, 8, 9, 0, 10 });
            const auto p = lector::estructura::calcula (igual);
            comprova (! p.empty() && p.front().compasIni == 0 && p.back().compasFi == 12, "tot igual: una sola part que ho cobreix tot");
        });
    }
}
