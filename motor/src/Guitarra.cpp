#include "mibase/Guitarra.h"
#include "mibase/Midi.h"
#include "mibase/Piano.h"
#include "mibase/Edicio.h"
#include <nlohmann/json.hpp>
#include <map>
#include <set>
#include <algorithm>
#include <memory>
#include <cstdint>
#include <cmath>
#include <sstream>

namespace mibase
{
    const char* nomPart (PartCanco v)
    {
        static const char* const n[] = { "Original", "Estrofa", "Pont", "Tornada", "C" };
        return n[std::clamp ((int) v, 0, numPartsCanco - 1)];
    }
    const char* sufixPart (PartCanco v)
    {
        static const char* const n[] = { "", "estrofa", "pretornada", "tornada", "pont" };
        return n[std::clamp ((int) v, 0, numPartsCanco - 1)];
    }
    const char* ajudaPart (PartCanco v, bool piano)
    {
        switch (v)
        {
            case PartCanco::Original:   return "Tal com és el patró";
            case PartCanco::Estrofa:    return piano ? "Més suau, i el baix només al principi i a mig compàs" : "Més buida i suau: fora els cops amunt, el que no cau a temps més fluix";
            case PartCanco::PreTornada: return piano ? "El baix a cada temps, una mica més fort: empeny" : "Corxeres avall que empenyen, amb els temps marcats i la força que puja";
            case PartCanco::Tornada:    return piano ? "Plena: acords a tots els temps i el baix en octaves" : "Plena i oberta: els forats s'omplen i el 2 i el 4 van marcats";
            case PartCanco::Pont:       return piano ? "De balada: al principi i a mig compàs, deixant sonar" : "Un cop a cada mig compàs, deixant sonar";
        }
        return "";
    }
}

namespace mibase::guitarra
{
    namespace
    {
        int pc (int n) { return ((n % 12) + 12) % 12; }

        // Els acords oberts de tota la vida (i quatre celletes molt fetes servir), tal com es toquen.
        struct Obert { const char* acord; const char* pos; };
        constexpr Obert oberts[] = {
            { "C", "x32010" }, { "D", "xx0232" }, { "E", "022100" }, { "G", "320003" }, { "A", "x02220" },
            { "Am", "x02210" }, { "Dm", "xx0231" }, { "Em", "022000" },
            { "C7", "x32310" }, { "D7", "xx0212" }, { "E7", "020100" }, { "G7", "320001" }, { "A7", "x02020" }, { "B7", "x21202" },
            { "Am7", "x02010" }, { "Dm7", "xx0211" }, { "Em7", "022030" },
            { "Cmaj7", "x32000" }, { "Dmaj7", "xx0222" }, { "Amaj7", "x02120" }, { "Fmaj7", "xx3210" }, { "Gmaj7", "320002" }, { "Emaj7", "021100" },
            { "Dsus4", "xx0233" }, { "Dsus2", "xx0230" }, { "Asus4", "x02230" }, { "Asus2", "x02200" }, { "Esus4", "022200" },
            { "F", "133211" }, { "Fm", "133111" }, { "Bm", "x24432" }, { "B", "x24442" },
            { "Cadd9", "x32030" }, { "E9", "020102" }, { "A6", "x02222" }, { "E6", "022120" }, { "D6", "xx0202" }, { "C6", "x32210" },
            { "G6", "320000" }, { "Am6", "x02212" }, { "Em6", "022020" },
        };

        /** Les classes de to de l'acord (0..11, relatives a la fonamental). */
        std::vector<int> intervals (const harmonia::AcordPad& a)
        {
            auto b = a;
            b.inversio = 0;
            b.baix = -1;
            std::vector<int> r;
            for (int n : harmonia::notesPad (b))
            {
                const int i = pc (n - a.arrel);
                if (std::find (r.begin(), r.end(), i) == r.end()) r.push_back (i);
            }
            return r;
        }
    }

    bool Posicio::buida() const noexcept
    {
        for (int t : trast) if (t >= 0) return false;
        return true;
    }

    std::vector<int> Posicio::notes() const
    {
        std::vector<int> r;
        for (int s = 0; s < numCordes; ++s)
            if (trast[(size_t) s] >= 0) r.push_back (afinacio[(size_t) s] + trast[(size_t) s]);
        return r;
    }

    std::string Posicio::text() const
    {
        bool llarg = false;
        for (int t : trast) if (t > 9) llarg = true;
        std::string r;
        for (int s = 0; s < numCordes; ++s)
        {
            if (llarg && s > 0) r += '-';
            const int t = trast[(size_t) s];
            r += t < 0 ? std::string ("x") : std::to_string (t);
        }
        return r;
    }

    Posicio llegeixPosicio (const std::string& text)
    {
        Posicio p;
        int s = 0;
        for (size_t i = 0; i < text.size() && s < numCordes; ++i)
        {
            const char c = text[i];
            if (c == '-') continue;
            if (c == 'x' || c == 'X') { p.trast[(size_t) s++] = -1; continue; }
            if (c < '0' || c > '9') continue;
            int v = c - '0';
            if (text.find ('-') != std::string::npos)
                while (i + 1 < text.size() && text[i + 1] >= '0' && text[i + 1] <= '9') v = v * 10 + (text[++i] - '0');
            p.trast[(size_t) s++] = v;
        }
        return p;
    }

    Posicio posicio (const harmonia::AcordPad& a)
    {
        if (a.buit()) return {};
        const int baix = a.baix >= 0 ? a.baix : a.arrel;

        if (baix == a.arrel)
        {
            auto net = a;
            net.inversio = 0;
            net.baix = -1;
            for (auto& o : oberts)
                if (harmonia::llegeixAcord (o.acord) == net) return llegeixPosicio (o.pos);
        }

        // Les notes que hi han de ser i les que es poden deixar (amb 5 notes o més, la quinta; amb 6 o més, també la 9a i l'11a).
        const auto iv = intervals (a);
        std::vector<int> cal = iv;
        auto treu = [&cal] (int i) { cal.erase (std::remove (cal.begin(), cal.end(), i), cal.end()); };
        if (iv.size() >= 5) treu (7);
        if (cal.size() > 4) treu (2);
        if (cal.size() > 4) treu (5);
        bool esDe[12] = {}, esCal[12] = {};
        for (int i : iv) esDe[pc (a.arrel + i)] = true;
        for (int i : cal) esCal[pc (a.arrel + i)] = true;
        esDe[baix] = true;

        // Fora dels acords oberts de la taula, cordes a l'aire només si l'acord porta una altra nota greu (D/F#, G/B…):
        // la resta surten amb celleta, que és com es toquen.
        const bool permetAire = baix != a.arrel;
        Posicio millor;
        double millorPunts = 1e9;
        std::array<std::vector<int>, numCordes> opcions;
        for (int base = 1; base <= 10; ++base)
        {
            for (int s = 0; s < numCordes; ++s)
            {
                auto& o = opcions[(size_t) s];
                o.assign (1, -1);
                if (permetAire && base <= 2 && esDe[pc (afinacio[(size_t) s])]) o.push_back (0);
                for (int t = base; t <= base + 3; ++t)
                    if (esDe[pc (afinacio[(size_t) s] + t)]) o.push_back (t);
            }
            std::array<size_t, numCordes> k {};
            for (;;)
            {
                Posicio p;
                for (int s = 0; s < numCordes; ++s) p.trast[(size_t) s] = opcions[(size_t) s][k[(size_t) s]];

                // Vàlida? Cordes seguides, la greu fa el baix, hi són les notes que cal, i es pot posar amb 4 dits.
                int primera = -1, ultima = -1, quantes = 0, trepitjades = 0, minT = 99, maxT = 0, aire = 0;
                bool forat = false, te[12] = {};
                for (int s = 0; s < numCordes; ++s)
                {
                    const int t = p.trast[(size_t) s];
                    if (t < 0) continue;
                    if (primera < 0) primera = s;
                    if (ultima >= 0 && s != ultima + 1) forat = true;
                    ultima = s;
                    ++quantes;
                    te[pc (afinacio[(size_t) s] + t)] = true;
                    if (t == 0) ++aire;
                    else { ++trepitjades; minT = std::min (minT, t); maxT = std::max (maxT, t); }
                }
                bool val = quantes >= 4 && ! forat && pc (afinacio[(size_t) primera] + p.trast[(size_t) primera]) == baix;
                for (int n = 0; val && n < 12; ++n) if (esCal[n] && ! te[n]) val = false;
                int dits = trepitjades;
                if (val && aire == 0 && trepitjades > 0)
                {
                    dits = 1;   // la celleta
                    for (int t : p.trast) if (t > minT) ++dits;
                }
                if (val && dits > 4) val = false;
                if (val)
                {
                    int falten = 0;
                    for (int i : iv) if (! te[pc (a.arrel + i)]) ++falten;
                    // Com més avall del mànec, més cordes i menys dits, millor; les posicions molt obertes (4 trasts) costen.
                    const double punts = (trepitjades > 0 ? 1.5 * minT + (minT > 7 ? 4.0 : 0.0) : 0.0) - 3.0 * quantes + 1.5 * dits + 3.0 * falten + 1.0 * aire
                                         + (trepitjades > 0 && maxT - minT >= 3 ? 8.0 : 0.0) + (ultima < numCordes - 1 ? 2.0 : 0.0);
                    if (punts < millorPunts - 1e-9) { millorPunts = punts; millor = p; }
                }

                int s = numCordes - 1;
                while (s >= 0 && ++k[(size_t) s] >= opcions[(size_t) s].size()) k[(size_t) s--] = 0;
                if (s < 0) break;
            }
        }
        return millor;
    }

    std::vector<int> notes (const harmonia::AcordPad& a)
    {
        const auto p = posicio (a);
        if (! p.buida()) return p.notes();
        return harmonia::notesPad (a);
    }

    //==========================================================================
    std::vector<Pas> llegeixPassos (const std::string& text)
    {
        std::vector<Pas> r;
        size_t i = 0;
        while (i < text.size())
        {
            while (i < text.size() && text[i] == ' ') ++i;
            if (i >= text.size()) break;
            size_t f = i;
            while (f < text.size() && text[f] != ' ') ++f;
            std::string w = text.substr (i, f - i);
            i = f;
            Pas p;
            if (w[0] == '[')
            {
                // dits
                const auto tanca = w.find (']');
                const std::string d = w.substr (1, tanca == std::string::npos ? std::string::npos : tanca - 1);
                p.cop = Cop::Avall;
                if (d == "p" || d == "b") p.dit = Dit::P;
                else if (d == "p2") p.dit = Dit::P2;
                else if (d == "i") p.dit = Dit::I;
                else if (d == "m") p.dit = Dit::M;
                else if (d == "a") p.dit = Dit::A;
                else if (d == "pc" || d == "p+chord") p.dit = Dit::PolzeAcord;
                else if (d == "pl" || d == "pluck" || d == "ch") p.dit = Dit::Pluck;
                else if (d == "tap") p.dit = Dit::Tap;
                else if (d == "r") p.dit = Dit::Rasguejat;
                else continue;
                if (tanca != std::string::npos && w.find ('>', tanca) != std::string::npos) p.accent = true;
                r.push_back (p);
                continue;
            }
            size_t k = 0;
            if (w == ".") { r.push_back (p); continue; }
            if (w == "_") { p.cop = Cop::Silenci; r.push_back (p); continue; }
            // prefix
            char pre = 0;
            if (w.size() >= 2 && (w[0] == 'P' || w[0] == 'X' || w[0] == 'S') && std::string ("DUdu").find (w[1]) != std::string::npos)
                pre = w[k++];
            const char c = w[k];
            if (c == 'S') { p.cop = Cop::Avall; p.tec = Tecnica::Slap; ++k; }
            else if (c == 'X') { p.cop = Cop::MutAvall; ++k; }
            else if (c == 'x') { p.cop = Cop::MutAmunt; ++k; }
            else if (c == 'D' || c == 'd') { p.cop = Cop::Avall; p.suau = c == 'd'; ++k; }
            else if (c == 'U' || c == 'u') { p.cop = Cop::Amunt; p.suau = c == 'u'; ++k; }
            else continue;
            if (pre == 'P') p.tec = Tecnica::Palm;
            else if (pre == 'S') { p.tec = Tecnica::Slap; p.cop = Cop::Avall; }
            else if (pre == 'X') p.cop = p.cop == Cop::Amunt ? Cop::MutAmunt : Cop::MutAvall;
            for (; k < w.size(); ++k)
            {
                if (w[k] == '>') p.accent = true;
                else if (w[k] == '!') p.curt = true;
                else if (w.compare (k, 3, "(b)") == 0) { p.abast = Abast::Baix; k += 2; }
                else if (w.compare (k, 3, "(t)") == 0) { p.abast = Abast::Aguts; k += 2; }
                else if ((w[k] == '5' || w[k] == '6' || w[k] == '7') && (p.cop == Cop::Avall || p.cop == Cop::Amunt) && p.tec != Tecnica::Slap)
                    p.lliure = w[k] - '0';   // 0.49
            }
            r.push_back (p);
        }
        return r;
    }

    namespace
    {
        std::string dibuixa (const std::vector<Pas>& v);
    }
    std::string dibuixPassos (const std::vector<Pas>& v) { return dibuixa (v); }
    namespace
    {
        std::string dibuixa (const std::vector<Pas>& v)
        {
            std::string d;
            for (auto& s : v)
            {
                if (! d.empty()) d += ' ';
                const char* fl = s.cop == Cop::Amunt ? "\xe2\x86\x91" : "\xe2\x86\x93";
                if (s.dit != Dit::Cap)
                {
                    static const char* const noms[] = { "", "p", "p", "i", "m", "a", "pl", "p+", "tap", "r" };
                    d += noms[(int) s.dit];
                }
                else if (s.cop == Cop::Res) d += "\xc2\xb7";
                else if (s.cop == Cop::Silenci) d += "-";
                else if (s.cop == Cop::MutAvall || s.cop == Cop::MutAmunt) d += "x";
                else
                {
                    if (s.tec == Tecnica::Palm) d += "p";
                    if (s.tec == Tecnica::Slap) d += "s";
                    else d += fl;
                    if (s.lliure >= 5 && s.lliure <= 7 && s.tec != Tecnica::Slap) d += (char) ('0' + s.lliure);   // 0.49
                    if (s.abast == Abast::Baix) d += "b";
                    if (s.abast == Abast::Aguts) d += "t";
                }
                if (s.accent) d += ">";
            }
            return d;
        }
    }

    // ---- 0.49: powerchords i octaves ----
    std::string textForma (Forma f)
    {
        switch (f)
        {
            case Forma::Power:         return "power";
            case Forma::OctavesGreus:  return "oct";
            case Forma::OctavesAgudes: return "oct+";
            case Forma::Oberts:        break;
        }
        return {};
    }
    Forma llegeixForma (const std::string& t)
    {
        if (t == "power") return Forma::Power;
        if (t == "oct") return Forma::OctavesGreus;
        if (t == "oct+") return Forma::OctavesAgudes;
        return Forma::Oberts;
    }
    const char* nomForma (Forma f)
    {
        switch (f)
        {
            case Forma::Power:         return "Powerchords";
            case Forma::OctavesGreus:  return "Octaves greus";
            case Forma::OctavesAgudes: return "Octaves agudes";
            case Forma::Oberts:        break;
        }
        return "Oberts";
    }
    Posicio posicio (const harmonia::AcordPad& a, Forma f)
    {
        if (f == Forma::Oberts) return posicio (a);
        if (a.buit()) return {};
        Posicio p;
        const int arrel = ((a.arrel % 12) + 12) % 12;
        if (f == Forma::OctavesAgudes)
        {
            // La fonamental entre Mi3 i Re#4: a la 4a corda (trasts 2–9) i l'octava a la 2a; de Do4 en amunt, a la 3a
            // corda (trasts 5–8) i l'octava a la 1a. De la 4a a la 2a i de la 3a a la 1a, l'octava és 3 trasts més amunt.
            const int to = 52 + ((arrel - 4 + 12) % 12);
            const int corda = to <= 59 ? 2 : 3;
            const int t = to - afinacio[(size_t) corda];
            p.trast[(size_t) corda] = t;
            p.trast[(size_t) corda + 2] = t + 3;
            return p;
        }
        // Fonamental greu: de Mi a Sol# a la 6a corda (trasts 0–4); de La a Re# a la 5a (trasts 0–6).
        const int t6 = (arrel - 4 + 12) % 12;
        const int corda = t6 <= 4 ? 0 : 1;
        const int t = corda == 0 ? t6 : (arrel - 9 + 12) % 12;
        p.trast[(size_t) corda] = t;
        // 0.49.1: el powerchord és fonamental i quinta, sense l'octava (en Roger: «quasi mai ha de sonar»).
        if (f == Forma::Power) p.trast[(size_t) corda + 1] = t + 2;   // la quinta
        else p.trast[(size_t) corda + 2] = t + 2;                      // l'octava
        return p;
    }
    std::vector<int> notes (const harmonia::AcordPad& a, Forma f)
    {
        if (f == Forma::Oberts) return notes (a);
        return posicio (a, f).notes();
    }

