#include <mibase/PatronsBateria.h>
#include <mibase/Bateria.h>
#include <mibase/Midi.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <memory>

namespace mibase::bateria
{
    namespace
    {
        const char* const etiquetes[numPistesPatro] = { "HH", "RD", "CR", "SN", "KK", "T1", "T2", "FT" };
        bool buida (const std::string& s) { return s.find_first_not_of ('-') == std::string::npos; }
        /** Copia el compàs «de» al compàs «a» (0..3). (1.108: les caselles per compàs surten de la llargada de la tira) */
        void copiaCompas (std::string& s, int de, int a)
        {
            const size_t C = s.size() / (size_t) compassosPatro;
            s.replace ((size_t) a * C, C, s, (size_t) de * C, C);
        }

        std::uint32_t barreja (std::uint32_t a, std::uint32_t b, std::uint32_t c, std::uint32_t d)
        {
            std::uint32_t h = a * 2654435761u ^ (b + 0x9E3779B9u) * 40503u ^ (c + 1u) * 2246822519u ^ (d + 7u) * 3266489917u;
            h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; h *= 3266489917u; h ^= h >> 16;
            return h;
        }

        /** La nota de la primera fila que sigui d'un d'aquests tipus (per ordre de preferència); -1 si no n'hi ha cap.
            Amb una pista sense files, la General MIDI del primer. */
        int notaDe (const std::vector<FilaBateria>& files, std::initializer_list<const char*> tipusPref)
        {
            if (files.empty()) return notaDeTipus (*tipusPref.begin());
            for (auto* t : tipusPref)
                for (auto& f : files) if (f.tipus == t) return f.nota;
            return -1;
        }

        int notaDeCop (const std::vector<FilaBateria>& files, int pista, char ch)
        {
            switch (pista)
            {
                case PHH: return ch == 'o' ? notaDe (files, { "hihat-obert", "hihat" }) : notaDe (files, { "hihat", "hihat-pedal", "hihat-obert" });
                case PRD: return ch == 'X' ? notaDe (files, { "ride", "hihat-obert", "hihat" }) : notaDe (files, { "ride", "hihat" });
                case PCR: return notaDe (files, { "crash", "ride", "hihat-obert" });
                case PSN: return notaDe (files, { "snare", "rim", "clap" });
                case PKK: return notaDe (files, { "kick" });
                case PT1: return notaDe (files, { "tom-agut", "tom", "tom-mig", "tom-greu", "snare" });
                case PT2: return notaDe (files, { "tom-mig", "tom", "tom-agut", "tom-greu", "snare" });
                case PFT: return notaDe (files, { "tom-greu", "tom", "tom-mig", "tom-agut", "snare" });
                default: return -1;
            }
        }

        /** Un cop «de mans» (caixa o toms) que no és una nota fantasma. */
        bool copDeMans (const GraellaPatro& g, int k)
        {
            if (k < 0 || k >= (int) g.p[0].size()) return false;
            for (int pi : { (int) PSN, (int) PT1, (int) PT2, (int) PFT })
            {
                const char c = g.p[(size_t) pi][(size_t) k];
                if (c != '-' && c != 'g') return true;
            }
            return false;
        }

        /** 1.138: un patró que no és de sèrie, amb els seus textos (PatroBat en té els punters). */
        struct Meu { PatroPropi d; PatroBat p; };
        using Llista = std::vector<std::unique_ptr<Meu>>;
        Llista& elsPropis() { static Llista l; return l; }
        Llista& elsApresos() { static Llista l; return l; }
        std::vector<PatroPropi>& dadesPropis() { static std::vector<PatroPropi> v; return v; }
        const Meu* meu (int num)
        {
            for (auto* l : { &elsPropis(), &elsApresos() }) for (auto& m : *l) if (m->d.num == num) return m.get();
            return nullptr;
        }
        void munta (std::vector<PatroPropi> v, Llista& l, std::vector<PatroPropi>& dades)
        {
            l.clear();
            for (auto& x : v)
            {
                auto m = std::make_unique<Meu>();
                m->d = x;
                auto& d = m->d;
                m->p = { d.num, d.nom.c_str(), d.ref.c_str(), d.grup.c_str(), d.ajuda.c_str(), {}, d.caselles, d.temps };
                for (int i = 0; i < numPistesPatro; ++i)
                {
                    d.g.p[(size_t) i].resize ((size_t) m->p.llarg(), '-');
                    m->p.files.push_back ({ etiquetes[i], d.g.p[(size_t) i].c_str() });
                }
                for (auto& w : d.vars) if (w) for (auto& s : w->p) s.resize ((size_t) m->p.llarg(), '-');
                l.push_back (std::move (m));
            }
            dades = std::move (v);
        }

