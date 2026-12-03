#include "mibase/VocalMelody.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <memory>

/* 1.55: Mibase Vocal Melody. Síntesi de veu per formants (com els sintetitzadors de veu clàssics, tipus Klatt):
   - Font: un pols glotal (Rosenberg) derivat i suavitzat, amb una mica d'alè (soroll) i jitter.
   - Nas: un pol i un zero a 270 Hz que s'anul·len; per a la n i la m el zero puja (el «forat» del murmuri nasal).
   - Boca: 5 ressonadors en cascada (F1..F5) amb amplades de banda.
   - Consonants: rampes de les formants cap al «locus» de cada consonant, tancades (silenci o veu fosca), ràfegues de
     soroll filtrat (t, p, d, b) i aspiració (t, p, h).
   Tot es mou amb rampes que comencen al valor actual: mai hi ha salts (els clics). Els controls s'actualitzen cada
   16 mostres; la gola (font + filtres) va mostra a mostra. */
namespace mibase::vocal
{
    using sinte::num; using sinte::ms;
    using sinte::Lineal; using sinte::Enter; using sinte::Log; using sinte::Cub;

    namespace
    {
        constexpr float pi = 3.14159265358979f;
        constexpr int kTick = 16;
        constexpr int KRaf = -1, KTo = -2, KVib = -3;
        const char* const notesDelay = "1/16|1/8T|1/8|1/8.|1/4T|1/4|1/4.|1/2";
        const int notaDelay[] = { 2, 3, 5, 7, 6, 8, 10, 11 };   // índex de delay::nomNota (com al LEAD)
        const char* const silabesText = "Da|Du|Ba|Bi|Ra|Na|La|Oh|Yeah|Hey|Ooh|Ah|Uh|Mmm|Ta|Tu|Pa|Pam|Doo|Dum";

        const sinte::InfoParam infos[numParams] = {
            { "veu", "Veu", SVeu, 0, 1, 0, Enter, "Femenina|Masculina", "La mida de la boca: veu femenina o masculina (el to el diu la nota)" },
            { "oct", "Octava", SVeu, -1, 1, 0, Enter, "Una avall|Normal|Una amunt", "Canta una octava més avall o més amunt del que està escrit" },
            { "timb", "Timbre", SVeu, -1, 1, 0, Lineal, nullptr, "Més fosc (−) o més clar (+): mou totes les formants" },
            { "ale", "Alè", SVeu, 0, 1, 0.25f, Lineal, nullptr, "Quant aire se sent a la veu" },
            { "bri", "Brillantor", SVeu, 0, 1, 0.5f, Lineal, nullptr, "Veu més apagada o més brillant" },
            { "est", "Estil", SSilabes, 0, 4, 4, Enter, "Scat|Pop|Soul|Cor|Indie", "Quines síl·labes fa servir el taral·leig" },
            { "msil", "Síl·labes", SSilabes, 0, 2, 2, Enter, "Fixa|Seqüència|Taral·leig", "Fixa: sempre la mateixa · Seqüència: la que escrius · Taral·leig: les tria Mibase" },
            { "sil", "Síl·laba", SSilabes, 0, 19, 0, Enter, silabesText, "La síl·laba del mode Fixa" },
            { "comb", "Combinació", SSilabes, 1, 99, 1, Enter, nullptr, "Canvia-la per sentir unes altres síl·labes amb la mateixa melodia" },
            { "mode", "Mode", SInterpretacio, 0, 1, 0, Enter, "Solista|Cor", "Solista: una veu que lliga les notes · Cor: diverses veus i acords" },
            { "leg", "Legato", SInterpretacio, 0, 1, 0.5f, Lineal, nullptr, "Com de fàcil lliga dues notes seguides (i com de llarga és la cua)" },
            { "port", "Portament", SInterpretacio, 10, 300, 70, Log, nullptr, "Quant triga a lliscar d'una nota a la següent quan van lligades" },
            { "vib", "Vibrato", SInterpretacio, 0, 1, 0.45f, Lineal, nullptr, "Quant vibrato a les notes llargues" },
            { "vvel", "Velocitat del vibrato", SInterpretacio, 3, 8, 5.4f, Lineal, nullptr, "Com de ràpid oscil·la el vibrato" },
            { "vret", "Retard del vibrato", SInterpretacio, 0, 1000, 300, Lineal, nullptr, "Quan comença el vibrato després de la vocal" },
            { "expr", "Expressió", SInterpretacio, 0, 1, 0.6f, Lineal, nullptr, "Quant canvia la força amb la velocitat de la nota i els accents" },
            { "hum", "Humanitza", SInterpretacio, 0, 1, 0.4f, Lineal, nullptr, "Petites imperfeccions: entrades des de sota, afinació que es mou" },
            { "var", "Variació", SInterpretacio, 0, 1, 0.4f, Lineal, nullptr, "Cada nota sona una mica diferent (boca i color)" },
            { "cons", "Consonants", SInterpretacio, 0, 1, 0.6f, Lineal, nullptr, "Força de les consonants (cops de la t, la p, la d)" },
            { "ant", "Consonants abans", SInterpretacio, 0, 1, 1, Enter, "No|Sí", "Sí: la consonant comença abans del temps i la vocal cau a sobre (80 ms de retard compensat). No: per tocar en directe" },
            { "cveu", "Veus", SCor, 1, 4, 3, Enter, nullptr, "Quantes veus canten cada nota en mode Cor" },
            { "cdis", "Dispersió", SCor, 0, 30, 12, Lineal, nullptr, "Com de desafinades estan les veus del cor entre elles" },
            { "amp", "Amplada", SCor, 0, 1, 0.6f, Lineal, nullptr, "Com de repartides estan les veus del cor (estèreo)" },
            { "rvm", "Reverb", SSortida, 0, 1, 0.18f, Lineal, nullptr, "Quanta reverb (la de Mibase)" },
            { "rvs", "Mida de la reverb", SSortida, 0, 1, 0.45f, Lineal, nullptr, "Sala petita o gran" },
            { "dlm", "Delay", SSortida, 0, 1, 0, Lineal, nullptr, "Quant delay (el de Mibase, al tempo de la cançó)" },
            { "dln", "Nota del delay", SSortida, 0, 7, 5, Enter, notesDelay, "Cada quant es repeteix" },
            { "dlf", "Repeticions", SSortida, 0, 0.9f, 0.3f, Lineal, nullptr, "Quantes repeticions" },
            { "vol", "Volum", SSortida, -24, 6, 0, Lineal, nullptr, "Volum de sortida" },
        };

        // ---- la boca ----
        // formants de les vocals (veu masculina i femenina): a e i o u ʌ M
        const float vocM[numVocals][5] = { { 730, 1090, 2440, 3400, 4200 }, { 480, 1900, 2500, 3400, 4200 }, { 270, 2290, 3010, 3400, 4200 },
                                           { 500, 800, 2400, 3400, 4200 }, { 300, 870, 2240, 3400, 4200 }, { 640, 1190, 2390, 3400, 4200 },
                                           { 250, 1100, 2300, 3400, 4200 } };
        const float vocF[numVocals][5] = { { 850, 1220, 2810, 3800, 4950 }, { 600, 2300, 2900, 3900, 4950 }, { 310, 2790, 3310, 4000, 4950 },
                                           { 560, 900, 2830, 3800, 4950 }, { 370, 950, 2670, 3800, 4950 }, { 760, 1400, 2780, 3800, 4950 },
                                           { 280, 1300, 2600, 3800, 4950 } };
        const float schwaM[3] = { 500, 1400, 2450 }, schwaF[3] = { 560, 1600, 2800 };
        // d'on surten les formants de cada consonant (veu masculina; la femenina ×1,15 a F2 i F3)
        const float locus[numCons][3] = { { 0, 0, 0 }, { 300, 1750, 2700 }, { 250, 1700, 2650 }, { 280, 850, 2250 }, { 260, 850, 2200 },
                                          { 260, 1450, 2550 }, { 260, 900, 2200 }, { 320, 1550, 2350 }, { 340, 1100, 2600 },
                                          { 280, 2250, 3000 }, { 0, 0, 0 }, { 300, 750, 2200 } };
        const float bwM[5] = { 60, 90, 120, 175, 250 }, bwF[5] = { 70, 100, 130, 190, 260 };

