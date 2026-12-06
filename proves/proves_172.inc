// 1.72: el Creador tria progressions conegudes o apreses netes, coherents entre parts.
namespace
{
    void proves172()
    {
        using namespace mibase;
        prova ("1.72 Creador: acords coherents a tota la cançó", []
        {
            // una biblioteca amb progressions brutes (com les que de vegades llegeix el Lector)
            cancons::Biblioteca b;
            b.estils = { "Rock" };
            for (int k = 0; k < 6; ++k)
            {
                cancons::Fitxa f;
                f.fitxer = "C:/M/b" + std::to_string (k) + ".mp3";
                f.estils = { "Rock" }; f.analitzada = true; f.bpm = 130.0; f.to = 9; f.menor = true;
                int c = 0;
                for (auto [n, g] : std::vector<std::pair<std::string, std::vector<std::string>>> {
                         { "Estrofa", { "V", "iv", "v", "IV", "V", "i", "v", "i" } }, { "Tornada", { "iv", "i", "bIII", "bVI", "IV", "i", "bVI", "iv" } },
                         { "Pont", { "bIII", "i", "IV" } }, { "C", { "i", "bVI", "bIII", "bVII" } } })
                {
                    lector::Seccio s; s.nom = n; s.compasIni = c; s.compasFi = c + 8; c += 8; s.graus = g;
                    f.seccions.push_back (s);
                }
                b.cancons.push_back (f);
            }
            int bones = 0, tornadesLligades = 0, pontsTensio = 0, apres = 0;
            const int n = 40;
            for (int seed = 0; seed < n; ++seed)
            {
                creador::Peticio p; p.estils = { "Rock" };
                std::mt19937 atzar ((unsigned) seed);
                const auto r = creador::proposa (b, p, atzar);
                std::map<int, bool> q;
                bool ok = true;
                std::vector<std::string> est, tor;
                for (auto& pt : r.parts)
                {
                    if (pt.graus.size() < 1 || pt.graus.size() > 8) ok = false;
                    for (auto& g : pt.graus)
                    {
                        int a = 0; bool m = false;
                        if (! creador::arrelDeGrau (g, 0, a, m)) { ok = false; continue; }
                        if (auto it = q.find (a); it != q.end() && it->second != m) ok = false;   // el mateix acord major i menor
                        q[a] = m;
                        if (g == "V" && r.menor) {}   // la V major en menor és normal
                    }
                    if (pt.nom == "Estrofa") est = pt.graus;
                    if (pt.nom == "Tornada") tor = pt.graus;
                    if (pt.nom == "Pont" && ! pt.graus.empty()) { int a = 0; bool m = false; creador::arrelDeGrau (pt.graus.back(), 0, a, m); pontsTensio += a != 0; }
                    if (pt.nom == "C" && pt.graus == std::vector<std::string> { "i", "bVI", "bIII", "bVII" }) ++apres;
                }
                bones += ok;
                if (! est.empty() && ! tor.empty())
                {
                    int comuns = 0;
                    for (auto& g : std::set<std::string> (tor.begin(), tor.end())) comuns += std::count (est.begin(), est.end(), g) > 0;
                    tornadesLligades += comuns >= 2;
                }
            }
            comprova (bones == n, "mai el mateix acord en major i en menor, i progressions de 2 a 8 acords (" + std::to_string (bones) + "/" + std::to_string (n) + ")");
            comprova (tornadesLligades >= n * 7 / 10, "la tornada comparteix acords amb l'estrofa (" + std::to_string (tornadesLligades) + "/" + std::to_string (n) + ")");
            comprova (pontsTensio >= n * 7 / 10, "el pont no s'acaba a la tònica (" + std::to_string (pontsTensio) + "/" + std::to_string (n) + ")");
            comprova (apres >= 3, "fa servir el que ha après i és net (i bVI bIII bVII a la C: " + std::to_string (apres) + "/" + std::to_string (n) + ")");
        });
    }
}
