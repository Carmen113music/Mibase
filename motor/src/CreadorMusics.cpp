// 1.75: el Creador amb els músics importats de Jammer (Musics.h). Tria una banda que encaixi amb l'estil i el tempo,
// li fa tocar cada part (Intro, Groove 1 o 2 segons la intensitat, Ending...) amb els redobles al final de cada frase,
// i en fa el so per escoltar la proposta.

#include "mibase/Creador.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <functional>
#include <map>
#include <set>

namespace mibase::creador
{
    namespace
    {
        std::string minuscules (std::string s)
        {
            for (auto& c : s) c = (char) std::tolower ((unsigned char) c);
            return s;
        }
        bool conte (const std::string& s, const char* q) { return s.find (q) != std::string::npos; }

        // Quins estils de Jammer encaixen amb els estils i les etiquetes de la petició (pes 1 = el principal)
        std::map<std::string, double> estilsJammer (const Peticio& p)
        {
            std::map<std::string, double> r;
            auto posa = [&] (std::initializer_list<const char*> l, double w) { for (auto* e : l) r[e] = std::max (r[e], w); };
            std::string tot;
            for (auto& e : p.estils) tot += " " + minuscules (e);
            for (auto& [e, v] : p.etiquetes) if (v > 0.05) tot += " " + minuscules (e);
            if (conte (tot, "blues")) posa ({ "blues", "slow shufflin' blues", "route 66 shuffle", "shuffle" }, 1.0);
            if (conte (tot, "funk")) posa ({ "funk" }, 1.0);
            if (conte (tot, "soul") || conte (tot, "r&b") || conte (tot, "rnb")) posa ({ "r&b", "funk" }, 1.0);
            if (conte (tot, "reggae") || conte (tot, "ska")) posa ({ "reggae" }, 1.0);
            if (conte (tot, "country") || conte (tot, "folk") || conte (tot, "americana")) posa ({ "country", "country swing", "bluegrass" }, 1.0);
            if (conte (tot, "bluegrass")) posa ({ "bluegrass" }, 1.0);
            if (conte (tot, "jazz") || conte (tot, "swing")) posa ({ "jazz", "jazz swing", "jazz swing ballad" }, 1.0);
            if (conte (tot, "latin") || conte (tot, "rumba") || conte (tot, "salsa") || conte (tot, "bossa") || conte (tot, "flamen")) posa ({ "latin", "tex-mex" }, 1.0);
            if (conte (tot, "dance") || conte (tot, "electr") || conte (tot, "house") || conte (tot, "techno") || conte (tot, "disco")) posa ({ "dance", "house" }, 1.0);
            if (conte (tot, "hip") || conte (tot, "rap") || conte (tot, "trap")) posa ({ "hip hop" }, 1.0);
            if (conte (tot, "gospel") || conte (tot, "inspira")) posa ({ "inspirational" }, 1.0);
            if (conte (tot, "rock") || conte (tot, "indie") || conte (tot, "punk") || conte (tot, "grunge") || conte (tot, "metal")
                || conte (tot, "estadi") || conte (tot, "canyer")) posa ({ "rock" }, 1.0);
            if (conte (tot, "pop") || conte (tot, "mainstream") || conte (tot, "indie")) posa ({ "pop" }, 1.0);
            if (r.empty()) posa ({ "rock", "pop" }, 1.0);   // per defecte (en Roger toca en una banda d'indie)
            else { if (! r.count ("rock")) r["rock"] = 0.15; if (! r.count ("pop")) r["pop"] = 0.15; }
            return r;
        }

        // El nom de la variant diu el caràcter: lenta (Ballad, Slow) o ràpida (Upbeat, Fast)
        double pesTempo (const std::string& variant, double bpm)
        {
            const auto v = minuscules (variant);
            const bool lenta = conte (v, "ballad") || conte (v, "slow") || conte (v, "serene");
            const bool rapida = conte (v, "upbeat") || conte (v, "fast") || conte (v, "quick") || conte (v, "double");
            if (lenta) return bpm < 95.0 ? 2.0 : bpm < 115.0 ? 0.6 : 0.15;
            if (rapida) return bpm > 125.0 ? 2.0 : bpm > 105.0 ? 0.8 : 0.2;
            return 1.0;
        }