        // ---- les paletes del taral·leig ----
        struct Paleta { std::vector<Sil> inici, dins; float coda; };
        std::vector<Sil> sils (std::initializer_list<const char*> l)
        {
            std::vector<Sil> r;
            for (auto* t : l) { Sil s; if (llegeixSil (t, s)) r.push_back (s); }
            return r;
        }
        const Paleta& paleta (int estil)
        {
            static const Paleta p[] = {
                { sils ({ "Da", "Du", "Ba", "Bi", "Doo", "Ba", "Dee" }), sils ({ "Ra", "Da", "Du", "Bi", "Ba" }), 0.4f },     // Scat
                { sils ({ "Na", "La", "Na", "Da", "Oh" }), sils ({ "Na", "La", "Na" }), 0.0f },                               // Pop
                { sils ({ "Yeah", "Hey", "Ooh", "Oh", "Ah" }), sils ({ "Ah", "Oh", "Yeah", "Ooh" }), 0.0f },                   // Soul
                { sils ({ "Ah", "Oh", "Ooh" }), sils ({ "Ah", "Oh" }), 0.3f },                                                // Cor
                { sils ({ "Tu", "Ta", "Ti", "Da", "Pa", "To", "Ta" }), sils ({ "Re", "Ra", "Ri", "Da", "Ru", "Na", "Ra" }), 0.6f }, // Indie
            };
            return p[std::clamp (estil, 0, 4)];
        }

        inline float msA (float ms, double fs) { return ms * (float) fs * 0.001f; }
    }

    const sinte::InfoParam& info (int p) { return infos[std::clamp (p, 0, (int) numParams - 1)]; }

    std::string textValor (int p, float v)
    {
        const auto& i = info (p);
        if (i.opcions != nullptr)
        {
            const auto o = sinte::opcions (i);
            const int k = (int) std::lround (v - i.mn);
            return k >= 0 && k < (int) o.size() ? o[(size_t) k] : std::string();
        }
        switch (p)
        {
            case Portament: case VibRetard: return ms (v);
            case VibVel: return num (v, 1) + " Hz";
            case CorDispersio: return num (v, 0) + " cèn";
            case Volum: return (v > 0 ? "+" : "") + num (v, 1) + " dB";
            case Timbre: return (v > 0.005f ? "+" : "") + num (v * 100.0f, 0) + " %";
            case Combinacio: case CorVeus: return std::to_string ((int) std::lround (v));
            default: return num (v * 100.0f, 0) + " %";
        }
    }

    // ==========================================================================
    // síl·labes escrites
    namespace
    {
        bool esSep (unsigned char c) { return c == ' ' || c == '-' || c == ',' || c == '.' || c == '/' || c == '|' || c == '\t' || c == '\n' || c == '\r' || c == ';'; }
        int vocalDe (char c)
        {
            switch (c) { case 'a': return VA; case 'e': return VE; case 'i': return VI; case 'o': return VO; case 'u': return VU; default: return -1; }
        }
        /** Text en minúscules, amb les vocals accentuades sense accent i el punt volat com a separador. */
        std::string normalitza (const std::string& t)
        {
            std::string r;
            for (size_t i = 0; i < t.size(); ++i)
            {
                const unsigned char c = (unsigned char) t[i];
                if (c == 0xC3 && i + 1 < t.size())
                {
                    const unsigned char d = (unsigned char) t[++i] | 0x20;   // majúscules accentuades → minúscules
                    switch (d)
                    {
                        case 0xA0: case 0xA1: case 0xA2: case 0xA4: r += 'a'; break;
                        case 0xA8: case 0xA9: case 0xAA: case 0xAB: r += 'e'; break;
                        case 0xAC: case 0xAD: case 0xAE: case 0xAF: r += 'i'; break;
                        case 0xB2: case 0xB3: case 0xB4: case 0xB6: r += 'o'; break;
                        case 0xB9: case 0xBA: case 0xBB: case 0xBC: r += 'u'; break;
                        case 0xA7: r += 's'; break;   // ç
                        case 0xB1: r += 'n'; break;   // ñ
                        default: break;
                    }
                }
                else if (c == 0xC2 && i + 1 < t.size() && (unsigned char) t[i + 1] == 0xB7) { r += ' '; ++i; }
                else if (c < 0x80) r += (char) std::tolower (c);
            }
            return r;
        }
        bool llegeixNet (const std::string& w, Sil& s)
        {
            s = Sil {};
            if (w.empty()) return false;
            struct Esp { const char* t; Sil s; };
            static const Esp especials[] = {
                { "yeah", { CY, VE, VA, CCap } }, { "yea", { CY, VE, VA, CCap } }, { "hey", { CH, VE, VI, CCap } },
                { "ooh", { CCap, VU, 255, CCap } }, { "oo", { CCap, VU, 255, CCap } }, { "oh", { CCap, VO, 255, CCap } },
                { "ah", { CCap, VA, 255, CCap } }, { "uh", { CCap, VUh, 255, CCap } }, { "doo", { CD, VU, 255, CCap } },
                { "dee", { CD, VI, 255, CCap } }, { "mmm", { CCap, VM, 255, CCap } }, { "mm", { CCap, VM, 255, CCap } },
                { "hmm", { CCap, VM, 255, CCap } }, { "hm", { CCap, VM, 255, CCap } }, { "m", { CCap, VM, 255, CCap } },
                { "eh", { CCap, VE, 255, CCap } }, { "ay", { CCap, VA, VI, CCap } }, { "oho", { CCap, VO, 255, CCap } } };
            for (const auto& e : especials) if (w == e.t) { s = e.s; return true; }
            size_t i = 0;
            auto cons = [] (char c) -> int
            {
                switch (c)
                {
                    case 't': case 'k': case 'c': case 'q': return CT;
                    case 'd': case 'g': return CD;
                    case 'p': return CP;
                    case 'b': case 'v': return CB;
                    case 'n': return CN;
                    case 'm': return CM;
                    case 'r': return CR;
                    case 'l': return CL;
                    case 'y': case 'j': return CY;
                    case 'h': return CH;
                    case 'w': return CW;
                    default: return -1;
                }
            };
            // l'inici: la primera consonant que coneixem (les altres lletres d'abans es salten: «sha» → h)
            while (i < w.size() && vocalDe (w[i]) < 0)
            {
                const int c = cons (w[i]);
                if (c >= 0 && s.inici == CCap) s.inici = (std::uint8_t) c;
                else if (c >= 0) s.inici = (std::uint8_t) c;   // «tr» → r, «pl» → l: la més propera a la vocal
                ++i;
            }
            if (i >= w.size()) { if (s.inici == CM || s.inici == CN) { s.inici = CCap; s.v1 = VM; return true; } return false; }
            s.v1 = (std::uint8_t) vocalDe (w[i++]);
            if (i < w.size() && w[i] == w[i - 1]) ++i;   // «oo», «ee»
            if (i < w.size() && w[i - 1] == 'o' && w[i] == 'o') ++i;
            if (i < w.size() && vocalDe (w[i]) >= 0 && vocalDe (w[i]) != s.v1) s.v2 = (std::uint8_t) vocalDe (w[i++]);
            while (i < w.size() && vocalDe (w[i]) >= 0) ++i;
            for (; i < w.size(); ++i)
                if (w[i] == 'm' || w[i] == 'n') { s.coda = w[i] == 'm' ? CM : CN; break; }
            return true;
        }
    }

    bool llegeixSil (const std::string& text, Sil& s)
    {
        const auto n = normalitza (text);
        std::string w;
        for (char c : n) if (! esSep ((unsigned char) c)) w += c;
        return llegeixNet (w, s);
    }