    // ---- 0.61: CAGED ----
    namespace
    {
        /** La posició més còmoda amb la fonamental a la corda «cr» al trast «r» i la resta de dits entre els trasts
            «lo» i «hi» (les cordes més greus no sonen). Mateixes regles que posicio(): cordes seguides, totes les notes
            que calen i com a molt 4 dits (amb celleta). */
        Posicio cercaFinestra (const harmonia::AcordPad& a, int cr, int r, int lo, int hi)
        {
            const auto iv = intervals (a);
            std::vector<int> cal = iv;
            auto treu = [&cal] (int i) { cal.erase (std::remove (cal.begin(), cal.end(), i), cal.end()); };
            if (iv.size() >= 5) treu (7);
            if (cal.size() > 4) treu (2);
            if (cal.size() > 4) treu (5);
            bool esDe[12] = {}, esCal[12] = {};
            for (int i : iv) esDe[pc (a.arrel + i)] = true;
            for (int i : cal) esCal[pc (a.arrel + i)] = true;
            std::array<std::vector<int>, numCordes> op;
            for (int s = 0; s < numCordes; ++s)
            {
                auto& o = op[(size_t) s];
                o.assign (1, -1);
                if (s < cr) continue;
                if (s == cr) { o.assign (1, r); continue; }
                for (int t = std::max (0, lo); t <= hi; ++t)
                    if (esDe[pc (afinacio[(size_t) s] + t)]) o.push_back (t);
            }
            Posicio millor;
            double millorPunts = 1e9;
            std::array<size_t, numCordes> k {};
            for (;;)
            {
                Posicio p;
                for (int s = 0; s < numCordes; ++s) p.trast[(size_t) s] = op[(size_t) s][k[(size_t) s]];
                int ultima = -1, quantes = 0, trepitjades = 0, minT = 99, maxT = 0, aire = 0;
                bool forat = false, te[12] = {};
                for (int s = cr; s < numCordes; ++s)
                {
                    const int t = p.trast[(size_t) s];
                    if (t < 0) continue;
                    if (ultima >= 0 && s != ultima + 1) forat = true;
                    ultima = s;
                    ++quantes;
                    te[pc (afinacio[(size_t) s] + t)] = true;
                    if (t == 0) ++aire;
                    else { ++trepitjades; minT = std::min (minT, t); maxT = std::max (maxT, t); }
                }
                bool val = quantes >= std::min (4, numCordes - cr) && ! forat;
                for (int n = 0; val && n < 12; ++n) if (esCal[n] && ! te[n]) val = false;
                int dits = trepitjades;
                if (val && aire == 0 && trepitjades > 0) { dits = 1; for (int t : p.trast) if (t > minT) ++dits; }
                if (val && (dits > 4 || maxT - minT > 3)) val = false;
                if (val)
                {
                    int falten = 0;
                    for (int i : iv) if (! te[pc (a.arrel + i)]) ++falten;
                    const double punts = -3.0 * quantes + 1.5 * dits + 3.0 * falten + (maxT - minT >= 3 ? 4.0 : 0.0) + (ultima < numCordes - 1 ? 2.0 : 0.0);
                    if (punts < millorPunts - 1e-9) { millorPunts = punts; millor = p; }
                }
                int s = numCordes - 1;
                while (s >= 0 && ++k[(size_t) s] >= op[(size_t) s].size()) k[(size_t) s--] = 0;
                if (s < 0) break;
            }
            return millor;
        }

        double altura (const Posicio& p)
        {
            double sum = 0.0;
            int n = 0;
            for (int t : p.trast) if (t >= 0) { sum += t; ++n; }
            return n > 0 ? sum / n : 0.0;
        }
    }

    std::vector<PosicioCaged> posicionsCaged (const harmonia::AcordPad& a, Forma f)
    {
        std::vector<PosicioCaged> v;
        if (a.buit()) return v;
        const auto deSempre = posicio (a, f);
        auto afegeix = [&v] (const Posicio& p, char forma)
        {
            if (p.buida()) return;
            for (int t : p.trast) if (t > 17) return;   // fora del mànec
            for (auto& x : v) if (x.pos == p) { if (x.forma == 0) x.forma = forma; return; }
            v.push_back ({ p, forma });
        };
        const int arrel = pc (a.arrel);
        if (f != Forma::Oberts)
        {
            // powerchords i octaves: la fonamental a la 6a, 5a, 4a (i 3a) corda
            for (int c = 0; c <= 3; ++c)
            {
                const int segona = f == Forma::Power ? c + 1 : c + 2;
                if (segona >= numCordes) continue;
                const int t = pc (arrel - afinacio[(size_t) c]);
                Posicio p;
                p.trast[(size_t) c] = t;
                p.trast[(size_t) segona] = f == Forma::Power ? t + 7 - (afinacio[(size_t) segona] - afinacio[(size_t) c])
                                                             : t + 12 - (afinacio[(size_t) segona] - afinacio[(size_t) c]);
                if (p.trast[(size_t) segona] < 0) continue;
                afegeix (p, (char) ('6' - c));
            }
        }
        else if (a.baix < 0 || a.baix == a.arrel)
        {
            auto net = a;
            net.inversio = 0;
            net.baix = -1;
            struct Forma1 { char lletra; int arrel; int corda; bool avall; };   // avall: la forma s'estén per sota de la fonamental
            static const Forma1 formes[] = { { 'C', 0, 1, true }, { 'A', 9, 1, false }, { 'G', 7, 0, true }, { 'E', 4, 0, false }, { 'D', 2, 2, false } };
            for (const auto& fm : formes)
            {
                // la forma de l'acord obert (C, Am, G7, Emaj7…) moguda amb celleta fins a la fonamental bona
                auto obert = net;
                obert.arrel = fm.arrel;
                Posicio p;
                for (auto& o : oberts)
                    if (o.acord[0] == fm.lletra && harmonia::llegeixAcord (o.acord) == obert)
                    {
                        const auto base = llegeixPosicio (o.pos);
                        const int d = pc (arrel - fm.arrel);
                        for (int s = 0; s < numCordes; ++s) p.trast[(size_t) s] = base.trast[(size_t) s] < 0 ? -1 : base.trast[(size_t) s] + d;
                        break;
                    }
                if (p.buida())
                {
                    // aquest tipus d'acord no té forma oberta amb aquesta lletra: la més còmoda a la mateixa zona
                    int r = pc (arrel - afinacio[(size_t) fm.corda]);
                    if (fm.avall && r < 3) r += 12;
                    p = fm.avall ? cercaFinestra (net, fm.corda, r, r - 3, r) : cercaFinestra (net, fm.corda, r, r, r + 3);
                }
                afegeix (p, fm.lletra);
            }
        }
        afegeix (deSempre, 0);
        std::stable_sort (v.begin(), v.end(), [] (const PosicioCaged& x, const PosicioCaged& y) { return altura (x.pos) < altura (y.pos); });
        return v;
    }

    PosicioCaged posicioCaged (const harmonia::AcordPad& a, Forma f, int pas)
    {
        const auto v = posicionsCaged (a, f);
        if (v.empty()) return { posicio (a, f), 0 };
        const auto deSempre = posicio (a, f);
        int i0 = 0;
        for (size_t i = 0; i < v.size(); ++i) if (v[i].pos == deSempre) { i0 = (int) i; break; }
        const int n = (int) v.size();
        return v[(size_t) (((i0 + pas) % n + n) % n)];
    }

    // ---- 1.143: altres afinacions i celleta ----
    const char* nomAfinacio (int quina) { return quina == 1 ? "Re obert (D A D F# A D)" : "Normal (E A D G B E)"; }
    std::array<int, numCordes> Afinat::cordes() const
    {
        auto r = quina == 1 ? std::array<int, numCordes> { 38, 45, 50, 54, 57, 62 } : afinacio;
        for (auto& x : r) x += celleta;
        return r;
    }
    Afinat afinatDe (const Pista& t) { return { std::clamp (t.guitarra.afinacio, 0, numAfinacions - 1), std::clamp (t.guitarra.celleta, 0, 11), t.guitarra.exacte }; }
    std::vector<int> notes (const Posicio& p, const Afinat& af)
    {
        const auto c = af.cordes();
        std::vector<int> r;
        for (size_t s = 0; s < numCordes; ++s) if (p.trast[s] >= 0) r.push_back (c[s] + p.trast[s]);
        return r;
    }

    namespace
    {
        /** L'acord que veuen els dits: el que sona, menys la celleta. */
        harmonia::AcordPad senseCelleta (harmonia::AcordPad a, int celleta)
        {
            if (a.buit() || celleta == 0) return a;
            a.arrel = pc (a.arrel - celleta);
            if (a.baix >= 0) a.baix = pc (a.baix - celleta);
            return a;
        }
        /** Els acords de Re obert que es fan servir més (vistos des de la celleta): la primera de cada línia és la d'entrada,
            amb cordes a l'aire que de vegades hi afegeixen una nota (Em → Em7, C → Cadd9…). */
        struct Obert1 { const char* acord; std::vector<const char*> pos; };
        const std::vector<Obert1>& reObert()
        {
            static const std::vector<Obert1> v = {
                { "D", { "000000", "000354", "12-12-12-12-12-12" } }, { "Dsus2", { "002302" } }, { "Dmaj7", { "000040" } }, { "D7", { "000030" } }, { "Dsus4", { "000100" } }, { "D6", { "000020" } }, { "Dm", { "000303" } },
                { "Em", { "222120", "222122" } }, { "Em7", { "222120" } }, { "F#m", { "444304", "444344" } }, { "F", { "333300", "333333" } },
                { "G", { "020120", "555500", "555555" } }, { "Gmaj7", { "555000", "554555" } }, { "Gm", { "x10110" } },
                { "A", { "x02342", "777700", "777777" } }, { "A7", { "x02142" } }, { "Asus4", { "x02300" } }, { "Asus2", { "x02322" } },
                { "Am", { "x02332" } }, { "Am7", { "x02132" } }, { "Bm", { "x20020", "999899" } }, { "Bm7", { "x20000" } }, { "C", { "x32130", "x32132" } } };
            return v;
        }
        bool exactaRel (const harmonia::AcordPad& a, const Posicio& p, const std::array<int, numCordes>& aire)
        {
            const auto iv = intervals (a);
            bool es[12] = {}, te[12] = {};
            for (int i : iv) es[pc (a.arrel + i)] = true;
            if (a.baix >= 0) es[pc (a.baix)] = true;
            for (size_t s = 0; s < numCordes; ++s)
                if (p.trast[s] >= 0) { const int n = pc (aire[s] + p.trast[s]); if (! es[n]) return false; te[n] = true; }
            for (size_t k = 0; k < iv.size(); ++k) if (! te[pc (a.arrel + iv[k])] && ! (iv.size() > 3 && iv[k] == 7) && ! (iv.size() > 4 && iv[k] == 2)) return false;
            return ! p.buida();
        }
        /** Les posicions exactes que es poden tocar: cada corda a l'aire (si és de l'acord) o entre «base» i base + 3. */
        std::vector<Posicio> cercaObert (const harmonia::AcordPad& a, const std::array<int, numCordes>& aire)
        {
            bool es[12] = {};
            for (int i : intervals (a)) es[pc (a.arrel + i)] = true;
            const int baix = a.baix >= 0 ? a.baix : a.arrel;
            es[pc (baix)] = true;
            std::vector<Posicio> r;
            for (int base = 1; base <= 12; ++base)
            {
                Posicio millor;
                double punts = 1.0e9;
                std::array<std::vector<int>, numCordes> op;
                for (size_t s = 0; s < numCordes; ++s)
                {
                    op[s].assign (1, -1);
                    if (es[pc (aire[s])]) op[s].push_back (0);
                    for (int t = base; t <= base + 3; ++t) if (es[pc (aire[s] + t)]) op[s].push_back (t);
                }
                std::array<size_t, numCordes> k {};
                for (;;)
                {
                    Posicio p;
                    int primera = -1, ultima = -1, quantes = 0, trepitjades = 0, mn = 99, mx = 0, aireN = 0;
                    bool forat = false, unisso = false;
                    std::set<int> sonen;
                    for (size_t s = 0; s < numCordes; ++s)
                    {
                        const int t = p.trast[s] = op[s][k[s]];
                        if (t < 0) continue;
                        if (primera < 0) primera = (int) s;
                        if (ultima >= 0 && (int) s != ultima + 1) forat = true;
                        ultima = (int) s;
                        ++quantes;
                        unisso = ! sonen.insert (aire[s] + t).second || unisso;
                        if (t == 0) ++aireN; else { ++trepitjades; mn = std::min (mn, t); mx = std::max (mx, t); }
                    }
                    int dits = trepitjades;
                    if (aireN == 0 && trepitjades > 0) { dits = 1; for (int t : p.trast) dits += t > mn; }
                    if (quantes >= 4 && ! forat && dits <= 4 && pc (aire[(size_t) primera] + p.trast[(size_t) primera]) == pc (baix) && exactaRel (a, p, aire))
                    {
                        const double x = -3.0 * quantes + 1.5 * dits - 1.0 * aireN + (unisso ? 5.0 : 0.0) + (trepitjades > 0 && mx - mn >= 3 ? 4.0 : 0.0);
                        if (x < punts - 1e-9) { punts = x; millor = p; }
                    }
                    int s = numCordes - 1;
                    while (s >= 0 && ++k[(size_t) s] >= op[(size_t) s].size()) k[(size_t) s--] = 0;
                    if (s < 0) break;
                }
                if (! millor.buida() && std::find (r.begin(), r.end(), millor) == r.end()) r.push_back (millor);
            }
            return r;
        }
        /** La posició amb la primera (i la segona) corda a l'aire, si la nota que hi afegeix hi queda bé (9a, 6a; en els
            menors, 7a i 4a) i no fa un semitò amb cap altra. */
        Posicio ambAire (const harmonia::AcordPad& a, const Posicio& p, const std::array<int, numCordes>& aire)
        {
            const auto iv = intervals (a);
            const bool menor = std::find (iv.begin(), iv.end(), 3) != iv.end();
            auto be = [&] (const Posicio& q)
            {
                for (size_t s = 4; s < numCordes; ++s)
                {
                    if (q.trast[s] != 0) continue;
                    const int i = pc (aire[s] - a.arrel);
                    const bool hiEs = std::find (iv.begin(), iv.end(), i) != iv.end();
                    if (! hiEs && ! (i == 2 || (menor ? i == 10 || i == 5 : i == 9))) return false;
                    for (size_t z = 0; z < numCordes; ++z)
                        if (z != s && q.trast[z] >= 0) if (const int d = pc (aire[z] + q.trast[z] - aire[s]); d == 1 || d == 11) return false;
                }
                bool te[12] = {};
                for (size_t z = 0; z < numCordes; ++z) if (q.trast[z] >= 0) te[pc (aire[z] + q.trast[z])] = true;
                for (int i : iv) if (i != 7 && ! te[pc (a.arrel + i)]) return false;
                return true;
            };
            for (int quines : { 3, 1, 2 })
            {
                auto q = p;
                if (quines & 1) q.trast[5] = 0;
                if (quines & 2) q.trast[4] = 0;
                if (! (q == p) && p.trast[4] >= 0 && p.trast[5] >= 0 && be (q)) return q;
            }
            return {};
        }
    }

    bool esExacta (const harmonia::AcordPad& a, const Posicio& p, const Afinat& af) { return exactaRel (a, p, af.cordes()); }

    std::vector<PosicioCaged> posicions (const harmonia::AcordPad& acord, Forma f, const Afinat& af, int* entrada)
    {
        if (entrada != nullptr) *entrada = 0;
        std::vector<PosicioCaged> v;
        if (acord.buit()) return v;
        const auto a = senseCelleta (acord, af.celleta);
        const auto aire = Afinat { af.quina, 0, false }.cordes();
        auto troba = [&] (const Posicio& p) { for (size_t i = 0; i < v.size(); ++i) if (v[i].pos == p) return (int) i; return 0; };
        if (af.quina == 0)
        {
            v = posicionsCaged (a, f);
            if (entrada != nullptr) *entrada = troba (posicio (a, f));
            return v;
        }
        Posicio primera, exacta;
        auto afegeix = [&] (const Posicio& p, char forma)
        {
            if (p.buida()) return;
            for (int t : p.trast) if (t > 15) return;
            for (auto& x : v) if (x.pos == p) return;
            v.push_back ({ p, forma });
            if (primera.buida()) primera = p;
        };
        const int arrel = pc (a.arrel);
        if (f != Forma::Oberts)
        {
            // powerchords i octaves: la segona corda és la que queda més a prop
            const int des = f == Forma::Power ? 7 : 12;
            for (int c = f == Forma::OctavesAgudes ? 2 : 0; c <= 3; ++c)
            {
                const int t = pc (arrel - aire[(size_t) c]);
                Posicio millor;
                int lluny = 5;
                for (int s = c + 1; s < numCordes; ++s)
                    if (const int t2 = t + des - (aire[(size_t) s] - aire[(size_t) c]); t2 >= 0 && std::abs (t2 - t) < lluny)
                    {
                        lluny = std::abs (t2 - t);
                        millor = {};
                        millor.trast[(size_t) c] = t;
                        millor.trast[(size_t) s] = t2;
                    }
                afegeix (millor, (char) ('6' - c));
            }
            std::stable_sort (v.begin(), v.end(), [] (const PosicioCaged& x, const PosicioCaged& y) { return altura (x.pos) < altura (y.pos); });
            // d'entrada, la que té la fonamental a la corda més greu sense passar del trast 6
            primera = {};
            for (char c : { '6', '5', '4', '3' }) for (auto& x : v) if (primera.buida() && x.forma == c && *std::max_element (x.pos.trast.begin(), x.pos.trast.end()) <= 7) primera = x.pos;
        }
        else
        {
            if (a.baix < 0 || a.baix == a.arrel)
            {
                auto net = a;
                net.inversio = 0; net.baix = -1;
                for (auto& o : reObert())
                    if (harmonia::llegeixAcord (o.acord[0] ? o.acord : "") == net)
                        for (auto* t : o.pos) afegeix (llegeixPosicio (t), 0);
            }
            const auto trobades = cercaObert (a, aire);
            if (primera.buida() && ! trobades.empty())
                for (auto& p : trobades) if (*std::max_element (p.trast.begin(), p.trast.end()) <= 7) if (const auto q = ambAire (a, p, aire); ! q.buida()) { afegeix (q, 0); break; }
            for (auto& p : trobades) afegeix (p, 0);
            for (auto& x : v) if (exacta.buida() && exactaRel (a, x.pos, aire)) exacta = x.pos;
            std::stable_sort (v.begin(), v.end(), [] (const PosicioCaged& x, const PosicioCaged& y) { return altura (x.pos) < altura (y.pos); });
        }
        if (entrada != nullptr) *entrada = troba (af.exacte && ! exacta.buida() ? exacta : primera);
        return v;
    }

