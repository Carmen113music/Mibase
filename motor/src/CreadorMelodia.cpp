// Mibase 1.91: la melodia de la veu del Song Creator.
//
// La veu és un músic més de la proposta (Extra amb rol 2, «Veu»), amb el Vocal Melody com a so. La melodia es fa amb
// les estadístiques de com canta la veu a les cançons que encaixen amb la petició (lector::EstadistiquesVeu: intervals,
// notes de l'escala, on comencen les notes dins del compàs, registre i frases), mai amb melodies concretes. Si per a
// una part n'hi ha poques, es completa amb regles generals de melodia pop.
//
// Com es fa: la part es divideix en frases de 2 compassos amb un pla «A A B A'» (una frase que torna, com a les cançons
// de debò). Les frases amb la mateixa lletra comparteixen el ritme i la llavor de les notes: el contorn es repeteix
// encara que l'acord canviï. A les parts fortes, les notes de l'acord; a la resta, el que diuen les estadístiques. La
// darrera frase de la part acaba en una nota de l'acord (cadència). Tot és determinista (la llavor és el nom de la
// part i «un altre patró»): les parts amb el mateix nom canten el mateix.
#include "mibase/Creador.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <numeric>

namespace mibase::creador
{
    namespace
    {
        constexpr int setzena = musics::ticksCompas / 16;   // 30 ticks

        struct Dist
        {
            std::array<double, 25> intervals {};   // -12..+12
            std::array<double, 12> graus {};       // respecte de la tònica
            std::array<double, 16> posicio {};     // on comencen les notes dins el compàs
            double notesPerCompas = 4.5, amplada = 9.0, alcada = 0.0;
        };

        template <size_t N> void normalitza (std::array<double, N>& a)
        {
            double s = 0.0;
            for (auto x : a) s += x;
            if (s > 0.0) for (auto& x : a) x /= s;
        }

        /** Les regles generals (melodia pop): passos petits, notes de l'escala, notes a les parts fortes. */
        Dist regles (const std::string& part, bool menor)
        {
            Dist d;
            const double iv[13] = { 22, 9, 16, 7, 5, 4, 0.5, 2, 0.8, 0.6, 0.3, 0.2, 0.6 };
            for (int k = -12; k <= 12; ++k)
            {
                double w = iv[std::abs (k)];
                if (k == -1 || k == -2) w *= 1.15;   // les melodies baixen per graus una mica més que no pugen
                d.intervals[(size_t) (k + 12)] = w;
            }
            const double maj[12] = { 10, 0.3, 7, 0.3, 9, 5, 0.3, 9, 0.3, 6, 0.3, 2 };
            const double men[12] = { 10, 0.3, 5, 9, 0.3, 6, 0.3, 9, 4, 0.3, 5, 0.5 };
            for (int g = 0; g < 12; ++g) d.graus[(size_t) g] = menor ? men[g] : maj[g];
            const double pos[16] = { 12, 1, 5, 1, 8, 1, 5, 1, 10, 1, 5, 1, 8, 1, 5, 1 };
            for (int s = 0; s < 16; ++s) d.posicio[(size_t) s] = pos[s];
            d.notesPerCompas = part == "Tornada" ? 5.0 : part == "Estrofa" ? 5.0 : part == "Pont" ? 4.5 : 4.0;
            d.amplada = part == "Tornada" ? 10.0 : 9.0;
            d.alcada = part == "Tornada" ? 3.0 : part == "C" ? 2.0 : part == "Pont" ? 1.0 : part == "Estrofa" ? -1.0 : 0.0;
            normalitza (d.intervals); normalitza (d.graus); normalitza (d.posicio);
            return d;
        }

        Dist deEstadistiques (const lector::EstadistiquesVeu& e)
        {
            Dist d;
            for (size_t i = 0; i < 25; ++i) d.intervals[i] = e.intervals[i];
            for (size_t i = 0; i < 12; ++i) d.graus[i] = e.graus[i];
            for (size_t i = 0; i < 16; ++i) d.posicio[i] = e.posicio[i];
            normalitza (d.intervals); normalitza (d.graus); normalitza (d.posicio);
            d.notesPerCompas = std::clamp (e.notesPerCompas(), 1.5, 10.0);
            d.amplada = std::clamp ((double) e.amplada(), 5.0, 16.0);
            d.alcada = std::clamp (e.alcadaMitja(), -7.0, 9.0);
            return d;
        }

