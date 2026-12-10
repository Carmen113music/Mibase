// 1.86: el baix amb les línies apreses de les cançons; netejar el taulell.
namespace
{
    void proves186()
    {
        using namespace mibase;
        prova ("1.86 Creador: el baix toca les línies apreses, adaptades als acords", []
        {
            cancons::Biblioteca b;
            cancons::Fitxa f;
            f.fitxer = "a.wav"; f.analitzada = true; f.revisada = true; f.bpm = 120;
            f.seccions.push_back ({});
            // 8 compassos en La menor (arrel 9): arrel, tercera menor (+3) i quinta (+7) a les corxeres
            for (int m = 0; m < 8; ++m)
            {
                lector::CompasBaix cb;
                cb.nota[0] = 33; cb.atac[0] = 1;
                cb.nota[4] = 36; cb.atac[4] = 1;
                cb.nota[8] = 40; cb.atac[8] = 1;
                f.baix.push_back (cb);
                cancons::AcordDesat a; a.compas = m; a.durada = 1; a.arrel = 9; a.menor = true;
                f.acords.push_back (a);
            }
            b.cancons.push_back (f);
            auto p = creador::interpreta ("Una can\xC3\xA7\xC3\xB3", b);
            std::mt19937 at (1);
            auto r = creador::proposa (b, p, at);
            comprova (! r.baixosApresos.empty(), "ha recollit la línia apresa");
            if (r.baixosApresos.empty()) return;
            const auto& x = r.baixosApresos.front();
            comprova (x.nota[0] == 0 && x.nota[4] == 3 && x.nota[8] == 7 && x.menor, "en semitons sobre l'arrel: 0, 3, 7");
            r.fonts[creador::PaperBaix] = "-";
            r.musicsBanda[creador::PaperBaix] = "apres";
            comprova (creador::baixApres (r), "el baix toca les línies apreses");
            // en un acord major, la tercera passa a ser major
            r.to = 0; r.menor = false;
            r.parts[0].graus = { "I" };
            const auto l = creador::baixApresDePart (r, 0);
            comprova (! l.empty() && l[0].first[0] == 0 && l[0].first[4] == 4 && l[0].first[8] == 7, "sobre un acord major: 0, 4, 7");
        });

        prova ("1.86 Edició: netejar el taulell", []
        {
            Projecte p;
            edicio::afegeixPista (p, "Guitarra", "audio");
            edicio::afegeixPista (p, "Reverb", "fx");
            edicio::creaPart (p, "Intro", 0, 4, 0);
            p.marcadors[0] = 3.0;
            const int n = edicio::netejaTaulell (p);
            comprova (n == 1 && p.pistes.size() == 1 && esBus (p.pistes[0]), "fora la pista; el bus es queda");
            comprova (p.parts.empty() && p.marcadors[0] < 0, "fora les parts i els marcadors");
        });
    }
}