        unsigned capaDeNota (const std::vector<FilaBateria>& files, int to)
        {
            for (auto& f : files) if (f.nota == to) return capaDeTipus (f.tipus);
            for (auto& t : tipus()) if (t.nota == to) return capaDeTipus (t.id);
            return 0;
        }
        /** Fa lloc a [a, fi) a la línia de patrons (els cops no es toquen). */
        void buidaBlocs (std::vector<BlocBateria>& v, long long a, long long fi)
        {
            std::vector<BlocBateria> r;
            for (auto& b : v)
            {
                const long long bf = b.ini + b.dur;
                if (bf <= a || b.ini >= fi) { r.push_back (b); continue; }
                if (b.ini < a) { auto x = b; x.dur = a - b.ini; r.push_back (x); }
                if (bf > fi) { auto x = b; x.ini = fi; x.dur = bf - fi; r.push_back (x); }
            }
            v = std::move (r);
        }
    }

    const char* nomCapa (int k)
    {
        static const char* const n[numCapes] = { "Bombo", "Caixa", "Hihat", "Plats", "Toms" };
        return k >= 0 && k < numCapes ? n[k] : "";
    }

    const std::vector<PatroBat>& patronsBat()
    {
        static const std::vector<PatroBat> v = {
#include "PatronsBateriaDades.inc"
        };
        return v;
    }

    const PatroBat* patroBat (int num)
    {
        for (auto& p : patronsBat()) if (p.num == num) return &p;
        if (const auto* m = meu (num)) return &m->p;
        return nullptr;
    }

    void posaPropis (std::vector<PatroPropi> v)  { munta (std::move (v), elsPropis(), dadesPropis()); }
    void posaApresos (std::vector<PatroPropi> v) { std::vector<PatroPropi> cap; munta (std::move (v), elsApresos(), cap); }
    const std::vector<PatroPropi>& propis() { return dadesPropis(); }
    std::vector<const PatroBat*> patronsBatTots()
    {
        std::vector<const PatroBat*> v;
        for (auto& p : patronsBat()) v.push_back (&p);
        for (auto* l : { &elsPropis(), &elsApresos() }) for (auto& m : *l) v.push_back (&m->p);
        return v;
    }

    GraellaPatro graellaDeNotes (const std::vector<Nota>& notes, const std::vector<FilaBateria>& files, long long a, int compassos, long long tc, int C)
    {
        GraellaPatro g;
        for (auto& s : g.p) s.assign ((size_t) (C * compassosPatro), '-');
        compassos = std::clamp (compassos, 1, compassosPatro);
        if (tc <= 0) return g;
        auto tipusDe = [&] (int to) -> std::string
        {
            for (auto& f : files) if (f.nota == to) return f.tipus;
            for (auto& t : tipus()) if (t.nota == to) return t.id;
            return {};
        };
        for (auto& n : notes)
        {
            const auto k = (long long) std::floor ((double) (n.ini - a) * C / (double) tc + 0.5);   // la casella més propera
            if (k < 0 || k >= (long long) C * compassos) continue;
            const auto t = tipusDe (n.to);
            int pi = -1;
            char ch = n.vel >= 108 ? 'X' : 'x';
            if (t == "kick") pi = PKK;
            else if (t == "snare" || t == "rim" || t == "clap") { pi = PSN; if (n.vel < 55) ch = 'g'; }
            else if (t == "hihat-obert") { pi = PHH; ch = 'o'; }
            else if (t.rfind ("hihat", 0) == 0) pi = PHH;
            else if (t == "ride") pi = PRD;
            else if (t == "crash") pi = PCR;
            else if (t == "tom-agut") pi = PT1;
            else if (t == "tom-greu") pi = PFT;
            else if (t.rfind ("tom", 0) == 0) pi = PT2;
            if (pi < 0) continue;   // percussió i altres: un patró no en té
            auto& on = g.p[(size_t) pi][(size_t) k];
            if (on == '-' || on == 'g' || ch == 'o' || ch == 'X') on = ch;
        }
        for (auto& s : g.p)
            for (int b = compassos; b < compassosPatro; ++b) copiaCompas (s, b % compassos, b);
        return g;
    }

