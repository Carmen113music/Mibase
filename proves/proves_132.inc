// 1.32: l'Analitza del Mastering Studio jutja el to i l'amplada amb el que sona (el màster).
namespace
{
    void proves132()
    {
        using namespace mibase;
        using namespace mibase::diagnosi;
        prova ("1.32 Analitza: el que s'ha aplicat al màster compta", []
        {
            std::array<float, numBandes> fang {}, z {};
            fang[9] = fang[10] = 8.0f;
            auto mf = mescla100 (fang), mp = mescla100 (z);
            auto aFang = analitza (mf.L.data(), mf.R.data(), mf.L.size(), 48000);
            auto aPla = analitza (mp.L.data(), mp.R.data(), mp.L.size(), 48000);
            for (auto* a : { &aFang, &aPla }) { a->loud.integrated = -12.0f; a->loud.truePeakMax = -2.0f; }
            auto teFang = [] (const Informe& i) { for (auto& t : i.troballes) if (t.titol.find ("fang") != std::string::npos) return true; return false; };
            const auto sense = diagnostica (aFang, nullptr, {}, {});
            comprova (teFang (sense) && sense.compensatsMaster.empty(), "sense màster: el fang de la mescla surt");
            const auto corregit = diagnostica (aFang, &aPla, {}, {});
            comprova (! teFang (corregit), "el màster ja l'ha tret: no surt com a problema");
            comprova (corregit.compensatsMaster.size() == 1 && corregit.enginyer.rfind ("El màster ja ho compensa", 0) == 0, "i diu que el màster ja ho compensa");
            const auto alReves = diagnostica (aPla, &aFang, {}, {});
            comprova (teFang (alReves) && alReves.compensatsMaster.empty(), "si el màster l'afegeix, surt");
        });
    }
}
