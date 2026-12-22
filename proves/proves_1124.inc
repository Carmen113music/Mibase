// 1.124: el mini editor de bateria: moure cops de temps, tres toms.
namespace
{
    void proves1124()
    {
        namespace lc = mibase::lector;
        namespace cn = mibase::cancons;
        prova ("Bateria a mà: moure de temps, esborrar, afegir i tres toms (1.124)", []
        {
            std::vector<lc::Graella> g (10, lc::Graella {});
            for (int k = 0; k < 10; ++k)
            {
                auto& x = g[(size_t) k];
                x[lc::Bombo][0] = (uint8_t) (100 + k);   // la força de cada compàs és diferent (humanitzat)
                x[lc::Caixa][5] = (uint8_t) (90 + k);   // la caixa, una setzena tard: va al 4
                x[lc::Toms][12] = 95; x[lc::Toms][14] = 96;
                if (k == 3) x[lc::Caixa][5] = 0;        // en aquest compàs no hi és
            }
            cn::Fitxa f;
            f.bateria = g;
            f.seccions = { { 'A', "Pont", 0, 8 }, { 'B', "Final", 8, 10 } };
            std::vector<lc::CanviBateria> canvis;
            canvis.push_back ({ lc::CanviBateria::Tipus::Mou, 0, { { lc::Caixa, 5, lc::Caixa, 4 } } });
            canvis.push_back ({ lc::CanviBateria::Tipus::Mou, 0, { { lc::Toms, 14, lc::Tom3, 14 } } });   // el segon tom és el de terra
            canvis.push_back ({ lc::CanviBateria::Tipus::Afegeix, 0, { { lc::Charles, 2, 70, 0 }, { lc::Charles, 6, 70, 0 } } });
            canvis.push_back ({ lc::CanviBateria::Tipus::Esborra, 0, { { lc::Toms, 12, 0, 0 } } });
            const int n = cn::corregeixBateria (f, f.seccions[0], canvis);
            comprova (n == 8, "els 8 compassos del pont: " + std::to_string (n));
            bool be = true;
            for (int k = 0; k < 8; ++k)
            {
                const auto& x = f.bateria[(size_t) k];
                be = be && x[lc::Caixa][5] == 0 && x[lc::Charles][2] == 70 && x[lc::Toms][12] == 0 && x[lc::Toms][14] == 0 && x[lc::Tom3][14] == 96;
                be = be && x[lc::Caixa][4] == (k == 3 ? 0 : 90 + k) && x[lc::Bombo][0] == 100 + k;
            }
            comprova (be, "la caixa, una setzena abans i amb la seva força; el tom de terra; el charles afegit; on no hi era, res");
            comprova (f.bateria[8][lc::Caixa][5] == 98 && f.bateria[9][lc::Toms][14] == 96, "el final no es toca");
            // el patró que es veu, amb els mateixos canvis
            auto vist = cn::patroBateria (f, f.seccions[0]);
            comprova (vist.compassos[0][lc::Tom3][14] > 0 && vist.compassos[0][lc::Caixa][4] > 0, "el patró de la part, corregit");
            // es desa amb els toms nous i es llegeix
            cn::Biblioteca b;
            f.fitxer = "t.mp3";
            b.cancons.push_back (f);
            const auto text = cn::desa (b);
            auto l = cn::llegeix (text);
            comprova (l.has_value() && l->cancons[0].bateria == f.bateria, "amb tres toms, es desa i es llegeix igual");
            // aplicat al patró (per a l'editor)
            lc::PatroBateria p;
            p.compassos = { g[0] };
            lc::aplicaCanvis (p, canvis);
            comprova (p.compassos[0][lc::Caixa][4] == 90 && p.compassos[0][lc::Tom3][14] == 96, "els canvis, al patró de l'editor");
            comprova (lc::notaGM[lc::Tom2] == 45 && lc::notaGM[lc::Tom3] == 43, "els toms 2 i 3 són el 45 i el 43 de General MIDI");
        });

        prova ("Guitarres: on no toquen, el bloc hi és però silenciat (1.124)", []
        {
            namespace gt = mibase::guitarra;
            const long long compas = 4 * mibase::ticksPerNegra;
            auto b = gt::blocDe (gt::patro ("folk"), 0, 2 * compas, 0.0, 1u, 90);
            std::vector<gt::Tram> acords { { 0, 2 * compas, "C" } };
            comprova (! gt::notesBloc (b, acords, 120.0).empty(), "el bloc sona");
            b.silenciat = true;
            comprova (gt::notesBloc (b, acords, 120.0).empty(), "silenciat, no sona");
            mibase::Clip c = mibase::midi::clipNou (0.0, 8.0);
            c.notes.push_back ({ 100, 200, 60, 90, 0 });
            gt::posaBloc (c, b);
            gt::escriuBloc (c, 0, acords, 120.0);
            comprova (c.notes.empty(), "i al clip no hi deixa notes");
            // es desa
            mibase::Projecte p;
            auto& t = mibase::edicio::afegeixPista (p, "Guitarra", "midi");
            t.clips.push_back (c);
            namespace fs = std::filesystem;
            const auto dir = fs::temp_directory_path() / "mibase_prova_1124";
            fs::remove_all (dir); fs::create_directories (dir);
            mibase::disc::desa (dir / "p.mibase", p, "2026-12-22T12:00:00", "2026-12-22 120000", false);
            const auto l = mibase::disc::llegeix (dir / "p.mibase");
            comprova (l.has_value() && l->pistes.back().clips[0].blocs[0].silenciat, "es desa silenciat");
            fs::remove_all (dir);
        });
    }
}
