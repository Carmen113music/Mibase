// 1.121: patrons de baix que llegeixen els acords.

#include "mibase/Baix.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <memory>
#include <random>

namespace mibase::baix
{
    // ---- text ------------------------------------------------------------------------------------------------------
    std::vector<Pas> llegeixPassos (const std::string& text)
    {
        std::vector<Pas> r;
        size_t i = 0;
        while (i < text.size())
        {
            while (i < text.size() && (text[i] == ' ' || text[i] == '\t' || text[i] == '\n')) ++i;
            if (i >= text.size()) break;
            size_t j = i;
            while (j < text.size() && text[j] != ' ' && text[j] != '\t' && text[j] != '\n') ++j;
            std::string w = text.substr (i, j - i);
            i = j;
            Pas p;
            size_t k = 0;
            if (k < w.size() && (w[k] == '-' || w[k] == '+') && w.size() > 1) { p.octava = w[k] == '-' ? -1 : 1; ++k; }
            if (k >= w.size()) { r.push_back (p); continue; }
            switch (w[k])
            {
                case 'R': case 'r': case '1': p.grau = Grau::Arrel; break;
                case '2': p.grau = Grau::Segona; break;
                case '3': p.grau = Grau::Tercera; break;
                case '4': p.grau = Grau::Quarta; break;
                case '5': p.grau = Grau::Quinta; break;
                case '6': p.grau = Grau::Sexta; break;
                case '7': p.grau = Grau::Setena; break;
                case '8': p.grau = Grau::Octava; break;
                case 'A': p.grau = Grau::Apropament; break;
                case 'a': p.grau = Grau::ApropamentDalt; break;
                case 'x': case 'X': p.grau = Grau::Morta; break;
                case '_': p.grau = Grau::Silenci; break;
                default: p.grau = Grau::Res; break;   // «.» i el que no s'entengui
            }
            for (++k; k < w.size(); ++k)
            {
                if (w[k] == '>') p.accent = true;
                else if (w[k] == '~') p.fluix = true;
                else if (w[k] == '!') p.curt = true;
            }
            if (p.grau == Grau::Res || p.grau == Grau::Silenci) p = Pas { p.grau };
            if (p.grau == Grau::Morta || p.grau == Grau::Apropament || p.grau == Grau::ApropamentDalt) p.octava = 0;
            if (p.accent && p.fluix) p.fluix = false;
            r.push_back (p);
        }
        return r;
    }

    std::string textPassos (const std::vector<Pas>& v)
    {
        std::string r;
        for (auto& p : v)
        {
            if (! r.empty()) r += ' ';
            static const char* const noms[] = { ".", "_", "R", "2", "3", "4", "5", "6", "7", "8", "A", "a", "x" };
            if (p.octava != 0 && p.grau != Grau::Res && p.grau != Grau::Silenci) r += p.octava < 0 ? '-' : '+';
            r += noms[(int) p.grau];
            if (p.grau == Grau::Res || p.grau == Grau::Silenci) continue;
            if (p.accent) r += '>';
            if (p.fluix) r += '~';
            if (p.curt) r += '!';
        }
        return r;
    }

    std::string dibuix (const Patro& p)
    {
        std::string r;
        for (auto& x : p.passos)
        {
            if (! r.empty()) r += ' ';
            r += x.grau == Grau::Res ? std::string ("\xc2\xb7") : textPassos ({ Pas { x.grau, x.octava } });
        }
        return r;
    }

    // ---- la llista de sèrie ----------------------------------------------------------------------------------------
    namespace
    {
        Patro fes (const char* id, const char* nom, const char* grup, long long pas, const char* passos, int vel = 96, double gate = 0.9)
        {
            Patro p;
            p.id = id; p.nom = nom; p.grup = grup; p.pasTicks = pas; p.passos = llegeixPassos (passos); p.vel = vel; p.gate = gate;
            return p;
        }

        std::vector<std::unique_ptr<std::vector<Patro>>>& llistesVelles() { static std::vector<std::unique_ptr<std::vector<Patro>>> v; return v; }
        std::unique_ptr<std::vector<Patro>>& elsPropis() { static auto v = std::make_unique<std::vector<Patro>>(); return v; }
        std::map<std::string, Patro>& cau() { static std::map<std::string, Patro> m; return m; }
    }