        /** Les estadístiques de la part (si n'hi ha poques, les de totes les parts) barrejades amb les regles. */
        Dist distribucio (const Proposta& r, const std::string& part, double& confianca)
        {
            const auto& mapa = r.menor ? r.veu.menor : r.veu.major;
            const Dist reg = regles (part, r.menor);
            lector::EstadistiquesVeu e;
            if (auto it = mapa.find (part); it != mapa.end()) e = it->second;
            double a = std::clamp (e.notes / 400.0, 0.0, 1.0);
            if (a < 0.5)
            {
                // poques notes d'aquesta part: totes les parts juntes (menys pes, perquè no és la mateixa part)
                lector::EstadistiquesVeu tot;
                for (auto& [nom, x] : mapa) tot.suma (x);
                const double b = std::clamp (tot.notes / 600.0, 0.0, 1.0) * 0.7;
                if (b > a) { e = tot; a = b; }
            }
            confianca = a;
            if (e.notes <= 0 || a <= 0.0) return reg;
            const Dist st = deEstadistiques (e);
            Dist d;
            auto mix = [a] (const auto& x, const auto& y, auto& out) { for (size_t i = 0; i < out.size(); ++i) out[i] = (1.0 - a) * x[i] + a * y[i]; };
            mix (reg.intervals, st.intervals, d.intervals);
            mix (reg.graus, st.graus, d.graus);
            mix (reg.posicio, st.posicio, d.posicio);
            d.notesPerCompas = (1.0 - a) * reg.notesPerCompas + a * st.notesPerCompas;
            d.amplada = (1.0 - a) * reg.amplada + a * st.amplada;
            // l'alçada: la de les estadístiques és respecte de la mitjana de cada cançó; la regla de la part hi suma una mica
            d.alcada = (1.0 - a) * reg.alcada + a * st.alcada;
            return d;
        }

        bool aEscala (int nota, int to, bool menor)
        {
            static const bool maj[12] = { 1, 0, 1, 0, 1, 1, 0, 1, 0, 1, 0, 1 };
            static const bool men[12] = { 1, 0, 1, 1, 0, 1, 0, 1, 1, 0, 1, 0 };
            const int g = ((nota - to) % 12 + 12) % 12;
            return menor ? men[g] : maj[g];
        }
        bool deLAcord (int nota, int arrel, bool menorAcord)
        {
            const int g = ((nota - arrel) % 12 + 12) % 12;
            return g == 0 || g == 7 || g == (menorAcord ? 3 : 4);
        }

        template <size_t N> int tria (const std::array<double, N>& w, std::mt19937& at)
        {
            double s = 0.0;
            for (auto x : w) s += x;
            if (s <= 0.0) return 0;
            double u = std::uniform_real_distribution<double> (0.0, s) (at);
            for (size_t i = 0; i < N; ++i) { u -= w[i]; if (u <= 0.0) return (int) i; }
            return (int) N - 1;
        }