    std::vector<Sil> llegeixSeq (const std::string& text)
    {
        std::vector<Sil> r;
        const auto n = normalitza (text);
        std::string w;
        auto tanca = [&] { Sil s; if (! w.empty() && llegeixNet (w, s) && (int) r.size() < maxSeq) r.push_back (s); w.clear(); };
        for (char c : n) { if (esSep ((unsigned char) c)) tanca(); else w += c; }
        tanca();
        return r;
    }

    std::string textSil (const Sil& s)
    {
        if (s.v1 == VM && s.inici == CCap) return "Mmm";
        if (s.inici == CY && s.v1 == VE && s.v2 == VA) return "Yeah";
        if (s.inici == CH && s.v1 == VE && s.v2 == VI) return "Hey";
        static const char* ini[] = { "", "T", "D", "P", "B", "N", "M", "R", "L", "Y", "H", "W" };
        static const char* voc[] = { "a", "e", "i", "o", "u", "uh", "m" };
        std::string r = ini[std::min<int> (s.inici, numCons - 1)];
        std::string v = voc[std::min<int> (s.v1, numVocals - 1)];
        if (s.inici == CCap && s.v2 == 255)
        {
            if (s.v1 == VU) v = "ooh"; else if (s.v1 == VA) v = "ah"; else if (s.v1 == VO) v = "oh"; else if (s.v1 == VE) v = "eh";
        }
        r += v;
        if (s.v2 != 255 && s.v2 < numVocals) r += voc[s.v2];
        if (s.coda == CM) r += "m"; else if (s.coda == CN) r += "n";
        if (! r.empty()) r[0] = (char) std::toupper ((unsigned char) r[0]);
        return r;
    }

    const std::vector<std::string>& silabesFixes()
    {
        static const std::vector<std::string> v = [] { sinte::InfoParam i = infos[Silaba]; return sinte::opcions (i); }();
        return v;
    }

    // ==========================================================================
    VocalMelody::VocalMelody() : sinte::Base (infos, numParams, "mibase-vocal", {})
    {
        dl.posaTempo (&sinte::tempo());
        rv.posaTempo (&sinte::tempo());
        dl.posa (delay::Sync, 1.0f);
        dl.posa (delay::CaracterP, (float) delay::Analogic);
        dl.posa (delay::HighCut, 6000.0f);
        dl.posa (delay::LowCut, 200.0f);
        rv.posa (reverb::Alg, (float) reverb::Plate);
        rv.posa (reverb::PreDelay, 20.0f);
        rv.posa (reverb::LowCut, 220.0f);
        assignaCC (1, Vibrato);
        extraPerDefecte();
    }

    std::string VocalMelody::nomComplet (int i) const
    {
        static const char* seccions[] = { "Veu", "Síl·labes", "Interpretació", "Cor", "Sortida" };
        const auto& x = info (i);
        return std::string (seccions[std::clamp (x.seccio, 0, 4)]) + " · " + x.nom;
    }

    int VocalMelody::latencia() const noexcept { return retard.load (std::memory_order_relaxed); }

    void VocalMelody::posaSequencia (const std::string& text)
    {
        textSeq = text;
        for (auto& c : textSeq) if (c == ';' || c == '=') c = ' ';
        const auto v = llegeixSeq (textSeq);
        const int nova = 1 - seqActiva.load();
        nSeq[nova] = (int) v.size();
        for (size_t i = 0; i < v.size(); ++i) seq[nova][i] = v[i];
        seqActiva.store (nova);
    }

    std::string VocalMelody::estatExtra() const { return ";seq=" + textSeq; }
    void VocalMelody::extraPerDefecte() { posaSequencia ("Tu-re ta ta-ra ti-tu-pam"); }
    void VocalMelody::posaExtra (const std::string& clau, const std::string& valor) { if (clau == "seq") posaSequencia (valor); }

    std::string VocalMelody::silabaAra() const
    {
        const int x = silAra.load (std::memory_order_relaxed);
        if (x < 0) return {};
        Sil s; s.inici = (std::uint8_t) (x & 0xff); s.v1 = (std::uint8_t) ((x >> 8) & 0xff); s.v2 = (std::uint8_t) ((x >> 16) & 0xff); s.coda = (std::uint8_t) ((x >> 24) & 0x7f);
        return textSil (s);
    }

    void VocalMelody::preparaSo (double f)
    {
        dl.prepara (f, tros);
        rv.prepara (f, tros);
        apagaVeus();
        for (auto& g : goles)
        {
            // una boca neutra (amb les amplades de banda normals: amb amplades estretes la primera nota sortiria massa forta)
            g = Gola {};
            const float ini[numCtrl] = { 0, 0, 500, 1500, 2500, 3500, 4500, 60, 90, 120, 270 };
            for (int k = 0; k < numCtrl; ++k) g.c[k].v = g.c[k].obj = ini[k];
        }
        for (int k = 0; k < maxGoles; ++k) goles[k].rnd = 0x9E3779B9u * (std::uint32_t) (k + 1);
        ara = 0; tickQueda = 0;
        polC = -std::exp (-2.0f * pi * 100.0f / (float) f);
        polB = 2.0f * std::exp (-pi * 100.0f / (float) f) * std::cos (2.0f * pi * 270.0f / (float) f);
        polA = 1.0f - polB - polC;
        retard.store (valor (Anticipa) > 0.5f ? (int) (0.08 * f) : 0);
    }

    std::uint32_t VocalMelody::hash (std::uint32_t a, std::uint32_t b, std::uint32_t c) const noexcept
    {
        std::uint32_t h = 2166136261u;
        for (std::uint32_t x : { a, b, c, (std::uint32_t) valor (Combinacio) })
        { h ^= x; h *= 16777619u; h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15; }
        return h;
    }

    float VocalMelody::semisDe (int nota) const noexcept { return (float) nota + 12.0f * std::round (valor (Octava)); }

    // ---- esdeveniments ----
    void VocalMelody::notaOn (int nota, int vel) noexcept
    {
        if (nCua >= maxCua) return;
        Ev e; e.t = ara + retard.load (std::memory_order_relaxed); e.nota = nota; e.vel = vel; e.on = true;
        cua[nCua++] = e;
    }

    void VocalMelody::notaOff (int nota) noexcept
    {
        if (nCua >= maxCua) return;
        Ev e; e.t = ara + retard.load (std::memory_order_relaxed); e.nota = nota; e.vel = 0; e.on = false;
        cua[nCua++] = e;
    }

    void VocalMelody::apagaVeus() noexcept
    {
        nCua = 0;
        for (auto& g : goles)
        {
            g.nClaus = 0;
            if (g.viva) { g.c[CAmp].obj = 0; g.c[CAmp].queden = std::max (1, (int) (0.012 * fs / kTick)); g.c[CAmp].pas = -g.c[CAmp].v / (float) g.c[CAmp].queden; g.c[CAsp] = {}; }
        }
        cur = Actual {};
        for (auto& n : notesCor) n = NotaCor {};
        for (auto& s : salta) s = 0;
        notaFrase = 0; paraula = 0; notaParaula = 0; notaAnt = -1; fiAnt = -1000000; idxSeq = 0; tCor = -1000000;
        silAra.store (-1);
    }

    bool VocalMelody::veusSonen() const noexcept
    {
        if (nCua > 0) return true;
        for (const auto& g : goles) if (g.viva) return true;
        return false;
    }

    int VocalMelody::numVeusActives() const noexcept
    {
        int n = 0;
        for (const auto& g : goles) if (g.viva) ++n;
        return n;
    }

    int VocalMelody::anticipacio (std::uint8_t c, bool lligat) const noexcept
    {
        float m = 0.0f;
        switch (c)
        {
            case CT: m = lligat ? 50 : 45; break;
            case CD: m = lligat ? 30 : 35; break;
            case CP: m = lligat ? 55 : 50; break;
            case CB: m = lligat ? 40 : 45; break;
            case CN: case CM: m = lligat ? 55 : 60; break;
            case CR: m = lligat ? 25 : 75; break;
            case CL: m = lligat ? 40 : 45; break;
            case CY: case CW: m = lligat ? 40 : 45; break;
            case CH: m = 60; break;
            default: m = 0; break;
        }
        return (int) msA (m, fs);
    }

