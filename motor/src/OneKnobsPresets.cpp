// 1.111: MiB OneKnobs: noms, paràmetres, presets de fàbrica i biblioteca de presets de l'usuari.
#include "mibase/OneKnobs.h"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <initializer_list>
#include <nlohmann/json.hpp>
#include <utility>

namespace mibase::oneknob
{
    namespace
    {
        struct Nom { const char *id, *nom, *curt, *sub, *desc, *pom; };
        const Nom noms[numTipus] = {
            { "intern:ok-pump", "MiB PUMP", "PUMP", "Rhythmic Pumping",
              "Bombeig al tempo de la cançó, com un sidechain, sense compressor ni cap altra pista.", "PUMP" },
            { "intern:ok-filter", "MiB FILTER", "FILTER", "Creative Filter",
              "Filtre creatiu: escombrades de passa-baix, passa-alt o DJ, amb ressonància automàtica.", "CUTOFF" },
            { "intern:ok-compress", "MiB COMPRESS", "COMPRESS", "Intelligent Compression",
              "Compressor d'un sol pom: llindar, ratio, atac, release i makeup a la vegada.", "COMPRESS" },
            { "intern:ok-space", "MiB SPACE", "SPACE", "Reverb",
              "De l'habitació petita a l'espai enorme, amb la Reverb de Mibase per dins.", "SPACE" },
            { "intern:ok-fat", "MiB FAT", "FAT", "Low End & Body",
              "Cos, gruix i contundència als greus i mitjos-greus, sense que s'acumulin.", "FAT" },
            { "intern:ok-bright", "MiB BRIGHT", "BRIGHT", "Presence & Clarity",
              "Presència i aire amb EQ dinàmica que s'aparta de les sibilàncies.", "BRIGHT" },
            { "intern:ok-drive", "MiB DRIVE", "DRIVE", "Analog Saturation",
              "De la saturació de cinta subtil a la distorsió intensa, amb el volum compensat.", "DRIVE" },
            { "intern:ok-loud", "MiB LOUD", "LOUD", "Loudness Maximizer",
              "Més volum percebut: compressor suau i limitador true peak, amb sostre fix.", "LOUD" },
        };

        InfoParam pom (float def, const char* ajuda) { return { "knob", "Pom", 0, 100, def, false, ajuda, {} }; }
        InfoParam mix (const char* ajuda) { return { "mix", "Mix", 0, 100, 100, false, ajuda, {} }; }
        InfoParam sortida() { return { "sortida", "Sortida", -12, 12, 0, false, "Volum de sortida de l'efecte (dB). No afecta el so quan està en OFF.", {} }; }
        InfoParam onP() { return { "on", "ON", 0, 1, 1, true, "Encén o apaga l'efecte, sense clics (a l'SPACE, la cua continua sonant).", {} }; }
        InfoParam sel (const char* clau, const char* nom, float def, const char* ajuda, std::vector<const char*> o)
        {
            return { clau, nom, 0, (float) o.size() - 1.0f, def, true, ajuda, std::move (o) };
        }
        const char* mixSec = "Barreja amb el so original: 100 % = tot l'efecte; menys = en paral·lel.";

