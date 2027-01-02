// Mibase 1.92: la guitarra del Song Creator amb els patrons de Mibase (els de la pestanya de patrons de guitarra).
//
// Decisions d'en Roger (10 des 2026): només per a la guitarra; les guitarres de Jammer fora (musics::esGuitarra); un
// sol patró per a tota la cançó, i cada part en toca la seva variació (guitarra::variacioPart), mai un patró diferent.
//
// Quin patró: cada grup de patrons té un pes segons l'estil i el que s'ha demanat (taula de sota). Si hi ha prou cançons
// amb l'acompanyament separat (la pista d'altres instruments), també compta com s'assembla el ritme del patró al de les
// teves cançons (on cauen els cops dins del compàs) i si és sostingut o tallat.
#include "mibase/PatronsApresos.h"
#include "mibase/Creador.h"
#include "mibase/GeneralMidi.h"
#include "mibase/Guitarra.h"
#include "mibase/LectorCancons.h"

#include <algorithm>
#include <cmath>

namespace mibase::creador
{
    namespace
    {
        bool conte (const std::string& s, const char* x) { return s.find (x) != std::string::npos; }
        std::string minuscules (std::string s) { for (auto& c : s) c = (char) std::tolower ((unsigned char) c); return s; }

        /** Què demana el músic: la seva frase («guitarra arpegiada») i les paraules de la petició. */
        std::string paraulesDe (const Proposta& r, int paper)
        {
            std::string s = r.paraules;
            if (paper >= numPapers && paper < numMusics (r)) s += " " + minuscules (r.extres[(size_t) (paper - numPapers)].demanat);
            return s;
        }

        bool esApres (const std::string& g) { return g.rfind ("apr\xc3\xa8s per mibase", 0) == 0; }
        /** Un grup de patrons d'arpegis: els de sèrie o (1.148) els apresos. */
        bool esArpegi (const std::string& g) { return conte (g, "fingerpicking") || (esApres (g) && conte (g, "arpegis")); }

        /** 1.148: el pes d'un patró après d'una cançó d'aquest estil («pes», de la cançó), segons el que es demana. */
        double pesApres (const guitarra::Patro& p, double pes, const std::string& w)
        {
            const bool esArp = esArpegi (minuscules (p.grup)), esPower = p.forma == guitarra::Forma::Power;
            const bool arpegi = conte (w, "arpeg") || conte (w, "picking") || conte (w, "puntejad");
            double x = 2.0 + 0.5 * std::min (2.0, pes) + (arpegi && esArp ? 2.0 : 0.0);
            if (arpegi && ! esArp) x *= 0.25;
            if (conte (w, "guitarra power") && ! esPower) x *= 0.2;
            if (conte (w, "r\xc3\xadtmica") && (esArp || esPower)) x *= 0.3;
            return x;
        }

