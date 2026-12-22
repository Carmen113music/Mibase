// 1.121: patrons de baix.
#include "mibase/Baix.h"
namespace
{
    void proves1121()
    {
        namespace bx = mibase::baix;
        namespace gt = mibase::guitarra;
        namespace hm = mibase::harmonia;
        prova ("Baix: el text dels passos (1.121)", []
        {
            const std::string t = "R> . -5 _ 3~ 7! A a x 8 +2";
            const auto v = bx::llegeixPassos (t);
            comprova (v.size() == 11 && bx::textPassos (v) == t, "es llegeix i s'escriu igual: " + bx::textPassos (v));
            comprova (v[0].accent && v[2].octava == -1 && v[2].grau == bx::Grau::Quinta && v[4].fluix && v[5].curt && v[6].grau == bx::Grau::Apropament,
                      "accent, octava avall, fluix, curt, apropament");
            for (auto& p : bx::patrons())
                comprova (! p.passos.empty() && bx::llegeixPassos (bx::textPassos (p.passos)) == p.passos && gt::patro (p.id) != nullptr && gt::patro (p.id)->baix,
                          "el de sèrie «" + p.nom + "» es llegeix bé i surt a la llista");
            comprova (gt::patronsBaix().size() == bx::patrons().size(), "la llista de baixos");
        });

        prova ("Baix: les notes segueixen l'acord (1.121)", []
        {
            const auto* p = bx::patro ("bx06");   // R . 5 . 8 . 5 .
            comprova (p != nullptr, "hi és");
            if (p == nullptr) return;
            const long long compas = 4 * mibase::ticksPerNegra;
            auto tons = [] (const std::vector<mibase::Nota>& v) { std::vector<int> r; for (auto& n : v) r.push_back (n.to); return r; };
            const auto c = bx::toca (hm::llegeixAcord ("C"), {}, -1, *p, compas);
            comprova (tons (c) == std::vector<int> ({ 36, 43, 48, 43 }), "C: do, sol, do+8, sol (a l'octava greu del baix)");
            comprova (c.size() == 4 && c[0].ini == 0 && c[1].ini == 960 && c[0].dur > 800 && c[0].dur < 960, "a negres, deixant sonar");
            const auto am = bx::toca (hm::llegeixAcord ("Am"), {}, -1, *p, compas);
            comprova (tons (am) == std::vector<int> ({ 33, 40, 45, 40 }), "Am: la, mi...");
            const auto e = bx::toca (hm::llegeixAcord ("E"), {}, -1, *p, compas);
            comprova (! e.empty() && e[0].to == 28, "el mi és el més greu (mi 1)");
            const auto ce = bx::toca (hm::llegeixAcord ("C/E"), {}, -1, *p, compas);
            comprova (! ce.empty() && ce[0].to == 28, "C/E: l'arrel que sona és el mi");
            // tercera menor i major
            bx::Patro t; t.pasTicks = 960; t.passos = bx::llegeixPassos ("R 3 5 7");
            comprova (tons (bx::toca (hm::llegeixAcord ("Am7"), {}, -1, t, compas)) == std::vector<int> ({ 33, 36, 40, 43 }), "Am7: la do mi sol");
            comprova (tons (bx::toca (hm::llegeixAcord ("Cmaj7"), {}, -1, t, compas)) == std::vector<int> ({ 36, 40, 43, 47 }), "Cmaj7: do mi sol si");
            comprova (tons (bx::toca (hm::llegeixAcord ("G"), {}, -1, t, compas)) == std::vector<int> ({ 31, 35, 38, 41 }), "G sense setena: la menor (fa)");
        });

        prova ("Baix: l'apropament a l'acord que ve (1.121)", []
        {
            const auto* p = bx::patro ("bx22");   // Walking: R 3 5 A (negres)
            if (p == nullptr) { comprova (false, "hi és"); return; }
            const long long compas = 4 * mibase::ticksPerNegra;
            const auto v = bx::toca (hm::llegeixAcord ("C"), hm::llegeixAcord ("F"), compas, *p, compas);
            comprova (v.size() == 4 && v[3].to == 40, "C → F: l'última negra és el mi (un semitò sota el fa)");
            const auto w = bx::toca (hm::llegeixAcord ("C"), hm::llegeixAcord ("F"), 2 * compas, *p, 2 * compas);
            comprova (w.size() == 8 && w[3].to == 43 && w[7].to == 40, "si l'acord dura dos compassos, al primer fa la quinta i al segon s'apropa");
            const auto x = bx::toca (hm::llegeixAcord ("C"), {}, -1, *p, compas);
            comprova (x.size() == 4 && x[3].to == 43, "sense acord següent, la quinta");
        });

        prova ("Baix: articulacions, variacions per part i blocs (1.121)", []
        {
            const long long compas = 4 * mibase::ticksPerNegra;
            bx::Patro f; f.pasTicks = 240; f.passos = bx::llegeixPassos ("R> x R~ R!"); f.vel = 100;
            const auto v = bx::toca (hm::llegeixAcord ("D"), {}, -1, f, 960);
            comprova (v.size() == 4 && v[0].vel > v[2].vel && v[1].dur <= 60 && v[1].vel < 80 && v[3].dur < 100, "accent, nota morta, fluix i curt");
            bx::Patro s; s.pasTicks = 480; s.passos = bx::llegeixPassos ("R _ 5 .");
            const auto w = bx::toca (hm::llegeixAcord ("C"), {}, -1, s, 1920);
            comprova (w.size() == 2 && w[0].dur < 480 && w[1].dur > 800, "el silenci talla; el «.» deixa sonar");

            const auto* p = bx::patro ("bx04");   // corxeres
            if (p == nullptr) return;
            const auto e = bx::variacioPart (*p, mibase::PartCanco::Estrofa);
            comprova (bx::toca (hm::llegeixAcord ("C"), {}, -1, e, compas).size() == 4, "estrofa: només els temps");
            const auto pt = bx::variacioPart (*bx::patro ("bx01"), mibase::PartCanco::PreTornada);
            comprova (bx::toca (hm::llegeixAcord ("C"), {}, -1, pt, compas).size() == 8, "pre-tornada: corxeres que empenyen");
            const auto tn = bx::variacioPart (*bx::patro ("bx03"), mibase::PartCanco::Tornada);
            const auto tv = bx::toca (hm::llegeixAcord ("C"), {}, -1, tn, compas);
            comprova (tv.size() == 8 && tv[1].to == 48, "tornada: l'octava als contratemps");
            comprova (bx::patro ("bx03~tornada") != nullptr && gt::patro ("bx03~tornada") != nullptr && gt::patro ("bx03~tornada")->baix, "per id, també des de la llista");

            // bloc en un clip amb acords
            auto b = gt::blocDe (gt::patro ("bx22"), 0, 2 * compas, 0.0, 1u, 0);
            comprova (b.tipus == "baix" && b.passos == "R 3 5 A", "el bloc porta el patró");
            std::vector<gt::Tram> acords { { 0, compas, "C" }, { compas, 2 * compas, "G" } };
            const auto n = gt::notesBloc (b, acords, 120.0);
            std::vector<int> tons; for (auto& x : n) tons.push_back (x.to);
            comprova (tons == std::vector<int> ({ 36, 40, 43, 30, 31, 35, 38, 38 }), "C (do mi sol, i fa# cap al sol) i G (sol si re re)");
            b.octava = 1;
            comprova (! gt::notesBloc (b, acords, 120.0).empty() && gt::notesBloc (b, acords, 120.0)[0].to == 48, "una octava amunt");
        });

        prova ("Baix: els meus patrons i les seves variacions (1.121)", []
        {
            auto meu = bx::fesPropi ("El meu", 480, bx::llegeixPassos ("R . 5 . R . 7 ."));
            auto var = bx::fesPropi ("La C", 480, bx::llegeixPassos ("R 3 5 3 R 3 5 3"), "bx04");
            bx::posaPropis ({ meu, var });
            const auto torna = bx::llegeixPropis (bx::textPropis (bx::propis()));
            comprova (torna.size() == 2 && torna[1].de == "bx04" && torna[1].passos == var.passos, "es desen i es llegeixen");
            comprova (gt::patro ("baix:propi:El meu") != nullptr && gt::patro ("baix:propi:El meu")->baix, "patro() els troba");
            const auto lv = gt::variacionsPropies ("bx04");
            comprova (lv.size() == 1 && lv[0]->nom == "La C", "la variació pròpia surt amb el seu patró");
            const auto& llista = gt::patronsBaix();
            comprova (std::any_of (llista.begin(), llista.end(), [] (auto& p) { return p.id == "baix:propi:El meu"; })
                      && std::none_of (llista.begin(), llista.end(), [] (auto& p) { return p.id == "baix:propi:La C"; }), "a la llista, el meu i no la variació");
            comprova (gt::arrelDe ("baix:propi:La C") == "bx04", "la variació és de «Corxeres»");
            bx::posaPropis ({});
            comprova (gt::patro ("baix:propi:El meu") == nullptr, "i es treuen");
        });
    }
}