    PosicioCaged posicioPas (const harmonia::AcordPad& a, Forma f, int pas, const Afinat& af)
    {
        if (af.normal()) return pas == 0 ? PosicioCaged { posicio (a, f), 0 } : posicioCaged (a, f, pas);
        // es demana moltes vegades seguides (cada canvi del projecte): es recorda
        static thread_local std::map<std::string, std::pair<std::vector<PosicioCaged>, int>> memoria;
        const auto clau = harmonia::textPad (a) + "|" + std::to_string (a.inversio) + "|" + std::to_string ((int) f) + "|" + std::to_string (af.quina) + "|" + std::to_string (af.celleta) + (af.exacte ? "e" : "");
        auto it = memoria.find (clau);
        if (it == memoria.end())
        {
            if (memoria.size() > 600) memoria.clear();
            int e = 0;
            auto v = posicions (a, f, af, &e);
            it = memoria.emplace (clau, std::make_pair (std::move (v), e)).first;
        }
        const auto& [v, e] = it->second;
        const int n = (int) v.size();
        return n == 0 ? PosicioCaged {} : v[(size_t) (((e + pas) % n + n) % n)];
    }

    std::vector<int> notes (const harmonia::AcordPad& a, Forma f, const Afinat& af, int pas)
    {
        const auto p = posicioPas (a, f, pas, af).pos;
        return p.buida() ? notes (a, f) : notes (p, af);
    }

    int celletaProposada (int tonica, bool menor, int quina)
    {
        const int t = pc (tonica + (menor ? 3 : 0));   // la major del mateix to
        if (quina != 1) return 0;
        return std::min (pc (t - 2), pc (t - 7));      // tocant en Re o en Sol
    }

    bool posicioA (const Projecte& p, const Pista& t, const Clip& c, long long tick, Posicio& pos, std::string& acord)
    {
        for (const auto& b : c.blocs)
        {
            if (tick < b.ini || tick >= b.ini + b.dur || ! b.tipus.empty() || b.silenciat) continue;
            for (const auto& a : acordsDe (p, t, c))
                if (tick >= a.ini && tick < a.fi)
                {
                    pos = posicioPas (harmonia::llegeixAcord (a.acord), llegeixForma (b.forma), a.pas, afinatDe (t)).pos;
                    acord = a.acord;
                    return ! pos.buida();
                }
        }
        return false;
    }

    int veuDe (const Clip& c, long long ini)
    {
        for (const auto& v : c.veus) if (v.ini == ini) return v.pas;
        return 0;
    }

    int mouVeu (Clip& c, long long ini, long long dur, int delta, int maxAbs)
    {
        auto limita = [maxAbs] (int p) { return maxAbs > 0 ? std::clamp (p, -maxAbs, maxAbs) : p; };
        delta = limita (delta);
        for (auto it = c.veus.begin(); it != c.veus.end(); ++it)
            if (it->ini == ini)
            {
                it->pas = limita (it->pas + delta);
                it->dur = dur;
                const int p = it->pas;
                if (p == 0) c.veus.erase (it);
                return p;
            }
        if (delta == 0 || dur <= 0) return 0;
        // els compassos no es trepitgen: si n'hi havia un altre al mateix tros (canvi de compàs o de tempo), fora
        std::erase_if (c.veus, [&] (const VeuCompas& v) { return v.ini < ini + dur && ini < v.ini + v.dur; });
        c.veus.push_back ({ ini, dur, delta });
        std::sort (c.veus.begin(), c.veus.end(), [] (const VeuCompas& x, const VeuCompas& y) { return x.ini < y.ini; });
        return delta;
    }

    void treuVeu (Clip& c, long long ini)
    {
        std::erase_if (c.veus, [ini] (const VeuCompas& v) { return v.ini == ini; });
    }

    namespace
    {
        // 1.119: els patrons de sèrie i, al darrere, els apresos per Mibase (es tornen a posar si canvia la biblioteca)
        // Les llistes d'abans no s'esborren mai (n'hi ha poques): una finestra oberta pot tenir punters als seus patrons.
        std::vector<std::unique_ptr<std::vector<Patro>>>& llistesVelles() { static std::vector<std::unique_ptr<std::vector<Patro>>> v; return v; }
        std::unique_ptr<std::vector<Patro>>& laLlistaTots() { static auto v = std::make_unique<std::vector<Patro>>(); return v; }
        std::vector<Patro>& elsTots() { return *laLlistaTots(); }
        std::vector<Patro>& elsApresos() { static std::vector<Patro> v; return v; }
        // 1.120: les variacions apreses (les parts de la cançó), pel seu id «x~tornada»
        std::vector<std::unique_ptr<std::map<std::string, Patro>>>& mapesVells() { static std::vector<std::unique_ptr<std::map<std::string, Patro>>> v; return v; }
        std::unique_ptr<std::map<std::string, Patro>>& elMapaVariacions() { static auto m = std::make_unique<std::map<std::string, Patro>>(); return m; }
        std::map<std::string, piano::Patro>& variacionsPianoApreses() { static std::map<std::string, piano::Patro> m; return m; }
        std::map<std::string, Patro>& cauVariacions();
        const std::vector<Patro>& deSerie();
    }

    const std::vector<Patro>& patrons()
    {
        auto& t = elsTots();
        if (t.empty()) { t = deSerie(); t.insert (t.end(), elsApresos().begin(), elsApresos().end()); }
        return t;
    }

    const std::vector<Patro>& apresos() { return elsApresos(); }
    void posaApresos (std::vector<Patro> v, std::vector<Patro> variacions, std::vector<piano::Patro> variacionsPiano)
    {
        auto igual = [] (const Patro& a, const Patro& b) { return a.id == b.id && a.nom == b.nom && a.grup == b.grup && a.passos == b.passos && a.pasTicks == b.pasTicks; };
        const auto& m = *elMapaVariacions();
        bool igualsVar = variacions.size() + variacionsPiano.size() == m.size() && variacionsPiano.size() == variacionsPianoApreses().size();
        for (size_t i = 0; igualsVar && i < variacions.size(); ++i)
            igualsVar = m.count (variacions[i].id) > 0 && igual (m.at (variacions[i].id), variacions[i]);
        for (size_t i = 0; igualsVar && i < variacionsPiano.size(); ++i)
        {
            auto it = variacionsPianoApreses().find (variacionsPiano[i].id);
            igualsVar = it != variacionsPianoApreses().end() && it->second.dreta == variacionsPiano[i].dreta && it->second.grup == variacionsPiano[i].grup
                        && it->second.gate == variacionsPiano[i].gate && it->second.nom == variacionsPiano[i].nom;
        }
        if (igualsVar && v.size() == elsApresos().size() && std::equal (v.begin(), v.end(), elsApresos().begin(), igual))
            return;   // no ha canviat res
        mapesVells().push_back (std::move (elMapaVariacions()));
        elMapaVariacions() = std::make_unique<std::map<std::string, Patro>>();
        for (auto& x : variacions) (*elMapaVariacions())[x.id] = std::move (x);
        variacionsPianoApreses().clear();
        for (auto& x : variacionsPiano) variacionsPianoApreses()[x.id] = std::move (x);
        elsApresos() = std::move (v);
        llistesVelles().push_back (std::move (laLlistaTots()));
        laLlistaTots() = std::make_unique<std::vector<Patro>>();
        cauVariacions().clear();
    }