        bool esBateria (musics::Rol r) { return r == musics::Rol::Bateria || r == musics::Rol::Peca || r == musics::Rol::Redobles; }

        // ---- per tocar una banda ----
        struct Toca
        {
            const musics::Biblioteca& bib;
            musics::Banda banda;
            std::map<musics::Rol, std::pair<std::string, int>> preferit;   // instrument i número triats per a la cançó

            const musics::Music* busca (musics::Rol rol, const std::string& part, const std::string& instrument) const
            {
                const musics::Music* millor = nullptr;
                int puntsMillor = -1;
                const auto& pref = preferit.count (rol) ? preferit.at (rol) : std::pair<std::string, int> {};
                for (auto i : banda.musics)
                {
                    const auto& m = bib.musics[i];
                    if (m.rol != rol || m.part != part || m.patrons.empty()) continue;
                    if (! instrument.empty() && m.instrument != instrument) continue;
                    int punts = 0;
                    if (m.instrument == pref.first) punts += 10;
                    if (m.numero == pref.second) punts += 5;
                    punts -= std::min (m.numero, 4);
                    if (punts > puntsMillor) { puntsMillor = punts; millor = &m; }
                }
                return millor;
            }
            bool hiHa (musics::Rol rol, const std::string& part) const { return busca (rol, part, {}) != nullptr; }
            // les peces de bateria d'una part (una per instrument: bombo, caixa, charles...)
            std::vector<const musics::Music*> peces (const std::string& part) const
            {
                std::map<std::string, const musics::Music*> m;
                for (auto i : banda.musics)
                {
                    const auto& x = bib.musics[i];
                    if (x.rol != musics::Rol::Peca || x.part != part || x.patrons.empty()) continue;
                    auto& a = m[x.instrument];
                    if (a == nullptr || x.numero < a->numero) a = &x;
                }
                std::vector<const musics::Music*> v;
                for (auto& [k, x] : m) v.push_back (x);
                return v;
            }
        };

        musics::Rol rolBateria (const Toca& t)
        {
            return t.banda.te (t.bib, musics::Rol::Bateria) ? musics::Rol::Bateria : musics::Rol::Peca;
        }

        std::vector<std::string> grooves (int niv)
        {
            if (niv >= 2) return { "Groove 2", "Groove", "Groove 1", "Groove 1_2 Time" };
            return { "Groove 1", "Groove", "Groove 2", "Groove 1_2 Time" };
        }
        std::vector<std::string> fillsDe (const std::string& groove)
        {
            if (groove == "Groove 2") return { "Fill 2", "Fill 1", "Fill", "End of Section", "End of Verse Fill", "Break" };
            return { "Fill 1", "Fill 2", "Fill", "End of Section", "End of Verse Fill", "Break" };
        }

        // La part de Jammer que toca un músic (rol) a una part de la cançó; buit si no en té cap
        std::string partDe (const Toca& t, musics::Rol rol, const std::vector<std::string>& candidats)
        {
            for (auto& c : candidats)
            {
                if (rol == musics::Rol::Peca ? ! t.peces (c).empty() : t.hiHa (rol, c)) return c;
            }
            return {};
        }
    }

