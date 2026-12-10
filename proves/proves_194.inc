// 1.94: la revisió harmònica del Creador (cap nota que no encaixi amb l'acord del compàs).
namespace
{
    void proves194()
    {
        using namespace mibase;
        using namespace mibase::creador;
        prova ("1.94 Harmonia: quines notes encaixen amb l'acord", []
        {
            ToleranciaHarmonia tol;   // pas = 60 (una corxera)
            // Do major, acord de Do
            comprova (encaixa (64, 0, 480, 0, false, 0, false, tol), "la 3a (E), llarga i al primer temps: sí");
            comprova (! encaixa (65, 0, 240, 0, false, 0, false, tol), "la 4a (F) llarga al primer temps: no");
            comprova (encaixa (62, 150, 60, 0, false, 0, false, tol), "un D de pas, curt i fora del primer temps: sí");
            comprova (! encaixa (65, 150, 60, 0, false, 0, false, tol), "un F de pas (frega amb la E): no");
            comprova (! encaixa (61, 150, 240, 0, false, 0, false, tol), "un C# llarg: no");
            comprova (encaixa (63, 90, 30, 0, false, 0, false, tol, 64), "un D# d'aproximació a la E (setzena, fora de temps): sí");
            comprova (! encaixa (63, 120, 30, 0, false, 0, false, tol, 64), "el mateix D# a temps: no");
            comprova (notaDeLacord (70, 0, false) == 72, "un Bb damunt de Do va a parar al C");
            comprova (notaDeLacord (65, 9, true) == 64, "un F damunt de Lam va a la E (a igual distància, la de sota)");
        });
        prova ("1.94 Harmonia: les notes que no encaixen es mouen i les que s'allarguen es tallen", []
        {
            std::vector<std::pair<int, bool>> acords { { 0, false }, { 4, true } };   // C, Em (Do major)
            std::vector<musics::NotaSona> nn;
            nn.push_back ({ 0, 70, 90, 240, musics::Rol::Ritme, 2 });            // Bb sobre C: fora de la tonalitat
            nn.push_back ({ 240, 72, 90, 480, musics::Rol::Ritme, 2 });          // C que s'allarga dins d'Em (frega amb la B)
            nn.push_back ({ 480, 65, 90, 240, musics::Rol::Ritme, 2 });          // F sobre Em al primer temps (frega amb la E)
            nn.push_back ({ 480, 67, 90, 240, musics::Rol::Ritme, 2 });          // G sobre Em: bé
            nn.push_back ({ 480, 36, 100, 30, musics::Rol::Bateria, 0 });        // bateria: no es toca
            ToleranciaHarmonia tol;
            const int t = revisaHarmonia (nn, acords, 0, false, tol);
            comprova (t == 3, "ha tocat el Bb, el C allargat i el F");
            bool bb = false, tallat = false, bat = false;
            for (auto& x : nn)
            {
                if (x.tick == 0) bb = x.nota == 72;   // la de C més propera
                if (x.tick == 240 && x.nota == 72) tallat = x.durada <= 240;
                if (x.rol == musics::Rol::Bateria) bat = x.nota == 36;
            }
            comprova (bb, "el Bb passa al C");
            comprova (tallat, "el C s'acaba abans d'entrar a Em");
            comprova (bat, "la bateria es queda igual");
            for (auto& x : nn)
                if (x.rol != musics::Rol::Bateria)
                {
                    const auto& a = acords[(size_t) (x.tick / musics::ticksCompas)];
                    comprova (encaixa (x.nota, x.tick, x.durada, a.first, a.second, 0, false, tol), "després, totes encaixen");
                }
        });
        prova ("1.94 Harmonia: el baix per setzenes", []
        {
            std::vector<std::pair<int, bool>> acords { { 0, false }, { 4, true } };   // C, Em (Do major)
            std::vector<lector::CompasBaix> bx (2);
            bx[0].nota[0] = 34; bx[0].atac[0] = 1;                      // Bb al primer temps: fora
            for (int s = 1; s < 4; ++s) bx[0].nota[(size_t) s] = 34;
            bx[0].nota[8] = 36; bx[0].atac[8] = 1;                      // C que s'allarga dins d'Em (frega amb la B)
            for (int s = 9; s < 16; ++s) bx[0].nota[(size_t) s] = 36;
            for (int s = 0; s < 4; ++s) bx[1].nota[(size_t) s] = 36;
            bx[1].nota[4] = 40; bx[1].atac[4] = 1;                      // E sobre Em: bé
            const int t = revisaHarmoniaBaix (bx, acords, 0, false);
            comprova (t == 2, "dos canvis (el Bb i el C allargat)");
            comprova (bx[0].nota[0] == 36 && bx[0].nota[3] == 36, "el Bb passa al C (i tota la nota)");
            comprova (bx[1].nota[0] == -1 && bx[1].nota[3] == -1, "el C deixa de sonar quan entra Em");
            comprova (bx[1].nota[4] == 40, "la E es queda");
        });
    }
}