    namespace {
    const std::vector<Patro>& deSerie()
    {
        static const std::vector<Patro> llista = []
        {
            struct Def { const char* id; const char* grup; const char* nom; const char* compas; long long pas; const char* passos; double ms; int cresc; };
            static const char* const B = "Bàsics";
            static const char* const R1 = "Rock elèctric: powerchords";
            static const char* const R2 = "Rock elèctric: galops, metall i ternaris";
            static const char* const R3 = "Rock elèctric: octaves";
            static const char* const R4 = "Rock elèctric: boogie i dit lliure (6a i 7a)";
            static const char* const G1 = "Pop, rock i indie";
            static const char* const G2 = "Funk, percussiu i apagats";
            static const char* const G3 = "Ternaris (3/4, 6/8, 12/8)";
            static const char* const G4 = "Fingerpicking";
            static const char* const G5 = "Llatins i flamenc";
            static const char* const G6 = "Prog i metal (5/4, 7/8)";
            static const char* const V1 = "Apagats: pop rock clàssic";
            static const char* const V2 = "Apagats: pop modern i indie";
            static const char* const V3 = "Apagats: balades i ternaris";
            static const char* const C1 = "Cançons: pop i acústic";
            static const char* const C2 = "Cançons: rock i indie";
            static const char* const C3 = "Cançons: llatines i clàssics";
            static const char* const F2 = "Fingerpicking: arpegis";       // 0.45
            static const char* const K1 = "Folk modern";
            const Def defs[] = {
                // ---- els de la 0.29 (no es canvien: els projectes ja els fan servir) ----
                { "un",         B, "Un sol rasgueig",            "",    0,   "D", 0, 0 },
                { "negres",     B, "Negres avall",               "4/4", 480, "D> . D . D . D .", 0, 0 },
                { "corxeres",   B, "Corxeres avall",             "4/4", 480, "D> D D D D> D D D", 0, 0 },
                { "seguit",     B, "Avall i amunt seguit",       "4/4", 480, "D> U D U D> U D U", 0, 0 },
                { "folk",       B, "Folk / pop",                 "4/4", 480, "D> . D U . U D U", 0, 0 },
                { "balada",     B, "Balada",                     "4/4", 480, "D> . D . . U D U", 0, 0 },
                { "percussiu",  B, "Percussiu",                  "4/4", 480, "D> . X U . U X U", 0, 0 },
                { "rock",       B, "Rock apagat",                "4/4", 480, "D> D X U D> D X U", 0, 0 },
                { "contratemps",B, "Contratemps",                "4/4", 480, "_ D> _ D> _ D> _ D>", 0, 0 },
                { "balada16",   B, "Balada 1/16",                "4/4", 240, "D> . . . D . D U . U D U D . D U", 0, 0 },
                { "funk",       B, "Funk 1/16",                  "4/4", 240, "D> . X U X U D . X U D> U X U X U", 0, 0 },
                { "vals",       B, "Vals (3/4)",                 "3/4", 480, "D> . D U D U", 0, 0 },
                { "accents",    B, "Accents i síncopa",          "4/4", 480, "D D> . U U D> U .", 0, 0 },
                { "poprock",    B, "Pop/rock estàndard",         "4/4", 480, "D . D U . U D U", 0, 0 },
                { "funkyx",     B, "Funky amb apagats",          "4/4", 480, "D U X U X U D U", 0, 0 },
                { "polzerasg",  B, "Polze + rasgueig (2/4)",     "2/4", 240, "[p] [a] [m] [i] D . U .", 0, 0 },
                // ---- Catàleg de 50 rasguejos moderns ----
                { "m01", G1, "Universal Pop",               "4/4", 480, "D . D U . U D U", 4, 0 },
                { "m02", G1, "Quatre a terra",              "4/4", 480, "D> . D> . D> . D> U", 0, 0 },
                { "m03", G1, "Corxeres seguides",           "4/4", 480, "D U D> U D U D> U", 3, 0 },
                { "m04", G1, "Indie rock",                  "4/4", 480, "D> . D U D U D U", 0, 0 },
                { "m05", G1, "Folk empès",                  "4/4", 480, "D . D . . U D U", 0, 0 },
                { "m06", G1, "Himne pop sincopat",          "4/4", 480, "D D> u . u D> u .", 0, 0 },
                { "m07", G1, "Balada suau",                 "4/4", 480, "d . . u d . . u", 12, 0 },
                { "m08", G1, "Alt-pop 1/16",                "4/4", 240, "D . D U U D . U", 0, 0 },
                { "m09", G1, "Power chords avall",          "4/4", 480, "D> D D D D> D D D", 0, 0 },
                { "m10", G1, "Foguera clàssic",             "4/4", 480, "D . D U D . D U", 0, 0 },
                { "m11", G1, "Indie botant",                "4/4", 480, "D U(t) . U(t) D U(t) . U(t)", 0, 0 },
                { "m12", G1, "Ràdio acústic",               "4/4", 480, "D . D U . u . u", 0, 0 },
                { "m13", G1, "Estrofa que creix",           "4/4", 480, "D . D . D U D U", 0, 30 },
                { "m14", G1, "Moviment 1/16",               "4/4", 240, "D U D U D . D U D U D U D . D U", 2, 0 },
                { "m15", G1, "Disco acústic",               "4/4", 480, ". U(t)! . U(t)! . U(t)! . U(t)!", 0, 0 },
                { "m16", G1, "Balada a mig temps",          "4/4", 480, "D . . . D> . U .", 0, 0 },
                { "m17", G1, "Tornada amb energia",         "4/4", 480, "D U D U D> U D U", 0, 0 },
                { "m18", G1, "Britpop",                     "4/4", 480, "D . D U D D U .", 0, 0 },
                { "m19", G2, "Funk scratch",                "4/4", 240, "D U X U D U X U", 0, 0 },
                { "m20", G2, "Estrofa rock amb palm",       "4/4", 480, "PD PD PD PD PD PD D U", 0, 0 },
                { "m21", G2, "Slap de caixa",               "4/4", 480, "D . S> . D . S> U", 0, 0 },
                { "m22", G2, "Funk 1/16 picat",             "4/4", 240, "D> X U x X D x U D> X U x X D x U", 0, 0 },
                { "m23", G2, "Pop acústic percussiu",       "4/4", 480, "D U(t) S U(t) . U(t) S U(t)", 0, 0 },
                { "m24", G2, "Clave llatina 3-3-2",         "4/4", 480, "D>! . . D>! . . D>! .", 0, 0 },
                { "m25", G2, "Reggae (skank)",              "4/4", 480, "_ D! _ D! _ D! _ D!", 2, 0 },
                { "m26", G2, "Reggaeton acústic",           "4/4", 480, "D> . . U> D . U> .", 0, 0 },
                { "m27", G2, "Arpegi funk apagat",          "4/4", 480, "X x D> x X x D> U", 0, 0 },
                { "m28", G2, "Country boom-chick",          "4/4", 480, "D(b) . D(t) . D(b) . D(t) .", 0, 0 },
                { "m29", G2, "Country baix i rasgueig",     "4/4", 480, "D(b) U D(t) U D(b) U D(t) U", 0, 0 },
                { "m30", G3, "Vals acústic",                "3/4", 480, "D(b)> . D(t) . D(t) .", 0, 0 },
                { "m31", G3, "Vals pop modern",             "3/4", 480, "D> . D u D u", 0, 0 },
                { "m32", G3, "Folk en 3/4",                 "3/4", 480, "D> U D U D U", 0, 0 },
                { "m33", G3, "Balada lenta 6/8",            "6/8", 240, "D> . D . D . D> . D . D .", 0, 0 },
                { "m34", G3, "6/8 arpegiat",                "6/8", 240, "D> U D U D U D> U D U D U", 5, 0 },
                { "m35", G3, "Blues soul 12/8",             "12/8",480, "D> . . D> . . D> . . D> . .", 0, 0 },
                { "m36", G4, "Travis picking",              "4/4", 480, "[p] [i] [p2] [m] [p] [i] [p2] [m]", 0, 0 },
                { "m37", G4, "Arpegi folk 1/16",            "4/4", 240, "[p] [i] [m] [a] [m] [i] [p] [i]", 0, 0 },
                { "m38", G4, "Pima + rasgueig (2/4)",       "2/4", 240, "[p] [a] [m] [i] D . U .", 0, 0 },
                { "m39", G4, "Clawhammer indie",            "4/4", 480, "[pc] . [pl] . [pc] . [pl] .", 0, 0 },
                { "m40", G4, "Arpegi lent 6/8",             "6/8", 480, "[p] [i] [m] [a] [m] [i]", 0, 0 },
                { "m41", G5, "Bossa nova (2/4)",            "2/4", 240, "[p] . [pl] [p] . [pl] . [pl]", 0, 0 },
                { "m42", G5, "Rumba catalana",              "4/4", 480, "D S U D S U D U", 2, 0 },
                { "m43", G5, "Rasgueado flamenc",           "4/4", 480, "[r] . D> . [r] . D> U", 0, 0 },
                { "m44", G5, "Balada pop espanyola",        "4/4", 480, "D> . D U X U D U", 0, 0 },
                { "m45", G6, "5/4 (3 + 2)",                 "5/4", 480, "D> . D U D . D> . D U", 0, 0 },
                { "m46", G6, "7/8 (2 + 2 + 3)",             "7/8", 480, "D> U D> U D> U D", 0, 0 },
                { "m47", G6, "Chug metal 1/16",             "4/4", 240, "PD PD PD PD D> PD PD PD", 0, 0 },
                { "m48", G6, "Djent sincopat",              "4/4", 480, "D> PD PD D> PD D> PD PD", 0, 0 },
                { "m49", G6, "Post-rock (swell)",           "4/4", 480, "d . . . . . . .", 30, 0 },
                { "m50", G6, "Math-rock amb tapping",       "4/4", 480, "D U [tap] U D [tap] U D", 0, 0 },
                // ---- Volum 2: 50 rasguejos pop/rock i apagats ----
                { "v51", V1, "Estrofa amb palm",            "4/4", 480, "PD PD PD PD PD PD D> U", 0, 0 },
                { "v52", V1, "Pop rock amb notes mortes",   "4/4", 480, "D . X U . U X U", 0, 0 },
                { "v53", V1, "Palm 1/16 bombejant",         "4/4", 240, "PD PU PD PU D> PU PD PU PD PU PD PU D> PU PD PU", 0, 0 },
                { "v54", V1, "Pop acústic amb slap",        "4/4", 480, "D u S u . u S u", 0, 0 },
                { "v55", V1, "Power pop dels 80",           "4/4", 480, "D . PD U D PD D U", 0, 0 },
                { "v56", V1, "Funk pop scratch",            "4/4", 240, "D x X U D x X U", 0, 0 },
                { "v57", V1, "Himne rock 3-3-2",            "4/4", 480, "D> PD PD D> PD PD D> PD", 0, 0 },
                { "v58", V1, "Indie: del palm a obert",     "4/4", 480, "PD . PD . D U X U", 0, 0 },
                { "v59", V1, "Acústic percussiu",           "4/4", 480, "D . S U PD U S U", 0, 0 },
                { "v60", V1, "Alt-rock amb notes mortes",   "4/4", 480, "D X D X D X D U", 0, 0 },
                { "v61", V1, "Pop suau apagat",             "4/4", 480, "PD PU PD PU D . . .", 0, 0 },
                { "v62", V1, "Punk: palm i explosió",       "4/4", 480, "PD PD PD PD D> D> D> D>", 0, 0 },
                { "v63", V1, "Pop apagat sincopat",         "4/4", 480, "D PD . PU D X . U", 0, 0 },
                { "v64", V1, "Dance pop picat",             "4/4", 480, "X D! X D! X D! X D!", 0, 0 },
                { "v65", V1, "Soft rock amb palm",          "4/4", 480, "PD . PD PU . PU D U", 0, 0 },
                { "v66", V1, "Funk-rock staccato",          "4/4", 240, "D! X X X D! X X X D! X X X D! U X X", 0, 0 },
                { "v67", V1, "Folk-rock amb slap",          "4/4", 480, "D U S . D U S .", 0, 0 },
                { "v68", V1, "Acústic amb palm al baix",    "4/4", 480, "PD U PD U PD U D U", 0, 0 },
                { "v69", V2, "Indie disco scratch",         "4/4", 480, "X D x D X D x D", 0, 0 },
                { "v70", V2, "Palm que creix",              "4/4", 480, "PD PD PD PD PD PD PD PD", 0, 60 },
                { "v71", V2, "Pop-punk: obre i apaga",      "4/4", 480, "D> PD PD D> PD PD D> D>", 0, 0 },
                { "v72", V2, "Pop amb slap i amunt",        "4/4", 480, "D . S . U D S .", 0, 0 },
                { "v73", V2, "Funk acústic de notes mortes","4/4", 480, "D x X x D x D U", 2, 0 },
                { "v74", V2, "Synth-pop apagat",            "4/4", 480, "PD PD . PU PD PD . PU", 0, 0 },
                { "v75", V2, "Britrock: amunts apagats",    "4/4", 480, "D PU D PU D PU D PU", 0, 0 },
                { "v76", V2, "Pop sincopat amb nota morta", "4/4", 480, "D . X U . U X .", 0, 0 },
                { "v77", V2, "Country pop modern",          "4/4", 480, "PD(b) D(t) PD(b) D(t) PD(b) D(t) D U", 0, 0 },
                { "v78", V2, "Garage rock",                 "4/4", 480, "X X D> X X X D> U", 0, 0 },
                { "v79", V2, "Ambient apagat",              "4/4", 480, "Pd . . Pu . . D .", 0, 0 },
                { "v80", V2, "Chug 1/16 amb accents",       "4/4", 240, "PD PU PD PU PD PU D> PU PD PU PD PU PD PU D> PU", 0, 0 },
                { "v81", V2, "Pop-funk staccato",           "4/4", 480, ". D! . X . D! . X", 0, 0 },
                { "v82", V2, "Redoble acústic",             "4/4", 240, "D S U S D S U S", 0, 0 },
                { "v83", V2, "Onada post-punk",             "4/4", 480, "PD PD D> PD PD PD D> PD", 0, 0 },
                { "v84", V2, "Bot acústic apagat",          "4/4", 480, "PD . U PD . U PD U", 0, 0 },
                { "v85", V2, "Rock dur amb notes mortes",   "4/4", 480, "D> X X D> X X D> D>", 0, 0 },
                { "v86", V3, "Balada rock 6/8 apagada",     "6/8", 480, "PD PD PD D> U U", 0, 0 },
                { "v87", V3, "Vals pop apagat (3/4)",       "3/4", 480, "PD(b) . D(t) X D(t) X", 0, 0 },
                { "v88", V3, "Balada 6/8 amb slap",         "6/8", 240, "D . . S . . D . U S . .", 0, 0 },
                { "v89", V3, "Estrofa lenta 12/8",          "12/8",480, "PD . . PD . . D> . . PD . .", 0, 0 },
                { "v90", V3, "Funk-pop 1/16 scratch",       "4/4", 240, "D> X X U X D X X D> X X U X D X X", 0, 0 },
                { "v91", V3, "Percussiu en 3/4",            "3/4", 480, "D U S> U D U", 0, 0 },
                { "v92", V3, "Arpegi pop apagat",           "4/4", 480, "PD PU PD PU PD PU PD U", 0, 0 },
                { "v93", V3, "Chug alt-rock",               "4/4", 480, "PD PD X D> PD PD X D>", 0, 0 },
                { "v94", V3, "Pop amb palm i slap",         "4/4", 480, "D PD S PU D PD S PU", 0, 0 },
                { "v95", V3, "Rock sincopat amb slap",      "4/4", 480, "D . S U . U S U", 0, 0 },
                { "v96", V3, "Indie amb octaves",           "4/4", 480, "PD PD D PD PD PD D PD", 0, 0 },
                { "v97", V3, "Grunge dels 90",              "4/4", 240, "D> X x D X x D> X x D X x D U . .", 0, 0 },
                { "v98", V3, "Pop staccato",                "4/4", 480, "PD! . PD! . PD! . PD! .", 0, 0 },
                { "v99", V3, "Onada percussiva",            "4/4", 480, "D U X U PD U X U", 0, 0 },
                { "v100",V3, "Híbrid pop-rock",             "4/4", 480, "D> PD S U D PD S U", 0, 0 },
                // ---- Volum 3: 50 cançons ----
                { "c01", C1, "Riptide (Vance Joy)",                     "4/4", 480, "D . D U . U D U", 2, 0 },
                { "c02", C1, "Good 4 U (Olivia Rodrigo)",               "4/4", 480, "PD PD PD PD PD PD D> U", 0, 0 },
                { "c03", C1, "Shape of You (Ed Sheeran)",               "4/4", 480, "D . S> . U D S> .", 0, 0 },
                { "c04", C1, "Wonderwall (Oasis)",                      "4/4", 240, "D . D U . U D U D U D U D U D U", 4, 0 },
                { "c05", C1, "As It Was (Harry Styles)",                "4/4", 480, "PD PU PD PU D> PU PD PU", 0, 0 },
                { "c06", C1, "Stick Season (Noah Kahan)",               "4/4", 480, "PD(b) D(t) PD(b) D(t) PD(b) D(t) D U", 0, 0 },
                { "c07", C1, "You Belong With Me (Taylor Swift)",       "4/4", 480, "D u D> u D u D> u", 0, 0 },
                { "c08", C1, "Boulevard of Broken Dreams (Green Day)",  "4/4", 480, "D> . D . D . D .", 0, 0 },
                { "c09", C1, "Flowers (Miley Cyrus)",                   "4/4", 480, "PD . D U PD . D U", 0, 0 },
                { "c10", C1, "Counting Stars (OneRepublic)",            "4/4", 480, "D . D U S U D U", 3, 0 },
                { "c11", C1, "Shallow (Gaga i Cooper)",                 "4/4", 480, "D(b) . D U D(b) . D U", 0, 0 },
                { "c12", C1, "Yellow (Coldplay)",                       "4/4", 480, "D . D U D D D U", 6, 0 },
                { "c13", C1, "Zombie (The Cranberries)",                "4/4", 480, "D U D U D> U D U", 0, 0 },
                { "c14", C1, "Riptide, pont (Vance Joy)",               "4/4", 480, "D> . D> . D> . D> .", 0, 0 },
                { "c15", C1, "Perfect (Ed Sheeran)",                    "12/8",480, "D> . . D . . D> . . D . .", 8, 0 },
                { "c16", C1, "Sweater Weather (The Neighbourhood)",     "4/4", 480, "PD PD X PD PD PD X PD", 0, 0 },
                { "c17", C1, "Havana (Camila Cabello)",                 "4/4", 480, "D! . . U! D! . U! .", 0, 0 },
                { "c18", C2, "Mr. Brightside (The Killers)",            "4/4", 240, "D U D U D U D U D U D U D U D U", 2, 0 },
                { "c19", C2, "Ho Hey (The Lumineers)",                  "4/4", 480, "D> . D> . D U D .", 0, 0 },
                { "c20", C2, "Dani California (RHCP)",                  "4/4", 480, "D . X U X U D U", 2, 0 },
                { "c21", C2, "Sex on Fire (Kings of Leon)",             "4/4", 480, "PD PD PD PD PD PD PD PD", 0, 0 },
                { "c22", C2, "Good Riddance (Green Day)",               "4/4", 480, "D(b) . D U . U D U", 0, 0 },
                { "c23", C2, "Drivers License (Olivia Rodrigo)",        "4/4", 480, "d . d . d . d .", 0, 0 },
                { "c24", C2, "Kill Bill (SZA)",                         "4/4", 480, "D . PD u . u PD u", 0, 0 },
                { "c25", C2, "Shut Up and Dance (Walk the Moon)",       "4/4", 240, "PD PU PD PU PD PU PD PU", 0, 0 },
                { "c26", C2, "Believer (Imagine Dragons)",              "12/8",480, "D . . S> . . D . . S> . .", 0, 0 },
                { "c27", C2, "Killing in the Name (RATM)",              "4/4", 480, "D> X PD D> X PD D> X", 0, 0 },
                { "c28", C2, "Superheroes (The Script)",                "4/4", 480, "D . D U D U D U", 0, 0 },
                { "c29", C2, "Love Yourself (Justin Bieber)",           "4/4", 480, "D . S . D . S .", 0, 0 },
                { "c30", C2, "Creep (Radiohead)",                       "4/4", 480, "D . D . D U D U", 0, 0 },
                { "c31", C2, "Stolen Dance (Milky Chance)",             "4/4", 480, "PD . X U PD . X U", 0, 0 },
                { "c32", C2, "Take Me to Church (Hozier)",              "6/8", 240, "D . D . D . D> . . . . .", 5, 0 },
                { "c33", C2, "Budapest (George Ezra)",                  "4/4", 480, "D U X U D U X U", 0, 0 },
                { "c34", C2, "Shivers (Ed Sheeran)",                    "4/4", 480, "D! . . U! S . U! .", 0, 0 },
                { "c35", C3, "Despacito (Luis Fonsi)",                  "4/4", 480, "D>! . . U>! D! . U>! .", 0, 0 },
                { "c36", C3, "Uptown Funk (Mark Ronson)",               "4/4", 240, ". D(t)! X U(t) . D(t)! X U(t)", 1, 0 },
                { "c37", C3, "Bailando (Enrique Iglesias)",             "4/4", 480, "D S U D S U D U", 2, 0 },
                { "c38", C3, "Hotel California (Eagles)",               "4/4", 480, "D . D U PD U D U", 5, 0 },
                { "c39", C3, "Fast Car (Tracy Chapman)",                "4/4", 480, "[pc] . [pl] . [pc] . [pl] .", 0, 0 },
                { "c40", C3, "La Camisa Negra (Juanes)",                "4/4", 480, "D X U D X U D U", 0, 0 },
                { "c41", C3, "Free Fallin' (Tom Petty)",                "4/4", 480, "D . . D D . D .", 0, 0 },
                { "c42", C3, "Cold Heart (Elton John i Dua Lipa)",      "4/4", 480, ". D! . D! . D! . D!", 0, 0 },
                { "c43", C3, "Over the Rainbow (IZ)",                   "4/4", 480, "d . d u d . d u", 10, 0 },
                { "c44", C3, "Crazy Little Thing Called Love (Queen)",  "4/4", 480, "D . D! U . U D! .", 0, 0 },
                { "c45", C3, "Let Her Go (Passenger)",                  "4/4", 480, "D(b) [i] [m] [a] D U D U", 0, 0 },
                { "c46", C3, "No Woman No Cry (Bob Marley)",            "4/4", 480, "_ D! _ U! _ D! _ U!", 0, 0 },
                { "c47", C3, "More Than Words (Extreme)",               "4/4", 480, "[pc] . S . [pl] . S .", 0, 0 },
                { "c48", C3, "Smooth (Santana)",                        "4/4", 480, "D . X U D X U D", 2, 0 },
                { "c49", C3, "I'm Yours (Jason Mraz)",                  "4/4", 480, ". D S u . D S u", 0, 0 },
                { "c50", C3, "Dust in the Wind (Kansas)",               "4/4", 240, "[p] [i] [m] [p] [a] [i] [m] [i]", 0, 0 },
                // ---- 0.45: 50 arpegis de fingerpicking i 50 ritmes de folk modern ----
                { "f01", F2, "Arpegi ascendent", "4/4", 480, "[p] [i] [m] [a] [p] [i] [m] [a]", 0, 0 },
                { "f02", F2, "Arpegi descendent", "4/4", 480, "[p] [a] [m] [i] [p] [a] [m] [i]", 0, 0 },
                { "f03", F2, "Anar i tornar", "4/4", 480, "[p] [i] [m] [a] [m] [i] [m] [i]", 0, 0 },
                { "f04", F2, "PIMA amb baix alternat", "4/4", 480, "[p] [i] [m] [a] [p2] [i] [m] [a]", 0, 0 },
                { "f05", F2, "Baix i pessic", "4/4", 480, "[p] [pl] [p2] [pl] [p] [pl] [p2] [pl]", 0, 0 },
                { "f06", F2, "Balada arpegiada", "4/4", 480, "[p] . [i] [m] [a] . [m] [i]", 0, 0 },
                { "f07", F2, "Baix, dit, pessic", "4/4", 480, "[p] [i] [pl] [i] [p2] [i] [pl] [i]", 0, 0 },
                { "f08", F2, "Travis bàsic", "4/4", 480, "[p] [i] [p2] [m] [p] [i] [p2] [m]", 0, 0 },
                { "f09", F2, "Travis amb pessic", "4/4", 480, "[pc] . [p2] [i] [p] [m] [p2] [i]", 0, 0 },
                { "f10", F2, "Travis sincopat", "4/4", 480, "[p] . [p2] [i] . [m] [p2] [i]", 0, 0 },
                { "f11", F2, "Rodó de tres", "4/4", 480, "[p] [i] [m] [p] [i] [m] [p] [i]", 0, 0 },
                { "f12", F2, "Rodó de tres invers", "4/4", 480, "[p] [m] [i] [p] [m] [i] [p] [m]", 0, 0 },
                { "f13", F2, "De fora cap a dins", "4/4", 480, "[p] [a] [i] [m] [p] [a] [i] [m]", 0, 0 },
                { "f14", F2, "De dins cap a fora", "4/4", 480, "[p] [m] [a] [i] [p] [m] [a] [i]", 0, 0 },
                { "f15", F2, "Baix caminant", "4/4", 480, "[p] [i] [p2] [i] [p] [m] [p2] [m]", 0, 0 },
                { "f16", F2, "Pessic i arpegi", "4/4", 480, "[pc] [i] [m] [a] [pc] [i] [m] [a]", 0, 0 },
                { "f17", F2, "Cançó de bressol", "4/4", 480, "[p] . [m] . [i] . [m] .", 0, 0 },
                { "f18", F2, "Folk als dits", "4/4", 480, "[p] [m] [p2] [i] [p] [m] [p2] [a]", 0, 0 },
                { "f19", F2, "Arpegi obert", "4/4", 480, "[p] . [i] . [m] [a] [m] [i]", 0, 0 },
                { "f20", F2, "Urpa suau", "4/4", 480, "[p] [pl] . [p2] [pl] . [p] [pl]", 0, 0 },
                { "f21", F2, "PIMA en semicorxeres", "4/4", 240, "[p] [i] [m] [a] [p] [i] [m] [a] [p] [i] [m] [a] [p] [i] [m] [a]", 0, 0 },
                { "f22", F2, "Ones", "4/4", 240, "[p] [i] [m] [a] [m] [i] [p] [i] [m] [a] [m] [i] [p] [i] [m] [i]", 0, 0 },
                { "f23", F2, "Travis ràpid", "4/4", 240, "[p] [i] [p2] [m] [p] [i] [p2] [m] [p] [i] [p2] [a] [p] [i] [p2] [m]", 0, 0 },
                { "f24", F2, "Travis amb melodia", "4/4", 240, "[pc] . [p2] [i] [p] [m] [p2] . [p] [a] [p2] [i] [p] [m] [p2] [i]", 0, 0 },
                { "f25", F2, "Cascada", "4/4", 240, "[p] [a] [m] [i] [a] [m] [i] [m] [p] [a] [m] [i] [a] [m] [i] [m]", 0, 0 },
                { "f26", F2, "Rodons 3-3-3-3-4", "4/4", 240, "[p] [i] [m] [p] [i] [m] [p] [i] [m] [p] [i] [m] [p] [i] [m] [a]", 0, 0 },
                { "f27", F2, "Baix quiet", "4/4", 240, "[p] [i] [m] [i] [a] [i] [m] [i] [p] [i] [m] [i] [a] [i] [m] [i]", 0, 0 },
                { "f28", F2, "Arpegi amb respir", "4/4", 240, "[p] [i] [m] [a] . [m] [i] . [p2] [i] [m] [a] . [m] [i] .", 0, 0 },
                { "f29", F2, "Roll de banjo", "4/4", 240, "[p] [i] [m] [p] [i] [m] [p] [m] [p] [i] [m] [p] [i] [m] [p] [m]", 0, 0 },
                { "f30", F2, "Polze i tres dits", "4/4", 240, "[p] [m] [i] [p] [a] [m] [i] [m] [p] [m] [i] [p] [a] [m] [i] [m]", 0, 0 },
                { "f31", F2, "Trèmolo clàssic", "4/4", 240, "[p] [a] [m] [i] [p] [a] [m] [i] [p2] [a] [m] [i] [p] [a] [m] [i]", 0, 0 },
                { "f32", F2, "Pessics a temps", "4/4", 240, "[pc] [i] [m] [i] [pc] [i] [m] [i] [pc] [i] [a] [i] [pc] [i] [m] [i]", 0, 0 },
                { "f33", F2, "Arpegi llarg", "4/4", 240, "[p] . [i] . [m] . [a] . [m] . [i] . [m] . [i] .", 0, 0 },
                { "f34", F2, "Sincopat modern", "4/4", 240, "[p] . [i] [m] . [a] . [m] [p2] . [i] [m] . [a] [m] [i]", 0, 0 },
                { "f35", F2, "Baix doble", "4/4", 240, "[p] [p2] [i] [m] [p] [p2] [a] [m] [p] [p2] [i] [m] [p] [p2] [a] [m]", 0, 0 },
                { "f36", F2, "Vals arpegiat", "3/4", 480, "[p] [i] [m] [a] [m] [i]", 0, 0 },
                { "f37", F2, "Vals amb pessic", "3/4", 480, "[p] [pl] [pl] [p2] [pl] [pl]", 0, 0 },
                { "f38", F2, "Vals obert", "3/4", 480, "[p] . [i] [m] [a] [m]", 0, 0 },
                { "f39", F2, "Vals descendent", "3/4", 480, "[p] [a] [m] [i] [m] [a]", 0, 0 },
                { "f40", F2, "Vals de bressol", "3/4", 480, "[p] [i] [m] [p2] [i] [m]", 0, 0 },
                { "f41", F2, "Vals ràpid", "3/4", 240, "[p] [i] [m] [a] [m] [i] [p2] [i] [m] [a] [m] [i]", 0, 0 },
                { "f42", F2, "6/8 clàssic", "6/8", 480, "[p]> [i] [m] [a]> [m] [i]", 0, 0 },
                { "f43", F2, "6/8 balada", "6/8", 480, "[p]> . [i] [m]> [a] [m]", 0, 0 },
                { "f44", F2, "6/8 amb baix alternat", "6/8", 480, "[p]> [m] [i] [p2]> [m] [i]", 0, 0 },
                { "f45", F2, "6/8 amb pessic", "6/8", 480, "[pc]> [i] [m] [p2] [i] [m]", 0, 0 },
                { "f46", F2, "6/8 de taverna", "6/8", 480, "[p]> [i] [a] [p2]> [m] [a]", 0, 0 },
                { "f47", F2, "12/8 arpegiat", "12/8", 480, "[p] [i] [m] [a] [m] [i] [p2] [i] [m] [a] [m] [i]", 0, 0 },
                { "f48", F2, "12/8 lent", "12/8", 480, "[p]> . [i] [m] . [a] [p2]> . [i] [m] . [a]", 0, 0 },
                { "f49", F2, "Bossa als dits", "4/4", 480, "[p] [pl] . [pl] [p2] . [pl] .", 0, 0 },
                { "f50", F2, "Amb tapping", "4/4", 480, "[p] [i] [tap] [m] [p2] [i] [tap] [a]", 0, 0 },
                { "k01", K1, "Galop folk", "4/4", 240, "D> . D U D> . D U D> . D U D> . D U", 0, 0 },
                { "k02", K1, "Galop amb bombo", "4/4", 240, "D(b)> . D U D(b)> . D U D(b)> . D U D(b)> . D U", 0, 0 },
                { "k03", K1, "Tren", "4/4", 240, "D> u d u D> u d u D> u d u D> u d u", 0, 0 },
                { "k04", K1, "Stomp", "4/4", 240, "D(b)> . U(t) . D> . U(t) . D(b)> . U(t) . D> . U(t) .", 0, 0 },
                { "k05", K1, "Cavalcada", "4/4", 240, "D> . D D U . D U D> . D D U . D U", 0, 0 },
                { "k06", K1, "Empenta", "4/4", 240, "D> . . U D> U D U D> . . U D> U D U", 0, 0 },
                { "k07", K1, "Bombo a negres", "4/4", 240, "D(b)> U(t) u U(t) D(b)> U(t) u U(t) D(b)> U(t) u U(t) D(b)> U(t) u U(t)", 0, 0 },
                { "k08", K1, "Contratemps folk", "4/4", 240, "D(b) . U> . D(b) . U> . D(b) . U> . D(b) . U> .", 0, 0 },
                { "k09", K1, "Sincopat 3-3-2", "4/4", 240, "D> . U D> . U D> . D> . U D> . U D> .", 0, 0 },
                { "k10", K1, "3-3-2 ple", "4/4", 240, "D> u d D> u d D> u D> u d D> u d D> u", 0, 0 },
                { "k11", K1, "Palm i obre", "4/4", 240, "PD PD PD PD PD PD D> U PD PD PD PD D> U D> U", 0, 0 },
                { "k12", K1, "Palm motor", "4/4", 240, "PD> PD PD PD PD> PD PD PD PD> PD PD PD PD> PD PD PD", 0, 0 },
                { "k13", K1, "Palm amb accents 3-3-2", "4/4", 240, "PD> PD PD PD> PD PD PD> PD PD> PD PD PD> PD PD PD> PD", 0, 0 },
                { "k14", K1, "Explosió", "4/4", 240, "PD PD PD PD PD PD PD PD D> U D U D> U D U", 0, 30 },
                { "k15", K1, "Crescendo de tornada", "4/4", 240, "d u d u d u d u D U D U D> U D> U", 0, 40 },
                { "k16", K1, "Roll rasguejat", "4/4", 240, "D(b)> U(t) U(t) D(b) U(t) U(t) D(b)> U(t) D(b)> U(t) U(t) D(b) U(t) U(t) D(b)> U(t)", 0, 0 },
                { "k17", K1, "Bum-txac", "4/4", 240, "D(b)> . D(t) . D(b) . D(t) . D(b)> . D(t) . D(b) . D(t) .", 0, 0 },
                { "k18", K1, "Bum-txaca", "4/4", 240, "D(b)> . D(t) U(t) D(b)> . D(t) U(t) D(b)> . D(t) U(t) D(b)> . D(t) U(t)", 0, 0 },
                { "k19", K1, "Bum-txaca sincopat", "4/4", 240, "D(b)> . D(t) U(t) . U(t) D(t) U(t) D(b)> . D(t) U(t) . U(t) D(t) U(t)", 0, 0 },
                { "k20", K1, "Mandolina", "4/4", 240, "D(t)> U(t) D(t) U(t) D(t)> U(t) D(t) U(t) D(t)> U(t) D(t) U(t) D(t)> U(t) D(t) U(t)", 0, 0 },
                { "k21", K1, "Pols de peu", "4/4", 240, "D(b)> . . . D> . U . D(b)> . . . D> U D U", 0, 0 },
                { "k22", K1, "Himne", "4/4", 240, "D> . . . D . D U . U D . D> . D U", 0, 0 },
                { "k23", K1, "Aturada", "4/4", 240, "D> . D U D> . D U D>! _ _ _ D>! _ _ _", 0, 0 },
                { "k24", K1, "Cops secs", "4/4", 240, "D>! _ D>! _ D> U D U D>! _ D>! _ D> U D U", 0, 0 },
                { "k25", K1, "Galop invers", "4/4", 240, "D> U . U D> U . U D> U . U D> U . U", 0, 0 },
                { "k26", K1, "Doble temps", "4/4", 240, "D> d U d D> d U d D> d U d D> d U d", 0, 0 },
                { "k27", K1, "Correguda final", "4/4", 240, "D> U D U D> U D U D> U D> U D> U D> U", 0, 30 },
                { "k28", K1, "Baix i agudes", "4/4", 240, "D(b)> . d(t) u(t) D . d(t) u(t) D(b)> . d(t) u(t) D . d(t) u(t)", 0, 0 },
                { "k29", K1, "Entrada suau", "4/4", 240, "d . d u . u d u d . d u . u d u", 0, 0 },
                { "k30", K1, "Percussiu folk", "4/4", 240, "D> . X U . U X U D> . X U D> U X U", 0, 0 },
                { "k31", K1, "Folk de foguera", "4/4", 480, "D> . D U D> . D U", 0, 0 },
                { "k32", K1, "Quatre a terra", "4/4", 480, "D(b)> U(t) D(b)> U(t) D(b)> U(t) D(b)> U(t)", 0, 0 },
                { "k33", K1, "Marxa", "4/4", 480, "D> D D> U D> D D> U", 0, 0 },
                { "k34", K1, "Cançó de carretera", "4/4", 480, "D> . D U . U D> U", 0, 0 },
                { "k35", K1, "Respir llarg", "4/4", 480, "D> . . . D . D U", 0, 0 },
                { "k36", K1, "Balada folk", "4/4", 480, "D(b)> . D . D(b) U D U", 0, 0 },
                { "k37", K1, "Palm tranquil", "4/4", 480, "PD> PD D> U PD> PD D> U", 0, 0 },
                { "k38", K1, "Peu i palmes", "4/4", 480, "D(b)> . X> . D(b)> D(b) X> .", 0, 0 },
                { "k39", K1, "Sincopat de tornada", "4/4", 480, "D> . . U . U D> .", 0, 0 },
                { "k40", K1, "Final de frase", "4/4", 480, "D> . D . D> U D>! _", 0, 0 },
                { "k41", K1, "6/8 mariner", "6/8", 480, "D> . U D> . U", 0, 0 },
                { "k42", K1, "6/8 amb bombo", "6/8", 480, "D(b)> U(t) U(t) D(b)> U(t) U(t)", 0, 0 },
                { "k43", K1, "6/8 ple", "6/8", 480, "D> D U D> D U", 0, 0 },
                { "k44", K1, "6/8 amb palm", "6/8", 480, "PD> PD PD PD> PD PD", 0, 0 },
                { "k45", K1, "6/8 galop", "6/8", 240, "D> . U D U . D> . U D U .", 0, 0 },
                { "k46", K1, "6/8 de taverna", "6/8", 240, "D> u d D u d D> u d D u d", 0, 0 },
                { "k47", K1, "Vals folk", "3/4", 480, "D(b)> . D(t) U(t) D(t) U(t)", 0, 0 },
                { "k48", K1, "Vals de peu", "3/4", 480, "D(b)> . D> . D> U", 0, 0 },
                { "k49", K1, "12/8 folk", "12/8", 480, "D> . U D . U D> . U D . U", 0, 0 },
                { "k50", K1, "12/8 himne", "12/8", 480, "D(b)> . U(t) D . U(t) D(b)> . U(t) D> U(t) U(t)", 0, 0 },
                // ---- 0.49: rock elèctric (powerchords i octaves) ----
                { "r01", R1, "Punk tot avall",              "4/4", 480, "D D D D D D D D", 0, 0 },
                { "r02", R1, "Punk amb accents",            "4/4", 480, "D> D D> D D> D D> D", 0, 0 },
                { "r03", R1, "Chug apagat",                 "4/4", 480, "PD PD PD PD PD PD PD PD", 0, 0 },
                { "r04", R1, "Chug amb accent a l'1",       "4/4", 480, "D> PD PD PD PD PD PD PD", 0, 0 },
                { "r05", R1, "Chug amb accents a l'1 i al 3", "4/4", 480, "D> PD PD PD D> PD PD PD", 0, 0 },
                { "r06", R1, "Chug 3+3+2",                  "4/4", 480, "D> PD PD D> PD PD D> PD", 0, 0 },
                { "r07", R1, "Chug a contratemps",          "4/4", 480, "PD D> PD D> PD D> PD D>", 0, 0 },
                { "r08", R1, "Rock clàssic obert i apagat", "4/4", 480, "D> PD D PD D> PD D PD", 0, 0 },
                { "r09", R1, "Hard rock amb aturades",      "4/4", 480, "D> . _ D> . _ D> D", 0, 0 },
                { "r10", R1, "Acord llarg (balada rock)",   "4/4", 480, "D> . . . . . . .", 0, 0 },
                { "r11", R1, "Dos cops per compàs",         "4/4", 480, "D> . . . D> . . .", 0, 0 },
                { "r12", R1, "Avançat (empeny el 3)",       "4/4", 480, "D> . . D> . . D .", 0, 0 },
                { "r13", R1, "Rock sec de dos cops",        "4/4", 480, "D> . D _ D> . D _", 0, 0 },
                { "r14", R1, "Para i arrenca",              "4/4", 480, "D> _ D> _ D D D> _", 0, 0 },
                { "r15", R1, "Fonamental apagada i acord",  "4/4", 480, "PD(b) PD(b) D> PD(b) PD(b) PD(b) D> PD(b)", 0, 0 },
                { "r16", R1, "Pedal de fonamental",         "4/4", 480, "D> PD(b) PD(b) PD(b) D> PD(b) PD(b) PD(b)", 0, 0 },
                { "r17", R1, "Punk-pop amb amunt",          "4/4", 480, "D> D D U D> D D U", 0, 0 },
                { "r18", R1, "Garatge amb rascades",        "4/4", 480, "D> X D X D> X D U", 0, 0 },
                { "r19", R1, "Grunge brut",                 "4/4", 480, "D> . D X . X D X", 0, 0 },
                { "r20", R1, "Rock amb rascades 3+3+2",     "4/4", 480, "D> X X D> X X D> X", 0, 0 },
                { "r21", R1, "Stoner lent",                 "4/4", 480, "D> . . PD PD . D> .", 0, 0 },
                { "r22", R1, "Ska-punk a contratemps",      "4/4", 480, "_ D! _ D! _ D! _ D!", 0, 0 },
                { "r23", R1, "Apagat amb empenta final",    "4/4", 480, "PD PD PD PD PD PD D> D>", 0, 0 },
                { "r24", R1, "Rock'n'roll de corxeres",     "4/4", 480, "D> D PD D D> D PD D", 0, 0 },
                { "r25", R1, "Estrofa que creix",           "4/4", 480, "PD PD PD PD PD PD PD PD", 0, 30 },
                { "r26", R2, "Galop",                       "4/4", 240, "D> . PD PD D> . PD PD D> . PD PD D> . PD PD", 0, 0 },
                { "r27", R2, "Galop invers",                "4/4", 240, "PD PD D> . PD PD D> . PD PD D> . PD PD D> .", 0, 0 },
                { "r28", R2, "Galop tot apagat",            "4/4", 240, "PD> . PD PD PD> . PD PD PD> . PD PD PD> . PD PD", 0, 0 },
                { "r29", R2, "Metall de semicorxeres",      "4/4", 240, "PD> PD PD PD PD> PD PD PD PD> PD PD PD PD> PD PD PD", 0, 0 },
                { "r30", R2, "Thrash alternat",             "4/4", 240, "PD> PU PD PU PD> PU PD PU PD> PU PD PU PD> PU PD PU", 0, 0 },
                { "r31", R2, "Metall 3+3+2",                "4/4", 240, "D> PD PD D> PD PD D> PD D> PD PD D> PD PD D> PD", 0, 0 },
                { "r32", R2, "Hard rock sincopat",          "4/4", 240, "D> . . D> . . D> . . . D> . D> . . .", 0, 0 },
                { "r33", R2, "Funk-rock amb rascades",      "4/4", 240, "D> . X X D> . X U . U X X D> . X X", 0, 0 },
                { "r34", R2, "Riff amb aturades",           "4/4", 240, "D> . D D _ . D> . D D _ . D> . D> .", 0, 0 },
                { "r35", R2, "Punk ràpid avall i amunt",    "4/4", 240, "D> U D U D> U D U D> U D U D> U D U", 0, 0 },
                { "r36", R2, "Apagat amb cops secs",        "4/4", 240, "PD PD D>! . PD PD D>! . PD PD D>! . PD D>! . D>!", 0, 0 },
                { "r37", R2, "Alt-rock obert i apagat",     "4/4", 240, "D> . . . PD PD PD PD D> . . . PD PD D> D>", 0, 0 },
                { "r38", R2, "Nu-metal amb silencis",       "4/4", 240, "D> D> _ . PD PD D> _ . . D> D> _ . PD PD", 0, 0 },
                { "r39", R2, "Pedal de fonamental ràpid",   "4/4", 240, "D> PD(b) PD(b) PD(b) D> PD(b) PD(b) PD(b) D> PD(b) PD(b) PD(b) D> PD(b) D> PD(b)", 0, 0 },
                { "r40", R2, "Galop amb acord llarg",       "4/4", 240, "D> . . . . . PD PD D> . PD PD D> . PD PD", 0, 0 },
                { "r41", R2, "Rock en 6/8",                 "6/8", 480, "D> PD PD D> PD PD", 0, 0 },
                { "r42", R2, "Balada rock en 6/8",          "6/8", 480, "D> . . D . U", 0, 0 },
                { "r43", R2, "Rock en 3/4",                 "3/4", 480, "D> . PD PD PD PD", 0, 0 },
                { "r44", R2, "Blues-rock 12/8",             "12/8",480, "D> . PD D> . PD D> . PD D> PD PD", 0, 0 },
                { "b01", R4, "Boogie clàssic (5a i 6a)",    "4/4", 480, "D5 D5 D6 D6 D5 D5 D6 D6", 0, 0 },
                { "b02", R4, "Rock'n'roll 5a, 6a, 7a, 6a",  "4/4", 480, "D5 D5 D6 D6 D7 D7 D6 D6", 0, 0 },
                { "b03", R4, "Boogie apagat",               "4/4", 480, "PD5 PD5 PD6 PD6 PD5 PD5 PD6 PD6", 0, 0 },
                { "b04", R4, "Boogie amb accents",          "4/4", 480, "D5> D5 D6> D5 D5> D5 D6> D5", 0, 0 },
                { "b05", R4, "Boogie ràpid 5a i 6a",        "4/4", 480, "D5 D6 D5 D6 D5 D6 D5 D6", 0, 0 },
                { "b06", R4, "Boogie amb la 7a al 3",       "4/4", 480, "D5> D5 D6 D5 D7> D5 D6 D5", 0, 0 },
                { "b07", R4, "Shuffle de blues (12/8)",     "12/8",480, "D5 . D5 D6 . D6 D5 . D5 D6 . D6", 0, 0 },
                { "b08", R4, "Shuffle 5a, 6a, 7a, 6a (12/8)", "12/8",480, "D5 . D5 D6 . D6 D7 . D7 D6 . D6", 0, 0 },
                { "b09", R4, "Boogie de semicorxeres",      "4/4", 240, "D5> D5 D6 D5 D5> D5 D6 D5 D5> D5 D7 D5 D5> D5 D6 D5", 0, 0 },
                { "b10", R4, "Blues-rock que baixa",        "4/4", 480, "D> . D7 . D6 . D5 .", 0, 0 },
                { "b11", R4, "Boogie amb rascades",         "4/4", 480, "D5 X D6 X D5 X D6 X", 0, 0 },
                { "b12", R4, "Boogie apagat amb remat",     "4/4", 480, "PD5 PD5 PD6 PD6 PD5 PD5 D7> D6>", 0, 0 },
                { "b13", R4, "Powerchord i 6a de pas",      "4/4", 480, "D> . . D6 D> . . D6", 0, 0 },
                { "b14", R4, "Hard rock amb la 7a",         "4/4", 240, "D> . PD5 PD5 D7> . PD5 PD5 D6> . PD5 PD5 D> . PD5 PD5", 0, 0 },
                { "o01", R3, "Octaves en corxeres",         "4/4", 480, "D D D D D D D D", 0, 0 },
                { "o02", R3, "Octaves 3+3+2",               "4/4", 480, "D> D D D> D D D> D", 0, 0 },
                { "o03", R3, "Indie avall i amunt",         "4/4", 240, "D> U D U D> U D U D> U D U D> U D U", 0, 0 },
                { "o04", R3, "Disco-punk",                  "4/4", 240, "D> . D U D> . D U D> . D U D> . D U", 0, 0 },
                { "o05", R3, "Octaves amb rascades",        "4/4", 240, "D> X D X D> X D U D> X D X D> X D U", 0, 0 },
                { "o06", R3, "Funk-rock d'octaves",         "4/4", 240, "D> . X U . U X U D> . X U . U X X", 0, 0 },
                { "o07", R3, "Rascada i octava",            "4/4", 480, "X D> X D> X D> X D>", 0, 0 },
                { "o08", R3, "Motor post-punk",             "4/4", 240, "D> D D D D> D D D D> D D D D> D D D", 0, 0 },
                { "o09", R3, "Octaves llargues",            "4/4", 480, "D> . . . D> . . .", 0, 0 },
                { "o10", R3, "Indie sincopat",              "4/4", 480, "D> . D . . D> . D", 0, 0 },
                { "o11", R3, "Trèmolo que creix",           "4/4", 240, "D U D U D U D U D U D U D U D U", 0, 28 },
                { "o12", R3, "Octaves curtes",              "4/4", 480, "D! . D! . D! D! D! .", 0, 0 },
                { "o13", R3, "Octaves en 6/8",              "6/8", 480, "D> D U D> D U", 0, 0 },
                { "o14", R3, "Salts amb silenci",           "4/4", 240, "D> . _ . D> U _ . D> . _ . D> U D U", 0, 0 },
            };
            std::vector<Patro> v;
            for (auto& d : defs)
            {
                Patro p;
                p.id = d.id;
                p.grup = d.grup;
                p.nom = d.nom;
                p.compas = d.compas;
                p.pasTicks = d.pas;
                p.passos = llegeixPassos (d.passos);
                p.msCorda = d.ms;
                p.crescendo = d.cresc;
                p.dibuix = dibuixa (p.passos);
                const bool nou = p.id.size() == 3 && p.id[1] >= '0' && p.id[1] <= '9' && p.id[2] >= '0' && p.id[2] <= '9';   // 0.49
                if (nou && (p.id[0] == 'r' || p.id[0] == 'b')) p.forma = Forma::Power;
                if (nou && p.id[0] == 'o') p.forma = Forma::OctavesAgudes;
                v.push_back (std::move (p));
            }
            return v;
        }();
        return llista;
    }
    }