    const std::vector<Patro>& patrons()
    {
        static const std::vector<Patro> v = []
        {
            const char* b = "Baix: B\xc3\xa0sics";
            const char* r = "Baix: Rock i pop";
            const char* g = "Baix: Groove";
            const char* l = "Baix: Balades";
            return std::vector<Patro> {
                fes ("bx01", "Rodones", b, 480, "R . . . . . . ."),
                fes ("bx02", "Blanques", b, 480, "R . . . R . . ."),
                fes ("bx03", "Negres", b, 480, "R . R . R . R ."),
                fes ("bx04", "Corxeres", b, 480, "R> R R R R R R R"),
                fes ("bx05", "Arrel i quinta", b, 480, "R . . . 5 . . ."),
                fes ("bx06", "Arrel, quinta i octava", b, 480, "R . 5 . 8 . 5 ."),
                fes ("bx07", "Arrel i quinta de sota", b, 480, "R . -5 . R . -5 ."),
                fes ("bx10", "Rock a corxeres amb apropament", r, 480, "R> R R R R R R A"),
                fes ("bx11", "Punk", r, 480, "R>! R! R! R! R>! R! R! R!", 104),
                fes ("bx12", "Octaves disco", r, 480, "R 8 R 8 R 8 R 8"),
                fes ("bx13", "Pop 3-3-2", r, 480, "R> . . R . . R ."),
                fes ("bx14", "Pop amb quinta", r, 480, "R> . . R 5 . R ."),
                fes ("bx15", "Galop", r, 240, "R> . R R R . R R R . R R R . R R"),
                fes ("bx16", "Rock and roll", r, 480, "R . 3 . 5 . 6 ."),
                fes ("bx20", "Motown", g, 240, "R> . . R . . 5 . 8 . . . 7 . 5 ."),
                fes ("bx21", "Funk", g, 240, "R> _ x R~ _ _ 8 _ R _ x R~ 7 _ 5 _", 100, 0.6),
                fes ("bx22", "Walking", g, 960, "R 3 5 A"),
                fes ("bx23", "Country", g, 960, "R -5 R -5"),
                fes ("bx24", "Reggae", g, 480, "_ _ R . _ R 5 .", 92, 0.8),
                fes ("bx25", "Soul amb notes fantasma", g, 240, "R> . . R~ . . R . . . 5~ . 8 . 7~ ."),
                fes ("bx30", "Balada", l, 480, "R . . . . . 5 .", 84),
                fes ("bx31", "Balada amb apropament", l, 480, "R . . . 5 . A .", 84),
                fes ("bx32", "Balada a negres", l, 960, "R . 5 3", 82),
            };
        }();
        return v;
    }

    const std::vector<Patro>& propis() { return *elsPropis(); }
    void posaPropis (std::vector<Patro> v)
    {
        llistesVelles().push_back (std::move (elsPropis()));   // una finestra oberta pot tenir punters a la llista d'abans
        elsPropis() = std::make_unique<std::vector<Patro>> (std::move (v));
        cau().clear();
    }

    Patro fesPropi (const std::string& nom, long long pasTicks, const std::vector<Pas>& passos, const std::string& de)
    {
        Patro p;
        p.id = "baix:propi:" + nom;
        p.nom = nom;
        p.grup = grupPropis;
        p.pasTicks = pasTicks;
        p.passos = passos;
        p.de = de;
        return p;
    }

    std::string textPropis (const std::vector<Patro>& v)
    {
        nlohmann::ordered_json j = nlohmann::ordered_json::array();
        for (auto& p : v)
        {
            j.push_back ({ { "nom", p.nom }, { "pasTicks", p.pasTicks }, { "passos", textPassos (p.passos) } });
            if (! p.de.empty()) j.back()["de"] = p.de;
        }
        return nlohmann::ordered_json ({ { "baixos", j } }).dump (2);
    }

    std::vector<Patro> llegeixPropis (const std::string& text)
    {
        std::vector<Patro> r;
        const auto j = nlohmann::ordered_json::parse (text, nullptr, false);
        if (! j.is_object() || ! j.contains ("baixos") || ! j["baixos"].is_array()) return r;
        for (auto& e : j["baixos"])
        {
            if (! e.is_object()) continue;
            const std::string nom = e.value ("nom", std::string());
            const auto passos = llegeixPassos (e.value ("passos", std::string()));
            if (nom.empty() || passos.empty()) continue;
            r.push_back (fesPropi (nom, std::clamp (e.value ("pasTicks", 480LL), 60LL, 1920LL), passos, e.value ("de", std::string())));
        }
        return r;
    }

    const Patro* patro (const std::string& id)
    {
        for (auto& p : patrons()) if (p.id == id) return &p;
        for (auto& p : propis()) if (p.id == id) return &p;
        if (const auto on = id.rfind ('~'); on != std::string::npos)
        {
            auto& c = cau();
            if (auto it = c.find (id); it != c.end()) return &it->second;
            if (const auto* base = patro (id.substr (0, on)))
                for (int k = 1; k < numPartsCanco; ++k) { auto v = variacioPart (*base, (PartCanco) k); c[v.id] = v; }
            if (auto it = c.find (id); it != c.end()) return &it->second;
        }
        return nullptr;
    }

