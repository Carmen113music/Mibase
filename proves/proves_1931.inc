// 1.93.1: les veus d'acord dels músics de Jammer no surten de la tonalitat.
namespace
{
    void proves1931()
    {
        using namespace mibase;
        using namespace mibase::musics;
        prova ("1.93.1 Músics: una 6a major (forma 6/9) damunt d'un acord menor no surt de la tonalitat", []
        {
            Context c; c.to = 1; c.tonMenor = true;   // C# menor
            std::vector<int> nn;
            auto veu = [] (int nota) { musics::Nota n; n.nota = (uint8_t) nota; n.tipus = Tipus::VeuAcord; return n; };
            // patró escrit en C (arrel 0): 5a (G), 6a (A), 9a (D)
            bool totes = true;
            for (int nota : { 67, 69, 74 })
                for (auto ac : { AcordCompas { 1, true }, AcordCompas { 8, true } })   // C#m i G#m
                {
                    adapta (veu (nota), 0, Rol::Ritme, ac, c, nn);
                    const int r = ((nn[0] - 1) % 12 + 12) % 12;
                    static const int men[7] = { 0, 2, 3, 5, 7, 8, 10 };
                    totes = totes && std::find (std::begin (men), std::end (men), r) != std::end (men);
                }
            comprova (totes, "totes les notes són de C# menor (ni A# ni E#)");
            adapta (veu (69), 0, Rol::Ritme, { 1, true }, c, nn);
            comprova (nn[0] % 12 == 8, "la 6a de C#m (A#) passa a la 5a (G#)");
            adapta (veu (74), 0, Rol::Ritme, { 1, true }, c, nn);
            comprova (nn[0] % 12 == 4, "1.94.1: la 9a de C#m (D#) passa a la 3a, E (els acords, només notes de l'acord)");
            Context cm; cm.to = 1; cm.tonMenor = false;   // C# major: la 6a de C# (A#) sí que hi és
            adapta (veu (69), 0, Rol::Ritme, { 1, false }, cm, nn);
            comprova (nn[0] % 12 == 8, "1.94.1: a C# major, la 6a de C# també passa a la 5a");
        });
    }
}