    namespace { std::vector<Patro>& elsPropis() { static std::vector<Patro> v; return v; } }

    const std::vector<Patro>& propis() { return elsPropis(); }
    namespace { std::map<std::string, Patro>& cauVariacions() { static std::map<std::string, Patro> m; return m; } }
    void posaPropis (std::vector<Patro> v) { elsPropis() = std::move (v); cauVariacions().clear(); }

    static Patro dePiano (const piano::Patro& q)
    {
        Patro p;
        p.id = q.id; p.nom = q.nom; p.grup = q.grup; p.compas = q.compas; p.pasTicks = q.pasDreta;
        p.dibuix = piano::dibuix (q);
        p.piano = true;
        return p;
    }

    const std::vector<Patro>& patronsPiano()
    {
        // 1.119: es refà si han canviat els patrons de piano apresos
        static auto v = std::make_unique<std::vector<Patro>>();
        static int feta = -1;
        if (feta != piano::versioApresos())
        {
            if (feta >= 0) { llistesVelles().push_back (std::move (v)); v = std::make_unique<std::vector<Patro>>(); }
            for (auto& q : piano::patrons()) v->push_back (dePiano (q));
            feta = piano::versioApresos();
        }
        return *v;
    }

    static Patro deBaix (const baix::Patro& q)
    {
        Patro p;
        p.id = q.id; p.nom = q.nom; p.grup = q.grup; p.compas = q.compas; p.pasTicks = q.pasTicks;
        p.dibuix = baix::dibuix (q);
        p.baix = true;
        p.de = q.de;
        return p;
    }