    const char* nomVariacio (Variacio v)
    {
        switch (v)
        {
            case Variacio::Original:   return "Original";
            case Variacio::Estrofa:    return "Estrofa";
            case Variacio::PreTornada: return "Pont";   // 1.133: la d'abans de la tornada
            case Variacio::Tornada:    return "Tornada";
            case Variacio::Pont:       return "C";
            case Variacio::SenseTall:  return "Sense tall";
        }
        return "";
    }

    const char* ajudaVariacio (Variacio v)
    {
        switch (v)
        {
            case Variacio::Original:   return "Tal com és: tres compassos de ritme i el quart amb el tall";
            case Variacio::Estrofa:    return "Més suau: hihat tancat, sense crash ni tall, tot una mica més fluix";
            case Variacio::PreTornada: return "Creix: caixa a totes les negres al tercer compàs i redoble que puja al quart";
            case Variacio::Tornada:    return "Oberta i forta: el hihat passa al ride amb la campana a les negres i crash a l'entrada";
            case Variacio::Pont:       return "Mig temps: la caixa només al tercer temps, bombo i plats més espaiats; al final, el tall per sortir-ne";
            case Variacio::SenseTall:  return "El ritme sense el tall del quart compàs: per repetir-lo seguit";
        }
        return "";
    }

    unsigned capaDePista (int pista)
    {
        switch (pista)
        {
            case PHH: return CapaHihat;
            case PRD: case PCR: return CapaPlats;
            case PSN: return CapaCaixa;
            case PKK: return CapaBombo;
            case PT1: case PT2: case PFT: return CapaToms;
            default: return 0;
        }
    }

    unsigned capaDeTipus (const std::string& t)
    {
        if (t == "kick") return CapaBombo;
        if (t == "snare" || t == "rim" || t == "clap") return CapaCaixa;
        if (t.rfind ("hihat", 0) == 0) return CapaHihat;
        if (t == "ride" || t == "crash") return CapaPlats;
        if (t.rfind ("tom", 0) == 0) return CapaToms;
        return 0;
    }

    unsigned capesDe (const GraellaPatro& g)
    {
        unsigned m = 0;
        for (int i = 0; i < numPistesPatro; ++i) if (! buida (g.p[(size_t) i])) m |= capaDePista (i);
        return m;
    }

