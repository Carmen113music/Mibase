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
namespace
{
    void proves1125b()
    {
        prova ("Cada pista, el seu canal: «t41» i «t169» ja no comparteixen (1.125)", []
        {
            mibase::Projecte p;
            for (const char* id : { "t41", "t168", "t169", "t170", "t297" })
            {
                mibase::Pista t; t.id = id; t.nom = id; t.tipus = "midi";
                p.pistes.push_back (t);
            }
            mibase::assignaSlots (p);
            std::set<int> s;
            for (auto& t : p.pistes) s.insert (mibase::slotDePista (t));
            comprova (s.size() == p.pistes.size(), "cinc pistes, cinc canals diferents");
            const int abans = mibase::slotDePista (p.pistes[2]);
            // una pista nova que hi xocaria: la d'abans no canvia
            mibase::Pista n; n.id = "t425"; n.tipus = "midi";   // 425 % 128 = 41
            p.pistes.push_back (n);
            mibase::assignaSlots (p);
            std::set<int> s2;
            for (auto& t : p.pistes) s2.insert (mibase::slotDePista (t));
            comprova (s2.size() == p.pistes.size() && mibase::slotDePista (p.pistes[2]) == abans, "la nova en pren un de lliure; les altres no es mouen");
        });
    }
}
namespace
{
    void proves1127()
    {
        prova ("Patrons: el primer temps de cada acord no es perd; els apresos comencen a l'u (1.127)", []
        {
            namespace gt = mibase::guitarra;
            namespace lc = mibase::lector;
            const long long compas = 4 * mibase::ticksPerNegra;
            std::vector<gt::Tram> acords { { 0, compas, "G" }, { compas, 2 * compas, "D" }, { 2 * compas, 3 * compas, "C" }, { 3 * compas, 4 * compas, "G" } };
            bool be = true;
            for (const char* id : { "bx04", "pa01", "folk" })
                for (unsigned ll = 1; ll < 40; ++ll)
                {
                    auto b = gt::blocDe (gt::patro (id), 0, 4 * compas, 1.0, ll, 90);   // humanitzat al màxim
                    const auto n = gt::notesBloc (b, acords, 134.0);
                    for (int k = 0; k < 4; ++k)
                        be = be && std::any_of (n.begin(), n.end(), [&] (const mibase::Nota& x) { return std::llabs (x.ini - k * compas) <= 40; });
                }
            comprova (be, "baix, piano i guitarra humanitzats: cada acord sona des de l'u");
            lc::EstadistiquesAcomp e;
            e.compassos = e.ambSo = 8;
            for (int s : { 2, 6, 10, 14 }) e.atac[(size_t) s] = 8.0;   // tot a contratemps
            e.sostingut = 6.0; e.nivell = 4.0;
            const auto r = mibase::apres::rasgueig (e, "apres:p", "P");
            comprova (r.has_value() && r->passos[0].cop != gt::Cop::Res && r->passos[0].cop != gt::Cop::Silenci, "un après a contratemps comença igualment a l'u");
        });
    }
}