    /** Quina síl·laba toca: no canvia res (es pot cridar per endavant); el comptador avança a disparaSolista/Cor. */
    Sil VocalMelody::triaSil (const Ev& e, bool lligat) noexcept
    {
        const int modeS = (int) std::lround (valor (ModeSil));
        const double gap = (double) (e.t - fiAnt) / fs;
        const bool fraseNova = notaFrase == 0 || gap > 0.6;
        Sil s;
        if (modeS == Fixa)
        {
            const auto& f = silabesFixes();
            const int k = std::clamp ((int) std::lround (valor (Silaba)), 0, (int) f.size() - 1);
            llegeixSil (f[(size_t) k], s);
            return s;
        }
        if (modeS == Sequencia)
        {
            const int a = seqActiva.load (std::memory_order_acquire);
            const int n = nSeq[a];
            if (n <= 0) { s.v1 = VA; return s; }
            return seq[a][(fraseNova ? 0 : idxSeq) % n];
        }
        // taral·leig: una paraula comença a cada nota «separada»; les notes lligades (o molt seguides i curtes) s'hi enganxen
        const auto& p = paleta ((int) std::lround (valor (Estil)));
        const bool dins = ! fraseNova && (lligat || (gap < 0.09 && notaParaula < 3 && durAnt < 0.4));
        const auto& llista = dins ? p.dins : p.inici;
        if (llista.empty()) return s;
        std::uint32_t h = hash ((std::uint32_t) (fraseNova ? 0 : notaFrase), (std::uint32_t) e.nota, (std::uint32_t) (notaAnt + 1) * 131u + (std::uint32_t) paraula);
        s = llista[h % llista.size()];
        return s;
    }

    void VocalMelody::afegeix (Gola& g, long long t, int ctrl, float v, float msT) noexcept
    {
        if (g.nClaus >= maxClaus)
        {
            // ple: s'aplica ara la més antiga per fer lloc
            std::memmove (g.claus, g.claus + 1, sizeof (Clau) * (size_t) (maxClaus - 1));
            --g.nClaus;
        }
        int i = g.nClaus;
        while (i > 0 && g.claus[i - 1].t > t) { g.claus[i] = g.claus[i - 1]; --i; }
        g.claus[i] = { t, (std::int16_t) ctrl, v, msT };
        ++g.nClaus;
    }

    void VocalMelody::aplicaClaus (Gola& g) noexcept
    {
        int k = 0;
        while (k < g.nClaus && g.claus[k].t <= ara)
        {
            const auto& c = g.claus[k];
            if (c.ctrl == KRaf)
            {
                // ràfega: soroll filtrat (pas banda) que puja en 1 ms i s'apaga
                const int tipus = (int) c.ms;
                const float fc = tipus == 0 ? 5100.0f : tipus == 1 ? 1000.0f : 3900.0f;
                const float q = tipus == 0 ? 1.3f : tipus == 1 ? 0.5f : 1.45f;
                const float w = 2.0f * pi * std::min (fc, 0.45f * (float) fs) / (float) fs, al = std::sin (w) / (2.0f * q);
                const float a0 = 1.0f + al;
                g.rb0 = al / a0;
                g.ra1 = -2.0f * std::cos (w) / a0; g.ra2 = (1.0f - al) / a0;
                const float tau = (tipus == 0 ? 3.2f : tipus == 1 ? 2.4f : 2.0f) * 0.001f * (float) fs;
                g.rafCau = std::exp (-1.0f / tau);
                g.raf = c.v;
                g.rafComptador = 0.0f;
            }
            else if (c.ctrl == KTo)
            {
                g.semisObj = c.v;
                g.quedenSemis = std::max (1, (int) (c.ms * 0.001 * fs / kTick));
                g.pasSemis = (g.semisObj - g.semis) / g.quedenSemis;
            }
            else if (c.ctrl == KVib)
            {
                g.vibObj = c.v;
                if (c.ms <= 0.5f) g.vib = c.v;
            }
            else if (c.ctrl >= 0 && c.ctrl < numCtrl)
            {
                auto& r = g.c[c.ctrl];
                r.obj = c.v;
                r.queden = std::max (1, (int) (c.ms * 0.001f * (float) fs / kTick));
                r.pas = (r.obj - r.v) / (float) r.queden;
            }
            ++k;
        }
        if (k > 0)
        {
            std::memmove (g.claus, g.claus + k, sizeof (Clau) * (size_t) (g.nClaus - k));
            g.nClaus -= k;
        }
    }

    /** Una síl·laba: les claus de la consonant (des de tCons) i de la vocal (des de tVocal). */
    void VocalMelody::silaba (Gola& g, const Sil& s, long long tCons, long long tVocal, bool lligat, float niv, bool fem, float esc) noexcept
    {
        const auto t = [&] (float m) { return (long long) msA (m, fs); };
        const float (&taula)[numVocals][5] = fem ? vocF : vocM;
        const float* bw = fem ? bwF : bwM;
        const float escL[3] = { esc, esc * (fem ? 1.15f : 1.0f), esc * (fem ? 1.15f : 1.0f) };
        const float forca = std::clamp (valor (Consonants) / 0.6f, 0.0f, 1.67f);
        float tgt[5];
        for (int k = 0; k < 5; ++k) tgt[k] = taula[s.v1 < numVocals ? s.v1 : 0][k] * esc;
        float loc[3] {};
        for (int k = 0; k < 3; ++k) loc[k] = locus[s.inici < numCons ? s.inici : 0][k] * escL[k];
        const bool hum = s.v1 == VM;
        const float nivV = hum ? 0.45f * niv : niv;
        // F4 i F5 no es mouen gaire: van a la vocal des de la consonant
        afegeix (g, tCons, CF4, tgt[3], 20); afegeix (g, tCons, CF5, tgt[4], 20);
        auto formants = [&] (long long t0, const float* v, float m) { for (int k = 0; k < 3; ++k) afegeix (g, t0, CF1 + k, v[k], m); };
        auto amples = [&] (long long t0, float b1, float b2, float b3, float m) { afegeix (g, t0, CB1, b1, m); afegeix (g, t0, CB2, b2, m); afegeix (g, t0, CB3, b3, m); };
        auto obre = [&] (long long t0, float mAmp, float mF, bool lineal)
        {
            (void) lineal;
            afegeix (g, t0, CAmp, nivV, mAmp);
            formants (t0, tgt, mF);
            if (! hum) { amples (t0, bw[0], bw[1], bw[2], 8); afegeix (g, t0, CNas, 270, 8); }
        };
        if (! lligat && g.c[CAmp].v < 0.02f && g.c[CAmp].obj < 0.02f)
        {
            // la gola calla: la boca es posa a lloc de cop abans de sonar
            amples (tCons, bw[0], bw[1], bw[2], 0.5f);
            afegeix (g, tCons, CNas, 270, 0.5f);
        }
        if (hum) { amples (tCons, 80, 350, 500, 15); afegeix (g, tCons, CNas, 950, 15); }
        switch (s.inici)
        {
            case CT: case CP:
            {
                const float ve = s.inici == CT ? 20.0f : 16.0f, aAsp = (s.inici == CT ? 0.10f : 0.07f) * std::min (1.3f, forca);
                if (lligat) formants (tCons - t (20), loc, 30); else formants (tCons, loc, 1);
                afegeix (g, tCons, CAmp, 0.0f, lligat ? 18 : 8);
                afegeix (g, tVocal - t (ve), KRaf, (s.inici == CT ? 0.20f : 0.14f) * forca * (0.8f + 0.2f * niv), s.inici == CT ? 0 : 1);
                afegeix (g, tVocal - t (ve - 6), CAsp, aAsp, 3);
                afegeix (g, tVocal, CAsp, 0.0f, 8);
                obre (tVocal, 12, 45, true);
                break;
            }
            case CD: case CB:
            {
                const float fons = lligat ? 0.30f : (s.inici == CD ? 0.07f : 0.10f);
                if (lligat) formants (tCons - t (20), loc, 30); else formants (tCons, loc, 1);
                afegeix (g, tCons, CAmp, fons, lligat ? 15 : 12);
                amples (tCons, bw[0], 300, 450, 10);
                afegeix (g, tVocal - t (4), KRaf, (s.inici == CD ? (lligat ? 0.03f : 0.09f) : 0.06f) * forca, s.inici == CD ? 2 : 1);
                obre (tVocal, 12, 45, true);
                break;
            }
            case CN: case CM:
            {
                if (lligat) formants (tCons - t (15), loc, 30); else formants (tCons, loc, 1);
                afegeix (g, tCons, CAmp, 0.5f * niv, 15);
                amples (tCons, 80, 350, 500, 10);
                afegeix (g, tCons, CNas, s.inici == CN ? 1150.0f : 950.0f, 10);
                obre (tVocal, 10, 40, true);   // la nasal s'obre de cop
                break;
            }
            case CR:
            {
                const long long ta = tVocal - t (25);
                if (! lligat)
                {
                    // «ere»: una vocal curta abans del cop de llengua
                    const float* sc = fem ? schwaF : schwaM;
                    const float v[3] = { sc[0] * esc, sc[1] * esc, sc[2] * esc };
                    formants (tCons, v, 1);
                    afegeix (g, tCons, CAmp, 0.35f * niv, 30);
                }
                formants (ta, loc, 12);
                afegeix (g, ta, CAmp, 0.10f, 12);
                afegeix (g, ta + t (12), CAmp, 0.6f * niv, 13);
                obre (tVocal, 12, 40, true);
                break;
            }
            case CL: case CY: case CW:
            {
                const float a = s.inici == CL ? 0.55f : 0.6f;
                formants (tCons, loc, lligat ? 25 : 1);
                afegeix (g, tCons, CAmp, a * niv, lligat ? 15 : 20);
                obre (tVocal, 20, s.inici == CL ? 50.0f : 70.0f, false);
                break;
            }
            case CH:
            {
                formants (tCons, tgt, lligat ? 30 : 1);
                afegeix (g, tCons, CAmp, 0.0f, 15);
                afegeix (g, tCons, CAsp, 0.11f * std::min (1.3f, forca), 15);
                afegeix (g, tVocal, CAsp, 0.0f, 30);
                afegeix (g, tVocal, CAmp, nivV, 25);
                break;
            }
            default:
                if (lligat) { formants (tVocal, tgt, 90); afegeix (g, tVocal, CAmp, nivV, 15); }
                else { formants (tVocal, tgt, 1); afegeix (g, tVocal, CAmp, nivV, 35); }
                if (! hum) { amples (tVocal, bw[0], bw[1], bw[2], 10); afegeix (g, tVocal, CNas, 270, 10); }
                break;
        }
        if (s.v2 != 255 && s.v2 < numVocals)
        {
            float v2[5];
            for (int k = 0; k < 5; ++k) v2[k] = taula[s.v2][k] * esc;
            formants (tVocal + t (170), v2, 140);
            afegeix (g, tVocal + t (170), CF4, v2[3], 140);
        }
    }