    GraellaPatro graella (const PatroBat& p, Variacio v)
    {
        // 1.108: les caselles per compàs (C), per temps (B: 4 binari, 3 ternari) i el patró sencer (llargPatro)
        if (const auto* m = p.num >= primerPropi ? meu (p.num) : nullptr; m != nullptr && m->d.vars[(size_t) v]) return *m->d.vars[(size_t) v];   // 1.138
        const int C = p.caselles, T = std::max (1, p.temps), B = p.perTemps(), llargPatro = p.llarg();
        GraellaPatro g;
        for (auto& s : g.p) s.assign ((size_t) llargPatro, '-');
        for (auto& [et, tira] : p.files)
            for (int i = 0; i < numPistesPatro; ++i)
                if (std::strcmp (et, etiquetes[i]) == 0)
                {
                    const size_t n = std::min (std::strlen (tira), (size_t) llargPatro);
                    for (size_t k = 0; k < n; ++k) g.p[(size_t) i][k] = tira[k];
                }
        if (v == Variacio::Original) return g;

        const GraellaPatro orig = g;
        auto& HH = g.p[PHH]; auto& RD = g.p[PRD]; auto& CR = g.p[PCR]; auto& SN = g.p[PSN]; auto& KK = g.p[PKK];
        auto treuTall = [&] { for (auto& s : g.p) copiaCompas (s, 1, 3); };
        /** La segona meitat del quart compàs torna a ser la de l'original (el tall). */
        auto tallFinal = [&]
        {
            for (int i = 0; i < numPistesPatro; ++i)
                g.p[(size_t) i].replace ((size_t) (3 * C + C / 2), (size_t) (C / 2), orig.p[(size_t) i], (size_t) (3 * C + C / 2), (size_t) (C / 2));
        };

        switch (v)
        {
            case Variacio::SenseTall:
                treuTall();
                break;

            case Variacio::Estrofa:
            {
                treuTall();
                CR.assign ((size_t) llargPatro, '-');
                if (buida (HH) && ! buida (RD)) { HH = RD; RD.assign ((size_t) llargPatro, '-'); }   // el ride baixa al hihat
                for (auto& c : HH) if (c == 'o' || c == 'X') c = 'x';
                for (auto& c : RD) if (c == 'X') c = 'x';
                // una petita obertura a l'última corxera, per marcar el final de la frase
                const int ult = llargPatro - (B == 4 ? 2 : 1);   // l'última corxera (o el darrer treset)
                if (HH[(size_t) ult] != '-') HH[(size_t) ult] = 'o';
                break;
            }

            case Variacio::PreTornada:
            {
                treuTall();
                for (int s = 0; s < C; s += (T >= 4 ? 2 * B : B)) if (SN[(size_t) (2 * C + s)] == '-') SN[(size_t) (2 * C + s)] = 'x';   // caixa a totes les negres
                const size_t b = (size_t) (3 * C);
                for (int s = 0; s < C; ++s)
                {
                    SN[b + (size_t) s] = s < C / 2 ? (s % (B == 4 ? 2 : B) == 0 ? 'x' : '-') : (s == C - 1 ? 'X' : 'x');
                    KK[b + (size_t) s] = s % B == 0 ? 'X' : '-';
                    CR[b + (size_t) s] = '-';
                    if (s >= C / 2) for (int i : { (int) PHH, (int) PRD, (int) PT1, (int) PT2, (int) PFT }) g.p[(size_t) i][b + (size_t) s] = '-';
                }
                break;
            }

            case Variacio::Tornada:
            {
                if (buida (RD) && ! buida (HH))
                {
                    for (int k = 0; k < llargPatro; ++k)
                        if (HH[(size_t) k] != '-' && (B == 4 ? k % 2 == 0 : k % B == 0)) RD[(size_t) k] = k % B == 0 ? 'X' : 'x';
                    // el tall del final es queda al hihat (les obertures de l'original)
                    for (int k = 0; k < llargPatro; ++k) if (! (k >= 3 * C + C / 2 && HH[(size_t) k] == 'o')) HH[(size_t) k] = '-';
                    for (int k = 3 * C + C / 2; k < llargPatro; ++k) if (HH[(size_t) k] == 'o') RD[(size_t) k] = '-';
                }
                else if (! buida (RD))
                {
                    for (int k = 0; k < llargPatro; k += B) if (RD[(size_t) k] != '-') RD[(size_t) k] = 'X';
                }
                for (int k : { 0, 2 * C })
                {
                    CR[(size_t) k] = 'X';
                    KK[(size_t) k] = 'X';
                    HH[(size_t) k] = '-';   // la mà va al crash
                    RD[(size_t) k] = '-';
                }
                break;
            }

            case Variacio::Pont:
            {
                int backbeats = 0;
                std::vector<int> contra;   // els temps «2 i 4» (de 3/4: el 2 i el 3; de 6/8: el 2)
                if (T >= 4) contra = { B, 3 * B }; else if (T == 3) contra = { B, 2 * B }; else contra = { B };
                for (int b = 0; b < 3; ++b) for (int s : contra) { const char c = orig.p[PSN][(size_t) (b * C + s)]; if (c != '-' && c != 'g') ++backbeats; }
                const bool jaMigTemps = backbeats == 0;
                const int migTemps = T >= 3 ? 2 * B : B;   // la caixa del mig temps
                auto de16 = [&] (int s, std::initializer_list<int> llista) { for (int x : llista) if (s == x * B / 4) return true; return false; };
                for (int k = 0; k < llargPatro; ++k)
                {
                    const int s = k % C;
                    if (! jaMigTemps)
                    {
                        if (SN[(size_t) k] != 'g') SN[(size_t) k] = s == migTemps ? 'X' : '-';
                        if (! de16 (s, { 0, 6, 7, 10, 11 })) KK[(size_t) k] = '-';
                        for (auto* t : { &HH, &RD }) if (B == 4 ? s % 2 != 0 : s % B != 0) (*t)[(size_t) k] = '-';
                    }
                    else
                    {
                        if (! de16 (s, { 0, 10, 11 })) KK[(size_t) k] = '-';
                        for (auto* t : { &HH, &RD }) if (s % B != 0) (*t)[(size_t) k] = '-';
                    }
                    if (s == 0) KK[(size_t) k] = 'X';
                    if (k != 0) CR[(size_t) k] = '-';
                }
                tallFinal();
                break;
            }

            case Variacio::Original: break;
        }
        return g;
    }

