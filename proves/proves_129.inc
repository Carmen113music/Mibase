// 1.29: els resultats del Mix Assistant es desen i tornen en obrir.
namespace
{
    void proves129()
    {
        using namespace mibase;
        prova ("1.29 Mix Assistant: els resultats es desen i tornen", []
        {
            const auto s = sorollAmb ([] (double f) { return rosa (f) * (f > 220 && f < 420 ? 5.0 : 1.0) * (f > 6000 ? 0.3 : 1.0); }, 71);
            const auto a = mx::analitzaPista (s.data(), s.data(), s.size(), 48000.0);
            mx::ResultatsDesats r;
            r.quan = "29/11 09:00";
            r.numAnalisi = 3;
            mx::ResultatsDesats::Fila f;
            f.id = "t1";
            f.ident = idDe (mx::Instrument::Veu);
            f.diag = mx::diagnosticaPista ("t1", "Veu «principal»", a, f.ident);
            f.analitzada = true;
            r.files.push_back (f);
            mx::Incidencia g;
            g.id = "conflicte:t1:t2:15"; g.pista = "t2"; g.pistes = { "t1", "t2" }; g.altres = { "Sidechain…" }; g.titol = "«Gtr» tapa la veu";
            g.proposta.tipus = mx::Proposta::Campana; g.proposta.freq = 2500.0f; g.proposta.guany = -3.0f; g.proposta.pendent = 3;
            r.globals.push_back (g);
            r.balanc.push_back ({ "t1", "Veu", -3.0, 1.0, 0.5, 0.0 });
            r.seguiment.push_back ({ mx::Evolucio::Millorat, "fang:t1", "t1", "Excés de mitjos baixos" });
            r.correccions.push_back ({ "fang:t1", { "t1", "i9", 2 }, true, 3, { 5 } });
            r.conversa = { { true, "Per què la veu no sobresurt?" }, { false, "He mirat «Veu»…" } };
            const auto dir = std::filesystem::temp_directory_path() / "mibase_proves_129";
            std::filesystem::remove_all (dir);
            std::filesystem::create_directories (dir);
            comprova (mx::desaResultats (dir / "C.mixassistant.json", r), "es desa");
            const auto l = mx::llegeixResultats (dir / "C.mixassistant.json");
            comprova (l.has_value() && l->quan == r.quan && l->numAnalisi == 3, "torna");
            comprova (l && l->files.size() == 1 && l->files[0].diag.incidencies.size() == f.diag.incidencies.size()
                      && l->files[0].diag.incidencies[0].id == f.diag.incidencies[0].id && l->files[0].ident.instrument == mx::Instrument::Veu
                      && l->files[0].diag.incidencies[0].proposta.freq == f.diag.incidencies[0].proposta.freq, "les incidències de cada pista, iguals");
            comprova (l && l->globals.size() == 1 && l->globals[0].pistes.size() == 2 && l->globals[0].altres.size() == 1
                      && l->globals[0].proposta.pendent == 3 && l->globals[0].titol == g.titol, "els conflictes (amb les alternatives)");
            comprova (l && l->balanc.size() == 1 && l->balanc[0].fader == 1.0 && l->seguiment.size() == 1 && l->seguiment[0].estat == mx::Evolucio::Millorat,
                      "el balanç i el seguiment");
            comprova (l && l->correccions.size() == 1 && l->correccions[0].lloc.banda == 2 && l->correccions[0].aplicada && l->correccions[0].extres.size() == 1,
                      "les correccions (on són i si estan aplicades)");
            comprova (l && l->conversa.size() == 2 && l->conversa[0].first && l->conversa[1].second == "He mirat «Veu»…", "la conversa");
            comprova (! mx::llegeixResultats (dir / "no-hi-es.json").has_value(), "sense fitxer, res");
        });
    }
}
