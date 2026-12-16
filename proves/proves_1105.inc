// 1.105: la fitxa recorda d'on s'han tret els cops de la bateria (per comparar la cançó sencera amb la bateria separada).
namespace
{
    void proves1105()
    {
        prova ("1.105 La fitxa recorda si la bateria és de la bateria separada", []
        {
            namespace cn = mibase::cancons;
            cn::Biblioteca b;
            cn::Fitxa f; f.fitxer = "C:/m/a.mp3"; f.bateriaDeSeparada = true;
            cn::Fitxa g; g.fitxer = "C:/m/b.mp3";
            b.cancons = { f, g };
            const auto l = cn::llegeix (cn::desa (b));
            comprova (l && l->cancons.size() == 2 && l->cancons[0].bateriaDeSeparada && ! l->cancons[1].bateriaDeSeparada, "es desa i es llegeix");
        });
    }
}