        std::vector<std::vector<InfoParam>> creaParams()
        {
            std::vector<std::vector<InfoParam>> v ((size_t) numTipus);
            v[Pump] = { pom (55, "Quant baixa el volum a cada cicle: de res a un bombeig molt marcat (fins a -30 dB)."),
                        mix (mixSec), sortida(), onP(),
                        sel ("div", "Cicle", 2, "Cada quant bombeja, al tempo de la cançó.", { "1/1", "1/2", "1/4", "1/8" }),
                        sel ("forma", "Comportament", 0, "Clàssic: com un sidechain de bombo. Suau: onada. Dur: es queda avall i torna de cop. Rebot: curt i viu.",
                             { "Clàssic", "Suau", "Dur", "Rebot" }) };
            v[Filter] = { pom (40, "Escombra la freqüència de tall. Passa-baix: com més, més fosc. Passa-alt: com més, més prim. DJ: al mig no fa res."),
                          { "mix", "Mix", 0, 100, 100, false, "", {} }, sortida(), onP(),
                          sel ("mode", "Tipus", 0, "Passa-baix, passa-alt o DJ (a l'esquerra del mig, passa-baix; a la dreta, passa-alt).",
                               { "Passa-baix", "Passa-alt", "DJ" }),
                          sel ("pendent", "Pendent", 1, "Suau (12 dB/oct) o pronunciat (24 dB/oct).", { "Suau 12 dB", "Pronunciat 24 dB" }),
                          sel ("caracter", "Ressonància", 1, "Quanta ressonància afegeix a mesura que tanques el filtre (sempre protegida).",
                               { "Neta", "Musical", "Ressonant" }) };
            v[Compress] = { pom (45, "Com més, més compressió i més densitat: el llindar baixa i la ratio, l'atac i el release s'adapten."),
                            mix (mixSec), sortida(), onP(),
                            sel ("caracter", "Caràcter", 0, "Suau: transparent. Veu: ràpid i controlat. Punch: deixa passar l'atac. Glue: per a busos. Contundent: fort i dens.",
                                 { "Suau", "Veu", "Punch", "Glue", "Contundent" }) };
            v[Space] = { pom (40, "La mida de l'espai: de l'habitació petita (poc) a l'espai enorme (molt). També puja la quantitat de reverb."),
                         mix ("Quanta de la reverb que demana el pom se sent: 100 % = el que proposa el pom."), sortida(), onP(),
                         sel ("espai", "Espai", 0, "El tipus de reverb: Natural (sales), Plate (placa), Cambra o Ambient.",
                              { "Natural", "Plate", "Cambra", "Ambient" }),
                         sel ("to", "To", 1, "El color de la cua: fosc, neutre o brillant.", { "Fosc", "Neutre", "Brillant" }) };
            v[Fat] = { pom (45, "Més cos i gruix: greus, mitjos-greus i harmònics que pugen amb control."),
                       mix (mixSec), sortida(), onP(),
                       sel ("focus", "Material", 4, "On treballa: les freqüències canvien segons l'instrument.",
                            { "Baix", "Bombo", "Guitarra", "Veu", "General" }) };
            v[Bright] = { pom (45, "Més brillantor, definició i aire, apartant-se de les sibilàncies."),
                          mix (mixSec), sortida(), onP(),
                          sel ("focus", "Material", 2, "On treballa: veu, guitarra, general o suau (aguts més delicats).",
                               { "Veu", "Guitarra", "General", "Suau" }) };
            v[Drive] = { pom (40, "De saturació subtil (poc) a distorsió intensa (molt). El volum es compensa sol."),
                         mix (mixSec), sortida(), onP(),
                         sel ("model", "Model", 0, "Cinta (suau, simètrica), Vàlvula (harmònics parells), Analògic, Crunch o Heavy.",
                              { "Cinta", "Vàlvula", "Analògic", "Crunch", "Heavy" }),
                         { "color", "Color", -100, 100, 0, false, "El to de la saturació: més fosc (esquerra) o més brillant (dreta).", {} },
                         { "simetria", "Simetria", 0, 100, 30, false, "0 = simètrica (harmònics senars); més = asimètrica (parells, més càlida).", {} } };
            v[Loud] = { pom (40, "Més volum percebut i més densitat. En valors moderats, la dinàmica es respecta."),
                        { "mix", "Mix", 0, 100, 100, false, "", {} }, { "sortida", "Sortida", -12, 12, 0, false, "", {} }, onP(),
                        sel ("estil", "Estil", 0, "Transparent, Punch (respecta l'atac), Dens o Agressiu.", { "Transparent", "Punch", "Dens", "Agressiu" }),
                        { "sostre", "Sostre", -3, -0.1f, -1, false, "Cap pic (true peak) de la sortida passa d'aquí (dB).", {} } };
            return v;
        }