    std::vector<std::pair<musics::Banda, double>> bandesPer (const Peticio& p, double bpm)
    {
        std::vector<std::pair<musics::Banda, double>> res;
        const auto bib = musics::actual();
        if (bib == nullptr) return res;
        const auto estils = estilsJammer (p);
        for (auto& b : musics::bandes (*bib))
        {
            if (b.tempsPerCompas != 4) continue;
            const bool bat = b.te (*bib, musics::Rol::Bateria) || b.te (*bib, musics::Rol::Peca);
            const bool baix = b.te (*bib, musics::Rol::Baix);
            if (! bat && ! baix) continue;
            const auto it = estils.find (minuscules (b.estil));
            double w = it == estils.end() ? 0.0 : it->second;
            if (w <= 0.0) continue;
            w *= pesTempo (b.variant, bpm);
            if (! bat || ! baix) w *= 0.3;
            if (b.te (*bib, musics::Rol::Ritme)) w *= 1.3;
            res.push_back ({ b, w });
        }
        std::stable_sort (res.begin(), res.end(), [] (auto& a, auto& b) { return a.second > b.second; });
        return res;
    }

    void dauBanda (Proposta& r, const Peticio& p, std::mt19937& atzar)
    {
        if (r.groove.cadenat && ! r.banda.empty()) return;
        if (r.senseBanda) { r.banda.clear(); return; }
        const auto v = bandesPer (p, r.bpm);
        if (v.empty()) { r.banda.clear(); return; }
        std::vector<double> w;
        for (auto& [b, x] : v) w.push_back (b.clau() == r.banda && v.size() > 1 ? 0.0 : x);   // una altra
        if (std::all_of (w.begin(), w.end(), [] (double x) { return x <= 0.0; })) w.assign (w.size(), 1.0);
        r.banda = v[std::discrete_distribution<size_t> (w.begin(), w.end()) (atzar)].first.clau();
    }

    std::string descripcioBanda (const Proposta& r)
    {
        if (r.banda.empty()) return {};
        const auto bib = musics::actual();
        if (bib == nullptr) return {};
        for (auto& b : musics::bandes (*bib))
        {
            if (b.clau() != r.banda) continue;
            std::string qui;
            if (b.te (*bib, musics::Rol::Bateria) || b.te (*bib, musics::Rol::Peca)) qui += "bateria";
            if (b.te (*bib, musics::Rol::Baix)) qui += std::string (qui.empty() ? "" : ", ") + "baix";
            std::set<std::string> ritme;
            for (auto i : b.musics) if (bib->musics[i].rol == musics::Rol::Ritme) ritme.insert (minuscules (bib->musics[i].instrument));
            if (! ritme.empty()) qui += std::string (qui.empty() ? "" : ", ") + *ritme.begin() + (ritme.size() > 1 ? "..." : "");
            return "M\xC3\xBAsics: " + b.nom() + " (" + qui + ")";
        }
        return {};
    }