        /** El pes d'un grup de patrons per a aquestes paraules (0 = no hi encaixa). */
        double pesGrup (const std::string& grup, const std::string& w)
        {
            const std::string g = minuscules (grup);
            const bool arpegi = conte (w, "arpeg") || conte (w, "picking") || conte (w, "puntejad");
            const bool rasgueig = conte (w, "rasgue") || conte (w, "acords oberts") || conte (w, "r\xc3\xadtmica");   // 1.129
            const bool apagat = conte (w, "apagad") || conte (w, "palm") || conte (w, "muted");
            const bool electrica = conte (w, "el\xc3\xa8" "ctric") || conte (w, "electric") || conte (w, "distors") || conte (w, "power");
            const bool rock = conte (w, "rock") || conte (w, "punk") || conte (w, "canyer") || conte (w, "estadi");
            const bool pop = conte (w, "pop") || conte (w, "mainstream");
            const bool indie = conte (w, "indie");
            const bool balada = conte (w, "balad") || conte (w, "intim") || conte (w, "suau") || conte (w, "lent");
            const bool folk = conte (w, "folk") || conte (w, "ac\xc3\xba" "stic") || conte (w, "acustic") || conte (w, "country");
            const bool funk = conte (w, "funk") || conte (w, "disco") || conte (w, "soul");
            const bool llati = conte (w, "llati") || conte (w, "rumba") || conte (w, "flamenc") || conte (w, "reggae");
            if (conte (g, "prog") || conte (g, "ternaris")) return 0.0;   // 5/4, 7/8 i ternaris: la cançó és de 4/4
            if (esApres (g)) return 0.0;   // 1.119: els apresos, a part (vegeu patronsGuitarra)
            double x = 0.3;
            if (conte (g, "fingerpicking")) x = 0.25 + (balada ? 0.6 : 0.0) + (folk ? 0.5 : 0.0) + (arpegi ? (conte (g, "arpegis") ? 2.5 : 2.0) : 0.0);
            else if (conte (g, "folk modern")) x = 0.35 + (folk ? 0.9 : 0.0) + (indie ? 0.6 : 0.0) + (pop ? 0.3 : 0.0);
            else if (conte (g, "apagats: balades")) x = 0.25 + (balada ? 0.9 : 0.0) + (apagat ? 1.5 : 0.0);
            else if (conte (g, "apagats: pop modern")) x = 0.35 + (pop ? 0.7 : 0.0) + (indie ? 0.9 : 0.0) + (apagat ? 1.5 : 0.0);
            else if (conte (g, "apagats: pop rock")) x = 0.3 + (rock ? 0.7 : 0.0) + (pop ? 0.5 : 0.0) + (apagat ? 1.5 : 0.0);
            else if (conte (g, "cançons: pop") || conte (g, "can\xc3\xa7ons: pop")) x = 0.5 + (pop ? 0.9 : 0.0) + (folk ? 0.7 : 0.0) + (balada ? 0.4 : 0.0) + (rasgueig ? 1.0 : 0.0);
            else if (conte (g, "rock i indie") && conte (g, "can")) x = 0.4 + (rock ? 0.8 : 0.0) + (indie ? 0.9 : 0.0) + (rasgueig ? 0.8 : 0.0);
            else if (conte (g, "pop, rock i indie")) x = 0.5 + (pop ? 0.8 : 0.0) + (rock ? 0.6 : 0.0) + (indie ? 0.8 : 0.0) + (rasgueig ? 0.8 : 0.0);
            else if (conte (g, "llatines") || conte (g, "llatins")) x = 0.1 + (llati ? 1.8 : 0.0);
            else if (conte (g, "funk")) x = 0.15 + (funk ? 1.6 : 0.0) + (apagat ? 0.6 : 0.0);
            else if (conte (g, "powerchords")) x = 0.1 + (rock ? 1.2 : 0.0) + (electrica ? 1.5 : 0.0);
            else if (conte (g, "octaves")) x = 0.1 + (rock ? 0.6 : 0.0) + (indie ? 0.6 : 0.0) + (electrica ? 1.0 : 0.0);
            else if (conte (g, "boogie")) x = 0.05 + (rock ? 0.6 : 0.0) + (electrica ? 0.6 : 0.0);
            else if (conte (g, "galops")) x = 0.05 + (conte (w, "metal") ? 1.5 : 0.0) + (electrica ? 0.4 : 0.0);
            else if (conte (g, "b\xc3\xa0" "sics")) x = 0.4 + (rasgueig ? 0.6 : 0.0);
            else if (grup == guitarra::grupPropis) x = 0.6;   // els teus rasgueigs
            // el que no s'ha demanat: si es demana arpegi, els rasgueigs pesen poc (i al revés)
            if (arpegi && ! conte (g, "fingerpicking")) x *= 0.25;
            if (apagat && ! conte (g, "apagats") && ! conte (g, "funk")) x *= 0.5;
            if (electrica && ! (conte (g, "rock el") || conte (g, "powerchords") || conte (g, "octaves"))) x *= 0.6;
            if (conte (w, "guitarra power") && ! (conte (g, "powerchords") || conte (g, "rock el") || conte (g, "apagats: pop rock"))) x *= 0.2;   // 1.129
            if (conte (w, "r\xc3\xadtmica") && (conte (g, "fingerpicking") || conte (g, "powerchords"))) x *= 0.3;
            if (! electrica && ! rock && (conte (g, "powerchords") || conte (g, "octaves") || conte (g, "boogie") || conte (g, "galops"))) x *= 0.4;
            return x;
        }