    int velocitatPatro (const PatroBat& p, const GraellaPatro& g, Variacio v, int pista, int pas)
    {
        const int C = p.caselles, B = p.perTemps(), llargPatro = p.llarg();   // 1.108
        if (pista < 0 || pista >= numPistesPatro || pas < 0 || pas >= llargPatro) return 0;
        const auto& tira = g.p[(size_t) pista];
        const char ch = tira[(size_t) pas];
        if (ch == '-') return 0;
        const int compas = pas / C, s = pas % C;
        const std::uint32_t h = barreja ((std::uint32_t) p.num, (std::uint32_t) pista, (std::uint32_t) pas, (std::uint32_t) v);
        auto hiHa = [&] (int k) { return k >= 0 && k < llargPatro && tira[(size_t) k] != '-'; };

        // Notes fantasma: molt fluixes, i no les toca cap escala.
        if (ch == 'g') return 36 + (int) (h % 9u);

        double vel = 90.0;
        int ball = 3;   // quant balla a l'atzar (±)
        switch (pista)
        {
            case PKK:
                vel = s == 0 ? 118.0 : s % B == 0 ? 110.0 : (B == 4 && s % 2 == 0) ? 104.0 : 98.0;
                if (ch == 'x') vel -= 12.0;
                if (s % B != 0 && hiHa (pas + 1)) vel -= 12.0;      // doble de bombo: el primer cop, més fluix
                break;

            case PSN: case PT1: case PT2: case PFT:
            {
                if (pista == PSN) vel = (s != 0 && s % B == 0) ? 116.0 : 104.0;
                else vel = pista == PFT ? 108.0 : 106.0;
                if (ch == 'x') vel -= 13.0;
                else if (pista != PSN && s % B != 0) vel -= 5.0;                      // als toms, el temps pesa més
                // Redobles i talls: una tirada curta de cops seguits comença fluixa i creix. Primer es mira la
                // tirada del mateix tambor; si no en fa, la de caixa i toms junts (un tall que baixa pels toms).
                // Una tirada llarga no és un tall, és el ritme (un ostinato de goliat): es queda amb els seus accents.
                auto tirada = [&] (auto&& toca, int& i0, int& i1)
                {
                    i0 = i1 = pas;
                    while (toca (i0 - 1)) --i0;
                    while (toca (i1 + 1)) ++i1;
                    const int n = i1 - i0 + 1;
                    return n <= 8 || (n <= C && i0 >= 3 * C) ? n : 0;     // un compàs sencer només compta si és l'últim
                };
                auto propi = [&] (int k) { return k >= 0 && k < llargPatro && tira[(size_t) k] != '-' && tira[(size_t) k] != 'g'; };
                int i0 = pas, i1 = pas;
                int llarg = tirada (propi, i0, i1);
                if (llarg > 0 && llarg < 3)
                {
                    int j0 = pas, j1 = pas;
                    const int junts = tirada ([&] (int k) { return copDeMans (g, k); }, j0, j1);
                    if (junts >= 3) { llarg = junts; i0 = j0; i1 = j1; }
                }
                if (llarg >= 3)
                {
                    const double t = (double) (pas - i0) / (double) (llarg - 1);
                    vel = (pista == PSN ? 82.0 : 84.0) + 38.0 * t;
                    if ((pas - i0) % 2 == 1 && pas != i1) vel -= 4.0;     // la mà feble
                }
                else if (llarg == 2)
                    vel += pas == i0 ? -12.0 : 2.0;
                if (v == Variacio::PreTornada && compas == 3 && pista == PSN) vel = 72.0 + 3.3 * (double) s * 16.0 / C;   // tot el compàs puja
                break;
            }

            case PHH:
            {
                bool semis = false;   // el compàs va a semicorxeres?
                if (B == 4) for (int k = compas * C + 1; k < (compas + 1) * C; k += 2) if (tira[(size_t) k] != '-') { semis = true; break; }
                static const double perSemis[4] = { 100.0, 62.0, 82.0, 66.0 };
                if (B == 4) vel = semis ? perSemis[s % 4] : (s % 4 == 0 ? 98.0 : s % 2 == 0 ? 78.0 : 70.0);
                else vel = s % B == 0 ? 98.0 : s % B == 2 ? 80.0 : 70.0;   // 1.108: tresets (el darrer porta al temps següent)
                if (ch == 'X') vel = std::max (vel + 14.0, 110.0);
                if (ch == 'o') vel = s % B == 0 ? 106.0 : 98.0;
                ball = 5;
                break;
            }

            case PRD:
                vel = ch == 'X' ? (s % B == 0 ? 112.0 : 102.0) : (s % B == 0 ? 94.0 : (B == 4 ? s % 2 == 0 : s % B == 2) ? 76.0 : 66.0);
                ball = 5;
                break;

            case PCR:
                vel = ch == 'X' ? 120.0 : 104.0;
                break;

            default: break;
        }
        if (v == Variacio::PreTornada && compas == 3 && pista == PKK) vel = 100.0 + (double) s * 16.0 / C;
        // Cada compàs, una mica diferent (el segon afluixa, el quart empeny), i un petit ball a cada cop.
        vel += compas == 1 ? -1.0 : compas == 3 ? 2.0 : 0.0;
        vel += (double) ((int) (h % (std::uint32_t) (2 * ball + 1)) - ball);
        vel *= v == Variacio::Estrofa ? 0.88 : v == Variacio::Tornada ? 1.05 : v == Variacio::Pont ? 0.94 : 1.0;
        return std::clamp ((int) std::lround (vel), 1, 127);
    }