    namespace
    {
        // 1.121: tots els baixos (també les variacions pròpies). Es refà si canvien els propis.
        const std::vector<Patro>& totsBaixos()
        {
            static auto v = std::make_unique<std::vector<Patro>>();
            static const std::vector<baix::Patro>* fets = nullptr;
            static size_t quants = (size_t) -1;
            if (fets != &baix::propis() || quants != baix::propis().size())
            {
                if (! v->empty()) { llistesVelles().push_back (std::move (v)); v = std::make_unique<std::vector<Patro>>(); }
                for (auto& q : baix::propis()) v->push_back (deBaix (q));
                for (auto& q : baix::patrons()) v->push_back (deBaix (q));
                fets = &baix::propis();
                quants = baix::propis().size();
            }
            return *v;
        }
    }

    const std::vector<Patro>& patronsBaix()
    {
        static auto v = std::make_unique<std::vector<Patro>>();
        static const Patro* de = nullptr;
        static size_t quants = (size_t) -1;
        const auto& t = totsBaixos();
        if (de != t.data() || quants != t.size())
        {
            if (! v->empty()) { llistesVelles().push_back (std::move (v)); v = std::make_unique<std::vector<Patro>>(); }
            for (auto& p : t) if (p.de.empty()) v->push_back (p);
            de = t.data();
            quants = t.size();
        }
        return *v;
    }

    const Patro* patro (const std::string& id)
    {
        for (auto& p : patrons()) if (p.id == id) return &p;
        for (auto& p : totsBaixos()) if (p.id == id) return &p;   // 1.121
        for (auto& p : elsPropis()) if (p.id == id) return &p;
        for (auto& p : patronsPiano()) if (p.id == id) return &p;
        // 0.41: una variació («folk~ple») es fa a partir del seu patró
        if (const auto on = id.rfind ('~'); on != std::string::npos)
        {
            // 1.120: les parts d'una cançó apresa (de piano, es fan el primer cop que es demanen)
            auto& ap = *elMapaVariacions();
            if (auto it = ap.find (id); it != ap.end()) return &it->second;
            if (auto it = variacionsPianoApreses().find (id); it != variacionsPianoApreses().end())
            {
                auto q = dePiano (it->second);
                q.id = id;
                return &(ap[id] = std::move (q));
            }
            auto& cau = cauVariacions();
            if (auto it = cau.find (id); it != cau.end()) return &it->second;
            if (const auto* base = patro (id.substr (0, on)))
            {
                for (auto& v : variacions (*base)) cau[v.id] = v;
                for (int k = 1; k < numPartsCanco; ++k) { auto v = variacioPart (*base, (PartCanco) k); cau[v.id] = v; }   // 0.51
            }
            if (auto it = cau.find (id); it != cau.end()) return &it->second;
        }
        return nullptr;
    }

    std::string textPassos (const std::vector<Pas>& v)
    {
        std::string r;
        for (auto& s : v)
        {
            if (! r.empty()) r += ' ';
            if (s.dit != Dit::Cap)
            {
                static const char* const noms[] = { "", "p", "p2", "i", "m", "a", "pl", "pc", "tap", "r" };
                r += std::string ("[") + noms[(int) s.dit] + "]";
                if (s.accent) r += '>';
                continue;
            }
            if (s.cop == Cop::Res) { r += '.'; continue; }
            if (s.cop == Cop::Silenci) { r += '_'; continue; }
            if (s.cop == Cop::MutAvall) r += 'X';
            else if (s.cop == Cop::MutAmunt) r += 'x';
            else if (s.tec == Tecnica::Slap) r += 'S';
            else
            {
                if (s.tec == Tecnica::Palm) r += 'P';
                r += s.cop == Cop::Avall ? (s.suau ? 'd' : 'D') : (s.suau ? 'u' : 'U');
            }
            if (s.lliure >= 5 && s.lliure <= 7 && (s.cop == Cop::Avall || s.cop == Cop::Amunt) && s.tec != Tecnica::Slap) r += (char) ('0' + s.lliure);
            if (s.accent) r += '>';
            if (s.curt) r += '!';
            if (s.abast == Abast::Baix) r += "(b)";
            else if (s.abast == Abast::Aguts) r += "(t)";
        }
        return r;
    }

    Patro fesPropi (const std::string& nom, const std::string& compas, long long pasTicks, const std::vector<Pas>& passos, Forma forma,
                    const std::string& de)
    {
        Patro p;
        p.de = de;
        p.id = "propi:" + nom;
        p.nom = nom;
        p.grup = grupPropis;
        p.compas = compas;
        p.pasTicks = pasTicks;
        p.passos = passos;
        p.dibuix = dibuixPassos (passos);
        p.forma = forma;
        return p;
    }

    std::vector<const Patro*> variacionsPropies (const std::string& arrel)
    {
        std::vector<const Patro*> v;
        if (arrel.empty()) return v;
        for (auto& p : propis()) if (p.de == arrel) v.push_back (&p);
        for (auto& p : totsBaixos()) if (p.de == arrel) v.push_back (&p);   // 1.121
        return v;
    }

    std::string arrelDe (const std::string& id)
    {
        if (id.rfind ("propi:", 0) == 0)
            for (auto& p : propis()) if (p.id == id) return p.de.empty() ? id : p.de;
        if (id.rfind ("baix:propi:", 0) == 0)   // 1.121
            for (auto& p : baix::propis()) if (p.id == id) return p.de.empty() ? id : p.de;
        const auto on = id.find ('~');
        return on == std::string::npos ? id : id.substr (0, on);
    }

    PartCanco partDe (const std::string& id)
    {
        const auto on = id.find ('~');
        if (on == std::string::npos) return PartCanco::Original;
        const auto fi = id.find ('~', on + 1);
        const auto seg = id.substr (on + 1, fi == std::string::npos ? std::string::npos : fi - on - 1);
        for (int k = 1; k < numPartsCanco; ++k) if (seg == sufixPart ((PartCanco) k)) return (PartCanco) k;
        return PartCanco::Original;
    }

    std::string idPart (const std::string& arrel, PartCanco v)
    {
        return v == PartCanco::Original ? arrel : arrel + "~" + sufixPart (v);
    }

    std::string textPropis (const std::vector<Patro>& v)
    {
        nlohmann::ordered_json j = nlohmann::ordered_json::array();
        for (auto& p : v)
        {
            j.push_back ({ { "nom", p.nom }, { "compas", p.compas }, { "pasTicks", p.pasTicks }, { "passos", textPassos (p.passos) } });
            if (p.forma != Forma::Oberts) j.back()["forma"] = textForma (p.forma);   // 0.49
            if (! p.de.empty()) j.back()["de"] = p.de;                                 // 0.53
        }
        return nlohmann::ordered_json ({ { "rasgueigs", j } }).dump (2);
    }

    std::vector<Patro> llegeixPropis (const std::string& text)
    {
        std::vector<Patro> r;
        const auto j = nlohmann::ordered_json::parse (text, nullptr, false);
        if (! j.is_object() || ! j.contains ("rasgueigs") || ! j["rasgueigs"].is_array()) return r;
        for (auto& e : j["rasgueigs"])
        {
            if (! e.is_object()) continue;
            const std::string nom = e.value ("nom", std::string());
            const auto passos = llegeixPassos (e.value ("passos", std::string()));
            if (nom.empty() || passos.empty()) continue;
            r.push_back (fesPropi (nom, e.value ("compas", std::string ("4/4")), std::clamp (e.value ("pasTicks", 480LL), 60LL, 1920LL), passos,
                                  llegeixForma (e.value ("forma", std::string())), e.value ("de", std::string())));
        }
        return r;
    }

    std::vector<LlocMastil> alMastil (std::vector<int> tons, const Afinat& af)
    {
        // Afinació normal: Mi La Re Sol Si Mi. Es busca la posició més baixa on totes les notes caben en quatre
        // trasts (o a l'aire), cada una en una corda diferent i de greu a aguda.
        const auto aire = af.cordes();
        const int maxTrast = 19 - af.celleta;
        for (auto& t : tons)
        {
            while (t < aire[0]) t += 12;
            while (t > aire[5] + maxTrast) t -= 12;
        }
        std::sort (tons.begin(), tons.end());
        tons.erase (std::unique (tons.begin(), tons.end()), tons.end());
        std::vector<LlocMastil> r;
        if (tons.empty()) return r;
        if (tons.size() <= 6)
            for (int base = 0; base <= maxTrast - 3; ++base)
            {
                r.clear();
                int corda = 0;
                for (int to : tons)
                {
                    bool posada = false;
                    for (; corda < 6 && ! posada; ++corda)
                    {
                        const int trast = to - aire[(size_t) corda];
                        if (trast == 0 || (trast >= std::max (1, base) && trast <= base + 3)) { r.push_back ({ corda, trast, to }); posada = true; }
                    }
                    if (! posada) break;
                }
                if (r.size() == tons.size()) return r;
            }
        // No hi caben juntes: cada nota, al trast més baix on es pugui tocar.
        r.clear();
        for (int to : tons)
            for (int corda = 5; corda >= 0; --corda)
                if (to >= aire[(size_t) corda]) { r.push_back ({ corda, to - aire[(size_t) corda], to }); break; }
        return r;
    }

    std::vector<Patro> variacions (const Patro& p)
    {
        std::vector<Patro> r;
        if (p.baix) return r;   // 1.121: els baixos només tenen les variacions per part
        if (p.piano)
        {
            if (const auto* q = piano::patro (p.id)) for (auto& x : piano::variacions (*q)) r.push_back (dePiano (x));
            return r;
        }
        const int n = (int) p.passos.size();
        if (n < 2) return r;
        auto esCop = [] (const Pas& s) { return s.cop == Cop::Avall || s.cop == Cop::Amunt; };
        auto afegeix = [&] (const char* sufix, std::vector<Pas> v)
        {
            if (v == p.passos) return;
            for (auto& x : r) if (x.passos == v) return;
            Patro q = p;
            q.id = p.id + "~" + sufix;
            q.nom = p.nom + " · " + sufix;
            q.passos = std::move (v);
            q.dibuix = dibuixPassos (q.passos);
            r.push_back (std::move (q));
        };
        {   // més ple: els forats s'omplen amb cops fluixos (avall als passos parells, amunt als senars)
            auto v = p.passos;
            for (int i = 1; i < n; ++i)
                if (v[(size_t) i].cop == Cop::Res && v[(size_t) i].dit == Dit::Cap)
                {
                    v[(size_t) i] = Pas();
                    v[(size_t) i].cop = i % 2 == 0 ? Cop::Avall : Cop::Amunt;
                    v[(size_t) i].suau = true;
                }
            afegeix ("ple", v);
        }
        {   // més buit: fora els cops amunt sense accent (queda el que marca el ritme)
            auto v = p.passos;
            int trets = 0;
            for (int i = 1; i < n; ++i)
                if (v[(size_t) i].cop == Cop::Amunt && ! v[(size_t) i].accent && v[(size_t) i].dit == Dit::Cap && trets % 2 == 0) { v[(size_t) i] = Pas(); ++trets; }
                else if (v[(size_t) i].cop == Cop::Amunt && ! v[(size_t) i].accent) ++trets;
            afegeix ("buit", v);
        }
        {   // amb notes mortes: al segon i al quart temps (o, si el patró és curt, al mig), una nota morta
            auto v = p.passos;
            const int perTemps = (int) std::max (1LL, 960 / std::max (1LL, p.pasTicks));
            bool alguna = false;
            for (int i = perTemps; i < n; i += 2 * perTemps)
            {
                const bool accent = v[(size_t) i].accent;
                v[(size_t) i] = Pas();
                v[(size_t) i].cop = Cop::MutAvall;
                v[(size_t) i].accent = accent;
                alguna = true;
            }
            if (! alguna && esCop (v[(size_t) (n / 2)])) { v[(size_t) (n / 2)] = Pas(); v[(size_t) (n / 2)].cop = Cop::MutAvall; }
            afegeix ("mutes", v);
        }
        return r;
    }

    Patro variacioPart (const Patro& p, PartCanco v)
    {
        if (v == PartCanco::Original) return p;
        if (p.piano)
        {
            const auto* q = piano::patro (p.id);
            return q != nullptr ? dePiano (piano::variacioPart (*q, v)) : p;
        }
        if (p.baix)   // 1.121
        {
            const auto* q = baix::patro (p.id);
            return q != nullptr ? deBaix (baix::variacioPart (*q, v)) : p;
        }
        Patro q = p;
        q.id = p.id + "~" + sufixPart (v);
        q.nom = p.nom + " \xc2\xb7 " + nomPart (v);
        const int n = (int) p.passos.size();
        if (n == 0 || p.pasTicks <= 0) return q;
        const long long pas = p.pasTicks;
        bool dits = false;
        for (auto& x : p.passos) if (x.dit != Dit::Cap) dits = true;
        auto cop = [] (Cop c, bool accent) { Pas x; x.cop = c; x.accent = accent; return x; };
        auto esCop = [] (const Pas& x) { return x.cop == Cop::Avall || x.cop == Cop::Amunt || x.cop == Cop::MutAvall || x.cop == Cop::MutAmunt; };
        auto& v2 = q.passos;
        switch (v)
        {
            case PartCanco::Estrofa:
                // més buit i suau: fora els amunt sense accent; el que no cau a temps, fluix; sense crescendo
                for (int i = 0; i < n; ++i)
                {
                    auto& x = v2[(size_t) i];
                    const long long t = (long long) i * pas;
                    if (! dits && x.cop == Cop::Amunt && ! x.accent && i > 0) { x = Pas(); continue; }
                    if (i > 0 && t % 960 != 0) { x.suau = true; x.accent = false; }
                }
                q.crescendo = 0;
                break;
            case PartCanco::PreTornada:
                // corxeres avall que empenyen, amb els temps marcats, i la força puja al llarg del patró
                if (! dits)
                    for (int i = 0; i < n; ++i)
                    {
                        const long long t = (long long) i * pas;
                        v2[(size_t) i] = t % 480 == 0 ? cop (Cop::Avall, t % 960 == 0) : Pas();
                    }
                q.crescendo = std::max (q.crescendo, 22);
                break;
            case PartCanco::Tornada:
                // ple: els forats s'omplen (avall a les corxeres, amunt a les semicorxeres de pas), sense apagats,
                // i el 2 i el 4 amb accent
                for (int i = 0; i < n; ++i)
                {
                    auto& x = v2[(size_t) i];
                    const long long t = (long long) i * pas;
                    if (! dits)
                    {
                        if (x.cop == Cop::Res || x.cop == Cop::Silenci) x = cop (t % 480 == 0 ? Cop::Avall : Cop::Amunt, false);
                        x.tec = Tecnica::Obert; x.suau = false; x.curt = false;
                        if (x.cop == Cop::MutAvall) x.cop = Cop::Avall;
                        if (x.cop == Cop::MutAmunt) x.cop = Cop::Amunt;
                    }
                    if (t % 1920 == 960) x.accent = true;
                }
                break;
            case PartCanco::Pont:
                // un cop a cada mig compàs (amb accent el primer), i deixa sonar; als arpegis, només el que cau a temps
                for (int i = 0; i < n; ++i)
                {
                    const long long t = (long long) i * pas;
                    if (dits) { if (t % 960 != 0) v2[(size_t) i] = Pas(); continue; }
                    v2[(size_t) i] = t % 1920 == 0 ? cop (Cop::Avall, t % 3840 == 0) : Pas();
                }
                q.crescendo = 0;
                break;
            case PartCanco::Original: break;
        }
        if (std::none_of (v2.begin(), v2.end(), esCop) && ! dits) v2[0] = cop (Cop::Avall, true);
        q.dibuix = dibuixPassos (v2);
        return q;
    }

