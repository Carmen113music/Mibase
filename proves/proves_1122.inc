// 1.122: corregir a mà la bateria que ha après el Lector.
namespace
{
    void proves1122()
    {
        namespace lc = mibase::lector;
        namespace cn = mibase::cancons;
        prova ("Bateria corregida a mà: toms → bombo, sense moure el temps (1.122)", []
        {
            // 9 compassos d'estrofa: bombo a l'1 i al 3 però el Lector hi ha posat toms al 3; caixa al 2 i al 4; el 9 és un redoble
            std::vector<lc::Graella> g (12, lc::Graella {});
            for (int k = 0; k < 9; ++k)
            {
                auto& x = g[(size_t) k];
                x[lc::Bombo][0] = 110;
                x[lc::Toms][8] = k == 4 ? 0 : 95 + k;   // al compàs 4 no hi és (el patró el té igual)
                x[lc::Caixa][4] = 100; x[lc::Caixa][12] = 100;
                for (int s = 0; s < 16; s += 2) x[lc::Charles][(size_t) s] = 70;
            }
            for (int s = 0; s < 16; ++s) g[8][lc::Toms][(size_t) s] = 90;   // redoble
            cn::Fitxa f;
            f.bateria = g;
            f.seccions = { { 'A', "Estrofa", 0, 9 }, { 'B', "Tornada", 9, 12 } };
            const auto& est = f.seccions[0];
            const auto abans = cn::patroBateria (f, est);
            comprova (abans.compassos.size() == 1 && abans.compassos[0][lc::Toms][8] > 0 && abans.teRedoble, "el Lector: toms al 3 i un redoble");
            auto despres = abans;
            despres.compassos[0][lc::Bombo][8] = despres.compassos[0][lc::Toms][8];
            despres.compassos[0][lc::Toms][8] = 0;
            despres.compassos[0][lc::Charles][14] = 0;   // un charles que sobra
            const int n = cn::corregeixBateria (f, est, despres);
            comprova (n == 8, "8 compassos corregits (el redoble no ha canviat): " + std::to_string (n));
            bool be = true;
            for (int k = 0; k < 8; ++k)
            {
                const auto& x = f.bateria[(size_t) k];
                be = be && x[lc::Toms][8] == 0 && x[lc::Charles][14] == 0 && x[lc::Caixa][4] == 100;
                if (k != 4) be = be && x[lc::Bombo][8] == 95 + k;   // la força del cop que hi havia
                else be = be && x[lc::Bombo][8] == 0;              // on no hi havia el tom, no s'hi posa bombo
            }
            comprova (be, "els toms del 3 són bombos (amb la seva força), al mateix lloc; el charles tret");
            comprova (f.bateria[8][lc::Toms][3] == 90, "el redoble es queda");
            comprova (cn::bateriaCorregida (f, "Estrofa") && ! cn::bateriaCorregida (f, "Tornada"), "l'estrofa està corregida; la tornada, no");
            const auto ara = cn::patroBateria (f, est);
            comprova (ara.compassos[0][lc::Bombo][8] > 0 && ara.compassos[0][lc::Toms][8] == 0, "el patró que es veu ara és el corregit");

            // es desa i es llegeix; tornar a analitzar no ho esborra
            cn::Biblioteca b;
            f.fitxer = "x.mp3";
            b.cancons.push_back (f);
            auto llegida = cn::llegeix (cn::desa (b));
            comprova (llegida.has_value() && llegida->cancons.size() == 1 && llegida->cancons[0].bateriaAMa.size() == 8
                      && llegida->cancons[0].bateria == f.bateria, "es desa amb la biblioteca");
            if (llegida.has_value())
            {
                auto& f2 = llegida->cancons[0];
                cn::aplicaBateria (f2, g);   // el Lector torna a trobar el mateix
                comprova (f2.bateria == f.bateria, "tornar a analitzar manté les correccions");
                comprova (cn::treuCorreccionsBateria (f2, "Estrofa") == 8 && f2.bateria == g && f2.bateriaAMa.empty(), "i es poden treure: torna el del Lector");
            }

            // dues estrofes: la correcció val per a totes dues
            cn::Fitxa h;
            h.bateria = std::vector<lc::Graella> (8, lc::Graella {});
            for (auto& x : h.bateria) { x[lc::Bombo][0] = 110; x[lc::Toms][8] = 100; }
            h.seccions = { { 'A', "Estrofa", 0, 4 }, { 'B', "Tornada", 4, 6 }, { 'A', "Estrofa", 6, 8 } };
            auto ah = cn::patroBateria (h, h.seccions[0]);
            auto dh = ah;
            dh.compassos[0][lc::Bombo][8] = 100; dh.compassos[0][lc::Toms][8] = 0;
            cn::corregeixBateria (h, h.seccions[0], dh);
            comprova (h.bateria[6][lc::Bombo][8] == 100 && h.bateria[7][lc::Toms][8] == 0 && h.bateria[4][lc::Toms][8] == 100,
                      "també a la segona estrofa (i la tornada, no)");
        });
    }
}