        /** El ritme d'una frase de 2 compassos (setzenes on comença cada nota), amb un respir al final. */
        std::vector<int> ritmeFrase (const Dist& d, bool ultima, std::mt19937& at)
        {
            std::uniform_real_distribution<double> u (0.0, 1.0);
            const int respir = ultima ? 4 + (int) (u (at) * 4.0) : 3 + (int) (u (at) * 5.0);   // 3..7 setzenes (a l'última, més)
            const int fi = 32 - respir;
            // on comença: a l'u, o una mica després (una anacrusi dins del compàs)
            int ini = 0;
            {
                const double w0 = d.posicio[0] * 1.5, w2 = d.posicio[2], w4 = d.posicio[4];   // a l'u, o una mica després
                const double x = u (at) * (w0 + w2 + w4);
                ini = x < w0 ? 0 : x < w0 + w2 ? 2 : 4;
            }
            // compàs a compàs: unes quantes notes (al voltant de notesPerCompas), a les posicions on sol cantar la veu
            std::vector<int> v { ini };
            std::normal_distribution<double> soroll (0.0, 0.8);
            for (int c = 0; c < 2; ++c)
            {
                const int a = c == 0 ? ini + 1 : 16, b = c == 0 ? std::min (16, fi) : fi;
                if (b <= a) continue;
                const double part = (double) (b - (c == 0 ? ini : 16)) / 16.0;
                int k = (int) std::lround ((d.notesPerCompas + soroll (at)) * part) - (c == 0 ? 1 : 0);
                std::vector<double> w;
                const double maxW = *std::max_element (d.posicio.begin(), d.posicio.end());
                int llocs = 0;   // les posicions on la veu sol començar notes (les altres, gairebé mai)
                for (int s = a; s < b; ++s) { w.push_back (d.posicio[(size_t) (s % 16)] + 1e-6); llocs += d.posicio[(size_t) (s % 16)] > 0.03 * maxW; }
                k = std::clamp (k, 1, std::max (1, llocs));
                for (int j = 0; j < k; ++j)
                {
                    double t = 0.0;
                    for (auto x : w) t += x;
                    if (t <= 1e-9) break;
                    double x = u (at) * t;
                    size_t i = 0;
                    for (; i + 1 < w.size(); ++i) { x -= w[i]; if (x <= 0.0) break; }
                    v.push_back (a + (int) i);
                    w[i] = 0.0;
                    if (i > 0) w[i - 1] *= 0.5;          // poques setzenes seguides
                    if (i + 1 < w.size()) w[i + 1] *= 0.5;
                }
            }
            std::sort (v.begin(), v.end());
            return v;
        }

        struct Frase { std::vector<int> ritme; unsigned llavorNotes = 0; int inici = -1; bool feta = false; };
    }

    bool cantaPerDefecte (const std::string& nomPart)
    {
        return nomPart == "Estrofa" || nomPart == "Pont" || nomPart == "Tornada" || nomPart == "C";
    }

    int musicVeu (const Proposta& r)
    {
        for (size_t k = 0; k < r.extres.size(); ++k) if (r.extres[k].rol == 2) return (int) k + numPapers;
        return -1;
    }

    void omplVeuApresa (Proposta& r, const cancons::Biblioteca& b, const Peticio& p)
    {
        r.veu = {};
        const auto w = pesos (b, p);
        for (size_t k = 0; k < b.cancons.size(); ++k)
        {
            const auto& f = b.cancons[k];
            if (f.veu.empty()) continue;
            bool hiHa = false;
            for (auto& [nom, e] : f.veu) hiHa = hiHa || ! e.buida();
            if (! hiHa) continue;
            ++r.veu.biblioteca;
            if (k >= w.size() || w[k] <= 0.0) continue;
            ++r.veu.cancons;
            auto& mapa = f.menor ? r.veu.menor : r.veu.major;
            const int vegades = w[k] >= 1.5 ? 2 : 1;   // les de referència compten el doble
            for (int v = 0; v < vegades; ++v)
                for (auto& [nom, e] : f.veu)
                    if (! e.buida() && nom != "*") mapa[nom].suma (e);
        }
    }

    InfoVeu infoVeu (const Proposta& r, const std::string& nomPart)
    {
        InfoVeu i;
        i.cancons = r.veu.cancons;
        const auto& mapa = r.menor ? r.veu.menor : r.veu.major;
        if (auto it = mapa.find (nomPart); it != mapa.end()) i.notes = it->second.notes;
        double c = 0.0;
        distribucio (r, nomPart, c);
        i.ambRegles = r.veu.cancons < minimCanconsVeu || c < 0.999;
        return i;
    }

    std::vector<std::pair<std::string, std::string>> melodyPlayers()
    {
        std::vector<std::pair<std::string, std::string>> v;
        const auto bib = musics::actual();
        if (bib == nullptr) return v;
        for (auto& m : bib->musics)
        {
            if (m.rol != musics::Rol::Melodia || m.patrons.empty()) continue;
            const auto id = m.estil + "|" + m.variant + "|" + m.part + "|" + m.instrument + "|" + std::to_string (m.numero);
            std::string nom = m.estil;
            if (! m.variant.empty()) nom += " \xC2\xB7 " + m.variant;
            if (! m.part.empty()) nom += " \xC2\xB7 " + m.part;
            if (! m.instrument.empty()) nom += " (" + m.instrument + ")";
            if (m.numero > 1) nom += " " + std::to_string (m.numero);
            v.push_back ({ id, nom });
        }
        return v;
    }