    std::vector<Nota> notesDePatro (const PatroBat& p, Variacio v, unsigned capes, int compassos, long long ticksCompas,
                                    const std::vector<FilaBateria>& files, long long iniTicks)
    {
        std::vector<Nota> out;
        if (compassos <= 0 || ticksCompas <= 0) return out;
        const GraellaPatro g = graella (p, v);
        const int C = p.caselles;   // 1.108
        for (int b = 0; b < compassos; ++b)
            for (int pi = 0; pi < numPistesPatro; ++pi)
            {
                if ((capaDePista (pi) & capes) == 0) continue;
                for (int s = 0; s < C; ++s)
                {
                    const int pas = (b % compassosPatro) * C + s;
                    const char ch = g.p[(size_t) pi][(size_t) pas];
                    if (ch == '-') continue;
                    const int nota = notaDeCop (files, pi, ch);
                    if (nota < 0) continue;
                    Nota n;
                    n.ini = iniTicks + b * ticksCompas + s * ticksCompas / C;
                    n.dur = std::max (1LL, ticksCompas / C);
                    n.to = nota;
                    n.vel = velocitatPatro (p, g, v, pi, pas);
                    // dues pistes que cauen a la mateixa fila (una pista sense ride, per exemple): un sol cop, el més fort
                    auto it = std::find_if (out.begin(), out.end(), [&] (const Nota& x) { return x.ini == n.ini && x.to == n.to; });
                    if (it != out.end()) it->vel = std::max (it->vel, n.vel);
                    else out.push_back (n);
                }
            }
        std::vector<int> cap;
        midi::ordena (out, cap);
        return out;
    }