    std::vector<musics::NotaSona> notesDeBanda (const Proposta& r, int part)
    {
        std::vector<musics::NotaSona> out;
        if (r.banda.empty() || r.parts.empty()) return out;
        const auto bib = musics::actual();
        if (bib == nullptr) return out;
        Toca t { *bib, {}, {} };
        bool trobada = false;
        for (auto& b : musics::bandes (*bib)) if (b.clau() == r.banda) { t.banda = b; trobada = true; break; }
        if (! trobada) return out;

        // un sol instrument (i número) per paper a tota la cançó: el que surt a més parts (la guitarra, si n'hi ha)
        for (auto rol : { musics::Rol::Bateria, musics::Rol::Baix, musics::Rol::Ritme })
        {
            std::map<std::pair<std::string, int>, int> compte;
            for (auto i : t.banda.musics)
            {
                const auto& m = bib->musics[i];
                if (m.rol != rol) continue;
                int punts = 10;
                const auto ins = minuscules (m.instrument);
                if (rol == musics::Rol::Ritme && conte (ins, "guitar")) punts += 6;
                if (rol == musics::Rol::Ritme && (conte (ins, "piano") || conte (ins, "organ"))) punts += 3;
                if (rol == musics::Rol::Ritme && (conte (ins, "string") || conte (ins, "pad") || conte (ins, "pedal"))) punts -= 4;
                compte[{ m.instrument, m.numero }] += punts - std::min (m.numero, 5);
            }
            int mx = -1000;
            for (auto& [k, v] : compte) if (v > mx) { mx = v; t.preferit[rol] = k; }
        }

        musics::Context ctx;
        ctx.to = r.to; ctx.tonMenor = r.menor; ctx.dominant = musics::esDominant (t.banda.estil);
        const int p0 = part < 0 ? 0 : part, p1 = part < 0 ? (int) r.parts.size() : std::min (part + 1, (int) r.parts.size());
        int64_t inici = 0;   // en ticks
        const auto rolBat = rolBateria (t);
        for (int ip = p0; ip < p1; ++ip)
        {
            const auto& pt = r.parts[(size_t) ip];
            const int n = std::max (1, pt.compassos);
            // l'acord de cada compàs
            std::vector<musics::AcordCompas> acords ((size_t) n);
            for (int k = 0; k < n; ++k)
            {
                int arrel = r.to; bool men = r.menor;
                if (! pt.graus.empty()) arrelDeGrau (pt.graus[(size_t) grauDeCompas ((int) pt.graus.size(), k)], r.to, arrel, men);
                acords[(size_t) k] = { arrel, men };
            }
            const int64_t base = inici;
            auto acord = [&] (int64_t tick)
            {
                const int k = (int) std::clamp<int64_t> ((tick - base) / musics::ticksCompas, 0, n - 1);
                return acords[(size_t) k];
            };
            int niv = std::clamp (pt.intensitat, 0, 3);
            if (pt.nom == "Tornada")
            {
                int quantes = 0, ultima = -1;
                for (size_t i = 0; i < r.parts.size(); ++i) if (r.parts[i].nom == "Tornada") { ++quantes; ultima = (int) i; }
                if (quantes >= 2 && ip == ultima) niv = std::min (3, niv + 1);
            }
            const float guany = niv == 0 ? 0.78f : niv == 3 ? 1.1f : 1.0f;
            const bool final = pt.nom == "Final", intro = pt.nom == "Intro", interludi = pt.nom == "Interludi";
            const bool hiHaSeguent = ip + 1 < (int) r.parts.size();

            for (auto rol : { rolBat, musics::Rol::Baix, musics::Rol::Ritme })
            {
                // quina part de Jammer
                std::vector<std::string> cand;
                if (intro) cand.push_back ("Intro");
                if (interludi) for (auto* c : { "Break", "Groove 1_2 Time", "Groove 1_2 time" }) cand.push_back (c);
                for (auto& g : grooves (niv)) cand.push_back (g);
                const auto pj = partDe (t, rol, cand);
                if (pj.empty()) continue;
                std::string ending;
                if (final) ending = partDe (t, rol, { "Ending", "Ending Stop", "Ending Hold", "Pre-ending" });
                const auto fill = (intro || final) ? std::string() : partDe (t, rol, fillsDe (pj));

                // els músics que toquen (la bateria per peces pot ser-ne uns quants)
                auto musicsDe = [&] (const std::string& pjx) -> std::vector<const musics::Music*>
                {
                    if (pjx.empty()) return {};
                    if (rol == musics::Rol::Peca) return t.peces (pjx);
                    const auto& pref = t.preferit.count (rol) ? t.preferit.at (rol).first : std::string();
                    const auto* m = t.busca (rol, pjx, pref);
                    if (m == nullptr) m = t.busca (rol, pjx, {});
                    if (m == nullptr) return {};
                    return { m };
                };
                const auto mGroove = musicsDe (pj), mFill = musicsDe (fill), mEnding = musicsDe (ending);
                if (mGroove.empty()) continue;
                // el final: el groove i, als últims compassos, l'ending
                int compEnding = 0;
                std::vector<int> pEnding;
                for (auto* m : mEnding)
                {
                    std::mt19937 at ((unsigned) (std::hash<std::string> {} (r.banda + m->instrument) ^ (unsigned) ip * 7919u));
                    const int pe = musics::triaPatro (*m, at);
                    pEnding.push_back (pe);
                    if (pe >= 0) compEnding = std::max (compEnding, (m->patrons[(size_t) pe].llargada + musics::ticksCompas - 1) / musics::ticksCompas);
                }
                compEnding = std::min (compEnding, n);
                const int nGroove = n - compEnding;
                // frases de 4 compassos: un patró per frase; redoble a l'últim compàs (si n'hi ha i la part continua)
                for (int f = 0; f < nGroove; f += 4)
                {
                    const int fFi = std::min (f + 4, nGroove);
                    // redoble per passar a la part següent i, a les parts llargues, cada 8 compassos
                    const bool fiPart = fFi == nGroove;
                    const bool ambFill = ! mFill.empty() && fFi - f >= 2
                                         && (fiPart ? (hiHaSeguent && compEnding == 0) : fFi % 8 == 0);
                    for (size_t im = 0; im < mGroove.size(); ++im)
                    {
                        const auto* m = mGroove[im];
                        std::mt19937 at ((unsigned) (std::hash<std::string> {} (r.banda + m->instrument + pt.nom) ^ (unsigned) (f * 131 + 17)));
                        const int pg = musics::triaPatro (*m, at);
                        int64_t fiGroove = base + (int64_t) fFi * musics::ticksCompas;
                        // el redoble del mateix instrument (o el primer)
                        const musics::Music* mf = nullptr;
                        for (auto* x : mFill) if (x->instrument == m->instrument) mf = x;
                        if (mf == nullptr && ! mFill.empty() && im == 0) mf = mFill.front();
                        int pf = -1, desDe = 0;
                        int64_t iniFill = fiGroove;
                        if (ambFill && mf != nullptr)
                        {
                            pf = musics::triaPatro (*mf, at);
                            if (pf >= 0)
                            {
                                const int L = mf->patrons[(size_t) pf].llargada;
                                const int dura = std::min (L, musics::ticksCompas);
                                desDe = L - dura;
                                iniFill = fiGroove - dura;
                            }
                        }
                        const bool fillDeVeritat = pf >= 0;
                        musics::toca (*m, pg, base + (int64_t) f * musics::ticksCompas, fillDeVeritat ? iniFill : fiGroove,
                                      base + (int64_t) f * musics::ticksCompas, acord, ctx, guany, out);
                        if (fillDeVeritat) musics::toca (*mf, pf, iniFill, fiGroove, iniFill, acord, ctx, guany, out, desDe);
                    }
                    // amb bateria per peces i redobles a part: el redoble el fa el «Drum Fills» (si n'hi ha)
                }
                // l'ending
                for (size_t im = 0; im < mEnding.size(); ++im)
                {
                    const auto* m = mEnding[im];
                    const int pe = pEnding[im];
                    if (pe < 0) continue;
                    const int64_t a = base + (int64_t) nGroove * musics::ticksCompas, b = base + (int64_t) n * musics::ticksCompas;
                    musics::toca (*m, pe, a, b + musics::ticksCompas, a, acord, ctx, guany, out);   // el cop final pot passar una mica
                    // l'ending no es repeteix: treu el que hagi tornat a començar
                    const int L = m->patrons[(size_t) pe].llargada;
                    out.erase (std::remove_if (out.begin(), out.end(), [&] (const musics::NotaSona& x)
                                               { return x.rol == m->rol && x.tick >= a + L && x.tick < b + musics::ticksCompas; }), out.end());
                }
            }
            inici += (int64_t) n * musics::ticksCompas;
        }
        std::stable_sort (out.begin(), out.end(), [] (const musics::NotaSona& a, const musics::NotaSona& b) { return a.tick < b.tick; });
        return out;
    }