        /** El ritme del patró dins d'un compàs (16 setzenes; un cop fort pesa més) i com és de sostingut (0..1). */
        void perfil (const guitarra::Patro& p, std::array<double, 16>& r, double& sost)
        {
            r.fill (0.0);
            sost = 0.5;
            if (p.passos.empty() || p.pasTicks <= 0) return;
            const long long compas = 4 * ticksPerNegra, setz = ticksPerNegra / 4;
            int sonen = 0, deixa = 0, curts = 0;
            for (long long t = 0, i = 0; t < compas; t += p.pasTicks, ++i)
            {
                const auto& ps = p.passos[(size_t) (i % (long long) p.passos.size())];
                const bool cop = ps.cop == guitarra::Cop::Avall || ps.cop == guitarra::Cop::Amunt || ps.cop == guitarra::Cop::MutAvall || ps.cop == guitarra::Cop::MutAmunt;
                if (cop || ps.dit != guitarra::Dit::Cap)
                {
                    double w = ps.accent ? 1.4 : ps.suau ? 0.6 : 1.0;
                    if (ps.cop == guitarra::Cop::MutAvall || ps.cop == guitarra::Cop::MutAmunt) w *= 0.6;
                    r[(size_t) ((t / setz) % 16)] += w;
                    ++sonen;
                    if (ps.curt || ps.tec == guitarra::Tecnica::Palm || ps.cop == guitarra::Cop::MutAvall || ps.cop == guitarra::Cop::MutAmunt) ++curts;
                }
                else if (ps.cop == guitarra::Cop::Res) ++deixa;   // «.»: deixa sonar
            }
            double s = 0.0;
            for (auto x : r) s += x;
            if (s > 0.0) for (auto& x : r) x /= s;
            const int tot = std::max (1, sonen + deixa);
            sost = std::clamp (0.55 + 0.45 * (double) deixa / tot - 0.6 * (double) curts / std::max (1, sonen), 0.0, 1.0);
        }

        double cosinus (const std::array<double, 16>& a, const std::array<double, 16>& b)
        {
            double ab = 0.0, aa = 0.0, bb = 0.0;
            for (size_t i = 0; i < 16; ++i) { ab += a[i] * b[i]; aa += a[i] * a[i]; bb += b[i] * b[i]; }
            return aa > 0.0 && bb > 0.0 ? ab / std::sqrt (aa * bb) : 0.0;
        }

        /** El so de guitarra que va amb el patró (General MIDI, que sempre hi és): acústica, de niló, elèctrica neta o
            distorsionada. En Roger el pot canviar (i es recorda). */
        SoPaper soPerPatro (const guitarra::Patro& p)
        {
            const auto g = minuscules (p.grup);
            int prog = 25;   // acústica de cordes d'acer
            const char* nom = "Guitarra ac\xc3\xbastica";
            if (conte (g, "powerchords") || conte (g, "galops") || conte (g, "boogie") || p.forma == guitarra::Forma::Power)
                { prog = 29; nom = "Guitarra el\xc3\xa8" "ctrica (overdrive)"; }
            else if (conte (g, "octaves") || conte (g, "funk") || conte (g, "apagats: pop modern"))
                { prog = 27; nom = "Guitarra el\xc3\xa8" "ctrica neta"; }
            else if (conte (g, "llat")) { prog = 24; nom = "Guitarra de nil\xc3\xb3"; }
            return { gm::instrument (prog), {}, {}, std::string ("GM \xc2\xb7 ") + nom };
        }
    }