    // ---- variacions per part de la cançó ---------------------------------------------------------------------------
    Patro variacioPart (const Patro& p, PartCanco v)
    {
        if (v == PartCanco::Original) return p;
        Patro q = p;
        q.id = p.id + "~" + sufixPart (v);
        q.nom = p.nom + " \xc2\xb7 " + nomPart (v);
        const long long temps = ticksPerNegra;
        const long long pas = std::max (1LL, p.pasTicks);
        auto t = [&] (size_t i) { return (long long) i * pas; };
        auto teNota = [] (const Pas& x) { return x.grau != Grau::Res && x.grau != Grau::Silenci; };
        switch (v)
        {
            case PartCanco::Estrofa:
                // més buit: només les notes que cauen a temps (les altres deixen sonar la d'abans), més fluix
                for (size_t i = 0; i < q.passos.size(); ++i)
                    if (t (i) % temps != 0 && teNota (q.passos[i])) q.passos[i] = Pas {};
                if (std::none_of (q.passos.begin(), q.passos.end(), teNota) && ! q.passos.empty()) q.passos[0] = Pas { Grau::Arrel };
                q.vel = std::max (50, q.vel - 10);
                break;
            case PartCanco::PreTornada:
            {
                // corxeres d'arrel que empenyen (es queden les notes que ja hi havia a temps)
                const long long corxera = temps / 2;
                if (pas > corxera)
                {
                    std::vector<Pas> nou;
                    for (size_t i = 0; i < q.passos.size(); ++i)
                    {
                        nou.push_back (q.passos[i]);
                        for (long long k = 1; k < pas / corxera; ++k) nou.push_back (Pas {});
                    }
                    q.passos = std::move (nou);
                    q.pasTicks = corxera;
                }
                for (size_t i = 0; i < q.passos.size(); ++i)
                    if ((long long) i * q.pasTicks % corxera == 0 && ! teNota (q.passos[i])) q.passos[i] = Pas { Grau::Arrel };
                q.vel = std::min (118, q.vel + 6);
                break;
            }
            case PartCanco::Tornada:
                // ple: l'octava als contratemps de corxera que són buits, i accent a l'u
                for (size_t i = 0; i < q.passos.size(); ++i)
                    if (t (i) % temps == temps / 2 && q.passos[i].grau == Grau::Res) q.passos[i] = Pas { Grau::Octava };
                if (! q.passos.empty() && teNota (q.passos[0])) q.passos[0].accent = true;
                q.vel = std::min (118, q.vel + 10);
                break;
            case PartCanco::Pont:
            {
                // notes llargues: l'arrel a l'u i la quinta a mig compàs
                const long long compas = 4 * temps;
                q.pasTicks = temps;
                q.passos = { Pas { Grau::Arrel }, Pas {}, Pas { Grau::Quinta }, Pas {} };
                (void) compas;
                q.vel = std::max (50, q.vel - 6);
                break;
            }
            case PartCanco::Original: break;
        }
        return q;
    }

    // ---- tocar -------------------------------------------------------------------------------------------------------
    namespace
    {
        struct GrausAcord { int tercera = 4, quinta = 7, setena = 10; };
        GrausAcord grausDe (const harmonia::AcordPad& a)
        {
            GrausAcord g;
            auto b = a; b.inversio = 0; b.baix = -1;
            const auto n = harmonia::notesPad (b, 4);
            std::array<bool, 12> hi {};
            for (int x : n) hi[(size_t) (((x - a.arrel) % 12 + 12) % 12)] = true;
            for (int c : { 4, 3, 5, 2 }) if (hi[(size_t) c]) { g.tercera = c; break; }
            for (int c : { 7, 6, 8 }) if (hi[(size_t) c]) { g.quinta = c; break; }
            g.setena = hi[11] ? 11 : hi[9] && g.quinta == 6 ? 9 : 10;
            return g;
        }
        // l'arrel a l'octava greu del baix: de mi 1 (28) a re# 2 (39)
        int arrelGreu (int pc) { int n = 24 + ((pc % 12) + 12) % 12; if (n < 28) n += 12; return n; }
    }

