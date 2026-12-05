// 1.69: els acords d'una part que es repeteixen en cicle es mostren una sola vegada.
namespace
{
    void proves169()
    {
        using namespace mibase;
        prova ("1.69 Cicle d'acords", []
        {
            comprova (cancons::cicleAcords ({ "Am", "F", "C", "G", "Am", "F", "C", "G", "Am", "F", "C", "G" }) == std::pair<size_t, int> { 4, 3 }, "4 acords, 3 vegades");
            comprova (cancons::cicleAcords ({ "E", "A", "E", "A", "E", "A", "E" }).first == 2, "2 acords");
            comprova (cancons::cicleAcords ({ "Am", "F", "C", "G", "Am", "F", "C", "E", "Am", "F", "C", "G", "Am", "F", "C", "G" }).first == 4, "amb un acord diferent, també");
            comprova (cancons::cicleAcords ({ "C", "G", "Am", "F", "D", "E" }).second == 1, "sense cicle: tots");
        });
    }
}