    namespace
    {
        void suma (bateria::Mostra& m, const bateria::Mostra& s, double t, float guany, float pan)
        {
            const auto i0 = (long long) std::llround (t * m.fs);
            const float gl = guany * (pan <= 0.0f ? 1.0f : 1.0f - pan), gr = guany * (pan >= 0.0f ? 1.0f : 1.0f + pan);
            const auto& sR = s.R.empty() ? s.L : s.R;
            for (size_t j = 0; j < s.L.size(); ++j)
            {
                const long long i = i0 + (long long) j;
                if (i < 0) continue;
                if (i >= (long long) m.L.size()) break;
                m.L[(size_t) i] += gl * s.L[j];
                m.R[(size_t) i] += gr * sR[j];
            }
        }
        // un so senzill: «decai» = com de ràpid s'apaga; harmònics segons «brill»
        void nota (bateria::Mostra& m, int n, double t0, double t1, float guany, double decai, double brill, float pan)
        {
            const double fr = 440.0 * std::pow (2.0, (n - 69) / 12.0), pas = 2.0 * 3.14159265358979 * fr / m.fs;
            const double cua = 0.06;
            const auto i0 = (long long) std::llround (t0 * m.fs), num = (long long) std::llround ((t1 - t0 + cua) * m.fs);
            const float gl = guany * (pan <= 0.0f ? 1.0f : 1.0f - pan), gr = guany * (pan >= 0.0f ? 1.0f : 1.0f + pan);
            double fase = 0.0;
            for (long long j = 0; j < num; ++j)
            {
                const long long i = i0 + j;
                if (i < 0) continue;
                if (i >= (long long) m.L.size()) break;
                const double t = (double) j / m.fs, d = t1 - t0;
                double env = std::min (1.0, t / 0.004) * std::exp (-t * decai);
                if (t > d) env *= std::max (0.0, 1.0 - (t - d) / cua);
                const double s = std::sin (fase) + brill * 0.5 * std::sin (2.0 * fase) + brill * 0.3 * std::sin (3.0 * fase) + brill * 0.15 * std::sin (4.0 * fase);
                const float v = (float) (env * std::tanh (1.3 * s) / std::tanh (1.3));
                m.L[(size_t) i] += gl * v;
                m.R[(size_t) i] += gr * v;
                fase += pas;
            }
        }
        // la nota General MIDI de bateria → el so del kit intern, el guany i el panorama
        const char* soDe (int gm, float& g, float& pan)
        {
            g = 0.6f; pan = 0.0f;
            switch (gm)
            {
                case 35: case 36: g = 0.85f; return "intern:kick";
                case 38: case 40: g = 0.7f; return "intern:snare";
                case 37: g = 0.45f; return "intern:rim";
                case 39: g = 0.5f; return "intern:clap";
                case 42: g = 0.22f; pan = 0.25f; return "intern:hihat";
                case 44: g = 0.2f; pan = 0.25f; return "intern:hihat-pedal";
                case 46: g = 0.25f; pan = 0.25f; return "intern:hihat-obert";
                case 41: case 43: case 45: pan = 0.2f; return "intern:tom-greu";
                case 47: case 48: return "intern:tom-mig";
                case 50: pan = -0.2f; return "intern:tom-agut";
                case 49: case 52: case 55: case 57: g = 0.17f; pan = -0.3f; return "intern:crash";
                case 51: case 53: case 59: g = 0.18f; pan = -0.25f; return "intern:ride";
                default: g = 0.25f; pan = 0.35f; return "intern:perc";
            }
        }
    }

