// 1.88: la bandereta de l'u deixa l'u exactament on es posa (encara que no hi hagi cap temps detectat just allà).
namespace
{
    void proves188()
    {
        using namespace mibase;
        prova ("1.88 Estructura: la bandereta posa l'u exactament al seu lloc", []
        {
            lector::DadesCanco d;
            d.escoltat.bpm = 120.0;
            for (int k = 0; k <= 64; ++k) d.escoltat.temps.push_back (1.0 + 0.5 * k);
            d.escoltat.perTemps.assign (64, {});
            d.escoltat.fase = 0;
            int des = 0;
            std::vector<lector::AjustU> aj;
            // els temps detectats van 0,12 s avançats: en Roger posa la bandereta a 11,62 s
            estructura::deBanderetes (d, { 11.62 }, des, aj);
            const auto c = estructura::compassosDe (d, des, aj);
            bool exacte = false;
            for (double x : c) exacte = exacte || std::abs (x - 11.62) < 1e-6;
            comprova (exacte, "un u just a la bandereta");
            comprova (c.size() > 3 && std::abs ((c[2] - c[1]) - 2.0) < 1e-6, "els compassos es mouen tots igual (no s'estiren)");
            // dues banderetes, l'una 0,12 s tard i l'altra 0,20 s tard: totes dues exactes, i entre elles s'estira
            estructura::deBanderetes (d, { 11.62, 27.70 }, des, aj);
            const auto c2 = estructura::compassosDe (d, des, aj);
            bool a = false, b = false;
            for (double x : c2) { a = a || std::abs (x - 11.62) < 1e-6; b = b || std::abs (x - 27.70) < 1e-6; }
            comprova (a && b, "dues banderetes, totes dues exactes");
            bool creix = true;
            for (size_t k = 1; k < c2.size(); ++k) creix = creix && c2[k] > c2[k - 1];
            comprova (creix, "els compassos continuen en ordre");
        });
    }
}
namespace
{
    void proves189()
    {
        using namespace mibase;
        prova ("1.89 Estructura: tempo fix amb decimals", []
        {
            lector::DadesCanco d;
            d.escoltat.bpm = 120.0;
            // els temps detectats van una mica irregulars (± 0,03 s)
            for (int k = 0; k <= 64; ++k) d.escoltat.temps.push_back (1.0 + 0.5 * k + ((k % 3) - 1) * 0.03);
            d.escoltat.perTemps.assign (64, {});
            std::vector<lector::AjustU> aj;
            estructura::ambTempoFix (d, 0, aj, 119.75, 1.0);
            const auto c = estructura::compassosDe (d, 0, aj);
            bool iguals = c.size() > 10;
            for (size_t k = 1; k < c.size(); ++k) iguals = iguals && std::abs ((c[k] - c[k - 1]) - 240.0 / 119.75) < 1e-6;
            comprova (iguals && std::abs (c[0] - 1.0) < 1e-6, "tots els compassos iguals a 119,75 bpm, a partir de l'u");
            comprova (std::abs (estructura::bpmDeCompassos (c) - 119.75) < 1e-6, "el tempo mitjà");
            // dues banderetes a 30 compassos de distància, una mica més lentes que 120
            const double b = estructura::bpmDeBanderetes ({ 2.0, 2.0 + 30 * 240.0 / 119.6 }, 120.0);
            comprova (std::abs (b - 119.6) < 1e-6, "el tempo exacte entre dues banderetes");
        });
    }
}
