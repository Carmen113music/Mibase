// 1.131: la còpia de cada dia · 1.132: exportar es pot aturar
namespace
{
    void proves1131()
    {
        prova ("Còpia de cada dia: la primera vegada que s'obre, i tornar enrere sense perdre res (1.131)", []
        {
            namespace d = mibase::disc;
            namespace fs = std::filesystem;
            const auto mare = fs::temp_directory_path() / "mibase_1131";
            std::error_code ec;
            fs::remove_all (mare, ec);
            fs::create_directories (mare, ec);
            Projecte p;
            p.nom = "Cançó";
            const auto f = d::creaProjecte (mare, p, "2026-12-21T10:00:00", "21/12/2026 10:00").fitxer;
            auto posa = [&] (double bpm) { auto q = *d::llegeix (f); q.tempo = bpm; return d::desa (f, q, "x", "2026-12-22 100000", false).correcte; };
            auto ara = [&] { return d::llegeix (f)->tempo; };
            comprova (posa (100.0) && d::copiaDelDia (f, 22, 12, 2026), "el dia 22, en obrir: es fa");
            comprova (posa (140.0) && ! d::copiaDelDia (f, 22, 12, 2026), "tornar a obrir el mateix dia: no es torna a fer");
            comprova (d::copiaDelDia (f, 23, 12, 2026) && d::copiaDelDia (f, 1, 1, 2027), "els dies següents");
            // una versió amb el nom semblant no es barreja
            const auto v2 = d::novaVersio (f, *d::llegeix (f), "Cançó 2", "x", "x").fitxer;
            comprova (d::copiaDelDia (v2, 22, 12, 2026) && d::copiesDiaries (v2).size() == 1, "una altra versió, les seves");
            auto c = d::copiesDiaries (f);
            comprova (c.size() == 3 && c[0].any == 2027 && c[1].dia == 23 && c[2].dia == 22 && c[2].hora < 0, "ordenades per data, també en canviar d'any");
            comprova (std::abs (d::llegeix (c[2].fitxer)->tempo - 100.0) < 1e-9, "la del 22 és com estava en obrir-lo");

            const auto r = d::tornaACopia (f, c[2].fitxer, 23, 12, 2026, 9, 59);
            comprova (r.correcte && std::abs (ara() - 100.0) < 1e-9, "torna al dia 22");
            c = d::copiesDiaries (f);
            comprova (c.size() == 4 && c[1].dia == 23 && c[1].hora == 9 && c[1].minut == 59 && std::abs (d::llegeix (c[1].fitxer)->tempo - 140.0) < 1e-9,
                      "el que hi havia s'ha guardat amb l'hora");
            comprova (d::tornaACopia (f, c[1].fitxer, 23, 12, 2026, 9, 59).correcte && std::abs (ara() - 140.0) < 1e-9 && d::copiesDiaries (f)[1].hora == 10,
                      "i s'hi pot tornar, també el mateix minut");
            const auto dolenta = mare / "dolenta.mibase";
            { std::ofstream m (dolenta); m << "trencat"; }
            const double b = ara();
            const auto n = d::copiesDiaries (f).size();
            comprova (! d::tornaACopia (f, dolenta, 23, 12, 2026, 12, 0).correcte && std::abs (ara() - b) < 1e-9 && d::copiesDiaries (f).size() == n, "una còpia dolenta no toca res");

            for (int m = 1; m <= 2; ++m) for (int x = 1; x <= 28; ++x) d::copiaDelDia (f, x, m, 2028);
            c = d::copiesDiaries (f);
            comprova ((int) c.size() == d::maxDiaries && c[0].dia == 28 && c[0].mes == 2 && c.back().mes == 1, "se'n guarden 30: marxen les més velles");
            comprova (d::copiesDiaries (v2).size() == 1, "les de l'altra versió no es toquen");
            for (int k = 0; k < 15; ++k) d::desa (f, *d::llegeix (f), "x", "2028-03-01 1000" + std::to_string (10 + k), true);
            comprova ((int) d::copiesDiaries (f).size() == d::maxDiaries, "les còpies normals (10 últimes) no es mengen les de cada dia");
            fs::remove_all (mare, ec);
        });
    }

    void proves1132()
    {
        prova ("Exportar i treure acords: es poden aturar (1.132)", []
        {
            namespace fs = std::filesystem;
            const double sr = 48000.0;
            Projecte p;
            p.clic = false;
            mibase::edicio::afegeixPista (p, "Veu", "audio");
            mibase::edicio::afegeixGravacio (p, 0, "Àudios/a.wav", "a", 6.0, 0.0, 0.0, 0.0);
            auto au = std::make_shared<AudioPresa>();
            au->fs = sr; au->canals = 1; au->longitud = (long long) (6 * sr);
            au->dades[0].resize ((size_t) au->longitud);
            for (size_t i = 0; i < au->dades[0].size(); ++i)
                for (double f : { 261.63, 329.63, 392.0 }) au->dades[0][i] += (float) (0.1 * std::sin (2 * 3.14159265 * f * (double) i / sr));
            auto pla = construeixPla (p, MapaAudios { { p.pistes[0].clips[0].presa, au } });
            const auto f = fs::temp_directory_path() / "mibase_1132.wav";
            std::error_code ec;
            { std::ofstream m (f, std::ios::binary); m << "el d'abans"; }
            std::string error;
            int cops = 0;
            comprova (! exportaPla (*pla, sr, 0.0, 6.0, 24, 1.0, f, error, [&] (double) { return ++cops < 5; }) && cops == 5 && error == "Aturat.", "s'atura");
            comprova (fs::file_size (f, ec) == 10, "i no toca el fitxer que ja hi havia");
            double fi = 0.0;
            comprova (exportaPla (*pla, sr, 0.0, 6.0, 24, 1.0, f, error, [&] (double x) { fi = x; return true; }) && fi > 0.97 && fi <= 1.0, "sencer, arriba al final");
            cops = 0;
            comprova (! exportaMescla (*pla, sr, 0.0, 6.0, f, error, [&] (double) { return ++cops < 3; }) && cops == 3, "Print i Consolida, també");
            fs::remove (f, ec);
            const auto& c = p.pistes[0].clips[0];
            const auto a1 = mibase::acordsAudio::detecta (p, c, *au);
            double darrer = -1.0;
            bool puja = true;
            const auto a2 = mibase::acordsAudio::detecta (p, c, *au, [&] (double x) { puja = puja && x >= darrer && x <= 1.0; darrer = x; return true; });
            comprova (! a1.empty() && a1.size() == a2.size() && a1[0].nom == a2[0].nom && puja, "acords: els mateixos, dient per on va");
            comprova (mibase::acordsAudio::detecta (p, c, *au, [] (double) { return false; }).empty(), "acords: aturat");
        });
    }
}