    void VocalMelody::coda (Gola& g, std::uint8_t c, long long t0, long long tFi, float niv, bool fem, float esc) noexcept
    {
        const auto t = [&] (float m) { return (long long) msA (m, fs); };
        const float escL[3] = { esc, esc * (fem ? 1.15f : 1.0f), esc * (fem ? 1.15f : 1.0f) };
        for (int k = 0; k < 3; ++k) afegeix (g, t0, CF1 + k, locus[c][k] * escL[k], 40);
        afegeix (g, t0 + t (25), CB1, 80, 15); afegeix (g, t0 + t (25), CB2, 350, 15); afegeix (g, t0 + t (25), CB3, 500, 15);
        afegeix (g, t0 + t (25), CNas, c == CN ? 1150.0f : 950.0f, 15);
        afegeix (g, t0 + t (20), CAmp, 0.5f * niv, 25);
        const long long fi = std::max (tFi, t0 + t (60));
        afegeix (g, fi, CAmp, 0.0f, 150);
    }

    void VocalMelody::allibera (Gola& g, long long t0, long long t1) noexcept
    {
        const float m = std::max (4.0f, (float) (t1 - t0) * 1000.0f / (float) fs);
        afegeix (g, t0, CAmp, 0.0f, m);
        afegeix (g, t0, CAsp, 0.0f, std::min (m, 20.0f));
    }

    // ---- mode Solista ----
    void VocalMelody::disparaSolista (Ev& e) noexcept
    {
        auto& g = goles[0];
        const bool lligat = cur.viva && (! cur.deixada || cur.lligant) && ! cur.alliberada;
        if (cur.viva && ! cur.deixada && cur.nota == e.nota) ++salta[e.nota & 127];   // la mateixa nota, encavalcada
        if (! e.silFeta || e.lligat != lligat) { e.sil = triaSil (e, lligat); e.silFeta = true; e.lligat = lligat; }
        const Sil s = e.sil;
        const int ant = anticipacio (s.inici, lligat);
        const long long tCons = std::max (ara, e.t - ant);
        const long long tVocal = std::max (e.t, tCons + ant);
        // la frase i les paraules (per al taral·leig i la seqüència)
        const double gap = (double) (e.t - fiAnt) / fs;
        const bool fraseNova = notaFrase == 0 || gap > 0.6;
        const int modeS = (int) std::lround (valor (ModeSil));
        const auto& p = paleta ((int) std::lround (valor (Estil)));
        const bool dins = ! fraseNova && (lligat || (gap < 0.09 && notaParaula < 3 && durAnt < 0.4));
        if (fraseNova) { notaFrase = 0; paraula = 0; notaParaula = 0; idxSeq = 0; }
        if (! dins) { ++paraula; notaParaula = 0; }
        // la força: la velocitat i l'accent de la paraula, segons «Expressió»
        const float expr = valor (Expressio);
        float accent = 1.0f;
        if (modeS == Taraleig) accent = dins ? 0.72f : (notaFrase == 0 ? 1.0f : 0.9f);
        else accent = notaFrase == 0 ? 1.0f : 0.92f;
        const float velF = 0.55f + 0.45f * (float) e.vel / 127.0f;
        const float hum = valor (Humanitza), var = valor (Variacio);
        const std::uint32_t h = hash ((std::uint32_t) e.nota, (std::uint32_t) notaFrase, 77u);
        const float r1 = (float) (h & 1023) / 511.5f - 1.0f, r2 = (float) ((h >> 10) & 1023) / 511.5f - 1.0f, r3 = (float) ((h >> 20) & 1023) / 1023.0f;
        float niv = ((1.0f - expr) + expr * velF * accent) * (valor (Veu) < 0.5f ? 1.0f : 1.35f);   // la veu masculina surt més fluixa
        niv *= 1.0f + 0.08f * hum * r2;
        const bool fem = valor (Veu) < 0.5f;
        g.esc = (1.0f + 0.12f * valor (Timbre)) * (1.0f + 0.03f * var * r1);
        g.inclina = 0.15f * var * r2;
        g.pan = 0.0f; g.detune = 0.0f;
        g.vibHz = valor (VibVel);
        // el to: lliscant si va lligada; si encara sona la cua, un lliscament curt (sense salt)
        const float semis = semisDe (e.nota);
        const bool callat = g.c[CAmp].v < 0.02f && g.c[CAmp].obj < 0.02f;
        if (! g.viva || callat) { g.semis = semis; g.quedenSemis = 0; }
        float glide = lligat ? valor (Portament) : (callat ? 0.5f : 15.0f);
        const float scoop = hum * (0.25f + 0.35f * r3) * (lligat ? 0.0f : 1.0f);   // entrada des de sota (semitons)
        if (scoop > 0.02f)
        {
            afegeix (g, tCons, KTo, semis - scoop, glide);
            afegeix (g, tVocal, KTo, semis, 70.0f + 60.0f * r3);
        }
        else afegeix (g, tCons, KTo, semis, glide);
        // el vibrato torna a començar a cada nota
        afegeix (g, tVocal, KVib, 0.0f, lligat ? 60.0f : 0.0f);
        afegeix (g, tVocal + (long long) msA (valor (VibRetard), fs), KVib, 1.0f, 350.0f);
        silaba (g, s, tCons, tVocal, lligat, niv, fem, g.esc);
        g.viva = true;
        g.iniciVocal = tVocal;
        cur.viva = true; cur.deixada = false; cur.lligant = false; cur.codaFeta = false; cur.alliberada = false;
        cur.nota = e.nota; cur.sil = s; cur.iniciVocal = tVocal; cur.nivell = niv; cur.fiCua = 0;
        if (modeS == Taraleig && p.coda > 0.0f && s.coda == CCap && s.v1 != VM)
        {
            // un final en «-m» només si la nota acaba la frase i és llarga (es decideix en deixar-la)
        }
        ++notaFrase; ++notaParaula; ++idxSeq; notaAnt = e.nota;
        comptaSil.fetch_add (1, std::memory_order_relaxed);
        silAra.store ((int) s.inici | (int) s.v1 << 8 | (int) s.v2 << 16 | (int) s.coda << 24, std::memory_order_relaxed);
    }