    bool esGuitarraMibase (const Proposta& r, int paper)
    {
        if (paper >= numPapers && paper < numMusics (r))
        {
            const auto& ex = r.extres[(size_t) (paper - numPapers)];
            return ex.rol == 0 && ex.font == "g";
        }
        if (paper != PaperAcords) return false;
        // el músic d'acords d'una banda que, sense les guitarres de Jammer, no té cap instrument d'acords
        const auto& f = r.fonts[(size_t) PaperAcords];
        if (f == "x" || f == "-" || r.senseBanda) return false;
        if (f == "g") return true;
        const auto clau = fontDe (r, PaperAcords);
        return ! clau.empty() && musicsAcords (clau).empty();
    }

    std::string clauGuitarra (const Proposta& r, int paper)
    {
        if (paper >= numPapers && paper < numMusics (r)) return minuscules (r.extres[(size_t) (paper - numPapers)].demanat);
        return "acords";
    }

    std::vector<std::pair<std::string, double>> patronsGuitarra (const Proposta& r, int paper)
    {
        std::vector<std::pair<std::string, double>> v;
        const auto w = paraulesDe (r, paper);
        // el que s'ha après: l'estrofa i la tornada juntes (si n'hi ha prou)
        lector::EstadistiquesAcomp ap;
        for (const char* nom : { "Estrofa", "Tornada", "Pont" })
            if (auto it = r.acomp.find (nom); it != r.acomp.end()) ap.suma (it->second);
        bool apres = r.canconsAcomp >= 5 && ap.ambSo >= 20;
        // 1.147: si la guitarra s'ha après sola (sense el piano ni els sintes), mana el seu ritme
        const auto& gs = r.sols[lector::SolGuitarra];
        lector::EstadistiquesAcomp sola;
        for (const char* nom : { "Estrofa", "Tornada", "Pont" })
            if (auto it = gs.acomp.find (nom); it != gs.acomp.end()) sola.suma (it->second);
        const bool guitarraSola = gs.cancons >= 5 && sola.ambSo >= 20;
        if (guitarraSola) { ap = sola; apres = true; }
        const double papersGuitarra = gs.papers.rasgueig + gs.papers.sostingut + gs.papers.arpegi + gs.papers.power;
        const auto ritmeApres = ap.ritme();
        const double sostApres = ap.sostingutMig();
        auto valora = [&] (const guitarra::Patro& p)
        {
            if (p.piano || p.compas != "4/4" || p.passos.empty() || p.pasTicks <= 0) return 0.0;
            double x = 0.0;
            if (const auto ia = r.guitarresApreses.find (p.id); ia != r.guitarresApreses.end())
            {
                // cada proposta en prefereix uns altres, que no surti sempre la mateixa cançó
                const auto h = std::hash<std::string> {} (p.id + "|" + std::to_string ((int) r.bpm) + "|" + std::to_string (r.to));
                x = pesApres (p, ia->second, w) * (0.75 + 0.5 * (double) (h % 1000) / 1000.0);
            }
            else x = pesGrup (p.grup, w);
            if (x <= 0.0) return 0.0;
            if (p.pasTicks <= ticksPerNegra / 4 && r.bpm > 135.0) x *= 0.25;   // semicorxeres a tempo ràpid: massa
            if (p.pasTicks >= ticksPerNegra / 2 && r.bpm < 70.0) x *= 0.8;
            if (apres)
            {
                std::array<double, 16> pr {};
                double ps = 0.5;
                perfil (p, pr, ps);
                x *= (0.3 + 0.7 * cosinus (pr, ritmeApres)) * (1.0 - 0.5 * std::abs (ps - sostApres));
            }
            if (guitarraSola && papersGuitarra >= 20.0)   // 1.147: si hi fa arpegis, powerchords o rasgueigs
            {
                const auto g = minuscules (p.grup);
                const double quota = (esArpegi (g) ? gs.papers.arpegi
                                      : conte (g, "powerchords") || p.forma == guitarra::Forma::Power ? gs.papers.power
                                      : gs.papers.rasgueig + gs.papers.sostingut) / papersGuitarra;
                x *= 0.6 + 0.8 * quota;
            }
            return x;
        };
        for (auto& p : guitarra::patrons()) if (const double x = valora (p); x > 0.0) v.push_back ({ p.id, x });
        for (auto& p : guitarra::propis()) if (p.de.empty()) if (const double x = valora (p); x > 0.0) v.push_back ({ p.id, x });
        std::stable_sort (v.begin(), v.end(), [] (auto& a, auto& b) { return a.second > b.second; });
        return v;
    }

