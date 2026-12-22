// 1.125: les notes que segueixen els acords: reordenar-les no és un retoc, i un retoc no fa perdre un canvi d'acord.
namespace
{
    void proves1125()
    {
        prova ("Segueix els acords: reordenar no és retocar; retoc i canvi d'acord alhora (1.125)", []
        {
            namespace sg = mibase::segueix;
            namespace ed = mibase::edicio;
            mibase::Projecte p;
            p.tempo = 120.0;
            ed::posaAcord (p, ed::segonsDeCompas (p, 1.0), ed::segonsDeCompas (p, 3.0), "D");   // un D de dos compassos
            auto& t = ed::afegeixPista (p, "Baix", "midi");
            t.segueixAcords = true;
            const auto id = t.id;
            auto c = mibase::midi::clipNou (ed::segonsDeCompas (p, 1.0), ed::segonsDeCompas (p, 3.0));
            const long long compas = 4 * mibase::ticksPerNegra;
            for (int k = 0; k < 8; ++k) c.notes.push_back ({ k * compas / 4, compas / 4 - 20, k % 2 ? 45 : 38, 90, 0 });
            t.clips.push_back (c);
            auto clip = [&]() -> mibase::Clip& { for (auto& x : p.pistes) if (x.id == id) return x.clips[0]; return p.pistes[0].clips[0]; };
            sg::actualitza (p);
            // algú les reordena: no és un retoc
            std::reverse (clip().notes.begin(), clip().notes.end());
            // ara el segon compàs és un C (com en Roger: retalla el D i posa un C)
            ed::posaAcord (p, ed::segonsDeCompas (p, 2.0), ed::segonsDeCompas (p, 3.0), "C");
            comprova (sg::actualitza (p), "les notes es mouen");
            int re = 0, d = 0;
            for (auto& n : clip().notes) { if (n.ini >= compas && n.to % 12 == 0) ++re; if (n.ini >= compas && n.to % 12 == 2) ++d; }
            comprova (re == 2 && d == 0, "al segon compàs, el baix toca do (i cap re)");
            // un retoc a mà i, alhora (abans d'actualitzar), un altre canvi d'acord
            for (auto& n : clip().notes) if (n.ini == 0) n.vel = 70;
            ed::posaAcord (p, ed::segonsDeCompas (p, 2.0), ed::segonsDeCompas (p, 3.0), "G");
            sg::actualitza (p);
            int sol = 0;
            bool retoc = false;
            for (auto& n : clip().notes) { if (n.ini >= compas && n.to % 12 == 7) ++sol; if (n.ini == 0) retoc = n.vel == 70; }
            comprova (sol == 2 && retoc, "el retoc es queda i el canvi d'acord també es fa");
        });
    }
}
