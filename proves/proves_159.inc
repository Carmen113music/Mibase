// 1.59: l'alçada de cada pista es desa amb el projecte.
namespace
{
    void proves159()
    {
        using namespace mibase;
        prova ("1.59 L'alçada de cada pista es desa i es llegeix", []
        {
            Projecte p;
            p.nom = "Alcades";
            edicio::afegeixPista (p, "Veu", "audio");
            edicio::afegeixPista (p, "Guitarra", "audio");
            p.pistes[1].alcada = 2.5f;
            const auto dir = std::filesystem::temp_directory_path() / "mibase_proves_159";
            std::filesystem::remove_all (dir);
            std::filesystem::create_directories (dir);
            const auto f = dir / "Alcades.mibase";
            comprova (disc::desa (f, p, "2026-12-04T10:00:00", "2026-12-04 100000", false).correcte, "es desa");
            const auto l = disc::llegeix (f);
            comprova (l.has_value() && l->pistes.size() == 2, "es llegeix");
            if (! l) return;
            comprova (std::abs (l->pistes[0].alcada - 1.0f) < 1e-6f && std::abs (l->pistes[1].alcada - 2.5f) < 1e-4f, "la mínima i la més alta");
        });
    }
}
