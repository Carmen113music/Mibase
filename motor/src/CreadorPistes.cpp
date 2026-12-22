// 1.79: «Passa a pistes»: la proposta del Creador, al projecte obert (una pista MIDI per instrument, la pista d'Acords
// i les parts a la regla). Les notes són les mateixes que se senten en escoltar-la.

#include "mibase/Creador.h"
#include "mibase/Guitarra.h"
#include "mibase/Edicio.h"
#include "mibase/Midi.h"
#include "mibase/SegueixAcords.h"
#include "mibase/GuitarRack.h"
#include "mibase/Reverb.h"
#include "mibase/Delay.h"
#include "mibase/Dinamica.h"
#include "mibase/GeneralMidi.h"

#include <algorithm>
#include <array>

namespace mibase::creador
{
    namespace
    {
        bool conte (const std::string& s, const char* q) { return s.find (q) != std::string::npos; }
        std::string minus (std::string s) { for (auto& c : s) c = (char) std::tolower ((unsigned char) c); return s; }

        void afegeix (Projecte& p, Pista& t, const char* plugin, const char* nom, const std::string& estat, bool ambRM = false)
        {
            if (estat.empty()) return;
            Insert x;
            x.id = "i" + std::to_string (++p.comptador);
            x.plugin = plugin;
            x.nom = nom;
            x.estat = estat;
            x.encesAmbRM = ambRM;
            t.inserts.push_back (x);
        }
        template <typename V> const auto* busca (const V& v, std::initializer_list<const char*> noms, const char* categoria)
        {
            for (auto* n : noms) for (auto& x : v) if (x.nom == n) return &x;
            for (auto& x : v) if (x.categoria == categoria) return &x;
            return v.empty() ? nullptr : &v.front();
        }
        void reverb (Projecte& p, Pista& t, std::initializer_list<const char*> noms, const char* cat)
        {
            if (auto* x = busca (reverb::presetsFabrica(), noms, cat)) afegeix (p, t, reverb::idPlugin, reverb::nomPlugin, x->p.text());
        }
        void delay (Projecte& p, Pista& t, std::initializer_list<const char*> noms, const char* cat)
        {
            if (auto* x = busca (delay::presetsFabrica(), noms, cat)) afegeix (p, t, delay::idPlugin, delay::nomPlugin, x->estat);
        }
        void dinamica (Projecte& p, Pista& t, std::initializer_list<const char*> noms, const char* cat)
        {
            if (auto* x = busca (dinamica::presetsFabrica(), noms, cat)) afegeix (p, t, dinamica::idPlugin, dinamica::nomPlugin, x->estat);
        }
        void rack (Projecte& p, Pista& t, std::initializer_list<const char*> noms, const char* cat)
        {
            if (auto* x = busca (guitarrack::presetsFabrica(), noms, cat)) afegeix (p, t, guitarrack::idPlugin, guitarrack::nomPlugin, x->estat, true);
        }