    BlocPatro blocDe (const Patro* p, long long ini, long long dur, double variacio, unsigned llavor, int vel)
    {
        if (p != nullptr && p->piano) return piano::blocDe (piano::patro (p->id), ini, dur, variacio, llavor, vel);
        if (p != nullptr && p->baix) return baix::blocDe (baix::patro (p->id), ini, dur, variacio, llavor, vel);   // 1.121
        BlocPatro b;
        b.ini = ini; b.dur = dur; b.variacio = variacio; b.llavor = llavor; b.vel = vel;
        if (p != nullptr)
        {
            b.patro = p->id; b.nom = p->nom; b.passos = textPassos (p->passos); b.pasTicks = p->pasTicks;
            b.msCorda = p->msCorda; b.crescendo = p->crescendo;
            b.forma = textForma (p->forma);
        }
        return b;
    }

    Patro patroDeBloc (const BlocPatro& b)
    {
        Patro p;
        p.id = b.patro; p.nom = b.nom; p.pasTicks = b.pasTicks; p.passos = llegeixPassos (b.passos);
        p.msCorda = b.msCorda; p.crescendo = b.crescendo;
        p.forma = llegeixForma (b.forma);
        return p;
    }

    std::vector<Tram> acordsDe (const Projecte& p, const Pista& t, const Clip& c)
    {
        std::vector<Tram> r;
        if (t.segueixAcords && ! c.acordsPropis)   // 0.46: un clip pot anar pel seu compte
        {
            const double t0 = midi::ticks (p, c.pos);
            for (const auto& ta : p.pistes)
            {
                if (! esAcords (ta)) continue;
                for (const auto& k : ta.clips)
                {
                    if (! k.esAcord() || k.mut) continue;
                    const double a = k.iniciVisible(), b = k.fiVisible();
                    if (b - a < 0.01) continue;
                    r.push_back ({ std::llround (midi::ticks (p, a) - t0), std::llround (midi::ticks (p, b) - t0), k.acord });
                }
            }
        }
        else
            for (const auto& a : c.acords) r.push_back ({ a.ini, a.ini + a.dur, a.acord });
        auto endreca = [&]
        {
            std::stable_sort (r.begin(), r.end(), [] (const Tram& x, const Tram& y) { return x.ini < y.ini; });
            for (size_t i = 0; i + 1 < r.size(); ++i) r[i].fi = std::min (r[i].fi, r[i + 1].ini);   // el següent talla l'anterior
            std::erase_if (r, [] (const Tram& x) { return x.fi <= x.ini; });
        };
        endreca();
        if (t.segueixAcords && ! c.acordsPropis && ! c.acordsFixos.empty())
        {
            // 0.48: els acords fixats a mà manen sobre els de la pista d'Acords al seu tros
            for (const auto& f : c.acordsFixos)
            {
                const long long a = f.ini, b = f.ini + f.dur;
                std::vector<Tram> nou;
                for (const auto& x : r)
                {
                    if (x.fi <= a || x.ini >= b) { nou.push_back (x); continue; }
                    if (x.ini < a) nou.push_back ({ x.ini, a, x.acord, x.fix });
                    if (x.fi > b) nou.push_back ({ b, x.fi, x.acord, x.fix });
                }
                nou.push_back ({ a, b, f.acord, true });
                r = std::move (nou);
            }
            endreca();
        }
        // 0.61: els compassos amb disposició pròpia, en trams a part
        for (const auto& v : c.veus)
        {
            if (v.pas == 0 || v.dur <= 0) continue;
            const long long a = v.ini, b = v.ini + v.dur;
            std::vector<Tram> nou;
            for (const auto& x : r)
            {
                if (x.fi <= a || x.ini >= b) { nou.push_back (x); continue; }
                if (x.ini < a) { auto y = x; y.fi = a; nou.push_back (y); }
                auto m = x; m.ini = std::max (x.ini, a); m.fi = std::min (x.fi, b); m.pas = v.pas;
                nou.push_back (m);
                if (x.fi > b) { auto y = x; y.ini = b; nou.push_back (y); }
            }
            r = std::move (nou);
        }
        return r;
    }

    namespace
    {
        /** 1.143: en MIDI, dues cordes amb la mateixa nota es tapen. Si comencen (gairebé) alhora en queda una, una mica més
            forta; si no, la que sonava s'acaba on comença la nova. */
        void senseUnissons (std::vector<Nota>& v)
        {
            std::stable_sort (v.begin(), v.end(), [] (const Nota& x, const Nota& y) { return x.ini < y.ini; });
            std::map<int, size_t> sona;
            std::vector<Nota> r;
            for (const auto& n : v)
            {
                if (const auto it = sona.find (n.to); it != sona.end())
                {
                    auto& q = r[it->second];
                    if (n.ini - q.ini < 90 && q.ini + q.dur > n.ini)
                    {
                        q.dur = std::max (q.dur, n.ini + n.dur - q.ini);
                        q.vel = std::min (127, std::max (q.vel, n.vel) + 5);
                        continue;
                    }
                    if (q.ini + q.dur > n.ini) q.dur = n.ini - q.ini;
                }
                sona[n.to] = r.size();
                r.push_back (n);
            }
            v = std::move (r);
        }
    }

    std::vector<Nota> notesBloc (const BlocPatro& b, const std::vector<Tram>& acords, double tempo, const Afinat& af)
    {
        std::vector<Nota> r;
        if (b.silenciat) return r;   // 1.124: hi és, però no sona
        const long long bi = b.ini, bf = b.ini + b.dur;
        // 1.127: de quin acord és cada nota. Una nota humanitzada pot caure uns quants ticks abans del canvi d'acord: és
        // del tros que ve (si no, es perdia i el primer temps de l'acord quedava en silenci).
        auto delTros = [bi, bf] (long long t, long long x, long long y)
        {
            constexpr long long marge = 30;
            const long long x0 = x <= bi ? bi : x - marge, y0 = y >= bf ? bf : y - marge;
            return t >= x0 && t < y0;
        };
        if (b.tipus == "piano")
        {
            // 0.47: patró de piano. Com amb la guitarra, es toca tot el bloc amb cada acord i se'n queda el seu tros.
            const auto pp = piano::patroDeBloc (b);
            piano::Opcions o;
            o.vel = b.vel; o.tempo = tempo; o.variacio = b.variacio; o.llavor = b.llavor;
            for (const auto& a : acords)
            {
                const long long x = std::max (bi, a.ini), y = std::min (bf, a.fi);
                if (y - x < 10) continue;
                o.inversio = a.pas;   // 0.61
                for (auto n : piano::toca (harmonia::llegeixAcord (a.acord), pp, b.dur, o))
                {
                    n.ini += bi;
                    if (! delTros (n.ini, x, y)) continue;
                    n.dur = std::min (n.dur, y - n.ini);
                    if (n.dur > 0) r.push_back (n);
                }
            }
            return r;
        }
        if (b.tipus == "baix")
        {
            // 1.121: patró de baix. Com el piano: tot el bloc amb cada acord, se'n queda el seu tros; el que ve, per a
            // l'apropament.
            const auto pb = baix::patroDeBloc (b);
            baix::Opcions o;
            o.vel = b.vel; o.tempo = tempo; o.variacio = b.variacio; o.llavor = b.llavor; o.octava = b.octava;
            for (size_t i = 0; i < acords.size(); ++i)
            {
                const auto& a = acords[i];
                const long long x = std::max (bi, a.ini), y = std::min (bf, a.fi);
                if (y - x < 10) continue;
                const auto seg = i + 1 < acords.size() && acords[i + 1].ini <= a.fi + 10 ? harmonia::llegeixAcord (acords[i + 1].acord) : harmonia::AcordPad {};
                for (auto n : baix::toca (harmonia::llegeixAcord (a.acord), seg, a.fi - bi, pb, b.dur, o))
                {
                    n.ini += bi;
                    if (! delTros (n.ini, x, y)) continue;
                    n.dur = std::min (n.dur, y - n.ini);
                    if (n.dur > 0) r.push_back (n);
                }
            }
            return r;
        }
        const auto p = patroDeBloc (b);
        // 1.143: una corda a l'aire que també ho és a l'acord que ve segueix sonant fins que es torna a tocar
        auto finsOnSona = [&] (size_t i, int to, long long y)
        {
            if (af.quina == 0) return y;
            const auto aire = af.cordes();
            auto lliure = [&] (const Tram& t, int s) { return posicioPas (harmonia::llegeixAcord (t.acord), p.forma, t.pas, af).pos.trast[(size_t) s] == 0; };
            for (int s = 0; s < numCordes; ++s)
            {
                if (aire[(size_t) s] != to || ! lliure (acords[i], s)) continue;
                for (size_t j = i + 1; j < acords.size() && acords[j].ini <= y + 10 && acords[j].ini < bf && lliure (acords[j], s); ++j) y = std::min (bf, acords[j].fi);
                break;
            }
            return y;
        };
        for (size_t ia = 0; ia < acords.size(); ++ia)
        {
            const auto& a = acords[ia];
            const long long x = std::max (bi, a.ini), y = std::min (bf, a.fi);
            if (y - x < 10) continue;
            auto cordes = ! af.normal() ? notes (harmonia::llegeixAcord (a.acord), p.forma, af, a.pas) : notes (harmonia::llegeixAcord (a.acord), p.forma);   // 0.49: oberts, powerchords o octaves
            if (a.pas != 0 && af.normal())   // 0.61: una altra posició CAGED
                if (const auto pc = posicioCaged (harmonia::llegeixAcord (a.acord), p.forma, a.pas).pos; ! pc.buida()) cordes = pc.notes();
            if (cordes.empty()) continue;
            if (p.passos.empty())
            {
                for (int to : cordes) r.push_back ({ x, y - x, to, b.vel, 0 });   // sense ritme: l'acord sencer
                continue;
            }
            Opcions o;
            o.vel = b.vel; o.tempo = tempo; o.variacio = b.variacio; o.llavor = b.llavor;
            o.exacte = b.retocat; o.pasSo = b.pasSo;   // 1.134
            if (af.quina != 0) o.msPerCorda = 13.0;    // 1.143: el rasgueig més obert, que se sentin les cordes
            for (auto n : rasgueja (cordes, p, b.dur, o))   // tot el bloc amb aquest acord; se'n queda el seu tros
            {
                n.ini += bi;
                if (! delTros (n.ini, x, y)) continue;
                n.dur = std::min (n.dur, finsOnSona (ia, n.to, y) - n.ini);
                if (n.dur > 0) r.push_back (n);
            }
        }
        if (af.quina != 0) senseUnissons (r);   // 1.143
        if (b.octava != 0)   // 0.66: una octava més amunt (o avall)
            for (auto& n : r) n.to = std::clamp (n.to + 12 * b.octava, 0, 127);
        return r;
    }

    std::vector<EventMidi> pedalBloc (const BlocPatro& b, const std::vector<Tram>& acords)
    {
        // Pedal «re-ped»: es deixa anar just al canvi i es torna a trepitjar una mica després (30 ticks), a cada acord
        // i un o dos cops per compàs segons el patró. Al final de cada tros, es deixa anar.
        std::vector<EventMidi> r;
        if (b.tipus != "piano" || b.pedal <= 0 || b.silenciat) return r;
        const long long bi = b.ini, bf = b.ini + b.dur;
        const long long compas = std::max (480LL, piano::ticksCompas (b.compas.empty() ? std::string ("4/4") : b.compas));
        const long long cada = b.pedal >= 2 ? std::max (480LL, compas / 2) : compas;
        for (const auto& a : acords)
        {
            const long long x = std::max (bi, a.ini), y = std::min (bf, a.fi);
            if (y - x < 120 || harmonia::llegeixAcord (a.acord).buit()) continue;
            std::vector<long long> canvis { x };
            for (long long t = bi + cada; t < y - 60; t += cada) if (t > x + 60) canvis.push_back (t);
            for (long long t : canvis)
            {
                if (t != x) r.push_back ({ t, 0xB0, 64, 0, 0 });
                r.push_back ({ t + 30, 0xB0, 64, 127, 0 });
            }
            r.push_back ({ y - 20, 0xB0, 64, 0, 0 });
        }
        return r;
    }

    bool escriuBloc (Clip& c, int quin, const std::vector<Tram>& acords, double tempo, const Afinat& af)
    {
        if (quin < 0 || quin >= (int) c.blocs.size()) return false;
        const auto b = c.blocs[(size_t) quin];
        Clip nou;
        nou.midi = true;
        nou.notes = c.notes;
        std::erase_if (nou.notes, [&] (const Nota& n) { return n.ini >= b.ini && n.ini < b.ini + b.dur; });
        for (auto& n : nou.notes)
            if (n.ini < b.ini && n.ini + n.dur > b.ini) n.dur = b.ini - n.ini;   // el que venia sonant s'apaga aquí
        afegeix (nou, notesBloc (b, acords, tempo, af), 0);
        { std::vector<int> cap; midi::ordena (nou.notes, cap); }
        // 0.47: el pedal (CC64) del bloc també és seu: es treu el que hi havia al seu tros i s'hi posa el del patró.
        auto esPedal = [&] (const EventMidi& e) { return e.tipus == 0xB0 && e.num == 64 && e.tick >= b.ini && e.tick < b.ini + b.dur; };
        auto events = c.events;
        std::erase_if (events, esPedal);
        for (auto& e : pedalBloc (b, acords)) events.push_back (e);
        std::stable_sort (events.begin(), events.end(), [] (const EventMidi& x, const EventMidi& y) { return x.tick < y.tick; });
        if (nou.notes == c.notes && events == c.events) return false;
        c.notes = std::move (nou.notes);
        c.events = std::move (events);
        return true;
    }

    namespace
    {
        /** Fa lloc a [ini, fi) dins d'una llista de trossos (blocs o acords): escurça o treu els que trepitja. */
        template <typename T>
        int faLloc (std::vector<T>& v, long long ini, long long fi)
        {
            for (size_t i = 0; i < v.size();)
            {
                auto& x = v[i];
                const long long xfi = x.ini + x.dur;
                if (x.ini < ini && xfi > ini) { x.dur = ini - x.ini; ++i; }
                else if (x.ini >= ini && x.ini < fi)
                {
                    if (xfi > fi) { x.dur = xfi - fi; x.ini = fi; ++i; }
                    else v.erase (v.begin() + (std::ptrdiff_t) i);
                }
                else ++i;
            }
            return (int) (std::find_if (v.begin(), v.end(), [&] (const T& x) { return x.ini > ini; }) - v.begin());
        }
    }

    int posaBloc (Clip& c, BlocPatro b)
    {
        if (b.dur <= 0) return -1;
        // 1.133: si cau al mig d'un patró llarg, el que ve després continua sent d'aquell patró (abans en quedaven les notes
        // soltes, que ja no seguien els acords). Els passos es giren perquè el ritme continuï on era.
        for (size_t i = 0; i < c.blocs.size(); ++i)
        {
            const auto& x = c.blocs[i];
            const long long fi = b.ini + b.dur;
            if (x.ini >= b.ini || x.ini + x.dur <= fi) continue;
            auto cua = x;
            cua.ini = fi;
            cua.dur = x.ini + x.dur - fi;
            auto gira = [&] (std::string& passos, long long pas)
            {
                std::vector<std::string> v;
                std::istringstream e (passos);
                for (std::string s; e >> s;) v.push_back (s);
                if (v.size() < 2 || pas <= 0) return;
                const auto k = (size_t) (((fi - x.ini) / pas) % (long long) v.size());
                if (k == 0) return;
                std::rotate (v.begin(), v.begin() + (std::ptrdiff_t) k, v.end());
                passos.clear();
                for (auto& s : v) passos += (passos.empty() ? "" : " ") + s;
            };
            gira (cua.passos, cua.pasTicks);
            gira (cua.passosEsq, cua.pasTicksEsq);
            c.blocs.insert (c.blocs.begin() + (std::ptrdiff_t) i + 1, cua);
            c.blocs[i].dur = b.ini - c.blocs[i].ini;
            break;
        }
        const int quin = faLloc (c.blocs, b.ini, b.ini + b.dur);
        std::erase_if (c.notes, [&] (const Nota& n) { return n.ini >= b.ini && n.ini < b.ini + b.dur; });
        c.blocs.insert (c.blocs.begin() + quin, b);
        return quin;
    }