    namespace
    {
        const musics::Music* melodyPlayer (const std::string& id)
        {
            const auto bib = musics::actual();
            if (bib == nullptr) return nullptr;
            for (auto& m : bib->musics)
                if (m.rol == musics::Rol::Melodia
                    && m.estil + "|" + m.variant + "|" + m.part + "|" + m.instrument + "|" + std::to_string (m.numero) == id)
                    return &m;
            return nullptr;
        }
    }

    std::vector<musics::NotaSona> melodiaDePart (const Proposta& r, size_t part, int64_t tick0,
                                                 const std::vector<std::pair<int, bool>>& acords, int paper)
    {
        std::vector<musics::NotaSona> out;
        if (part >= r.parts.size()) return out;
        const auto& pt = r.parts[part];
        const int n = std::max (1, pt.compassos);
        int variant = 0;
        if (auto it = pt.variant.find (paper); it != pt.variant.end()) variant = it->second;
        const unsigned llavor = (unsigned) std::hash<std::string> {} ("veu|" + pt.nom) ^ (unsigned) variant * 2654435761u;
        auto acordDe = [&] (int compas) { return acords.empty() ? std::pair<int, bool> { r.to, r.menor } : acords[(size_t) std::clamp (compas, 0, (int) acords.size() - 1)]; };

        double confianca = 0.0;
        const Dist d = distribucio (r, pt.nom, confianca);
        // el registre: al voltant de Re4 (per a una veu masculina; el Vocal Melody té presets femenins una octava amunt)
        const int centre = 62 + (int) std::lround (d.alcada);
        const int mig = (int) std::lround (d.amplada / 2.0);
        const int lo = centre - mig - 1, hi = centre + mig + 1;

        // 1) Un Melody Player de Jammer: el seu patró sobre els acords, portat al registre de la veu
        if (paper >= numPapers && paper < numMusics (r))
        {
            const auto& ex = r.extres[(size_t) (paper - numPapers)];
            if (ex.font.rfind ("m:", 0) == 0)
            {
                const auto* m = melodyPlayer (ex.font.substr (2));
                if (m == nullptr) return out;
                std::mt19937 at (llavor);
                const int ip = musics::triaPatro (*m, at);
                if (ip < 0) return out;
                musics::Context c;
                c.to = r.to; c.tonMenor = r.menor; c.bib = musics::actual().get();
                const int64_t fi = tick0 + (int64_t) n * musics::ticksCompas;
                musics::toca (*m, ip, tick0, fi, tick0, [&] (int64_t t)
                {
                    const auto [a, men] = acordDe ((int) ((t - tick0) / musics::ticksCompas));
                    return musics::AcordCompas { a, men };
                }, c, 1.0f, out);
                if (out.empty()) return out;
                // al registre de la veu (per octaves), una sola nota alhora
                std::vector<int> nn;
                for (auto& x : out) nn.push_back (x.nota);
                std::nth_element (nn.begin(), nn.begin() + (long) nn.size() / 2, nn.end());
                int despl = 0;
                while (nn[nn.size() / 2] + despl > centre + 6) despl -= 12;
                while (nn[nn.size() / 2] + despl < centre - 6) despl += 12;
                std::stable_sort (out.begin(), out.end(), [] (auto& p, auto& q) { return p.tick < q.tick; });
                std::vector<musics::NotaSona> mono;
                for (auto& x : out)
                {
                    x.nota += despl;
                    x.rol = musics::Rol::Melodia;
                    if (! mono.empty() && mono.back().tick == x.tick) { if (x.nota > mono.back().nota) mono.back() = x; continue; }
                    mono.push_back (x);
                }
                for (size_t i = 0; i + 1 < mono.size(); ++i)
                    mono[i].durada = (int) std::max<int64_t> (10, std::min<int64_t> (mono[i].durada, mono[i + 1].tick - mono[i].tick - 4));
                return mono;
            }
        }

        // 2) La melodia apresa (o amb regles): frases de 2 compassos amb el pla A A B A'
        const int frases = (n + 1) / 2;
        const char* pla = pt.nom == "Tornada" ? "ABAC" : "AABA";
        std::map<char, Frase> fetes;
        std::mt19937 atRitme (llavor ^ 0x9e3779b9u);
        int anterior = -1;
        for (int f = 0; f < frases; ++f)
        {
            const bool ultima = f == frases - 1;
            char lletra = pla[f % 4];
            if (ultima && frases > 1 && lletra == 'A') lletra = 'Z';   // l'última frase: el mateix ritme amb cadència
            const char clauRitme = lletra == 'Z' ? 'A' : lletra;
            if (! fetes.count (clauRitme))
            {
                std::mt19937 atF ((unsigned) (llavor * 31u + (unsigned) clauRitme));
                fetes[clauRitme] = { ritmeFrase (d, false, atF), (unsigned) (llavor * 131u + (unsigned) clauRitme * 7919u) };
            }
            // una frase que torna comença des de la mateixa nota que la primera vegada (el contorn es repeteix)
            if (fetes[clauRitme].feta && lletra != 'Z') anterior = fetes[clauRitme].inici;
            if (! fetes[clauRitme].feta) { fetes[clauRitme].feta = true; fetes[clauRitme].inici = anterior; }
            Frase fr = fetes[clauRitme];
            if (ultima)
            {
                // l'última frase deixa més respir al final
                while (fr.ritme.size() > 3 && fr.ritme.back() > 26) fr.ritme.pop_back();
            }
            std::mt19937 at (fr.llavorNotes + (lletra == 'Z' ? 77u : 0u));
            const int64_t base = tick0 + (int64_t) f * 2 * musics::ticksCompas;
            for (size_t k = 0; k < fr.ritme.size(); ++k)
            {
                const int s = fr.ritme[k];
                const int compas = f * 2 + s / 16;
                if (compas >= n) break;
                const auto [arrel, menAcord] = acordDe (compas);
                const bool forta = s % 8 == 0;
                const bool darrera = k + 1 == fr.ritme.size();
                const bool cadencia = darrera && ultima;
                std::array<double, 40> w {};
                for (int c = lo; c < lo + 40 && c <= hi; ++c)
                {
                    double x = d.graus[(size_t) (((c - r.to) % 12 + 12) % 12)] + 1e-4;
                    if (! aEscala (c, r.to, r.menor)) x *= 0.05;
                    if (anterior >= 0)
                    {
                        const int iv = std::clamp (c - anterior, -12, 12);
                        x *= d.intervals[(size_t) (iv + 12)] + (std::abs (c - anterior) > 12 ? 0.0 : 1e-4);
                    }
                    else
                        x *= std::exp (-std::pow ((c - centre) / 3.0, 2.0));   // la primera nota, a prop del centre
                    if (forta) x *= deLAcord (c, arrel, menAcord) ? 2.5 : 0.4;
                    if (darrera) x *= deLAcord (c, arrel, menAcord) ? 2.0 : 0.3;
                    if (cadencia) x *= ((c - arrel) % 12 + 12) % 12 == 0 ? 4.0 : deLAcord (c, arrel, menAcord) ? 1.0 : 0.05;
                    x *= std::exp (-0.5 * std::pow ((c - centre) / std::max (2.0, d.amplada * 0.55), 2.0));   // el registre
                    w[(size_t) (c - lo)] = x;
                }
                const int nota = lo + tria (w, at);
                anterior = nota;
                const int seg = k + 1 < fr.ritme.size() ? fr.ritme[k + 1] : std::min (32, s + (cadencia ? 12 : 6));
                const int dur = std::max (1, seg - s) * setzena - (k + 1 < fr.ritme.size() ? 6 : 10);
                musics::NotaSona ns;
                ns.tick = base + (int64_t) s * setzena;
                ns.nota = nota;
                ns.vel = std::clamp ((forta ? 102 : 90) + (int) std::uniform_int_distribution<int> (-6, 6) (at), 60, 120);
                ns.durada = std::max (20, dur);
                ns.rol = musics::Rol::Melodia;
                ns.grup = paper;
                // no passa del final de la part
                const int64_t fiPart = tick0 + (int64_t) n * musics::ticksCompas;
                if (ns.tick >= fiPart) break;
                ns.durada = (int) std::min<int64_t> (ns.durada, fiPart - ns.tick - 4);
                out.push_back (ns);
            }
        }
        return out;
    }
}