    std::string patroGuitarra (const Proposta& r, int paper)
    {
        if (! esGuitarraMibase (r, paper)) return {};
        if (auto it = r.guitarres.find (clauGuitarra (r, paper)); it != r.guitarres.end() && guitarra::patro (it->second.patro) != nullptr)
            return it->second.patro;
        const auto v = patronsGuitarra (r, paper);
        return v.empty() ? std::string() : v.front().first;
    }

    void posaPatroGuitarra (Proposta& r, int paper, const std::string& id)
    {
        if (! esGuitarraMibase (r, paper) || guitarra::patro (id) == nullptr) return;
        auto& g = r.guitarres[clauGuitarra (r, paper)];
        g.patro = id;
        if (g.soAuto || soDe (r, paper).buit()) { soDe (r, paper) = soPerPatro (*guitarra::patro (id)); g.soAuto = true; }
    }

    void unAltrePatroGuitarra (Proposta& r, int paper)
    {
        // el següent dels 12 més adequats (en cicle)
        const auto v = patronsGuitarra (r, paper);
        if (v.empty()) return;
        const auto ara = patroGuitarra (r, paper);
        const size_t n = std::min<size_t> (12, v.size());
        size_t i = 0;
        while (i < n && v[i].first != ara) ++i;
        posaPatroGuitarra (r, paper, v[(i + 1) % n].first);
    }

    void triaGuitarres (Proposta& r)
    {
        for (int p = 0; p < numMusics (r); ++p)
        {
            if (! esGuitarraMibase (r, p)) continue;
            auto& g = r.guitarres[clauGuitarra (r, p)];
            if (guitarra::patro (g.patro) == nullptr) g.patro = patroGuitarra (r, p);
            if (const auto* pt = guitarra::patro (g.patro); pt != nullptr && (soDe (r, p).buit() || (g.soAuto && soDe (r, p).nom.rfind ("GM \xc2\xb7 Guitarra", 0) == 0)))
            {
                soDe (r, p) = soPerPatro (*pt);
                g.soAuto = true;
            }
        }
    }

    void omplAcompApres (Proposta& r, const cancons::Biblioteca& b, const Peticio& p)
    {
        r.acomp.clear();
        r.canconsAcomp = 0;
        r.sols = {};
        r.canconsSols = 0;
        r.guitarresApreses.clear();
        const auto w = pesos (b, p);
        for (size_t k = 0; k < b.cancons.size() && k < w.size(); ++k)
        {
            if (w[k] >= 0.3)   // 1.148: només de les cançons de l'estil demanat (les altres pesen deu vegades menys)
                for (auto& [part, x] : b.cancons[k].guitarraApresa)
                    if (x.estat != cancons::Fitxa::GuitarraApresa::Treta) { r.guitarresApreses[apres::idGuitarra (b.cancons[k].fitxer)] = w[k]; break; }
            if (w[k] > 0.0 && ! b.cancons[k].separador.empty())   // 1.147: la guitarra i el piano, per separat
            {
                ++r.canconsSols;
                for (size_t q = 0; q < lector::numSols; ++q)
                {
                    int compassos = 0, sonen = 0;
                    for (auto& [nom, e] : b.cancons[k].sols[q].acomp) { compassos += e.compassos; sonen += e.ambSo; }
                    if (compassos == 0 || sonen * 4 < compassos) continue;   // hi és de debò si sona almenys a una quarta part
                    ++r.sols[q].cancons;
                    for (int v = 0; v < (w[k] >= 1.5 ? 2 : 1); ++v)
                    {
                        for (auto& [nom, e] : b.cancons[k].sols[q].acomp) r.sols[q].acomp[nom].suma (e);
                        for (auto& [nom, pp] : b.cancons[k].sols[q].papers) r.sols[q].papers.suma (pp);
                    }
                }
            }
            if (w[k] <= 0.0 || b.cancons[k].acomp.empty()) continue;
            ++r.canconsAcomp;
            const int vegades = w[k] >= 1.5 ? 2 : 1;   // les de referència compten el doble
            for (int v = 0; v < vegades; ++v)
                for (auto& [nom, e] : b.cancons[k].acomp) r.acomp[nom].suma (e);
        }
        // les paraules de la petició (per triar el grup de patrons)
        r.paraules.clear();
        for (auto& e : p.estils) r.paraules += minuscules (e) + " ";
        for (auto& [e, x] : p.etiquetes) if (x > 0.0) r.paraules += minuscules (e) + " ";
        for (auto& i : p.global.instruments) r.paraules += minuscules (i) + " ";
    }

