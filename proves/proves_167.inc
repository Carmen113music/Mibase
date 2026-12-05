// 1.67: l'u es pot moure només a partir d'una part (el compàs d'abans s'allarga o s'escurça).
namespace
{
    void proves167()
    {
        using namespace mibase;
        using namespace mibase::lector;
        prova ("1.67 Moure l'u a partir d'una part", []
        {
            const auto c = canco133::fes (11025.0, 120.0, { { "Estrofa", { { 9, true }, { 5, false }, { 0, false }, { 7, false } }, 8, 0.8f, true },
                                                            { "Tornada", { { 5, false }, { 7, false }, { 0, false }, { 0, false } }, 8, 1.0f, true } });
            const auto a = analitza (c.so.data(), c.so.size(), 11025.0);
            if (a.escoltat == nullptr) { comprova (false, "sense dades"); return; }
            DadesCanco d;
            d.escoltat = *a.escoltat;
            d.acomp.assign (d.escoltat.perTemps.size(), {});
            d.acompValid.assign (d.acomp.size(), 1);
            std::vector<CompasBaix> bx ((size_t) a.numCompassos());
            for (auto& cb : bx) { cb.nota[0] = 40; cb.atac[0] = 1; }
            compassosASetzenes (bx, temps1 (a), d.escoltat.perTemps.size(), d.baixNota, d.baixAtac);
            d.baixValid.assign (d.baixNota.size(), 1);
            const auto r0 = reconstrueix (d, 0);
            comprova (iguals166 (reconstrueix (d, 0, {}).analisi, r0.analisi), "sense ajustos, com sempre");
            const int u0 = temps1 (a);
            const auto& T = d.escoltat.temps;
            const int iT = u0 + 4 * 8;   // l'u del compàs 9 (on comença la segona part)
            if (iT + 2 >= (int) T.size()) { comprova (false, "cançó massa curta"); return; }
            for (int dlt : { 1, -1, 2 })
            {
                const auto r = reconstrueix (d, 0, { { T[(size_t) iT], dlt } });
                const auto& b = r.analisi;
                comprova (b.correcte, "s'analitza");
                const double nou = T[(size_t) (iT + dlt)];
                bool hiEs = false, abansIgual = true;
                const auto ini = cancons::iniciCompassos (b);
                for (double t : ini) if (std::abs (t - nou) < 1e-6) hiEs = true;
                for (int k = 0; k < 7; ++k)   // els compassos d'abans de la part, com estaven
                    if (k >= (int) ini.size() || std::abs (ini[(size_t) k] - T[(size_t) (u0 + 4 * k)]) > 1e-6) abansIgual = false;
                comprova (hiEs, "l'u nou (" + std::to_string (dlt) + "), on toca");
                comprova (abansIgual, "els compassos d'abans no canvien (" + std::to_string (dlt) + ")");
                comprova (r.baix.size() == (size_t) b.numCompassos(), "el baix, compàs a compàs");
            }
        });
    }
}
