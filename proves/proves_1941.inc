// 1.94.1: els instruments d'acords toquen l'acord (amb l'arrel i la 3a), no formes sus2 o 6/9 que sonen a un altre acord.
namespace
{
    void proves1941()
    {
        using namespace mibase;
        prova ("1.94.1 Acords: una forma A-E-B damunt de D passa a ser un D (arrel, 3a i 5a)", []
        {
            std::vector<int> nn { 57, 64, 71 };   // A3 E4 B4, el que tocaven les cordes
            const int arrel = 2, tercera = 4;     // D
            const int n0 = nn.front() - ((nn.front() - arrel) % 12 + 12) % 12;
            for (auto& x : nn) x = n0 + musics::alAcord (x - n0, tercera);
            musics::completaAcord (nn, arrel, tercera);
            bool d = false, fs = false, fora = false;
            for (int x : nn) { d = d || x % 12 == 2; fs = fs || x % 12 == 6; fora = fora || (x % 12 != 2 && x % 12 != 6 && x % 12 != 9); }
            comprova (d && fs && ! fora, "té D i F#, i res que no sigui de D");
            comprova (nn.size() == 3 && nn.front() >= 50 && nn.back() <= 72, "tres notes, al mateix registre");
        });
        prova ("1.94.1 Acords: amb la revisió, cap nota de color llarga damunt de l'acord", []
        {
            std::vector<std::pair<int, bool>> acords { { 2, false }, { 9, false }, { 4, false } };   // D, A, E (La major)
            std::vector<musics::NotaSona> nn;
            // el que es veia a la captura: cada acord, amb la forma de l'acord una 5a amunt
            for (int k = 0; k < 3; ++k)
                for (int iv : { 7, 14, 21 })
                    nn.push_back ({ (int64_t) k * musics::ticksCompas, 50 + acords[(size_t) k].first + iv, 80, musics::ticksCompas - 10, musics::Rol::Ritme, 3 });
            creador::revisaHarmonia (nn, acords, 9, false, creador::ToleranciaHarmonia {});
            bool totes = true;
            for (auto& x : nn)
            {
                const auto& a = acords[(size_t) (x.tick / musics::ticksCompas)];
                const int d = ((x.nota - a.first) % 12 + 12) % 12;
                totes = totes && (d == 0 || d == 4 || d == 7);
            }
            comprova (totes, "totes les notes són de l'acord del seu compàs");
        });
    }
}