    std::shared_ptr<bateria::Mostra> sonaBanda (const Proposta& r, int part, double fs)
    {
        if (r.banda.empty() || fs <= 0.0 || r.bpm <= 0.0) return nullptr;
        const auto notes = notesDeBanda (r, part);
        if (notes.empty()) return nullptr;
        const int p0 = part < 0 ? 0 : part, p1 = part < 0 ? (int) r.parts.size() : std::min (part + 1, (int) r.parts.size());
        int compassos = 0;
        for (int i = p0; i < p1; ++i) compassos += std::max (1, r.parts[(size_t) i].compassos);
        const double segTick = 60.0 / (r.bpm * musics::ticksTemps);
        auto m = std::make_shared<bateria::Mostra>();
        m->fs = fs;
        m->L.assign ((size_t) std::ceil ((compassos * musics::ticksCompas * segTick + 2.0) * fs), 0.0f);
        m->R = m->L;
        std::map<std::string, std::shared_ptr<const bateria::Mostra>> sons;
        bool hiHaRitme = false;
        for (auto& x : notes)
        {
            const double t0 = x.tick * segTick, t1 = (x.tick + x.durada) * segTick;
            const float v = 0.3f + 0.7f * (float) x.vel / 127.0f;
            switch (x.rol)
            {
                case musics::Rol::Bateria: case musics::Rol::Peca: case musics::Rol::Redobles:
                {
                    float g, pan;
                    const std::string so = soDe (x.nota, g, pan);
                    auto& s = sons[so];
                    if (s == nullptr) s = bateria::mostraInterna (so, fs);
                    if (s == nullptr) s = sons["intern:perc"] = bateria::mostraInterna ("intern:snare", fs);
                    if (s != nullptr)
                    {
                        if (so == "intern:hihat" && s->L.size() > (size_t) (0.07 * fs))
                        {
                            // el charles tancat, curt (com a l'escolta de les parts)
                            auto curt = std::make_shared<bateria::Mostra> (*s);
                            const size_t llarg = (size_t) (0.07 * fs), fosa = (size_t) (0.02 * fs);
                            curt->L.resize (llarg);
                            if (! curt->R.empty()) curt->R.resize (llarg);
                            for (size_t j = llarg - fosa; j < llarg; ++j)
                            {
                                const float k = (float) (llarg - j) / (float) fosa;
                                curt->L[j] *= k;
                                if (! curt->R.empty()) curt->R[j] *= k;
                            }
                            s = curt;
                        }
                        suma (*m, *s, t0, g * v, pan);
                    }
                    break;
                }
                case musics::Rol::Baix:
                    nota (*m, x.nota, t0, std::max (t1, t0 + 0.05), 0.42f * v, 1.4, 0.8, 0.0f);
                    break;
                default:
                    hiHaRitme = true;
                    nota (*m, x.nota, t0, std::max (t1, t0 + 0.04), 0.09f * v, 2.6, 1.0, x.nota % 2 == 0 ? -0.2f : 0.2f);
                    break;
            }
        }
        // sense instrument d'acords: els acords amb un so suau (com abans)
        if (! hiHaRitme)
        {
            const double compas = musics::ticksCompas * segTick;
            int k0 = 0;
            for (int i = p0; i < p1; ++i)
            {
                const auto& pt = r.parts[(size_t) i];
                for (int k = 0; k < std::max (1, pt.compassos); ++k)
                {
                    int arrel = r.to; bool men = r.menor;
                    if (! pt.graus.empty()) arrelDeGrau (pt.graus[(size_t) grauDeCompas ((int) pt.graus.size(), k)], r.to, arrel, men);
                    const int b = 52 + ((arrel - 4) % 12 + 12) % 12;
                    for (int iv : { 0, men ? 3 : 4, 7 }) nota (*m, b + iv, (k0 + k) * compas, (k0 + k + 1) * compas - 0.02, 0.06f, 0.4, 0.3, 0.0f);
                }
                k0 += std::max (1, pt.compassos);
            }
        }
        float pic = 0.0f;
        for (size_t i = 0; i < m->L.size(); ++i) pic = std::max ({ pic, std::abs (m->L[i]), std::abs (m->R[i]) });
        if (pic > 0.95f) for (size_t i = 0; i < m->L.size(); ++i) { m->L[i] *= 0.95f / pic; m->R[i] *= 0.95f / pic; }
        return m;
    }
}