        // ---- presets de fàbrica ----
        std::string estatDe (int t, std::initializer_list<std::pair<const char*, float>> canvis)
        {
            const auto& ps = params (t);
            std::vector<float> v;
            for (const auto& p : ps) v.push_back (p.def);
            for (const auto& [c, x] : canvis)
                for (size_t i = 0; i < ps.size(); ++i)
                    if (std::string (ps[i].clau) == c) v[i] = x;
            std::string s = std::string ("mibase-oneknob=") + nomCurt (t);
            char b[64];
            for (size_t i = 0; i < ps.size(); ++i) { std::snprintf (b, sizeof b, ";%s=%.6g", ps[i].clau, (double) v[i]); s += b; }
            return s;
        }
        using L = std::initializer_list<std::pair<const char*, float>>;
        Preset pr (int t, const char* nom, const char* cat, const char* desc, L l) { return { nom, cat, desc, estatDe (t, l) }; }

        std::vector<std::vector<Preset>> creaPresets()
        {
            std::vector<std::vector<Preset>> v ((size_t) numTipus);
            v[Pump] = {
                pr (Pump, "Subtle", "Subtil", "Un moviment suau a negres: dona vida sense que es noti el truc.", { { "knob", 22 }, { "div", 2 }, { "forma", 1 } }),
                pr (Pump, "Dance", "Mitjà", "El bombeig clàssic de la música de ball, a negres.", { { "knob", 55 }, { "div", 2 }, { "forma", 0 } }),
                pr (Pump, "Deep Pump", "Intens", "Bombeig profund: el so desapareix a cada temps i torna a créixer.", { { "knob", 80 }, { "div", 2 }, { "forma", 0 } }),
                pr (Pump, "Aggressive", "Intens", "Es queda avall i torna de cop: molt marcat.", { { "knob", 92 }, { "div", 2 }, { "forma", 2 } }),
                pr (Pump, "Half Time", "Mitjà", "Un bombeig cada dos temps: més ample i lent.", { { "knob", 60 }, { "div", 1 }, { "forma", 0 } }),
                pr (Pump, "Bar Swell", "Creatiu", "Una onada per compàs: per a pads i fons.", { { "knob", 70 }, { "div", 0 }, { "forma", 1 } }),
                pr (Pump, "Eighth Bounce", "Creatiu", "Rebot curt a corxeres, per a acords i arpegis.", { { "knob", 45 }, { "div", 3 }, { "forma", 3 } }),
                pr (Pump, "Parallel Pump", "Mitjà", "Bombeig fort barrejat a mitges amb el so original.", { { "knob", 85 }, { "div", 2 }, { "forma", 0 }, { "mix", 50 } }),
            };
            v[Filter] = {
                pr (Filter, "Warm Sweep", "Subtil", "Passa-baix suau i musical: treu duresa i escalfa.", { { "knob", 35 }, { "mode", 0 }, { "pendent", 0 }, { "caracter", 1 } }),
                pr (Filter, "Deep Lowpass", "Intens", "Passa-baix profund i net: el so queda llunyà, com darrere d'una porta.", { { "knob", 70 }, { "mode", 0 }, { "pendent", 1 }, { "caracter", 0 } }),
                pr (Filter, "Bright Sweep", "Mitjà", "Passa-alt que aprima: per a intros i pujades.", { { "knob", 40 }, { "mode", 1 }, { "pendent", 1 }, { "caracter", 1 } }),
                pr (Filter, "Resonant", "Creatiu", "Passa-baix amb ressonància marcada (protegida) per escombrar.", { { "knob", 55 }, { "mode", 0 }, { "pendent", 1 }, { "caracter", 2 } }),
                pr (Filter, "Creative", "Creatiu", "Filtre DJ ressonant: a l'esquerra, fosc; a la dreta, prim.", { { "knob", 50 }, { "mode", 2 }, { "pendent", 1 }, { "caracter", 2 } }),
                pr (Filter, "Telephone", "Creatiu", "So prim, de telèfon o de ràdio petita.", { { "knob", 62 }, { "mode", 1 }, { "pendent", 1 }, { "caracter", 1 } }),
                pr (Filter, "DJ Filter", "Mitjà", "El filtre de mesclador DJ: al mig no fa res.", { { "knob", 50 }, { "mode", 2 }, { "pendent", 1 }, { "caracter", 1 } }),
            };
            v[Compress] = {
                pr (Compress, "Gentle", "Subtil", "Compressió transparent que només iguala una mica.", { { "knob", 30 }, { "caracter", 0 } }),
                pr (Compress, "Vocal Control", "Mitjà", "Controla la veu perquè no surti ni s'amagui.", { { "knob", 55 }, { "caracter", 1 } }),
                pr (Compress, "Punch", "Mitjà", "Deixa passar l'atac i engreixa el cos: bateria, baix, guitarra rítmica.", { { "knob", 50 }, { "caracter", 2 } }),
                pr (Compress, "Glue", "Subtil", "Enganxa un grup o el bus: tot sona més junt.", { { "knob", 40 }, { "caracter", 3 } }),
                pr (Compress, "Heavy", "Intens", "Compressió forta i densa.", { { "knob", 80 }, { "caracter", 4 } }),
                pr (Compress, "Parallel Smash", "Intens", "Compressió aixafada barrejada amb l'original (compressió en paral·lel).", { { "knob", 92 }, { "caracter", 4 }, { "mix", 40 } }),
                pr (Compress, "Bass Even", "Mitjà", "El baix sempre al mateix volum, sense perdre l'atac.", { { "knob", 60 }, { "caracter", 0 } }),
            };
            v[Space] = {
                pr (Space, "Room", "Petit", "Una habitació petita: dona aire sense allunyar.", { { "knob", 14 }, { "espai", 2 }, { "to", 1 } }),
                pr (Space, "Studio", "Petit", "La sala d'un estudi: natural i discreta.", { { "knob", 28 }, { "espai", 0 }, { "to", 1 } }),
                pr (Space, "Hall", "Gran", "Una sala de concerts.", { { "knob", 55 }, { "espai", 0 }, { "to", 1 } }),
                pr (Space, "Ambient", "Gran", "Cua llarga i fosca per a fons i textures.", { { "knob", 75 }, { "espai", 3 }, { "to", 0 } }),
                pr (Space, "Huge Space", "Enorme", "Un espai enorme, gairebé infinit.", { { "knob", 96 }, { "espai", 3 }, { "to", 1 } }),
                pr (Space, "Vocal Plate", "Mitjà", "La placa brillant clàssica per a veus.", { { "knob", 42 }, { "espai", 1 }, { "to", 2 } }),
                pr (Space, "Dark Hall", "Gran", "Sala gran i fosca, que no molesta la veu.", { { "knob", 62 }, { "espai", 0 }, { "to", 0 } }),
            };
            v[Fat] = {
                pr (Fat, "Bass Body", "Baix", "Més cos i rodonesa al baix, sense que retrunyi.", { { "knob", 55 }, { "focus", 0 } }),
                pr (Fat, "Kick Punch", "Bateria", "Més cop i pes al bombo.", { { "knob", 50 }, { "focus", 1 } }),
                pr (Fat, "Guitar Thick", "Guitarra", "Guitarres més gruixudes i plenes.", { { "knob", 50 }, { "focus", 2 } }),
                pr (Fat, "Vocal Body", "Veu", "Dona cos a una veu prima.", { { "knob", 40 }, { "focus", 3 } }),
                pr (Fat, "Warmth", "General", "Calidesa general, discreta.", { { "knob", 32 }, { "focus", 4 } }),
                pr (Fat, "Huge Low End", "Baix", "Greus molt presents per a baixos sintetitzats i 808.", { { "knob", 85 }, { "focus", 0 } }),
            };
            v[Bright] = {
                pr (Bright, "Vocal Air", "Veu", "Aire i presència a la veu, sense sibilàncies.", { { "knob", 50 }, { "focus", 0 } }),
                pr (Bright, "Guitar Presence", "Guitarra", "Les guitarres surten endavant.", { { "knob", 50 }, { "focus", 1 } }),
                pr (Bright, "Clarity", "General", "Més definició, discreta.", { { "knob", 38 }, { "focus", 2 } }),
                pr (Bright, "Shine", "General", "Brillantor marcada per a instruments apagats.", { { "knob", 75 }, { "focus", 2 } }),
                pr (Bright, "Soft Highs", "General", "Aguts suaus i dolços, mai agressius.", { { "knob", 45 }, { "focus", 3 } }),
                pr (Bright, "Acoustic Sparkle", "Guitarra", "Espurna a la guitarra acústica.", { { "knob", 62 }, { "focus", 1 } }),
            };
            v[Drive] = {
                pr (Drive, "Warm Tape", "Subtil", "Saturació de cinta: escalfa i arrodoneix.", { { "knob", 30 }, { "model", 0 }, { "color", -20 }, { "simetria", 10 } }),
                pr (Drive, "Tube", "Subtil", "Vàlvula: harmònics parells, càlid.", { { "knob", 40 }, { "model", 1 }, { "color", 0 }, { "simetria", 60 } }),
                pr (Drive, "Analog", "Mitjà", "Saturació analògica de consola.", { { "knob", 45 }, { "model", 2 }, { "color", 10 }, { "simetria", 30 } }),
                pr (Drive, "Crunch", "Mitjà", "Crunch per a guitarres, bateries o synths.", { { "knob", 60 }, { "model", 3 }, { "color", 15 }, { "simetria", 20 } }),
                pr (Drive, "Heavy Drive", "Intens", "Distorsió intensa.", { { "knob", 85 }, { "model", 4 }, { "color", 10 }, { "simetria", 15 } }),
                pr (Drive, "Parallel Grit", "Mitjà", "Distorsió barrejada amb l'original: caràcter sense perdre definició.", { { "knob", 70 }, { "model", 3 }, { "mix", 35 } }),
                pr (Drive, "Bass Warmth", "Subtil", "Calidesa i harmònics al baix, sense brutícia als aguts.", { { "knob", 38 }, { "model", 1 }, { "color", -45 }, { "simetria", 55 } }),
            };
            v[Loud] = {
                pr (Loud, "Gentle", "Subtil", "Una mica més de volum, gairebé sense tocar la dinàmica.", { { "knob", 30 }, { "estil", 0 }, { "sostre", -1 } }),
                pr (Loud, "Punchy", "Mitjà", "Més volum respectant l'atac.", { { "knob", 50 }, { "estil", 1 }, { "sostre", -1 } }),
                pr (Loud, "Dense", "Mitjà", "Dens i compacte.", { { "knob", 65 }, { "estil", 2 }, { "sostre", -1 } }),
                pr (Loud, "Aggressive", "Intens", "Fort i agressiu.", { { "knob", 80 }, { "estil", 3 }, { "sostre", -1 } }),
                pr (Loud, "Maximum", "Intens", "El màxim volum (la dinàmica es sacrifica).", { { "knob", 100 }, { "estil", 3 }, { "sostre", -0.5f } }),
                pr (Loud, "Streaming Safe", "Subtil", "Moderat, amb el sostre a -1 dB true peak (el que demanen les plataformes).", { { "knob", 42 }, { "estil", 0 }, { "sostre", -1 } }),
            };
            return v;
        }
    }

