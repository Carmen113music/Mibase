// 1.64: els acords amb sostinguts, i l'afinació de la cançó (no sempre és La 440).
namespace
{
    void proves164()
    {
        using namespace mibase;
        using namespace mibase::lector;
        prova ("1.64 Sempre sostinguts", []
        {
            comprova (nomAcord (10, false, 5, false) == "A#" && nomAcord (3, true, 3, true) == "D#m", "A# a Fa major, D#m a Re# menor");
            comprova (nomTonalitat (8, false) == "G# major", "la tonalitat també");
        });

        prova ("1.64 Una cançó afinada 45 cèntims amunt", []
        {
            const auto c = canco133::fes (11025.0, 120.0, { { "Estrofa", { { 0, false }, { 5, false }, { 7, false }, { 0, false } }, 8, 0.8f, true },
                                                            { "Tornada", { { 5, false }, { 7, false }, { 0, false }, { 0, false } }, 8, 1.0f, true } });
            const auto a = analitza (c.so.data(), c.so.size(), 11025.0);
            comprova (a.correcte && std::abs (a.afinacio) < 0.08, "a La 440: afinació 0");
            // el mateix so, dient que va més de pressa: tot sona 45 cèntims més agut
            const double fsAlt = 11025.0 * std::pow (2.0, 0.45 / 12.0);
            const auto b = analitza (c.so.data(), c.so.size(), fsAlt);
            comprova (b.correcte && std::abs (b.afinacio - 0.45) < 0.08, "troba els 45 cèntims");
            comprova (b.to == 0 && ! b.menor, "i la tonalitat continua sent Do major");
            int bons = 0, total = 0;
            for (auto& x : b.acords) { ++total; if ((x.arrel == 0 || x.arrel == 5 || x.arrel == 7) && ! x.menor) ++bons; }
            comprova (total > 0 && bons * 10 >= total * 9, "els acords, C F G");
        });
    }
}
