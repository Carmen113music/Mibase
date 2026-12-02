// 1.30: Mix Assistant (fase 5): estils de mescla i «Aplica-ho tot» al coach.
namespace
{
    void proves130()
    {
        using namespace mibase;
        namespace co = mibase::mix::coach;

        prova ("1.30 Estils: noms, claus i Indie = el criteri de sempre", []
        {
            bool ok = true;
            for (int k = 0; k < mx::numEstils; ++k) ok = ok && mx::estilDeClau (mx::clauEstil ((mx::Estil) k)) == (mx::Estil) k;
            comprova (ok, "cada clau torna el seu estil");
            comprova (mx::estilDeClau ("") == mx::Estil::Indie && mx::estilDeClau ("xyz") == mx::Estil::Indie, "buit o desconegut: Indie");
            comprova (std::string (mx::nomEstil (mx::Estil::RockCru)) == "Rock cru", "noms en català");
            const auto& I = mx::parametresEstil (mx::Estil::Indie);
            bool zeros = true;
            for (float t : I.to) zeros = zeros && t == 0.0f;
            comprova (zeros && I.veuMin == -4.0f && I.veuMax == 5.0f && I.guitarresSobreVeu == 5.0f && I.rangMult == 1.0f && std::isnan (I.rangMesclaMax),
                      "Indie no canvia res");
        });

        prova ("1.30 Estils: el balanç segueix l'estil", []
        {
            const auto fnVeu = [] (double f) { return rosa (f) * (f > 1000 && f < 5000 ? 2.0 : 1.0) * (f < 150 ? 0.1 : 1.0); };
            static const auto veu = sorollAmb (fnVeu, 301);
            static const auto gtr = sorollAmb ([] (double f) { return rosa (f) * (f > 6000 ? 0.3 : 1.0); }, 302);
            const auto aG = mx::analitzaPista (gtr.data(), gtr.data(), gtr.size(), 48000.0);
            bool mainstreamMesExigent = false, rockMesDins = false, sempreIgual = true;
            for (double f = -10.0; f <= 10.0; f += 1.0)   // la veu ja renderitzada amb el fader (l'anàlisi és post-fader)
            {
                const auto v2 = escala (veu, (float) std::pow (10.0, f / 20.0));
                const auto aV = mx::analitzaPista (v2.data(), v2.data(), v2.size(), 48000.0);
                std::vector<mx::PistaMescla> ps { pistaMescla ("t1", "Veu", mx::Instrument::Veu, aV), pistaMescla ("t2", "Gtr", mx::Instrument::GuitarraElectrica, aG) };
                std::vector<mx::CanviBalanc> pr;
                const auto bI = mx::balanc (ps, pr);
                const auto bD = mx::balanc (ps, pr, mx::Estil::Indie);
                sempreIgual = sempreIgual && bI.size() == bD.size();
                const auto bM = mx::balanc (ps, pr, mx::Estil::Mainstream);
                const auto bR = mx::balanc (ps, pr, mx::Estil::Rock);
                if (! ambId (bI, "balanc:t1:veu-enrere") && ambId (bM, "balanc:t1:veu-enrere")) mainstreamMesExigent = true;
                if (! ambId (bI, "balanc:t1:veu-davant") && ambId (bR, "balanc:t1:veu-davant")) rockMesDins = true;
            }
            comprova (sempreIgual, "sense estil = Indie");
            comprova (mainstreamMesExigent, "Mainstream vol la veu més davant");
            comprova (rockMesDins, "Rock vol la veu més dins de la banda");
        });

        prova ("1.30 Estils: la mescla sencera", []
        {
            auto s = sorollAmb (rosa, 303);
            for (size_t k = 0; k < s.size(); ++k) if ((k / 48000) % 2 == 1) s[k] *= 0.12f;   // un segon fort, un de fluix
            const auto a = mx::analitzaPista (s.data(), s.data(), s.size(), 48000.0);
            comprova (a.rangDinamicDb > 10.0f, "la prova és dinàmica");
            const auto dI = mx::diagnosticaMescla (a, {}, {});
            const auto dM = mx::diagnosticaMescla (a, {}, {}, mx::Estil::Mainstream);
            const auto dC = mx::diagnosticaMescla (a, {}, {}, mx::Estil::RockCru);
            comprova (! ambId (dI, "mescla:compacta") && ambId (dM, "mescla:compacta") && ! ambId (dC, "mescla:compacta"),
                      "Mainstream la vol compacta; Indie i Rock cru, no");
            // to: amb Rock cru (menys brillantor) no hi ha més queixes d'aguts que amb Mainstream
            auto nAguts = [] (const std::vector<mx::Incidencia>& v)
            { int n = 0; for (const auto& i : v) if (i.queVeig.find ("brillantor") != std::string::npos || i.queVeig.find ("aire") != std::string::npos) ++n; return n; };
            comprova (nAguts (dC) <= nAguts (dM) + 1, "l'estil mou la corba de referència");
            bool nom = false;
            for (const auto& i : dM) if (i.queVeig.find ("«Mainstream»") != std::string::npos || i.titol.find ("«Mainstream»") != std::string::npos) nom = true;
            comprova (nom, "els textos diuen l'estil");
            // una mescla mono no és «estreta» per a Estadi (ja hi ha la regla del mono)
            const auto dE = mx::diagnosticaMescla (a, {}, {}, mx::Estil::Estadi);
            comprova (! ambId (dE, "mescla:estreta"), "mono: no ho diu dues vegades");
        });

        prova ("1.30 Coach: entén els estils", []
        {
            co::Context c;
            c.analitzat = true;
            co::Conversa conv;
            comprova (co::respon ("fes-la més rock", c, conv).accio == "estil:rock", "més rock");
            comprova (co::respon ("la vull més mainstream", c, conv).accio == "estil:mainstream", "més mainstream");
            comprova (co::respon ("que soni més comercial", c, conv).accio == "estil:mainstream", "comercial = mainstream");
            comprova (co::respon ("vull un so d'estadi", c, conv).accio == "estil:estadi", "estadi");
            comprova (co::respon ("més cru, com en directe", c, conv).accio == "estil:rock-cru", "rock cru");
            comprova (co::respon ("posa l'estil Acústic", c, conv).accio == "estil:acustic", "acústic");
            const auto q = co::respon ("quin estil fem servir?", c, conv);
            comprova (q.accio.empty() && q.text.find ("«Indie»") != std::string::npos && ! q.suggeriments.empty(), "quin estil: el diu i n'ofereix d'altres");
            c.estil = mx::Estil::Rock;
            const auto ja = co::respon ("fes-la més rock", c, conv);
            comprova (ja.accio.empty() && ja.text.find ("Ja estem") != std::string::npos, "si ja ho és, ho diu");
            c.estil = mx::Estil::Indie;
            const auto r = co::respon ("fes-la més rock", c, conv);
            comprova (r.text.find ("guitarres") != std::string::npos, "explica què canvia");
            comprova (co::respon ("la guitarra acústica sona fluixa", c, conv).accio.rfind ("estil:", 0) != 0, "«guitarra acústica» no és un estil");
            const auto cp = co::respon ("vull que soni com Coldplay", c, conv);
            comprova (cp.accio.empty() && cp.text.find ("Estadi") != std::string::npos, "Coldplay: proposa Estadi sense canviar-lo sol");
        });

        prova ("1.30 Coach: «aplica-ho tot»", []
        {
            co::Context c;
            co::Conversa conv;
            comprova (co::respon ("aplica-ho tot", c, conv).accio != "aplica-tot", "sense anàlisi, no");
            c.analitzat = true;
            comprova (co::respon ("aplica-ho tot", c, conv).accio == "aplica-tot", "amb anàlisi, sí (i la finestra demana confirmació)");
        });

        prova ("1.30 L'estil es desa amb la cançó", []
        {
            Projecte p;
            edicio::afegeixPista (p, "Gtr", "audio");
            p.estilMescla = "rock-cru";
            const auto dir = std::filesystem::temp_directory_path() / "mibase_proves_130";
            std::filesystem::remove_all (dir);
            std::filesystem::create_directories (dir);
            comprova (disc::desa (dir / "C.mibase", p, "2026-11-29T13:00:00", "2026-11-29 130000", false).correcte, "es desa");
            const auto l = disc::llegeix (dir / "C.mibase");
            comprova (l && l->estilMescla == "rock-cru", "torna");
        });
    }
}