    const char* idPlugin (int t) { return t >= 0 && t < numTipus ? noms[t].id : ""; }
    const char* nomPlugin (int t) { return t >= 0 && t < numTipus ? noms[t].nom : ""; }
    const char* nomCurt (int t) { return t >= 0 && t < numTipus ? noms[t].curt : ""; }
    const char* subtitol (int t) { return t >= 0 && t < numTipus ? noms[t].sub : ""; }
    const char* descripcio (int t) { return t >= 0 && t < numTipus ? noms[t].desc : ""; }
    const char* etiquetaPom (int t) { return t >= 0 && t < numTipus ? noms[t].pom : ""; }
    int tipusPerId (const std::string& id)
    {
        if (id.rfind ("intern:ok-", 0) != 0) return -1;
        for (int t = 0; t < numTipus; ++t) if (id == noms[t].id) return t;
        return -1;
    }
    const std::vector<InfoParam>& params (int t)
    {
        static const auto v = creaParams();
        return v[(size_t) std::clamp (t, 0, numTipus - 1)];
    }
    bool teMix (int t) { return t != Filter && t != Loud; }
    bool teSortida (int t) { return t != Loud; }
    const std::vector<Preset>& presetsFabrica (int t)
    {
        static const auto v = creaPresets();
        return v[(size_t) std::clamp (t, 0, numTipus - 1)];
    }

