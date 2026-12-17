// 1.108: patrons de bateria ternaris (12/8, 6/8, 3/4) i la bateria i el baix del Lector en tresets.
namespace
{
    void proves1108()
    {
        namespace bt = mibase::bateria;
        using namespace mibase::lector;

        prova ("1.108 Patrons de bateria ternaris", []
        {
            int ternaris = 0;
            for (auto& p : bt::patronsBat()) if (p.caselles != 16) ++ternaris;
            comprova (ternaris == 20, "20 patrons ternaris: " + std::to_string (ternaris));
            const auto* p = bt::patroBat (151);
            comprova (p && p->caselles == 12 && p->temps == 4 && std::string (p->compas()) == "12/8" && p->perTemps() == 3, "el shuffle és de 12/8");
            bool llargs = true;
            for (int v = 0; v < bt::numVariacions; ++v) for (auto& t : bt::graella (*p, (bt::Variacio) v).p) llargs = llargs && t.size() == 48;
            comprova (llargs, "totes les variacions, de 48 caselles");
            const auto notes = bt::notesDePatro (*p, bt::Variacio::Original, bt::CapaTot, 4, 3840, {}, 0);
            bool aTresets = ! notes.empty();
            for (auto& n : notes) aTresets = aTresets && n.ini % 320 == 0;
            comprova (aTresets, "tots els cops cauen a tresets de corxera (cada 320 ticks)");
            int caixa2 = 0;
            for (auto& n : notes) if (n.ini == 960 && n.vel >= 100) ++caixa2;
            comprova (caixa2 >= 1, "la caixa del 2 sona i forta");
            const auto* sis = bt::patroBat (162);
            comprova (sis && sis->caselles == 6 && std::string (sis->compas()) == "6/8", "la balada és de 6/8");
            const auto n6 = bt::notesDePatro (*sis, bt::Variacio::Tornada, bt::CapaTot, 2, 1440, {}, 0);
            bool aCorxeres = ! n6.empty();
            for (auto& n : n6) aCorxeres = aCorxeres && n.ini % 240 == 0;
            comprova (aCorxeres, "6/8: a corxeres (240 ticks)");
        });

        prova ("1.108 El Lector: bateria i baix en tresets a les cançons ternàries", []
        {
            auto d = canco199 (4, 16, 0.5, 0, true, true);   // 12/8: tresets al charles
            posaMetrica (d);
            comprova (d.escoltat.ternari && d.escoltat.tempsPerCompas == 4, "és ternària de 4 temps: " + d.escoltat.nomCompas);
            // el baix: una nota a cada treset del primer temps de cada compàs
            for (int k = 0; k < 16; ++k)
            {
                const double t0 = d.escoltat.temps[(size_t) k * 4];
                for (int s = 0; s < 3; ++s) d.baixNotes.push_back ({ t0 + s * 0.5 / 3.0, t0 + (s + 1) * 0.5 / 3.0 - 0.01, 40 + s });
            }
            d.baixNota.assign (d.escoltat.perTemps.size() * 4, -1);
            d.baixAtac.assign (d.baixNota.size(), 0);
            d.baixValid.assign (d.baixNota.size(), 1);
            const auto r = reconstrueix (d, 0);
            comprova (r.analisi.ternari && r.bateria.size() >= 10 && r.baix.size() >= 10, "hi ha bateria i baix");
            if (r.bateria.size() < 10 || r.baix.size() < 10) return;
            const auto& g = r.bateria[4];
            comprova (g[Charles][0] > 0 && g[Charles][1] > 0 && g[Charles][2] > 0 && g[Charles][3] > 0, "el charles a tots els tresets (caselles 0, 1, 2, 3...)");
            bool res = true;
            for (int s = 12; s < 16; ++s) for (int c = 0; c < numCarrils; ++c) res = res && g[(size_t) c][(size_t) s] == 0;
            comprova (res, "de la casella 12 en endavant, res");
            comprova (g[Caixa][3] > 0 && g[Caixa][9] > 0 && g[Bombo][0] > 0, "caixa al 2 i al 4 (caselles 3 i 9), bombo a l'1");
            const auto& b = r.baix[4];
            comprova (b.atac[0] && b.atac[1] && b.atac[2] && b.nota[0] == 40 && b.nota[1] == 41 && b.nota[2] == 42 && ! b.atac[3], "el baix: tres notes als tres tresets");
            const auto text = patroBaix (r.baix, std::vector<int> (40, 4), 0, 16, 4, 3);
            comprova (std::count (text.begin(), text.end(), ' ') >= 11, "el text del baix té 12 fitxes per compàs: " + text);
            const auto pb = patroDeLaPart (r.bateria, 0, 16, 12);
            const auto tb = textPatro (pb);
            comprova (pb.caselles == 12 && tb.find ("xxxxxxxxxxxx") != std::string::npos, "el text de la bateria, de 12 caselles: " + tb);
        });

        prova ("1.108 La fitxa: caselles del ritme", []
        {
            namespace cn = mibase::cancons;
            cn::Fitxa f;
            comprova (cn::casellesRitme (f) == 16, "4/4: 16");
            f.tempsPerCompas = 3;
            comprova (cn::casellesRitme (f) == 12, "3/4: 12 setzenes");
            f.tempsPerCompas = 2; f.perTempsRitme = 3;
            comprova (cn::casellesRitme (f) == 6, "6/8: 6");
            cn::Biblioteca bib; f.fitxer = "x"; bib.cancons.push_back (f);
            const auto l = cn::llegeix (cn::desa (bib));
            comprova (l && l->cancons[0].perTempsRitme == 3, "es desa");
        });
    }
}
