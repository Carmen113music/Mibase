// 1.93: la bateria sense el shaker pres per caixa i el baix après a temps amb la bateria.
namespace
{
    void proves193()
    {
        using namespace mibase;
        using namespace mibase::lector;

        prova ("1.93 Lector: el shaker que la xarxa pren per caixa passa al charles (els redobles es queden)", []
        {
            std::vector<Graella> g (3);
            // compàs 0: caixa al 2 i al 4 (forta) i un shaker fluix a totes les corxeres
            for (int st = 0; st < 16; st += 2) g[0][Caixa][(size_t) st] = 55;
            g[0][Caixa][4] = 115; g[0][Caixa][12] = 115;
            // compàs 1: caixa al 2 i un redoble fort al final
            g[1][Caixa][4] = 110;
            for (int st = 12; st < 16; ++st) g[1][Caixa][(size_t) st] = 118;
            // compàs 2: cap cop al 2 ni al 4, només un shaker igual a les semicorxeres senars
            for (int st = 1; st < 16; st += 2) g[2][Caixa][(size_t) st] = 70;
            const auto n = bateriaNeta (g);
            int caixa0 = 0, ch0 = 0;
            for (int st = 0; st < 16; ++st) { caixa0 += n[0][Caixa][(size_t) st] > 0; ch0 += n[0][Charles][(size_t) st] > 0; }
            comprova (caixa0 == 2 && n[0][Caixa][4] > 0 && n[0][Caixa][12] > 0 && ch0 == 6, "compàs 1: la caixa al 2 i al 4; el shaker, al charles");
            int caixa1 = 0;
            for (int st = 0; st < 16; ++st) caixa1 += n[1][Caixa][(size_t) st] > 0;
            comprova (caixa1 == 5, "compàs 2: el redoble es queda");
            int caixa2 = 0, ch2 = 0;
            for (int st = 0; st < 16; ++st) { caixa2 += n[2][Caixa][(size_t) st] > 0; ch2 += n[2][Charles][(size_t) st] > 0; }
            comprova (caixa2 == 0 && ch2 == 8, "compàs 3: tot era shaker");
            comprova (bateriaNeta (n) == n, "fer-ho dues vegades no canvia res");
        });

        prova ("1.93 Lector: el baix après, a temps amb la bateria", []
        {
            std::vector<Graella> bat (8);
            for (auto& c : bat) { c[Bombo][0] = 110; c[Bombo][8] = 110; c[Caixa][4] = 100; c[Caixa][12] = 100; }
            // tot el baix una setzena tard (a 1 i 9)
            std::vector<CompasBaix> b (8);
            for (auto& c : b) for (int st : { 1, 9 }) { for (int k = st; k < st + 6; ++k) c.nota[(size_t) k] = 40; c.atac[(size_t) st] = 1; }
            const auto q = baixQuadrat (b, bat);
            bool ok = true;
            for (size_t k = 0; k < q.size(); ++k) ok = ok && q[k].atac[0] && q[k].atac[8] && ! q[k].atac[1] && ! q[k].atac[9] && q[k].nota[0] == 40;
            comprova (ok, "tota la cançó, una setzena abans (amb el bombo)");
            // un sol atac al costat d'un bombo, amb la resta a temps
            std::vector<CompasBaix> b2 (8);
            for (auto& c : b2) for (int st : { 0, 8 }) { for (int k = st; k < st + 6; ++k) c.nota[(size_t) k] = 43; c.atac[(size_t) st] = 1; }
            b2[3].atac[8] = 0; b2[3].atac[7] = 1; b2[3].nota[7] = 43;   // aquest, una setzena aviat
            const auto q2 = baixQuadrat (b2, bat);
            comprova (q2[3].atac[8] && ! q2[3].atac[7], "l'atac avançat va amb el bombo");
            comprova (q2[0].atac[0] && q2[0].atac[8], "la resta no es mou");
            // un atac que no té cap cop a prop es queda (és una nota del baixista)
            std::vector<CompasBaix> b3 (8);
            for (auto& c : b3) { c.atac[0] = 1; c.nota[0] = 40; c.atac[14] = 1; c.nota[14] = 45; }
            const auto q3 = baixQuadrat (b3, bat);
            comprova (q3[2].atac[14] && q3[2].nota[14] == 45, "una nota sense cop a prop es queda on és");
        });
    }
}