    // ---- biblioteca de l'usuari (com la del BUMP) ----
    bool BibliotecaPresets::carrega (const std::filesystem::path& fitxer)
    {
        usuari.clear();
        favorits.clear();
        std::error_code ec;
        if (! std::filesystem::exists (fitxer, ec)) return false;
        try
        {
            std::ifstream f (fitxer, std::ios::binary);
            const auto j = nlohmann::json::parse (f);
            const std::string prefix = std::string ("mibase-oneknob=") + nomCurt (tipus) + ";";
            for (const auto& x : j.value ("presets", nlohmann::json::array()))
            {
                Preset p { x.value ("nom", std::string()), x.value ("carpeta", std::string()), x.value ("descripcio", std::string()),
                           x.value ("estat", std::string()) };
                if (! p.nom.empty() && p.estat.rfind (prefix, 0) == 0 && busca (p.nom) == nullptr) usuari.push_back (std::move (p));
            }
            for (const auto& x : j.value ("favorits", nlohmann::json::array()))
                if (x.is_string()) favorits.push_back (x.get<std::string>());
            return true;
        }
        catch (...) { return false; }
    }
    bool BibliotecaPresets::desa (const std::filesystem::path& fitxer) const
    {
        nlohmann::json j;
        j["versio"] = 1;
        j["presets"] = nlohmann::json::array();
        for (const auto& p : usuari)
            j["presets"].push_back ({ { "nom", p.nom }, { "carpeta", p.categoria }, { "descripcio", p.descripcio }, { "estat", p.estat } });
        j["favorits"] = favorits;
        std::error_code ec;
        std::filesystem::create_directories (fitxer.parent_path(), ec);
        auto tmp = fitxer;
        tmp += ".tmp";
        {
            std::ofstream f (tmp, std::ios::binary | std::ios::trunc);
            if (! f) return false;
            f << j.dump (1);
            if (! f) return false;
        }
        std::filesystem::rename (tmp, fitxer, ec);
        if (ec) { std::filesystem::remove (fitxer, ec); std::filesystem::rename (tmp, fitxer, ec); }
        return ! ec;
    }
    void BibliotecaPresets::desaPreset (const Preset& p)
    {
        for (auto& x : usuari) if (x.nom == p.nom) { x = p; return; }
        usuari.push_back (p);
    }
    bool BibliotecaPresets::esborra (const std::string& nom)
    {
        const auto it = std::find_if (usuari.begin(), usuari.end(), [&] (const Preset& p) { return p.nom == nom; });
        if (it == usuari.end()) return false;
        usuari.erase (it);
        favorits.erase (std::remove (favorits.begin(), favorits.end(), clauUsuari (nom)), favorits.end());
        return true;
    }
    bool BibliotecaPresets::reanomena (const std::string& nom, const std::string& nou)
    {
        if (nou.empty() || nou == nom || busca (nou) != nullptr) return false;
        for (auto& p : usuari)
            if (p.nom == nom)
            {
                p.nom = nou;
                for (auto& f : favorits) if (f == clauUsuari (nom)) f = clauUsuari (nou);
                return true;
            }
        return false;
    }
    bool BibliotecaPresets::mou (const std::string& nom, const std::string& carpeta)
    {
        for (auto& p : usuari) if (p.nom == nom) { p.categoria = carpeta; return true; }
        return false;
    }
    const Preset* BibliotecaPresets::busca (const std::string& nom) const
    {
        for (const auto& p : usuari) if (p.nom == nom) return &p;
        return nullptr;
    }
    std::vector<std::string> BibliotecaPresets::carpetes() const
    {
        std::vector<std::string> v;
        for (const auto& p : usuari) if (std::find (v.begin(), v.end(), p.categoria) == v.end()) v.push_back (p.categoria);
        std::sort (v.begin(), v.end());
        return v;
    }
    bool BibliotecaPresets::esFavorit (const std::string& clau) const { return std::find (favorits.begin(), favorits.end(), clau) != favorits.end(); }
    void BibliotecaPresets::commutaFavorit (const std::string& clau)
    {
        const auto it = std::find (favorits.begin(), favorits.end(), clau);
        if (it != favorits.end()) favorits.erase (it); else favorits.push_back (clau);
    }
    std::string BibliotecaPresets::nomLliure (const std::string& base) const
    {
        if (busca (base) == nullptr) return base;
        for (int i = 2;; ++i) { auto n = base + " " + std::to_string (i); if (busca (n) == nullptr) return n; }
    }
}