        /** 1.129: els efectes de Mibase que li escauen a cada instrument del Creador. */
        void posaEfectes (Projecte& p, Pista& t, const Proposta& r, int paper)
        {
            const auto w = r.paraules;
            const bool rock = conte (w, "rock") || conte (w, "punk") || conte (w, "canyer") || conte (w, "potent");
            const bool suau = conte (w, "balad") || conte (w, "intim") || conte (w, "suau");
            const int tg = tipusGuitarra (r, paper);
            if (paper == PaperBateria) { dinamica (p, t, { "Bus de bateria" }, "Bateria"); return; }
            if (paper == PaperBaix) { dinamica (p, t, { rock ? "Baix rock" : "Baix pop" }, "Baix"); return; }
            int rol = 0;
            if (paper >= numPapers && paper < numMusics (r)) rol = r.extres[(size_t) (paper - numPapers)].rol;
            if (rol == 2) { reverb (p, t, { suau ? "Intimate Vocal" : "Big Indie Vocal" }, "Veus"); delay (p, t, { suau ? "Veu balada" : "Veu pop moderna" }, "Veus"); return; }
            if (rol == 1) { reverb (p, t, { "Huge Synth Hall", "Infinite Pad" }, "Sintes i pads"); return; }
            if (tg >= 0)
            {
                // una guitarra: amb un so d'elèctrica, l'ampli del Guitar Rack (el so de GM distorsionat passa a net:
                // la distorsió la fa l'ampli)
                const auto ins = t.instrument;
                bool electrica = conte (minus (t.instrument), "electric") || conte (minus (t.nom), "el\xc3\xa8" "ctrica");
                for (int pg = 26; pg <= 31; ++pg) electrica = electrica || ins == gm::instrument (pg);
                if (tg == 2 && (ins == gm::instrument (29) || ins == gm::instrument (30) || ins == gm::instrument (25) || ins == gm::instrument (24)))
                    { t.instrument = gm::instrument (27); electrica = true; }
                if (tg == 2)
                {
                    rack (p, t, { rock ? "Stadium Rock" : "Indie Rock Crunch", "Classic Rock Marshall" }, "Rock");
                    reverb (p, t, { "Tight Guitar Room" }, "Guitarres");
                }
                else if (tg == 1)
                {
                    if (electrica) rack (p, t, { "Dreamy Chorus", "Clean Fender" }, "Net");
                    delay (p, t, { "Arpegis amb punt" }, "Guitarres");
                    reverb (p, t, { electrica ? "Indie Guitar Hall" : "Acoustic Fingerstyle Hall" }, "Guitarres");
                }
                else
                {
                    if (electrica) rack (p, t, { "Indie Rock Clean", "Clean Fender" }, "Net");
                    else dinamica (p, t, { "Ac\xc3\xbastica natural" }, "Guitarres");
                    reverb (p, t, { electrica ? "Clean Guitar Ambience" : "Acoustic Studio" }, "Guitarres");
                }
                return;
            }
            const auto n = minus (t.nom + " " + t.instrument);
            if (conte (n, "piano")) { dinamica (p, t, { "Piano pop" }, "Teclats i sintes"); reverb (p, t, { suau ? "Intimate Piano" : "Grand Piano Hall" }, "Piano i teclats"); }
            else if (conte (n, "pad") || conte (n, "atmos") || conte (n, "cordes") || conte (n, "string")) reverb (p, t, { "Huge Synth Hall" }, "Sintes i pads");
            else reverb (p, t, { "Wide Keyboard" }, "Piano i teclats");
        }
    }