    int partCancoDe (const std::string& nom, int intensitat)
    {
        if (nom == "Estrofa") return (int) PartCanco::Estrofa;
        if (nom == "Pont") return (int) PartCanco::PreTornada;   // el «pont» d'en Roger és la pre-tornada
        if (nom == "Tornada") return (int) PartCanco::Tornada;
        if (nom.size() == 1 && nom[0] >= 'C' && nom[0] <= 'F') return (int) PartCanco::Pont;
        if (intensitat <= 1) return (int) PartCanco::Estrofa;   // intro, interludi, final suaus: la variació més buida
        if (intensitat >= 3) return (int) PartCanco::Tornada;
        return (int) PartCanco::Original;
    }

    bool acompCallaA (const Proposta& r, const std::string& nomPart)
    {
        const auto it = r.acomp.find (nomPart);
        return r.canconsAcomp >= 10 && it != r.acomp.end() && it->second.compassos >= 30 && it->second.presencia() < 0.25;
    }

    std::vector<musics::NotaSona> guitarraDePart (const Proposta& r, int paper, size_t part, int64_t tick0,
                                                  const std::vector<std::pair<int, bool>>& acords)
    {
        std::vector<musics::NotaSona> out;
        if (part >= r.parts.size()) return out;
        const auto* base = guitarra::patro (patroGuitarra (r, paper));
        if (base == nullptr) return out;
        const auto& pt = r.parts[part];
        const int n = std::max (1, pt.compassos);
        const auto var = guitarra::variacioPart (*base, (PartCanco) partCancoDe (pt.nom, pt.intensitat));
        const long long compas = 4 * ticksPerNegra;
        const int vel = std::clamp (70 + 10 * pt.intensitat, 60, 112);
        const unsigned llavor = (unsigned) std::hash<std::string> {} ("gtr|" + pt.nom);
        auto b = guitarra::blocDe (&var, 0, (long long) n * compas, 0.12, llavor, vel);
        if (tipusGuitarra (r, paper) == 2) b.forma = guitarra::textForma (guitarra::Forma::Power);   // 1.129
        std::vector<guitarra::Tram> trams;
        for (int k = 0; k < n; ++k)
        {
            const auto [arrel, men] = k < (int) acords.size() ? acords[(size_t) k] : std::pair<int, bool> { r.to, r.menor };
            const auto nom = lector::nomAcord (arrel, men, r.to, r.menor);
            if (! trams.empty() && trams.back().acord == nom) { trams.back().fi = (long long) (k + 1) * compas; continue; }
            trams.push_back ({ (long long) k * compas, (long long) (k + 1) * compas, nom });
        }
        const long long factor = ticksPerNegra / musics::ticksTemps;   // 960 / 120
        for (auto& x : guitarra::notesBloc (b, trams, r.bpm))
        {
            musics::NotaSona ns;
            ns.tick = tick0 + x.ini / factor;
            ns.nota = x.to;
            ns.vel = x.vel;
            ns.durada = (int) std::max<long long> (1, x.dur / factor);
            ns.rol = musics::Rol::Ritme;
            ns.grup = paper;
            out.push_back (ns);
        }
        return out;
    }
}
