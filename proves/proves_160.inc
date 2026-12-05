// 1.60: el Creador fa una cançó amb sentit: un sol groove, variat segons la intensitat de cada part, frases de 4 compassos.
namespace
{
    void proves160()
    {
        using namespace mibase;
        using namespace mibase::lector;
        auto proposta = []
        {
            creador::Proposta r;
            r.bpm = 120; r.to = 4; r.menor = false;
            r.groove.hiHa = true;
            for (int st : { 0, 8 }) r.groove.bateria[Bombo][(size_t) st] = 110;
            for (int st : { 4, 12 }) r.groove.bateria[Caixa][(size_t) st] = 110;
            for (int st = 0; st < 16; st += 2) r.groove.bateria[Charles][(size_t) st] = 80;
            r.groove.baix[0] = 0; r.groove.atacBaix[0] = 1; r.groove.baix[8] = 7; r.groove.atacBaix[8] = 1;
            creador::Part e; e.nom = "Estrofa"; e.compassos = 8; e.graus = { "I", "IV" };
            creador::Part t = e; t.nom = "Tornada";
            r.parts = { e, t };
            return r;
        };
        auto cops = [] (const std::array<uint8_t, 16>& c) { int n = 0; for (auto v : c) n += v > 0; return n; };

        prova ("1.60 Totes les parts surten del mateix groove; la intensitat el varia", [&]
        {
            auto r = proposta();
            const std::array<int, 4> nivells { 0, 1, 2, 3 };
            std::array<int, 4> bombos {}, charles {}, plats {}, notesBaix {};
            for (int n : nivells)
            {
                r.parts[0].intensitat = n;
                const auto g = creador::bateriaDePart (r, 0);
                comprova (g.size() == 8, "un compàs per compàs de la part");
                if (g.size() != 8) return;
                bombos[(size_t) n] = cops (g[1][Bombo]);
                charles[(size_t) n] = cops (g[1][Charles]);
                plats[(size_t) n] = cops (g[1][Plat]);
                comprova (g[1][Caixa][4] > 0 && g[1][Caixa][12] > 0, "la caixa del groove hi és sempre (nivell " + std::to_string (n) + ")");
                const auto bx = creador::baixDePart (r, 0);
                int nb = 0; for (int st = 0; st < 16; ++st) nb += bx[1].second[(size_t) st];
                notesBaix[(size_t) n] = nb;
            }
            comprova (bombos[0] <= bombos[1] && bombos[1] < bombos[2], "més intensitat, més bombos");
            comprova (charles[0] < charles[1] && plats[3] > 0 && charles[3] == 0, "suau: charles a negres; màxima: plats en lloc del charles");
            comprova (notesBaix[0] == 1 && notesBaix[1] == bombos[1] && notesBaix[2] == 8 && notesBaix[3] == 8, "el baix (1.69): rodona, amb el bombo, corxeres");
        });

        prova ("1.69 El baix segueix el bombo (no copia la línia de la referència)", [&]
        {
            auto r = proposta();
            r.parts[0].intensitat = 1;
            const auto g = creador::bateriaDePart (r, 0);
            const auto bx = creador::baixDePart (r, 0);
            bool segueix = bx.size() == g.size();
            for (size_t k = 0; k < bx.size() && segueix; ++k)
                for (int st = 1; st < 14; ++st)
                    if ((bx[k].second[(size_t) st] > 0) != (g[k][Bombo][(size_t) st] > 0)) segueix = false;
            comprova (segueix, "una nota a cada bombo");
            bool arrel = true;
            for (auto& [n, a] : bx) for (int st = 0; st < 14; ++st) if (n[(size_t) st] != 0) arrel = false;
            comprova (arrel, "la nota de l'acord (no el 7 de la línia de referència)");
            comprova (bx[3].first[14] == 7 && bx[3].second[14] == 1 && bx[0].first[14] == 0, "la quinta al final de la frase de 4");
            r.parts[0].intensitat = 3;
            const auto mx = creador::baixDePart (r, 0);
            comprova (mx[1].first[2] == 12 && mx[1].first[0] == 0 && mx[1].second[2] == 1, "màxima: octava als contratemps");
        });

        prova ("1.60 Frases de 4 compassos: plat a l'inici, redoble al final", [&]
        {
            auto r = proposta();
            r.parts[1].intensitat = 2;
            const auto g = creador::bateriaDePart (r, 1);
            comprova (g[0][Plat][0] > 0 && g[4][Plat][0] > 0, "plat a l'inici de cada frase");
            comprova (g[3][Caixa][15] > 0 && g[3][Caixa][14] > 0, "redoble curt al final de la primera frase");
            comprova (cops (g[7][Caixa]) >= 6 && cops (g[7][Toms]) > 0, "redoble llarg (amb toms) al final de la part");
            comprova (g[1] == g[2], "dins la frase, el compàs no canvia");
            r.parts.push_back (r.parts[1]);   // una segona tornada, la final: puja un nivell (plats en lloc del charles)
            comprova (cops (creador::bateriaDePart (r, 2)[1][Plat]) > 0 && cops (creador::bateriaDePart (r, 1)[1][Plat]) == 0, "l'última tornada puja sola");
        });

        prova ("1.60 Estructura regular i durada", [&]
        {
            auto r = proposta();
            creador::Part e2 = r.parts[0]; e2.compassos = 5;
            creador::Part t2 = r.parts[1]; t2.compassos = 10;
            creador::Part e3 = r.parts[0]; e3.compassos = 3;
            r.parts.push_back (e2); r.parts.push_back (t2); r.parts.push_back (e3);
            creador::regularitza (r);
            comprova (r.parts[2].compassos == 4 && r.parts[3].compassos == 8 && r.parts[4].compassos == 4, "la meitat, igual, la meitat");
            for (auto& pt : r.parts) comprova (pt.compassos % 4 == 0, "múltiples de 4");
            comprova (std::abs (creador::duradaSegons (r) - 32 * 2.0) < 1e-9, "32 compassos a 120 = 1:04");
            std::string seq;
            for (int k = 0; k < 8; ++k) seq += std::to_string (creador::grauDeCompas (3, k));
            comprova (seq == "00120012", "3 acords en frases de 4: " + seq);
            seq.clear();
            for (int k = 0; k < 8; ++k) seq += std::to_string (creador::grauDeCompas (2, k));
            comprova (seq == "00110011", "2 acords: 2 compassos cadascun");
            creador::Peticio p;
            comprova (creador::intensitatPerDefecte ("Intro", p, false) == 0 && creador::intensitatPerDefecte ("Tornada", p, true) == 3, "intensitats de partida");
            p.parts["Intro"].intensitat = 1.0;
            comprova (creador::intensitatPerDefecte ("Intro", p, false) == 3, "el que demana la frase mana");
        });
    }
}