    // ---- mode Cor ----
    void VocalMelody::disparaCor (Ev& e) noexcept
    {
        // un acord (notes al mateix moment) canta la mateixa síl·laba
        Sil s;
        if (std::llabs (e.t - tCor) < (long long) (0.03 * fs)) s = silCor;
        else
        {
            s = triaSil (e, false);
            const double gap = (double) (e.t - fiAnt) / fs;
            if (notaFrase == 0 || gap > 0.6) { notaFrase = 0; idxSeq = 0; paraula = 0; }
            ++notaFrase; ++idxSeq; ++paraula; notaAnt = e.nota;
            silCor = s; tCor = e.t;
            comptaSil.fetch_add (1, std::memory_order_relaxed);
            silAra.store ((int) s.inici | (int) s.v1 << 8 | (int) s.v2 << 16 | (int) s.coda << 24, std::memory_order_relaxed);
        }
        const int ant = anticipacio (s.inici, false);
        const long long tCons = std::max (ara, e.t - ant);
        const long long tVocal = std::max (e.t, tCons + ant);
        // una plaça per a la nota (la més antiga si no n'hi ha cap de lliure)
        int slot = -1;
        for (int k = 0; k < maxNotesCor; ++k) if (! notesCor[k].viva) { slot = k; break; }
        if (slot < 0)
        {
            slot = 0;
            for (int j = 0; j < maxVeusCor; ++j) if (notesCor[0].goles[j] >= 0) allibera (goles[notesCor[0].goles[j]], ara, ara + (long long) msA (25, fs));
            for (int k = 0; k + 1 < maxNotesCor; ++k) notesCor[k] = notesCor[k + 1];
            slot = maxNotesCor - 1;
        }
        auto& nc = notesCor[slot];
        nc = NotaCor {}; nc.viva = true; nc.nota = e.nota; nc.sil = s;
        const int veus = std::clamp ((int) std::lround (valor (CorVeus)), 1, maxVeusCor);
        const float disp = valor (CorDispersio), ample = valor (Ample), expr = valor (Expressio), var = valor (Variacio), hum = valor (Humanitza);
        const bool fem = valor (Veu) < 0.5f;
        const float velF = 0.55f + 0.45f * (float) e.vel / 127.0f;
        const float niv = (fem ? 0.3f : 0.45f) * ((1.0f - expr) + expr * velF) / std::sqrt ((float) veus);   // els acords sumen: el cor va més fluix
        const float semis = semisDe (e.nota);
        for (int j = 0; j < maxVeusCor; ++j) nc.goles[j] = -1;
        for (int j = 0; j < veus; ++j)
        {
            // una gola lliure (o la més fluixa)
            int gi = -1; float minA = 1e9f;
            for (int k = 0; k < maxGoles; ++k)
            {
                bool usada = false;
                for (const auto& n : notesCor) if (n.viva) for (int q = 0; q < maxVeusCor; ++q) if (n.goles[q] == k) usada = true;
                if (usada) continue;
                if (! goles[k].viva) { gi = k; break; }
                if (goles[k].c[CAmp].v < minA) { minA = goles[k].c[CAmp].v; gi = k; }
            }
            if (gi < 0) break;
            auto& g = goles[gi];
            nc.goles[j] = gi;
            const std::uint32_t h = hash ((std::uint32_t) e.nota, (std::uint32_t) j, (std::uint32_t) notaFrase);
            const float r1 = (float) (h & 1023) / 511.5f - 1.0f, r2 = (float) ((h >> 10) & 1023) / 511.5f - 1.0f;
            const float pos = veus == 1 ? 0.0f : (float) j / (float) (veus - 1) * 2.0f - 1.0f;
            g.detune = veus == 1 ? 0.0f : (pos * disp + 3.0f * r1) * 0.01f;
            g.pan = pos * ample * 0.9f;
            g.esc = (1.0f + 0.12f * valor (Timbre)) * (1.0f + 0.025f * (0.5f + var) * r2);
            g.inclina = 0.1f * var * r1;
            g.vibHz = valor (VibVel) * (1.0f + 0.08f * r2);
            g.faseVib = 0.5f + 0.5f * r1;
            if (! g.viva || g.c[CAmp].v < 0.02f) { g.semis = semis + g.detune; g.quedenSemis = 0; }
            g.nClaus = 0;
            const float scoop = hum * 0.2f * (0.5f + 0.5f * r2);
            afegeix (g, tCons, KTo, semis - scoop, g.c[CAmp].v < 0.02f ? 0.5f : 15.0f);
            afegeix (g, tVocal, KTo, semis, 90.0f);
            afegeix (g, tVocal, KVib, 0.0f, 0.0f);
            afegeix (g, tVocal + (long long) msA (valor (VibRetard), fs), KVib, 1.0f, 450.0f);
            silaba (g, s, tCons, tVocal, false, niv, fem, g.esc);
            g.viva = true; g.iniciVocal = tVocal;
        }
    }

    void VocalMelody::deixaCor (const Ev& off) noexcept
    {
        for (auto& nc : notesCor)
        {
            if (! nc.viva || nc.nota != off.nota || nc.off >= 0) continue;
            const long long fi = off.t + (long long) msA (120.0f + 600.0f * valor (Legato), fs);
            for (int j = 0; j < maxVeusCor; ++j)
            {
                if (nc.goles[j] < 0) continue;
                auto& g = goles[nc.goles[j]];
                if (nc.sil.coda != CCap) coda (g, nc.sil.coda, std::max (ara, off.t - (long long) msA (60, fs)), off.t, g.c[CAmp].obj > 0 ? g.c[CAmp].obj : 0.3f, valor (Veu) < 0.5f, g.esc);
                else allibera (g, std::max (ara, off.t), fi);
            }
            nc.viva = false;
            break;
        }
    }