    void treuBloc (Clip& c, int quin, bool ambNotes)
    {
        if (quin < 0 || quin >= (int) c.blocs.size()) return;
        const auto b = c.blocs[(size_t) quin];
        if (ambNotes) std::erase_if (c.notes, [&] (const Nota& n) { return n.ini >= b.ini && n.ini < b.ini + b.dur; });
        c.blocs.erase (c.blocs.begin() + quin);
    }

    std::vector<Pas> passosTram (const BlocPatro& b, long long ini, long long dur)
    {
        const auto v = llegeixPassos (b.passos);
        const bool sencer = v.empty() || b.pasTicks <= 0;   // l'acord sencer o un sol cop: al principi del bloc
        const long long pas = sencer ? 480 : b.pasTicks;
        std::vector<Pas> r ((size_t) std::max (1LL, (dur + pas - 1) / pas));
        if (sencer)
        {
            if (ini <= b.ini) { if (v.empty()) r[0].cop = Cop::Avall; else r[0] = v[0]; }
            return r;
        }
        const auto k0 = (size_t) (std::max (0LL, ini - b.ini) / pas);
        for (size_t i = 0; i < r.size(); ++i) r[i] = v[(k0 + i) % v.size()];
        return r;
    }

    int canviaCop (Clip& c, int quin, long long ini, long long dur, long long tick, const Pas& nou)
    {
        if (quin < 0 || quin >= (int) c.blocs.size()) return -1;
        auto b = c.blocs[(size_t) quin];
        if (b.fix || ! b.tipus.empty()) return -1;
        const long long a = std::max (ini, b.ini), f = std::min (ini + dur, b.ini + b.dur);
        if (f <= a || tick < a || tick >= f) return -1;
        auto v = passosTram (b, a, f - a);
        long long pas = b.passos.empty() || b.pasTicks <= 0 ? 480 : b.pasTicks;
        const long long abans = b.pasSo > 0 ? b.pasSo : pas;
        while ((tick - a) % pas != 0 && pas % 2 == 0 && pas / 2 >= 240)
        {
            std::vector<Pas> w (v.size() * 2);
            for (size_t i = 0; i < v.size(); ++i) w[i * 2] = v[i];
            v = std::move (w);
            pas /= 2;
        }
        const auto k = (size_t) ((tick - a) / pas);
        if (k >= v.size()) return -1;
        v[k] = nou;
        b.ini = a; b.dur = f - a;
        b.passos = textPassos (v);
        b.pasTicks = pas;
        b.pasSo = abans > pas ? abans : 0;
        b.retocat = true;
        return posaBloc (c, b);
    }

    int posaAcord (Clip& c, AcordClip a)
    {
        if (a.dur <= 0 || a.acord.empty()) return -1;
        const int quin = faLloc (c.acords, a.ini, a.ini + a.dur);
        c.acords.insert (c.acords.begin() + quin, a);
        return quin;
    }

    int posaAcordFix (Clip& c, AcordClip a)
    {
        if (a.dur <= 0 || a.acord.empty()) return -1;
        const int quin = faLloc (c.acordsFixos, a.ini, a.ini + a.dur);
        c.acordsFixos.insert (c.acordsFixos.begin() + quin, a);
        return quin;
    }

    bool treuAcordsFixos (Clip& c, long long ini, long long fi)
    {
        return std::erase_if (c.acordsFixos, [&] (const AcordClip& a) { return a.ini < fi && a.ini + a.dur > ini; }) > 0;
    }

    void treuAcord (Clip& c, int quin)
    {
        if (quin >= 0 && quin < (int) c.acords.size()) c.acords.erase (c.acords.begin() + quin);
    }

    bool actualitza (Projecte& p)
    {
        bool canvi = false;
        for (auto& t : p.pistes)
        {
            if (! esMidi (t)) continue;
            for (auto& c : t.clips)
            {
                if (! c.midi || c.blocs.empty()) continue;
                auto acords = acordsDe (p, t, c);
                // 0.48: un bloc bloquejat es queda també amb els seus acords (si després canvia la pista d'Acords,
                // la línia dels acords ha de dir el que sona). Es fa el primer cop que es troba bloquejat.
                if (t.segueixAcords && ! c.acordsPropis)
                {
                    bool fixat = false;
                    for (const auto& b : c.blocs)
                    {
                        if (! b.fix) continue;
                        const long long bi = b.ini, bf = b.ini + b.dur;
                        if (std::any_of (c.acordsFixos.begin(), c.acordsFixos.end(), [&] (const AcordClip& a) { return a.ini < bf && a.ini + a.dur > bi; })) continue;
                        for (const auto& a : acords)
                        {
                            const long long x = std::max (bi, a.ini), y = std::min (bf, a.fi);
                            if (y - x >= 10) { posaAcordFix (c, { x, y - x, a.acord }); fixat = true; }
                        }
                    }
                    if (fixat) { acords = acordsDe (p, t, c); canvi = true; }
                }
                const double tempo = edicio::tramA (p, c.pos).tempo;
                for (int i = 0; i < (int) c.blocs.size(); ++i)
                    if (! c.blocs[(size_t) i].fix) canvi = escriuBloc (c, i, acords, tempo, afinatDe (t)) || canvi;
            }
        }
        return canvi;
    }

    int marcaEditats (Clip& despres, const Clip& abans)
    {
        int quants = 0;
        for (auto& b : despres.blocs)
        {
            if (b.fix) continue;
            const bool hiEra = std::any_of (abans.blocs.begin(), abans.blocs.end(), [&] (const BlocPatro& x) { return x.ini == b.ini && x.dur == b.dur; });
            if (! hiEra) continue;   // un bloc nou o mogut no és un retoc de notes
            auto dins = [&] (const Clip& c)
            {
                std::vector<Nota> v;
                for (auto& n : c.notes) if (n.ini >= b.ini && n.ini < b.ini + b.dur) v.push_back (n);
                return v;
            };
            if (dins (despres) != dins (abans)) { b.fix = true; ++quants; }
        }
        return quants;
    }

    namespace
    {
        /** Atzar petit i sempre igual per a la mateixa llavor (splitmix64). */
        struct Atzar
        {
            std::uint64_t s;
            explicit Atzar (std::uint64_t llavor) : s (llavor) {}
            double u()   // 0..1
            {
                std::uint64_t z = (s += 0x9e3779b97f4a7c15ull);
                z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ull;
                z = (z ^ (z >> 27)) * 0x94d049bb133111ebull;
                z ^= z >> 31;
                return (double) (z >> 11) * (1.0 / 9007199254740992.0);
            }
            double s1() { return u() * 2.0 - 1.0; }   // -1..1
        };
    }

    std::vector<Nota> rasgueja (const std::vector<int>& cordes, const Patro& p, long long durada, const Opcions& o)
    {
        std::vector<Nota> r;
        const int n = (int) cordes.size();
        if (n == 0 || durada <= 0 || p.passos.empty()) return r;

        const double v = std::clamp (o.variacio, 0.0, 1.0);
        const double ticksPerMs = std::max (20.0, o.tempo) / 60.0 * (double) ticksPerNegra / 1000.0;
        const long long pas = p.pasTicks > 0 ? p.pasTicks : durada;
        const long long pasD = std::max (pas, o.pasSo);   // 1.134: les durades, amb el pas d'abans de partir-lo
        const long long llargPatro = (long long) p.passos.size();
        // 0.49: amb dues o tres cordes (powerchords, octaves) el cop és gairebé un sol atac, i el palm mute no perd força
        // (amb distorsió el «chug» es toca fort: el que el fa apagat és que dura poc).
        const bool poques = n <= 3;
        const double ms = poques ? std::min (3.0, p.msCorda > 0.0 ? p.msCorda : o.msPerCorda) : p.msCorda > 0.0 ? p.msCorda : o.msPerCorda;
        // El rasgueig sencer no ha d'ocupar més de mig pas (a tempos molt ràpids s'estreny).
        const long long deltaMax = std::max (1LL, pas / (2 * (long long) std::max (1, n)));
        const long long deltaBase = std::max (1LL, std::min ((long long) std::llround (ms * ticksPerMs), deltaMax));
        const long long durMut = std::max (10LL, std::min ((long long) std::llround (45.0 * ticksPerMs), pasD / 2));
        const long long durSlap = std::max (8LL, std::min ((long long) std::llround (14.0 * ticksPerMs), pas / 3));
        const long long durPalm = std::max (10LL, std::min (pas, pasD * 35 / 100));
        const long long durCurt = std::max (10LL, std::min (pas, pasD * 33 / 100));

        std::vector<int> sonant ((size_t) n, -1);   // per corda: la nota que encara sona (índex a r)
        auto apaga = [&] (int s, long long t)
        {
            const int i = sonant[(size_t) s];
            if (i >= 0) r[(size_t) i].dur = std::max (1LL, t - r[(size_t) i].ini);
            sonant[(size_t) s] = -1;
        };
        auto apagaTot = [&] (long long t) { for (int s = 0; s < n; ++s) apaga (s, t); };
        auto petita = [] (long long k, int s) { return (int) (((k * 7 + s * 13 + 3) * 2654435761u >> 16) % 7) - 3; };   // -3..+3, sempre igual
        // una nota: «llarg» = 0 vol dir que sona fins que es torna a tocar
        auto posa = [&] (int s, int to, long long ini, int vel, long long llarg)
        {
            if (ini >= durada || ini < 0) return;
            apaga (s, ini);
            Nota nota;
            nota.ini = ini;
            nota.dur = std::max (1LL, std::min (llarg > 0 ? llarg : durada - ini, durada - ini));
            nota.to = std::clamp (to, 0, 127);
            nota.vel = std::clamp (vel, 1, 127);
            r.push_back (nota);
            if (llarg <= 0) sonant[(size_t) s] = (int) r.size() - 1;
        };

        for (long long k = 0; k * pas < durada; ++k)
        {
            if (p.pasTicks <= 0 && k > 0) break;
            const long long idx = k % llargPatro;
            Pas ps = p.passos[(size_t) idx];
            long long t = k * pas;
            int velExtra = p.crescendo != 0 && llargPatro > 1 ? (int) std::llround (p.crescendo * ((double) idx / (double) (llargPatro - 1) - 0.5)) : 0;
            double escalaDelta = 1.0;
            int saltaGreus = 0, saltaAgudes = 0;

            if (v > 0.0)
            {
                // 0.32: variació. Cada pas té el seu atzar (llavor + número de pas): cada repetició canvia.
                Atzar a ((std::uint64_t) o.llavor * 0x100000001b3ull + (std::uint64_t) k * 0x9e37ull + 17);
                const bool primer = idx == 0;
                const bool rasgueig = ps.dit == Dit::Cap && ps.tec != Tecnica::Slap;
                if (ps.cop == Cop::Res && ! primer && pas >= 240 && rasgueig && ! o.exacte)
                {
                    const double x = a.u();
                    if (x < 0.10 * v) { ps.cop = Cop::Amunt; ps.suau = true; ps.abast = Abast::Aguts; }      // cop fantasma
                    else if (x < 0.15 * v) ps.cop = Cop::MutAmunt;                                            // rascada
                }
                else if (ps.cop == Cop::Amunt && ! ps.accent && ! primer && ps.dit == Dit::Cap && ! o.exacte && a.u() < 0.07 * v)
                    ps.cop = Cop::Res;                                                                        // amunt que no hi és
                if (! primer) t = std::max (0LL, t + (long long) std::llround (a.s1() * 12.0 * v));
                velExtra += (int) std::llround (a.s1() * ((ps.cop == Cop::MutAvall || ps.cop == Cop::MutAmunt) ? 14.0 : 8.0) * v);
                escalaDelta = 1.0 + a.s1() * 0.35 * v;
                if (ps.cop == Cop::Avall && rasgueig && ps.abast == Abast::Totes && n > 4 && a.u() < 0.22 * v) saltaGreus = 1;
                if (ps.cop == Cop::Amunt && n > 4 && a.u() < 0.25 * v) saltaAgudes = -1;   // de vegades n'agafa 5
            }
            if (ps.cop == Cop::Res) continue;
            if (ps.cop == Cop::Silenci) { apagaTot (t); continue; }
            const long long delta = std::max (1LL, std::min ((long long) std::llround ((double) deltaBase * escalaDelta), deltaMax));
            const int acc = ps.accent ? 22 : 0;
            const int fluix = ps.suau ? -18 : 0;

            // ---- dits ----
            if (ps.dit != Dit::Cap)
            {
                const int vp = o.vel + 5 + acc + fluix + velExtra, vd = o.vel - 12 + acc + fluix + velExtra;
                auto aguda = [&] (int desDalt) { return std::max (0, n - 1 - desDalt); };
                switch (ps.dit)
                {
                    case Dit::P:  posa (0, cordes[0], t, vp + petita (k, 0), 0); break;
                    case Dit::P2: { const int s = std::min (1, n - 1); posa (s, cordes[(size_t) s], t, vp - 4 + petita (k, s), 0); } break;
                    case Dit::I:  { const int s = aguda (2); posa (s, cordes[(size_t) s], t, vd + petita (k, s), 0); } break;
                    case Dit::M:  { const int s = aguda (1); posa (s, cordes[(size_t) s], t, vd + petita (k, s), 0); } break;
                    case Dit::A:  { const int s = aguda (0); posa (s, cordes[(size_t) s], t, vd + 2 + petita (k, s), 0); } break;
                    case Dit::PolzeAcord: posa (0, cordes[0], t, vp + petita (k, 0), 0); [[fallthrough]];
                    case Dit::Pluck:
                        for (int j = 0; j < 3 && j < n - 1; ++j) { const int s = aguda (j); posa (s, cordes[(size_t) s], t, vd + petita (k, s), 0); }
                        if (n == 1 && ps.dit == Dit::Pluck) posa (0, cordes[0], t, vd, 0);
                        break;
                    case Dit::Tap: { const int s = aguda (0); posa (s, cordes[(size_t) s] + 12, t, o.vel + 15 + acc + velExtra, pas / 2); } break;
                    case Dit::Rasguejat:
                    {
                        // quatre dits (e, a, m, i) avall molt seguits
                        const long long entre = std::max (4LL, std::min ((long long) std::llround (28.0 * ticksPerMs), pas / 5));
                        const long long d2 = std::max (1LL, std::min ((long long) std::llround (3.0 * ticksPerMs), entre / (long long) std::max (1, n)));
                        for (int f = 0; f < 4; ++f)
                            for (int s = 0; s < n; ++s)
                                posa (s, cordes[(size_t) s], t + f * entre + s * d2, o.vel - 6 + 4 * f + acc + velExtra - (s == 0 ? 0 : 2) + petita (k + f, s), 0);
                    } break;
                    case Dit::Cap: break;
                }
                continue;
            }

            const bool mut = ps.cop == Cop::MutAvall || ps.cop == Cop::MutAmunt;
            const bool slap = ps.tec == Tecnica::Slap;
            const bool palm = ps.tec == Tecnica::Palm;
            if (mut || slap || palm) apagaTot (t);
            const bool avall = ps.cop == Cop::Avall || ps.cop == Cop::MutAvall;

            // quines cordes (índexs de greu a aguda)
            int de = 0, fins = n;                        // [de, fins)
            if (slap) { de = 0; fins = n; }
            else if (ps.abast == Abast::Baix) { de = 0; fins = 1; }
            else if (ps.abast == Abast::Aguts) { de = std::max (0, n - 4); fins = n; }
            else if (palm && avall) { de = 0; fins = std::min (n, 4); }      // el palm mute agafa les greus
            else if (! avall) { de = std::max (0, n - 4 + saltaAgudes); fins = n; }   // amunt: la pua només arriba a les agudes
            de = std::min (de + saltaGreus, fins - 1);
            // 0.49: dit lliure (riffs de rock'n'roll): fonamental i una nota més a la corda del costat.
            const bool lliure = ps.lliure >= 5 && ps.lliure <= 7 && ! mut && ! slap && n >= 2 && cordes[1] - cordes[0] == 7;
            if (lliure)
            {
                for (int s = 2; s < n; ++s) apaga (s, t);
                if (ps.abast != Abast::Baix) { de = 0; fins = 2; }
            }
            const int toLliure = lliure ? cordes[0] + (ps.lliure == 5 ? 7 : ps.lliure == 6 ? 9 : 10) : 0;

            long long llarg = 0;
            if (mut) llarg = durMut;
            else if (slap) llarg = durSlap;
            else if (palm) llarg = durPalm;
            else if (ps.curt) llarg = durCurt;
            if (ps.curt && llarg > durCurt) llarg = durCurt;

            const int quantes = fins - de;
            for (int j = 0; j < quantes; ++j)
            {
                const int s = avall ? de + j : fins - 1 - j;
                const long long ini = t + (slap ? j * std::max (1LL, delta / 3) : j * delta);
                int vel;
                if (mut) vel = 44 - 2 * j + (ps.accent ? 8 : 0);
                else if (slap) vel = o.vel + 14 + acc - j;
                else
                {
                    vel = o.vel + acc + fluix + (palm ? (poques ? -4 : -14) : 0);
                    vel += avall ? (j == 0 ? 10 : -2 * j) : (j == 0 ? -2 : -8 - 3 * j);
                }
                vel += velExtra + petita (k, s);
                posa (s, lliure && s == 1 ? toLliure : cordes[(size_t) s], ini, vel, llarg);
            }
            if (ps.curt && ! mut && ! slap && ! palm) { /* ja duren poc: les cordes no queden sonant */ }
        }
        std::stable_sort (r.begin(), r.end(), [] (const Nota& a, const Nota& b) { return a.ini < b.ini; });
        return r;
    }

    std::vector<int> afegeix (Clip& c, const std::vector<Nota>& notes, long long ini)
    {
        std::vector<Nota> noves;
        for (auto n : notes)
        {
            n.ini += ini;
            noves.push_back (n);
            c.notes.push_back (n);
        }
        std::vector<int> cap;
        midi::ordena (c.notes, cap);
        std::vector<int> r;
        for (int i = 0; i < (int) c.notes.size(); ++i)
            for (size_t j = 0; j < noves.size(); ++j)
                if (noves[j].to >= 0 && c.notes[(size_t) i] == noves[j]) { r.push_back (i); noves[j].to = -1; break; }
        return r;
    }
}