    std::vector<Nota> toca (const harmonia::AcordPad& acord, const harmonia::AcordPad& seguent, long long canvi,
                            const Patro& p, long long durada, const Opcions& o)
    {
        std::vector<Nota> r;
        if (acord.buit() || p.passos.empty() || p.pasTicks <= 0 || durada <= 0) return r;
        const auto g = grausDe (acord);
        const int pcBaix = acord.baix >= 0 ? acord.baix : acord.arrel;
        const int arrel = arrelGreu (acord.arrel) + 12 * o.octava;
        const int notaBaix = arrelGreu (pcBaix) + 12 * o.octava;   // «C/E»: l'arrel que sona és el mi
        const int velBase = o.vel > 0 ? o.vel : p.vel;
        std::mt19937 at (o.llavor);
        std::uniform_real_distribution<double> u (-1.0, 1.0);
        const size_t n = p.passos.size();
        const long long passos = (durada + p.pasTicks - 1) / p.pasTicks;
        for (long long k = 0; k < passos; ++k)
        {
            const auto& x = p.passos[(size_t) (k % (long long) n)];
            if (x.grau == Grau::Res || x.grau == Grau::Silenci) continue;
            const long long ini = k * p.pasTicks;
            int to = arrel;
            switch (x.grau)
            {
                case Grau::Arrel: to = notaBaix; break;
                case Grau::Segona: to = arrel + 2; break;
                case Grau::Tercera: to = arrel + g.tercera; break;
                case Grau::Quarta: to = arrel + 5; break;
                case Grau::Quinta: to = arrel + g.quinta; break;
                case Grau::Sexta: to = arrel + 9; break;
                case Grau::Setena: to = arrel + g.setena; break;
                case Grau::Octava: to = arrel + 12; break;
                case Grau::Morta: to = arrel; break;
                case Grau::Apropament: case Grau::ApropamentDalt:
                {
                    // només si l'acord canvia d'aquí a un temps o menys; si no, la quinta (una nota de l'acord)
                    const bool aprop = ! seguent.buit() && canvi >= 0 && canvi > ini && canvi - ini <= ticksPerNegra;
                    if (! aprop) { to = arrel + g.quinta; break; }
                    int desti = arrelGreu (seguent.baix >= 0 ? seguent.baix : seguent.arrel) + 12 * o.octava;
                    if (desti - arrel > 6) desti -= 12;   // la més propera a on som
                    if (arrel - desti > 6) desti += 12;
                    to = desti + (x.grau == Grau::Apropament ? -1 : 1);
                    break;
                }
                default: break;
            }
            to += 12 * x.octava;
            // quant dura: fins al pas següent que no sigui «.» (o el final)
            long long fi = ini + p.pasTicks;
            for (long long j = k + 1; j < passos; ++j)
            {
                if (p.passos[(size_t) (j % (long long) n)].grau != Grau::Res) break;
                fi = (j + 1) * p.pasTicks;
            }
            fi = std::min (fi, durada);
            long long dur = (long long) std::llround ((double) (fi - ini) * p.gate);
            if (x.curt) dur = std::min (dur, (long long) std::llround ((double) p.pasTicks * 0.35));
            if (x.grau == Grau::Morta) dur = std::min (dur, 60LL);
            dur = std::max (20LL, std::min (dur, durada - ini));
            double vel = velBase;
            if (x.accent) vel += 16;
            if (x.fluix) vel *= 0.6;
            if (x.grau == Grau::Morta) vel *= 0.55;
            long long desp = 0;
            if (o.variacio > 0.0)
            {
                vel *= 1.0 + 0.12 * o.variacio * u (at);
                // 1.127: només endarrereix (una nota avançada sortia del tros del seu acord i es perdia: el primer temps
                // d'un acord quedava en silenci)
                if (ini > 0) desp = (long long) std::llround (12.0 * o.variacio * std::abs (u (at)));
            }
            r.push_back ({ std::max (0LL, ini + desp), dur, std::clamp (to, 0, 127), std::clamp ((int) std::lround (vel), 1, 127), 0 });
        }
        return r;
    }

    BlocPatro blocDe (const Patro* p, long long ini, long long dur, double variacio, unsigned llavor, int vel)
    {
        BlocPatro b;
        b.tipus = "baix";
        b.ini = ini; b.dur = dur; b.variacio = variacio; b.llavor = llavor; b.vel = vel;
        if (p != nullptr)
        {
            b.patro = p->id; b.nom = p->nom;
            b.passos = textPassos (p->passos); b.pasTicks = p->pasTicks;
            b.gate = p->gate; b.compas = p->compas;
            if (vel <= 0) b.vel = p->vel;
        }
        return b;
    }

    Patro patroDeBloc (const BlocPatro& b)
    {
        Patro p;
        p.id = b.patro; p.nom = b.nom; p.compas = b.compas.empty() ? std::string ("4/4") : b.compas;
        p.passos = llegeixPassos (b.passos); p.pasTicks = std::max (30LL, b.pasTicks);
        p.gate = b.gate; p.vel = b.vel;
        return p;
    }
}
