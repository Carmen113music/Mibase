// 1.70: la tonalitat a partir dels acords (els que hi caben, on reposa la música, les cadències).
namespace
{
    void proves170()
    {
        using namespace mibase;
        using namespace mibase::lector;
        // un acord per compàs (2 mitjos); 0..11 majors, 12..23 menors
        auto ton = [] (std::vector<int> acords, int repeticions, std::vector<int> final = {})
        {
            Analisi a;
            std::vector<int> cami;
            for (int r = 0; r < repeticions; ++r) for (int q : acords) { cami.push_back (q); cami.push_back (q); }
            for (int q : final) { cami.push_back (q); cami.push_back (q); }
            a.energiaMig.assign (cami.size(), 1.0f);
            triaTonalitat (a, cami);
            return std::make_pair (nomTonalitat (a.to, a.menor), a.seguretatTon);
        };
        const int C = 0, D = 2, E = 4, F = 5, G = 7, A = 9, B = 11, m = 12;
        prova ("1.70 Tonalitat com un músic", [&]
        {
            comprova (ton ({ A + m, F, C, G }, 4, { C }).first == "C major", "vi-IV-I-V acabant a C: Do major (comença pel vi)");
            comprova (ton ({ A + m, F, C, G }, 4, { A + m }).first == "A menor", "la mateixa roda acabant a Am: La menor");
            comprova (ton ({ E, B, 1 + m, A }, 4, { E }).first == "E major", "E B C#m A: Mi major (amb C#m no pot ser La menor)");
            comprova (ton ({ E, D, A, E }, 4, { E }).first == "E major", "rock E D A (bVII): Mi major");
            comprova (ton ({ E, E, A, B }, 4).first == "E major", "frases que acaben al V (B): continua sent Mi major");
            comprova (ton ({ D + m, G, C, C }, 4).first == "C major", "ii-V-I: Do major");
            comprova (ton ({ A + m, D + m, E, A + m }, 4).first == "A menor", "i-iv-V-i: La menor");
            comprova (ton ({ E, B, 1 + m, A }, 4, { E }).second < 0.96f, "la seguretat mai és del 100 %");
        });

        prova ("1.70 Estils per ordre, l'arrel primer", []
        {
            std::vector<std::string> e { "Rock", "indie-rock", "Electrònica", "Indie", "Èpica", "Indie pop", "Grunge", "Indie-folk" };
            cancons::ordenaEstils (e);
            comprova (e == std::vector<std::string> { "Electrònica", "Èpica", "Grunge", "Indie", "Indie-folk", "Indie pop", "indie-rock", "Rock" }, "ordenats");
        });
    }
}