    ResultatPistes passaAPistes (Projecte& p, const Proposta& r, double compas0, const std::vector<Pista>& plantilles, bool posaTempo)
    {
        ResultatPistes res;
        if (r.parts.empty()) return res;
        if (posaTempo)
        {
            p.tempo = r.bpm;
            p.compasNum = 4;
            p.compasDen = 4;
            p.tonalitat.to = ((r.to % 12) + 12) % 12;
            p.tonalitat.escala = r.menor ? 1 : 0;
            p.tonalitatAuto = false;
        }
        for (auto& pt : r.parts) res.compassos += std::max (1, pt.compassos);
        // 1.123: un compàs més al final: l'acord de la tònica que es deixa sonar (la cançó no queda penjada)
        const int compasFinal = res.compassos;
        res.compassos += 1;
        const double ini = edicio::segonsDeCompas (p, compas0), fi = edicio::segonsDeCompas (p, compas0 + res.compassos);
        const long long tFinal = (long long) compasFinal * 4 * ticksPerNegra, llargFinal = 4 * ticksPerNegra;
        const auto& darrera = r.parts.back();
        const int to = ((r.to % 12) + 12) % 12;
        const std::array<int, 3> triada { 0, r.menor ? 3 : 4, 7 };
        auto mesPropera = [] (int pc, int centre) { int n = centre - 6; while (((n % 12) + 12) % 12 != pc) ++n; return n; };
        // els ticks del Creador (120 per temps) als del projecte (960 per negra)
        const long long factor = ticksPerNegra / musics::ticksTemps;
        const auto notes = notesPerPaper (r, -1);
        std::vector<std::string> pistesGuitarra;   // 1.92: les seves notes s'escriuen quan ja hi ha la pista d'Acords
        std::vector<std::string> pistesQueSegueixen;   // 1.117: baix, acords, pads, veu: les notes segueixen la pista d'Acords
        for (int paper = 0; paper < (int) notes.size(); ++paper)   // 1.81: tants músics com hi hagi
        {
            const auto& nn = notes[(size_t) paper];
            if (nn.empty()) continue;
            const Pista pl = paper < (int) plantilles.size() ? plantilles[(size_t) paper] : Pista {};
            std::vector<int> kit;
            for (auto& f : pl.files) kit.push_back (f.nota);
            auto& t = edicio::afegeixPista (p, nomMusic (r, paper), "midi");
            const auto id = t.id, nom = t.nom;
            const int color = t.color;
            t = pl;                          // l'instrument, el preset, el kit...
            t.id = id; t.nom = nom; t.color = color; t.tipus = "midi";
            t.clips.clear();
            if (t.inserts.empty()) posaEfectes (p, t, r, paper);   // 1.129: els efectes que li escauen (de Mibase)
            auto c = midi::clipNou (ini, fi);
            if (esGuitarraMibase (r, paper))
            {
                // 1.92: la guitarra arriba com a blocs de patró que segueixen la pista d'Acords (un per part, amb la
                // variació de la part): després es pot canviar el patró d'un compàs, la forma, les posicions...
                t.segueixAcords = true;
                const bool power = tipusGuitarra (r, paper) == 2;   // 1.129
                if (const auto* base = guitarra::patro (patroGuitarra (r, paper)))
                {
                    long long k0 = 0;
                    for (auto& pt : r.parts)
                    {
                        const int n = std::max (1, pt.compassos);
                        // 1.124: on la guitarra no toca, el bloc hi és igualment però silenciat (un clic l'encén)
                        const bool toca = tocaALaPart (r, paper, pt) && ! (paper == PaperAcords && acompCallaA (r, pt.nom));
                        if (! toca && ! calla (r, paper))
                        {
                            const auto var = guitarra::variacioPart (*base, (PartCanco) partCancoDe (pt.nom, pt.intensitat));
                            auto b = guitarra::blocDe (&var, k0 * 4 * ticksPerNegra, (long long) n * 4 * ticksPerNegra, 0.12,
                                                       (unsigned) std::hash<std::string> {} ("gtr|" + pt.nom), std::clamp (70 + 10 * pt.intensitat, 60, 112));
                            b.silenciat = true;
                            if (power) b.forma = guitarra::textForma (guitarra::Forma::Power);
                            guitarra::posaBloc (c, b);
                        }
                        if (toca)
                        {
                            const auto var = guitarra::variacioPart (*base, (PartCanco) partCancoDe (pt.nom, pt.intensitat));
                            const int vel = std::clamp (70 + 10 * pt.intensitat, 60, 112);
                            // 1.96: amb un paró a l'últim compàs, el bloc s'acaba al paró
                            // 1.97: i els acords poden entrar més tard o callar abans d'acabar la part (l'arranjament après)
                            const int a = std::clamp (pt.arr.entra[3], 0, n), z = a < n ? std::clamp (pt.arr.surt[3], 0, n - a) : 0;
                            const long long llarg = (long long) (n - a - z) * 4 * ticksPerNegra - (pt.arr.paro > 0 && z == 0 ? (16 - pt.arr.paro) * ticksPerNegra / 4 : 0);
                            if (llarg > 0)
                            {
                                auto b = guitarra::blocDe (&var, (k0 + a) * 4 * ticksPerNegra, llarg, 0.12,
                                                           (unsigned) std::hash<std::string> {} ("gtr|" + pt.nom), vel);
                                if (power) b.forma = guitarra::textForma (guitarra::Forma::Power);   // 1.129
                                guitarra::posaBloc (c, b);
                            }
                        }
                        k0 += n;
                    }
                    // 1.123: el final: l'acord sencer, una sola vegada, deixant-lo sonar
                    if (tocaALaPart (r, paper, darrera) && ! (paper == PaperAcords && acompCallaA (r, darrera.nom)))
                        guitarra::posaBloc (c, guitarra::blocDe (nullptr, tFinal, llargFinal, 0.0, 1u, 96));
                }
                t.clips.push_back (c);
                pistesGuitarra.push_back (t.id);
                ++res.pistes;
                continue;
            }
            for (auto& x : nn)
            {
                Nota n;
                n.ini = x.tick * factor;
                n.dur = std::max<long long> (1, (long long) x.durada * factor);
                n.to = paper == PaperBateria && ! kit.empty() ? notaDeKit (x.nota, kit) : x.nota;
                n.vel = std::clamp (x.vel, 1, 127);
                if (n.to < 0 || n.to > 127) continue;
                c.notes.push_back (n);
            }
            // 1.123: el final: els que toquen a l'última part fan l'acord de la tònica (la bateria, bombo i plat; el baix,
            // l'arrel; la veu, res) i el deixen sonar
            const bool esVeu = paper >= numPapers && paper < numMusics (r) && r.extres[(size_t) (paper - numPapers)].rol == 2;
            if (! esVeu && ! c.notes.empty() && tocaALaPart (r, paper, darrera))
            {
                if (paper == PaperBateria)
                {
                    for (int gm : { 36, 49 }) c.notes.push_back ({ tFinal, ticksPerNegra, kit.empty() ? gm : notaDeKit (gm, kit), gm == 49 ? 112 : 104, 0 });
                }
                else
                {
                    // al registre de les últimes notes que ha tocat
                    long long desDe = std::max (0LL, tFinal - 4 * 4 * ticksPerNegra);
                    int suma = 0, quantes = 0, minim = 127;
                    for (auto& n : c.notes) if (n.ini >= desDe) { suma += n.to; ++quantes; minim = std::min (minim, n.to); }
                    if (quantes == 0) for (auto& n : c.notes) { suma += n.to; ++quantes; minim = std::min (minim, n.to); }
                    const int centre = suma / std::max (1, quantes);
                    if (paper == PaperBaix)
                        c.notes.push_back ({ tFinal, llargFinal * 95 / 100, std::clamp (mesPropera (to, minim + 3), 0, 127), 100, 0 });
                    else
                    {
                        const int arrel = mesPropera (to, centre - 4);
                        for (int iv : triada) c.notes.push_back ({ tFinal, llargFinal * 95 / 100, std::clamp (arrel + iv, 0, 127), 88, 0 });
                    }
                }
            }
            std::sort (c.notes.begin(), c.notes.end(), [] (const Nota& a, const Nota& b) { return a.ini < b.ini; });
            t.clips.push_back (c);
            if (paper != PaperBateria) { t.segueixAcords = true; pistesQueSegueixen.push_back (t.id); }
            ++res.pistes;
        }
        // la pista d'Acords: un acord per compàs (els iguals seguits, junts) i les parts a la regla
        double c = compas0;
        for (size_t ip = 0; ip < r.parts.size(); ++ip)
        {
            const auto& pt = r.parts[ip];
            const int n = std::max (1, pt.compassos);
            edicio::creaPart (p, pt.nom, c, c + n + (ip + 1 == r.parts.size() ? 1 : 0), 0);   // 1.123: l'última s'allarga amb el compàs final
            ++res.parts;
            int k = 0;
            while (k < n)
            {
                std::string acord;
                if (! pt.graus.empty()) acord = acordDeGrau (pt.graus[(size_t) grauDeCompas ((int) pt.graus.size(), k)], r.to, r.menor);
                int k2 = k + 1;
                while (k2 < n && ! pt.graus.empty() && acordDeGrau (pt.graus[(size_t) grauDeCompas ((int) pt.graus.size(), k2)], r.to, r.menor) == acord) ++k2;
                if (! acord.empty() && edicio::posaAcord (p, edicio::segonsDeCompas (p, c + k), edicio::segonsDeCompas (p, c + k2), acord) >= 0) ++res.acords;
                k = k2;
            }
            c += n;
        }
        // 1.123: el compàs final, a la pista d'Acords: la tònica
        if (edicio::posaAcord (p, edicio::segonsDeCompas (p, c), edicio::segonsDeCompas (p, c + 1), acordDeGrau (r.menor ? "i" : "I", r.to, r.menor)) >= 0) ++res.acords;
        // 1.123: les banderetes d'inici i de final de la cançó: al principi i al final (amb un segon i mig perquè soni la cua)
        p.iniciCanco = ini;
        p.fiCanco = fi + 1.5;
        // 1.92: les guitarres de Mibase: les notes dels blocs, amb els acords que ara ja són a la pista d'Acords
        for (auto& id : pistesGuitarra)
            for (auto& t : p.pistes)
                if (t.id == id)
                    for (auto& cl : t.clips)
                        for (int q = 0; q < (int) cl.blocs.size(); ++q)
                            guitarra::escriuBloc (cl, q, guitarra::acordsDe (p, t, cl), p.tempo);
        // 1.117: les altres comencen a seguir els acords que hi ha ara (si en canvies un, les notes s'hi mouen)
        for (auto& id : pistesQueSegueixen)
            for (auto& t : p.pistes)
                if (t.id == id)
                    for (auto& cl : t.clips) segueix::activa (p, t, cl);
        return res;
    }
}
