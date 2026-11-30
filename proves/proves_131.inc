// 1.31: Electrònica i EDM al Mix Assistant, al rack de màster i al rack de veu.
namespace
{
    void proves131()
    {
        using namespace mibase;
        namespace co = mibase::mix::coach;

        prova ("1.31 Mix Assistant: Electrònica i EDM", []
        {
            comprova (mx::numEstils == 8 && mx::estilDeClau ("edm") == mx::Estil::EDM && mx::estilDeClau ("electronica") == mx::Estil::Electronica, "claus");
            comprova (std::string (mx::nomEstil (mx::Estil::Electronica)) == "Electrònica", "nom en català");
            comprova (mx::estilDeClau ("rock-cru") == mx::Estil::RockCru && mx::estilDeClau ("acustic") == mx::Estil::Acustic, "els d'abans no canvien");
            const auto& E = mx::parametresEstil (mx::Estil::EDM);
            const auto& L = mx::parametresEstil (mx::Estil::Electronica);
            comprova (E.to[0] > L.to[0] && L.to[0] > 0.0f && E.rangMesclaMax < L.rangMesclaMax && ! std::isnan (E.ampladaMin), "EDM: més sub, més compacta i ample");
            auto s = sorollAmb (rosa, 311);
            for (size_t k = 0; k < s.size(); ++k) if ((k / 48000) % 2 == 1) s[k] *= 0.4f;   // 8 dB de diferència
            const auto a = mx::analitzaPista (s.data(), s.data(), s.size(), 48000.0);
            comprova (! ambId (mx::diagnosticaMescla (a, {}, {}, mx::Estil::Indie), "mescla:compacta")
                      && ambId (mx::diagnosticaMescla (a, {}, {}, mx::Estil::EDM), "mescla:compacta"), "EDM la vol més compacta que Indie");
        });

        prova ("1.31 Coach: «més electrònica», «més EDM»", []
        {
            co::Context c;
            c.analitzat = true;
            co::Conversa conv;
            comprova (co::respon ("fes-la més electrònica", c, conv).accio == "estil:electronica", "més electrònica");
            comprova (co::respon ("la vull EDM", c, conv).accio == "estil:edm", "EDM");
            comprova (co::respon ("que soni més de festival", c, conv).accio == "estil:edm", "festival = EDM");
            comprova (co::respon ("posa l'estil Electrònica", c, conv).accio == "estil:electronica", "posa l'estil");
            comprova (co::respon ("la guitarra elèctrica tapa la veu", c, conv).accio.rfind ("estil:", 0) != 0, "«elèctrica» no és «electrònica»");
            const auto d = co::respon ("vull que soni com Avicii", c, conv);
            comprova (d.accio.empty() && d.text.find ("EDM") != std::string::npos, "Avicii: proposa EDM sense canviar-lo sol");
            const auto j = co::respon ("vull que soni com Justice", c, conv);
            comprova (j.text.find ("Estadi") != std::string::npos, "Justice continua sent Estadi");
        });

        prova ("1.31 Màster: suggerència i presets d'Electrònica i EDM", []
        {
            const auto& e = rack::estilsSuggeriment();
            comprova (e.size() == 15 && e[13] == "Electrònica" && e[14] == "EDM" && e[7] == "Indie Rock", "al final de la llista (els d'abans no es mouen)");
            auto m = sorollAmb (rosa, 312);
            auto a = diagnosi::analitza (m.data(), m.data(), m.size(), 48000);
            a.loud.integrated = -18.0f; a.loud.truePeakMax = -4.0f;
            for (int est : { 13, 14 })
            {
                const auto s = rack::suggereixMaster (a, est, {}, 0);
                rack::Rack r (rack::Tipus::Master);
                r.posaEstat (s.estat);
                bool le = false, clip = false;
                for (int i = 0; i < r.numModuls(); ++i) { le = le || r.modul (i)->clau == "lowend"; clip = clip || r.modul (i)->clau == "clipper"; }
                comprova (le, e[(size_t) est] + ": greus mono i sub sòlid");
                if (est == 14) comprova (clip && r.objectiu() == 6, "EDM: clipper i perfil Electrònica / Dance");
                else comprova (! clip && r.objectiu() == 4, "Electrònica: sense clipper i perfil Indie Rock / Pop");
                comprova (s.resum.find (e[(size_t) est]) != std::string::npos, "el resum diu l'estil");
            }
            int n = 0;
            for (const auto& p : rack::presetsFabrica (rack::Tipus::Master))
                if (p.nom == "Electrònica" || p.nom == "EDM")
                {
                    ++n;
                    rack::Rack r (rack::Tipus::Master);
                    r.posaEstat (p.estat);
                    r.prepara (48000.0, 256);
                    auto L = sorollAmb (rosa, 313), R = L;
                    L.resize (48000); R.resize (48000);
                    r.processa (L.data(), R.data(), 48000);
                    bool fin = true; float pk = 0; for (float x : L) { fin = fin && std::isfinite (x); pk = std::max (pk, std::abs (x)); }
                    comprova (fin && pk < 1.0f, p.nom + ": sona i no passa del sostre");
                }
            comprova (n == 2, "dos presets nous a Gèneres");
        });

        prova ("1.31 Rack de veu: categories Electrònica i EDM", []
        {
            const auto& cats = rack::categories();
            comprova (std::find (cats.begin(), cats.end(), "Electrònica") != cats.end() && std::find (cats.begin(), cats.end(), "EDM") != cats.end(), "hi són");
            int ne = 0, nd = 0;
            for (const auto& p : rack::presetsFabrica()) { ne += p.categoria == "Electrònica"; nd += p.categoria == "EDM"; }
            comprova (ne >= 5 && nd >= 5, "amb presets (" + std::to_string (ne) + " i " + std::to_string (nd) + ")");
        });
    }
}