    int posaPatro (Clip& c, const PatroBat& p, Variacio v, unsigned capes, const std::vector<FilaBateria>& files,
                   long long ticksCompas, long long a, long long fi)
    {
        if (ticksCompas <= 0 || fi <= a || (capes & CapaTot) == 0) return 0;
        auto capaDeNota = [&] (int to) -> unsigned
        {
            for (auto& f : files) if (f.nota == to) return capaDeTipus (f.tipus);
            for (auto& t : tipus()) if (t.nota == to) return capaDeTipus (t.id);
            return 0;
        };
        c.notes.erase (std::remove_if (c.notes.begin(), c.notes.end(), [&] (const Nota& x)
                       { return x.ini >= a && x.ini < fi && (capaDeNota (x.to) & capes) != 0; }), c.notes.end());
        const int compassos = (int) ((fi - a + ticksCompas - 1) / ticksCompas);
        int posades = 0;
        for (auto& n : notesDePatro (p, v, capes, compassos, ticksCompas, files, a))
            if (n.ini < fi) { c.notes.push_back (n); ++posades; }
        std::vector<int> cap;
        midi::ordena (c.notes, cap);
        return posades;
    }

    int posaBloc (Clip& c, const PatroBat& p, Variacio v, unsigned capes, const std::vector<FilaBateria>& files, long long tc, long long a, long long fi)
    {
        capes &= CapaTot;
        if (tc <= 0 || fi <= a || capes == 0) return 0;
        auto ambPatro = [&] (long long t) { return std::any_of (c.blocsBat.begin(), c.blocsBat.end(), [t] (const BlocBateria& b) { return t >= b.ini && t < b.ini + b.dur; }); };
        c.notes.erase (std::remove_if (c.notes.begin(), c.notes.end(), [&] (const Nota& x)
                       { return x.ini >= a && x.ini < fi && (capaDeNota (files, x.to) & capes) != 0 && (x.patro || ! ambPatro (x.ini)); }), c.notes.end());
        int posades = 0;
        const auto amaTick = c.notes.size();
        for (auto n : notesDePatro (p, v, capes, (int) ((fi - a + tc - 1) / tc), tc, files, a))
        {
            if (n.ini >= fi) continue;
            // un cop fet a mà al mateix lloc mana
            if (std::any_of (c.notes.begin(), c.notes.begin() + (long) amaTick, [&] (const Nota& x) { return x.to == n.to && std::llabs (x.ini - n.ini) < 60; })) continue;
            n.patro = true;
            c.notes.push_back (n);
            ++posades;
        }
        // si no són totes les capes, el que hi havia de les altres continua: el bloc en diu els dos noms
        std::string nom = p.nom;
        if (capes != CapaTot)
            for (auto& b : c.blocsBat)
                if (b.ini < fi && b.ini + b.dur > a && (b.capes & ~capes) != 0 && b.num != p.num)
                {
                    nom = b.nom.substr (0, b.nom.find (" + ")) + " + " + p.nom;
                    break;
                }
        unsigned totes = capes;
        for (auto& b : c.blocsBat) if (b.ini < fi && b.ini + b.dur > a) totes |= b.capes;
        buidaBlocs (c.blocsBat, a, fi);
        c.blocsBat.push_back ({ a, fi - a, p.num, nom, (int) v, totes });
        std::sort (c.blocsBat.begin(), c.blocsBat.end(), [] (const BlocBateria& x, const BlocBateria& y) { return x.ini < y.ini; });
        std::vector<int> cap;
        midi::ordena (c.notes, cap);
        return posades;
    }

    void treuBloc (Clip& c, int quin)
    {
        if (quin < 0 || quin >= (int) c.blocsBat.size()) return;
        const auto b = c.blocsBat[(size_t) quin];
        c.notes.erase (std::remove_if (c.notes.begin(), c.notes.end(), [&] (const Nota& x) { return x.patro && x.ini >= b.ini && x.ini < b.ini + b.dur; }), c.notes.end());
        c.blocsBat.erase (c.blocsBat.begin() + quin);
    }
}