    /** Mira la cua i fa el que toca ara: la consonant d'una nota comença abans del temps, la cua d'una nota acaba abans
        de la consonant següent, les notes que van seguides es lliguen. */
    void VocalMelody::tractaCua() noexcept
    {
        const bool cor = valor (Mode) > 0.5f;
        const long long gapLeg = (long long) msA (10.0f + 110.0f * valor (Legato), fs);
        for (int i = 0; i < nCua; ++i)
        {
            auto& e = cua[i];
            if (e.fet) continue;
            if (cor)
            {
                if (e.on)
                {
                    Sil s = (std::llabs (e.t - tCor) < (long long) (0.03 * fs)) ? silCor : triaSil (e, false);
                    if (ara >= e.t - anticipacio (s.inici, false)) { disparaCor (e); e.fet = true; }
                }
                else if (ara >= e.t - (long long) msA (60, fs))
                {
                    deixaCor (e); e.fet = true;
                    durAnt = 0.3; fiAnt = e.t;
                }
                continue;
            }
            if (e.on)
            {
                // si la nota anterior encara no s'ha deixat (i el seu «off» és més tard), aquesta hi va lligada
                const bool lligat = cur.viva && (! cur.deixada || cur.lligant) && ! cur.alliberada;
                if (! e.silFeta || e.lligat != lligat) { e.sil = triaSil (e, lligat); e.silFeta = true; e.lligat = lligat; }
                const long long inici = e.t - anticipacio (e.sil.inici, lligat);
                if (ara >= inici)
                {
                    // abans d'atacar, les «off» d'abans d'aquesta nota que encara no s'han tractat
                    disparaSolista (e);
                    e.fet = true;
                }
                continue;
            }
            // off
            if (salta[e.nota & 127] > 0 && ! (cur.viva && cur.nota == e.nota && ! cur.deixada && salta[e.nota & 127] == 0))
            {
                if (ara >= e.t) { --salta[e.nota & 127]; e.fet = true; }
                continue;
            }
            if (! (cur.viva && cur.nota == e.nota && ! cur.deixada))
            {
                if (ara >= e.t) { e.fet = true; if (! cur.viva || cur.nota != e.nota) { /* d'una nota que ja no canta */ } }
                continue;
            }
            // és la nota que canta: què ve després?
            const Ev* seg = nullptr;
            for (int j = i + 1; j < nCua; ++j) if (cua[j].on && ! cua[j].fet) { seg = &cua[j]; break; }
            const bool lligaAmbSeg = seg != nullptr && seg->t - e.t <= gapLeg;
            if (lligaAmbSeg)
            {
                if (ara >= e.t) { cur.deixada = true; cur.lligant = true; e.fet = true; durAnt = (double) (e.t - cur.iniciVocal) / fs; fiAnt = e.t; }
                continue;
            }
            // es deixa: la cua acaba abans de la consonant de la nota següent
            const float rel = 50.0f + 150.0f * valor (Legato);
            long long fiCua = e.t + (long long) msA (rel, fs);
            if (seg != nullptr)
            {
                Ev& sg = cua[seg - cua];
                // la síl·laba de la següent (no lligada) per saber quan comença la consonant
                const long long fiAntGuardat = fiAnt; const double durGuardada = durAnt;
                fiAnt = e.t; durAnt = (double) (e.t - cur.iniciVocal) / fs;
                if (! sg.silFeta || sg.lligat) { sg.sil = triaSil (sg, false); sg.silFeta = true; sg.lligat = false; }
                fiAnt = fiAntGuardat; durAnt = durGuardada;
                const long long iniciSeg = sg.t - anticipacio (sg.sil.inici, false);
                fiCua = std::min (fiCua, iniciSeg - (long long) msA (3, fs));
            }
            // final en «-m» del taral·leig: nota llarga que acaba la frase
            auto& g = goles[0];
            const double dur = (double) (e.t - cur.iniciVocal) / fs;
            const bool acabaFrase = seg == nullptr || (double) (seg->t - e.t) / fs > 0.25;
            if (! cur.codaFeta && cur.sil.coda == CCap && cur.sil.v1 != VM && acabaFrase && dur >= 0.5
                && (int) std::lround (valor (ModeSil)) == Taraleig)
            {
                const auto& p = paleta ((int) std::lround (valor (Estil)));
                const std::uint32_t h = hash ((std::uint32_t) cur.nota, (std::uint32_t) notaFrase, 991u);
                if ((float) (h % 1000) / 1000.0f < p.coda) cur.sil.coda = CM;
                cur.codaFeta = cur.sil.coda == CCap;   // si no en fa, ja està decidit
            }
            if (cur.sil.coda != CCap && ! cur.codaFeta)
            {
                const long long t0 = std::max (cur.iniciVocal + (long long) msA (60, fs), e.t - (long long) msA (60, fs));
                if (ara >= t0)
                {
                    coda (g, cur.sil.coda, std::max (ara, t0), std::min (e.t, fiCua), cur.nivell, valor (Veu) < 0.5f, g.esc);
                    cur.codaFeta = true;
                    silAra.store ((int) cur.sil.inici | (int) cur.sil.v1 << 8 | (int) cur.sil.v2 << 16 | (int) cur.sil.coda << 24, std::memory_order_relaxed);
                }
                if (ara >= e.t || (cur.codaFeta && ara >= e.t))
                {
                    cur.deixada = true; cur.alliberada = true; e.fet = true;
                    durAnt = dur; fiAnt = e.t;
                }
                continue;
            }
            const long long iniciCua = std::max (cur.iniciVocal + (long long) msA (30, fs), std::min (e.t, fiCua - (long long) msA (15, fs)));
            if (ara >= iniciCua)
            {
                        allibera (g, std::max (ara, iniciCua), std::max (fiCua, iniciCua + (long long) msA (6, fs)));
                cur.deixada = true; cur.alliberada = true; cur.fiCua = fiCua;
                durAnt = dur; fiAnt = e.t;
                if (ara >= e.t) e.fet = true;
                else e.fet = true;   // ja s'ha fet la cua (la nota s'ha escurçat per la consonant que ve)
            }
        }
        // treu el que ja està fet
        int w = 0;
        for (int i = 0; i < nCua; ++i) if (! cua[i].fet) cua[w++] = cua[i];
        nCua = w;
        if (! cor && cur.viva && cur.alliberada && goles[0].c[CAmp].v < 1e-4f && goles[0].nClaus == 0 && ara > cur.fiCua) { cur.viva = false; silAra.store (-1, std::memory_order_relaxed); }
    }

    void VocalMelody::controlGola (Gola& g) noexcept
    {
        aplicaClaus (g);
        for (auto& r : g.c)
            if (r.queden > 0) { r.v += r.pas; if (--r.queden == 0) r.v = r.obj; }
        if (g.quedenSemis > 0) { g.semis += g.pasSemis; if (--g.quedenSemis == 0) g.semis = g.semisObj; }
        const float dt = (float) kTick / (float) fs;
        g.vib += (g.vibObj - g.vib) * std::min (1.0f, dt / 0.35f);
        // la deriva de l'afinació (humanitza): cap a un objectiu nou cada mig segon, més o menys
        const float hum = valor (Humanitza);
        g.rnd ^= g.rnd << 13; g.rnd ^= g.rnd >> 17; g.rnd ^= g.rnd << 5;
        if ((g.rnd & 2047u) < 4u) g.derivaObj = ((float) ((g.rnd >> 11) & 1023) / 511.5f - 1.0f) * 0.12f * hum;
        g.deriva += (g.derivaObj - g.deriva) * dt * 2.0f;
        const float vibProf = (valor (Vibrato) * 0.5f + roda() * 0.6f) * g.vib;   // semitons de pic
        g.faseVib += g.vibHz * dt; if (g.faseVib >= 1.0f) g.faseVib -= 1.0f;
        const float semis = (float) g.semis + g.detune + g.deriva + vibProf * std::sin (2.0f * pi * g.faseVib) + bend() * 2.0f;
        const float hz = 440.0f * std::exp2 ((semis - 69.0f) / 12.0f);
        g.c[CF1].v = std::max (g.c[CF1].v, 1.0f);
        const float nyq = 0.45f * (float) fs;
        for (int k = 0; k < 5; ++k)
        {
            float F = g.c[CF1 + k].v;
            if (k == 0) F = std::max (F, hz * 1.05f);   // com els cantants: la primera formant mai per sota del to
            F = std::min (F, nyq);
            const float B = k < 3 ? std::max (30.0f, g.c[CB1 + k].v) : (k == 3 ? 180.0f : 260.0f);
            const float C = -std::exp (-2.0f * pi * B / (float) fs);
            const float Bc = 2.0f * std::exp (-pi * B / (float) fs) * std::cos (2.0f * pi * F / (float) fs);
            g.ca[k] = 1.0f - Bc - C; g.cb[k] = Bc; g.cc[k] = C;
        }
        {
            const float Fz = std::min (std::max (g.c[CNas].v, 200.0f), nyq);
            const float C = -std::exp (-2.0f * pi * 120.0f / (float) fs);
            const float Bc = 2.0f * std::exp (-pi * 120.0f / (float) fs) * std::cos (2.0f * pi * Fz / (float) fs);
            g.za = 1.0f - Bc - C; g.zb = Bc; g.zc = C;
        }
        // si ja no sona res, la gola descansa
        if (g.c[CAmp].v < 1e-5f && g.c[CAmp].obj <= 0.0f && g.c[CAmp].queden == 0 && g.ampS < 1e-5f && g.c[CAsp].v < 1e-5f && g.nClaus == 0 && g.raf < 1e-5f)
            g.viva = false;
        g.hz = hz;
    }

    void VocalMelody::renderitzaGola (Gola& g, float* L, float* R, int n) noexcept
    {
        const float hzBase = g.hz;
        const float ale = 0.4f + valor (Ale) * 2.5f;
        const float a = 0.85f - 0.30f * std::clamp (valor (Brillantor) + g.inclina, 0.0f, 1.0f);   // inclinació de l'espectre
        const float guany = 40.0f * (1.0f - a) / 0.25f * (44100.0f / (float) fs) * std::pow (200.0f / std::max (60.0f, hzBase), 0.3f);
        const float jitQ = 0.003f * (0.3f + valor (Humanitza));
        const float panL = std::cos ((g.pan + 1.0f) * 0.25f * pi) * 1.41421356f, panR = std::sin ((g.pan + 1.0f) * 0.25f * pi) * 1.41421356f;
        const float kAmp = 1.0f - std::exp (-1.0f / (0.002f * (float) fs));   // amplitud suavitzada mostra a mostra (2 ms)
        const float pujada = 1.0f / (0.001f * (float) fs);
        const float ampObj = g.c[CAmp].v, asp = g.c[CAsp].v * 3.0f;
        const double dfase = (double) hzBase / fs;
        for (int i = 0; i < n; ++i)
        {
            g.fase += dfase * (1.0 + (double) g.jitVal);
            if (g.fase >= 1.0)
            {
                g.fase -= 1.0;   // jitter: un petit canvi de to a cada període
                g.rnd ^= g.rnd << 13; g.rnd ^= g.rnd >> 17; g.rnd ^= g.rnd << 5;
                g.jitVal = ((float) (g.rnd & 0xffff) / 32767.5f - 1.0f) * jitQ;
            }
            const float p = (float) g.fase;
            float flux;
            if (p < 0.42f) flux = 0.5f * (1.0f - std::cos (pi * p / 0.42f));
            else if (p < 0.62f) flux = std::cos (0.5f * pi * (p - 0.42f) / 0.20f);
            else flux = 0.0f;
            const float dflux = flux - g.prevFlux;
            g.prevFlux = flux;
            g.tilt = a * g.tilt + (1.0f - a) * dflux * guany;
            g.rnd ^= g.rnd << 13; g.rnd ^= g.rnd >> 17; g.rnd ^= g.rnd << 5;
            const float soroll = (float) (g.rnd & 0xffffff) / 8388607.5f - 1.0f;
            g.ampS += (ampObj - g.ampS) * kAmp;
            float x = (g.tilt + 0.035f * ale * soroll * (0.4f + flux)) * g.ampS + soroll * asp;
            // nas: un pol fix a 270 Hz i un zero que es mou (a 270 Hz s'anul·len)
            const float yp = polA * x + polB * g.np1 + polC * g.np2;
            g.np2 = g.np1; g.np1 = yp;
            x = (yp - g.zb * g.nz1 - g.zc * g.nz2) / g.za;
            g.nz2 = g.nz1; g.nz1 = yp;
            // boca: 5 formants en cascada
            for (int k = 0; k < 5; ++k)
            {
                const float yk = g.ca[k] * x + g.cb[k] * g.y1[k] + g.cc[k] * g.y2[k];
                g.y2[k] = g.y1[k]; g.y1[k] = yk; x = yk;
            }
            // la ràfega de la consonant (fora de la boca)
            if (g.raf > 1e-6f)
            {
                const float bp = g.rb0 * (soroll - g.rx2) - g.ra1 * g.ry1 - g.ra2 * g.ry2;
                g.rx2 = g.rx1; g.rx1 = soroll; g.ry2 = g.ry1; g.ry1 = bp;
                g.rafComptador += pujada;
                x += bp * g.raf * std::min (1.0f, g.rafComptador) * 0.6f;
                g.raf *= g.rafCau;
            }
            L[i] += x * panL;
            R[i] += x * panR;
        }
    }

    void VocalMelody::efectes (float* L, float* R, int n) noexcept
    {
        const float dm = valor (DlMix);
        if (dm > 0.001f)
        {
            const float v[3] = { (float) notaDelay[std::clamp ((int) valor (DlNota), 0, 7)], valor (DlFeedback) * 100.0f, dm * 100.0f };
            if (v[0] != darrerDl[0]) dl.posa (delay::Nota, v[0]);
            if (v[1] != darrerDl[1]) dl.posa (delay::Feedback, v[1]);
            if (v[2] != darrerDl[2]) dl.posa (delay::Mix, v[2]);
            for (int k = 0; k < 3; ++k) darrerDl[k] = v[k];
            dl.processa (L, R, n);
        }
        const float rm = valor (RvMix);
        if (rm > 0.001f)
        {
            const float mida = valor (RvMida);
            if (mida != darrerRv[0]) { rv.posa (reverb::Decay, 0.6f + mida * mida * 5.0f); rv.posa (reverb::Size, 30.0f + 70.0f * mida); darrerRv[0] = mida; }
            if (rm != darrerRv[1]) { rv.posa (reverb::Mix, rm * 100.0f); darrerRv[1] = rm; }
            rv.processa (L, R, n);
        }
    }

    void VocalMelody::renderitza (float* L, float* R, int n) noexcept
    {
        retard.store (valor (Anticipa) > 0.5f ? (int) (0.08 * fs) : 0, std::memory_order_relaxed);
        std::fill (L, L + n, 0.0f);
        std::fill (R, R + n, 0.0f);
        int i = 0;
        while (i < n)
        {
            if (tickQueda <= 0)
            {
                tractaCua();
                for (auto& g : goles) if (g.viva || g.nClaus > 0) { g.viva = true; controlGola (g); }
                tickQueda = kTick;
            }
            const int m = std::min (tickQueda, n - i);
            for (auto& g : goles) if (g.viva) renderitzaGola (g, L + i, R + i, m);
            ara += m; i += m; tickQueda -= m;
        }
        // nivell, continu i volum
        const float vol = std::pow (10.0f, valor (Volum) / 20.0f) * 0.075f;
        const float atacC = 1.0f - std::exp (-1.0f / (0.001f * (float) fs)), caigudaC = 1.0f - std::exp (-1.0f / (0.15f * (float) fs));
        for (int k = 0; k < n; ++k)
        {
            volSuau += (vol - volSuau) * 0.002f;
            const float xl = L[k], xr = R[k];
            dcL = xl - dcxL + 0.9995f * dcL; dcxL = xl;
            dcR = xr - dcxR + 0.9995f * dcR; dcxR = xr;
            // un compressor suau, com el d'un cantant: segons la vocal i la nota, la veu surt més o menys forta
            const float pic = std::max (std::abs (dcL), std::abs (dcR)) * volSuau;
            segueix += (pic - segueix) * (pic > segueix ? atacC : caigudaC);
            const float llindar = 0.2f;
            const float gc = segueix > llindar ? std::pow (llindar / segueix, 0.6f) : 1.0f;
            L[k] = sinte::tanhR (dcL * volSuau * gc * 1.2f) / 1.2f;
            R[k] = sinte::tanhR (dcR * volSuau * gc * 1.2f) / 1.2f;
        }
        efectes (L, R, n);
    }
}
