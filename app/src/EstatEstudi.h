#pragma once
#include <optional>

#include "Dibuix.h"

#include <juce_audio_formats/juce_audio_formats.h>
#include <map>
#include <memory>
#include <array>
#include <mibase/Guitarra.h>
#include <mibase/SegueixAcords.h>
#include <mibase/Edicio.h>
#include <mibase/MotorEstudi.h>

/** L'ona d'una presa: mínims i màxims per blocs de 256 mostres (per dibuixar-la de lluny)
    i el fitxer obert per llegir les mostres de debò quan s'hi fa molt de zoom. Tot en mono (mitjana dels canals). */
struct OnaPresa
{
    static constexpr int bloc = 256;
    double sr = 48000.0;
    juce::int64 longitud = 0;
    int canals = 1;
    std::vector<float> mins, maxs;
    std::unique_ptr<juce::AudioFormatReader> lector;

    /** Mostres [ini, ini + n) en mono. Retorna nullptr si no es poden llegir. */
    const float* mostres (juce::int64 ini, int n)
    {
        if (lector == nullptr || n <= 0) return nullptr;
        if (ini >= memIni && ini + n <= memIni + memLen)
            return memoria.data() + (ini - memIni);

        const juce::int64 marge = juce::jmax (4096, n / 2);
        memIni = juce::jmax ((juce::int64) 0, ini - marge);
        memLen = (int) juce::jmin (longitud - memIni, (juce::int64) n + 2 * marge);
        if (memLen <= 0) return nullptr;

        juce::AudioBuffer<float> b ((int) juce::jmax (1u, lector->numChannels), memLen);
        lector->read (&b, 0, memLen, memIni, true, true);
        memoria.assign ((size_t) memLen, 0.0f);
        const float factor = 1.0f / (float) b.getNumChannels();
        for (int ch = 0; ch < b.getNumChannels(); ++ch)
        {
            const float* d = b.getReadPointer (ch);
            for (int i = 0; i < memLen; ++i) memoria[(size_t) i] += d[i] * factor;
        }
        if (ini + n > memIni + memLen) return nullptr;
        return memoria.data() + (ini - memIni);
    }

private:
    std::vector<float> memoria;
    juce::int64 memIni = -1;
    int memLen = 0;
};

/** Eines de la caixa d'eines de l'estudi. */
enum class Eina { Fletxa = 0, Llapis, Goma, Tisores, Cola, Silenci, Elastic };   // 0.86: Elastic Audio (7)

/** Tot el que comparteixen les seccions de l'estudi: el projecte, el que hi ha triat i com es mira
    (zoom, desplaçament, alçada de les pistes, capçal). Quan alguna cosa canvia, avisa totes les seccions. */
class EstatEstudi : public juce::ChangeBroadcaster
{
public:
    mibase::Projecte projecte;
    juce::File fitxer, carpeta;
    mibase::edicio::Desfes desfes;

    // Vista.
    double pxPerSegon = 48.0;
    double iniciVista = 0.0;     // segons a la vora esquerra
    int desplY = 0;              // píxels
    int altPista = 76;
    mutable std::vector<int> files;   // cau de edicio::filesVisibles
    double capcal = 0.0;         // segons

    // Triat.
    int pistaTriada = -1;                              // la pista de la columna esquerra
    /** 1.24: Mix Assistant obert i amb resultats: la pista té coses (0 important, 1 a revisar, 2 detall). Buit: no es pinta res. */
    std::map<std::string, int> puntsMix;
    std::vector<mibase::edicio::RefClip> triats;       // clips triats (poden ser de pistes diferents)

    /** Tros triat amb el requadre en mode «només el que queda dins». */
    struct Rang
    {
        bool actiu = false;
        double t0 = 0.0, t1 = 0.0;
        int pistaDe = 0, pistaFins = 0;
    } rang;

    // Botons de la barra d'eines.
    bool modeRang = false;     // requadre: false = clips sencers; true = només el que queda dins
    bool insereix = false;     // enganxar: false = trepitja; true = aparta el que hi ha (tecla Insert)

    /** Els editors MIDI oberts (Piano Rolls apilats a la zona de baix, fins a 3). Cada un mostra un clip; un editor
        bloquejat es queda amb el seu clip, i el que no ho està obre el clip MIDI on es fa doble clic. */
    struct EditorMidi
    {
        mibase::edicio::RefClip clip;
        std::string idPista;        // per seguir la pista si canvia de lloc (s'esborra o es mou una altra)
        bool bloquejat = false;
        bool pads = false;          // eina Chord Pad
        bool piano = false;         // 0.47: l'eina de patrons és la de piano (amb «patro»)
        bool baix = false;          // 1.121: l'eina de patrons és la de baix (amb «patro»)
        bool patro = false;         // 0.40: eina de patrons de guitarra (els pads i, al costat, els rasgueigs)
        bool drum = false;          // 0.39: eina Drumpad (en obrir un clip: sí, si la pista sona amb un kit de bateria)
        std::vector<std::string> fantasmes;   // 0.10: pistes (id) de les quals es veuen les notes fantasma (per defecte, cap)
    };
    static constexpr int maxEditors = 3;
    std::vector<EditorMidi> editors;
    int editorActiu = 0;            // el que fan servir el panell d'harmonia i les dreceres
    int filaBateria = 0;            // 0.20: la fila del Drumpad triada (el panell de la bateria l'edita)
    bool pianoRoll = false;         // la zona dels editors es veu

    /** 0.22: Vocal Editor obert a baix, sobre la presa d'un clip d'àudio (les edicions són de la presa). */
    struct EditorVeu
    {
        bool obert = false;
        int pista = -1, clip = -1;
        std::string presa;
        std::vector<int> triades;   // notes triades (índexs)
        int eina = 0;               // EditorVeu::Eina
        bool ona = true;            // l'ona de fons
    };
    EditorVeu veu;

    /** 0.26: editor del samplejador obert a baix (al mateix lloc que el Piano Roll), sobre una pista «sampler». */
    struct EditorSampler
    {
        bool obert = false;
        std::string pista;          // id
        double iniciVista = 0.0;    // segons del sample a la vora esquerra
        double pxPerSeg = 0.0;      // 0: encaixa-ho tot
        bool consola = true;        // els paràmetres a la vista (si no, tota l'alçada per a l'ona)
        int altConsola = 0;         // alçada dels paràmetres (0: la que calgui); es desa als ajustos
        double capcal = 0.0;        // 0.27: capçal de l'editor (segons del fitxer): d'aquí escolta l'original
    };
    EditorSampler sampler;

    /** 0.56: editor d'automatització obert a baix (al mateix lloc que el Piano Roll), sobre una pista. Zoom propi. */
    struct EditorAuto
    {
        bool obert = false;
        std::string pista;          // id
        std::string linia;          // id de la línia triada
        std::vector<int> punts;     // punts triats de la línia triada
        double iniciVista = -1.0;   // segons a la vora esquerra (-1: el mateix que la taula de treball en obrir-lo)
        double pxPerSeg = 0.0;
        int eina = 0;               // 0 fletxa, 1 llapis
        int forma = 0;              // forma dels trams nous: 0 lineal, 1 suau, 2 esglaó
        bool graella = true;
    };
    EditorAuto automat;

    /** 0.24: «Solo» dels editors (tecla * del teclat numèric): només sona la pista de l'editor; en apagar-lo,
        cada pista torna al solo que tenia. */
    struct SoloEditor
    {
        bool actiu = false;
        std::string pista;                                    // la que fa solo ara
        std::vector<std::pair<std::string, bool>> abans;      // (id de pista, solo) d'abans d'encendre'l
    };
    SoloEditor soloEditor;

    /** 0.24: posa el bucle entre dos temps (segons), enganxat a la graella del projecte, i l'encén (des de la regla
        dels editors). */
    void bucleEntre (double ta, double tb)
    {
        namespace ed = mibase::edicio;
        double a = std::max (0.0, std::min (ta, tb)), b = std::max (0.0, std::max (ta, tb));
        if (projecte.snap != mibase::Snap::Lliure)
        {
            a = ed::enganxa (projecte, a, projecte.snap);
            b = std::max (a + 1e-3, ed::enganxa (projecte, b, projecte.snap));
        }
        projecte.bucle.marcat = projecte.bucle.actiu = true;   // 0.28: amb el mapa de tempo
        projecte.bucle.de = ed::compasDeSegons (projecte, a);
        projecte.bucle.a = ed::compasDeSegons (projecte, b);
    }
    /** La presa que edita el Vocal Editor (nullptr si no n'hi ha). */
    mibase::Presa* presaVeu()
    {
        if (! veu.obert) return nullptr;
        for (auto& s : projecte.preses) if (s.id == veu.presa) return &s;
        return nullptr;
    }

    /** Vista horitzontal comuna a tots els editors (així tenen les mateixes referències de temps). */
    struct VistaEditors
    {
        double iniciVista = 0.0;    // ticks absoluts
        double pxPerTick = 0.06;
        bool feta = false;          // ja s'ha encaixat un cop
    } vistaEditors;

    /** Acord preparat per posar al Piano Roll amb un clic (del panell d'harmonia). */
    struct Segell
    {
        std::vector<int> notes;
        long long durada = 0;       // ticks
        bool enllaca = false;       // amb moviment mínim des de l'acord d'abans
        juce::String nom;
        bool perArrossegar = false; // es posa arrossegant (s'esborra quan s'amolla, caigui on caigui)
        std::string acordBloc;                // 0.41: si no és buit, a l'eina de patrons es posa aquest acord al clip (a mà)
        std::string acord;                    // 0.92: el nom de l'acord (per deixar-lo en un pad del Chord Pad o en un bloc de patró)
        std::vector<mibase::Nota> rasgueig;   // 0.29: si n'hi ha, es posen aquestes notes (ticks des de l'inici) en lloc de l'acord en bloc
        bool actiu() const noexcept { return ! notes.empty(); }
    } segell;

    void editorMostra (int i, mibase::edicio::RefClip r)
    {
        if (i < 0 || i >= (int) editors.size()) return;
        editors[(size_t) i].clip = r;
        editors[(size_t) i].idPista = pista (r.pista) != nullptr ? projecte.pistes[(size_t) r.pista].id : std::string();
        editors[(size_t) i].drum = pista (r.pista) != nullptr && mibase::esKit (projecte.pistes[(size_t) r.pista]);   // 0.39: l'eina per defecte
        if (auto* t = pista (r.pista); t != nullptr && r.clip >= 0 && r.clip < (int) t->clips.size() && ! t->clips[(size_t) r.clip].blocs.empty())
        {
            // 0.40: un clip fet amb patrons de guitarra s'obre amb la seva eina
            editors[(size_t) i].drum = false;
            editors[(size_t) i].pads = editors[(size_t) i].patro = true;
            editors[(size_t) i].piano = t->clips[(size_t) r.clip].blocs.front().tipus == "piano";   // 0.47
            editors[(size_t) i].baix = t->clips[(size_t) r.clip].blocs.front().tipus == "baix";     // 1.121
        }
        else if (auto* t2 = pista (r.pista); t2 != nullptr && r.clip >= 0 && r.clip < (int) t2->clips.size()
                 && t2->clips[(size_t) r.clip].notes.empty() && mibase::esPistaDeBaix (*t2))
        {
            // 1.121: un clip buit d'una pista de baix s'obre amb els patrons de baix
            editors[(size_t) i].drum = editors[(size_t) i].piano = false;
            editors[(size_t) i].pads = editors[(size_t) i].patro = editors[(size_t) i].baix = true;
        }
    }

    /** El clip d'un editor, si encara existeix i és MIDI. */
    mibase::Clip* clipEditor (int i)
    {
        if (i < 0 || i >= (int) editors.size()) return nullptr;
        auto& ed = editors[(size_t) i];
        if (auto* t = pista (ed.clip.pista); t == nullptr || t->id != ed.idPista)
        {
            ed.clip.pista = -1;
            for (int k = 0; k < numPistes(); ++k)
                if (projecte.pistes[(size_t) k].id == ed.idPista) ed.clip.pista = k;
        }
        auto* c = clip (ed.clip);
        return (c != nullptr && c->midi) ? c : nullptr;
    }

    /** Quin editor mostra aquest clip (-1: cap). */
    int editorDe (mibase::edicio::RefClip r)
    {
        for (int i = 0; i < (int) editors.size(); ++i)
            if (clipEditor (i) != nullptr && editors[(size_t) i].clip == r) return i;
        return -1;
    }

    /** El que s'ha copiat (Ctrl+C). */
    mibase::edicio::Retall portaretalls;
    std::optional<mibase::Insert> efecteCopiat;   // 1.29: «Copia l'efecte» (amb els ajustos) per enganxar-lo a una altra pista
    /** 1.16: on anirà el Ctrl+V (com a Pro Tools): l'inici i la pista de dalt del darrer requadre fet després de copiar.
        Si no n'hi ha, s'enganxa al capçal com abans. */
    struct DestiEnganxa { bool actiu = false; double t = 0.0; int pista = 0; } destiEnganxa;

    /** Text d'informació de dalt (el valor del que s'arrossega). */
    juce::String info;

    /** Ones de les preses. */
    std::map<std::string, std::shared_ptr<OnaPresa>> ones;

    /** Eina triada a la caixa d'eines. */
    Eina eina = Eina::Fletxa;

    /** Taula de treball (pistes) o taula de mescles. */
    bool vistaMescles = false;
    /** 1.16: la taula de mescles és en una finestra a part (F9), que es pot deixar oberta a una altra pantalla. */
    bool mesclesFinestra = false;
    /** 0.15: taula d'estructura (en lloc de la taula de treball). */
    bool vistaEstructura = false;
    bool foraTreball() const noexcept { return vistaMescles || vistaEstructura; }
    /** 0.16: el Piano Roll té el «focus» (la columna esquerra hi mostra el seu panell); clicant una altra pista, no. */
    bool focusEditor = true;

    // ---- Transport (la pantalla ho copia del motor unes 30 vegades per segon) ----
    int transport = 0;               // 0 aturat, 1 sonant, 2 comptant, 3 gravant
    double cursorGravacio = 0.0;     // on s'ha premut gravar
    /** 0.72: el darrer clip buit fet amb Ctrl + arrossegar (on anirà la propera gravació si la seva pista està armada). */
    struct ClipPreparat { std::string pista; double ini = 0.0, fi = 0.0; } clipPreparat;
    /** El capçal s'ha mogut a mà (per fer saltar el que sona). */
    std::function<void (double)> onCapcalMogut;

    /** Mou el capçal. Mentre sona, només ho fa la regla («sempre»): clicar els clips no fa saltar la música. */
    void mouCapcal (double t, bool sempre = false)
    {
        if (transport != 0 && ! sempre) return;
        capcal = juce::jmax (0.0, t);
        if (onCapcalMogut) onCapcalMogut (capcal);
    }

    // ---- Vúmetres (0..1, amb la caiguda suau ja feta) ----
    std::array<float, mibase::maxSlots * 2> nivells {};
    std::array<float, 32> nivellsEntrada {};
    std::array<float, 2> nivellsSortida {};
    juce::StringArray nomsEntrades;   // de la targeta (buit: entrada apagada)
    juce::StringArray nomsSortides;   // 1.17: totes les sortides de la targeta (buit: apagada a les Preferències)

    // ---- 1.5.2: el volum i el panorama que hi posa ara l'automatització (0..1; -1 = cap), per slot ----
    std::array<float, mibase::maxSlots> volumAuto = senseAuto(), panAuto = senseAuto();
    static std::array<float, mibase::maxSlots> senseAuto() { std::array<float, mibase::maxSlots> a; a.fill (-1.0f); return a; }
    /** El volum (dB) que s'ha de veure al fader: el de l'automatització si n'hi ha i sona, si no el del fader. */
    double faderMostrat (const mibase::Pista& t) const
    {
        const float v = volumAuto[(size_t) (mibase::slotDePista (t) % mibase::maxSlots)];
        if (v < 0.0f || ! teLinia (t, mibase::automatitzacio::volum)) return t.faderDb;
        return juce::jlimit (-60.0, 6.0, mibase::automatitzacio::dbDeVolum (v));
    }
    double panMostrat (const mibase::Pista& t) const
    {
        const float v = panAuto[(size_t) (mibase::slotDePista (t) % mibase::maxSlots)];
        if (v < 0.0f || ! teLinia (t, mibase::automatitzacio::pan)) return t.pan;
        return mibase::automatitzacio::panDe (v);
    }
    /** 1.22: l'automatització de volum (o de panorama) d'aquesta pista està llegint ara mateix (sonant). */
    bool volumLlegit (const mibase::Pista& t) const
    {
        return volumAuto[(size_t) (mibase::slotDePista (t) % mibase::maxSlots)] >= 0.0f && teLinia (t, mibase::automatitzacio::volum);
    }
    bool panLlegit (const mibase::Pista& t) const
    {
        return panAuto[(size_t) (mibase::slotDePista (t) % mibase::maxSlots)] >= 0.0f && teLinia (t, mibase::automatitzacio::pan);
    }
    static bool teLinia (const mibase::Pista& t, const char* objectiu)
    {
        for (const auto& a : t.autos) if (a.objectiu == objectiu && ! a.punts.empty()) return true;
        return false;
    }

    /** Nivell d'una pista: el que sona i, si té el botó de gravar encès, el que entra per la targeta. */
    float nivell (int pista, int canal) const
    {
        if (pista < 0 || pista >= numPistes()) return 0.0f;
        const auto& t = projecte.pistes[(size_t) pista];
        float v = nivells[(size_t) (mibase::slotDePista (t) * 2 + (canal & 1))];
        if (t.grava)
        {
            const int e = juce::jlimit (0, 31, t.entrada + (t.canals == 2 ? (canal & 1) : 0));
            v = juce::jmax (v, nivellsEntrada[(size_t) e]);
        }
        return v;
    }

    /** 0.34: menú d'entrada per gravar, com a Pro Tools: les entrades soles (mono) i els parells (estèreo) junts.
        Ids: base + e (mono, entrada e) i base + 100 + e (estèreo, e i e+1). */
    static juce::PopupMenu menuEntrades (const juce::StringArray& noms, const mibase::Pista& t, int base)
    {
        juce::PopupMenu m;
        if (noms.isEmpty())
        {
            m.addItem (base - 1, "La targeta no té entrades (o està aturada)"_ca, false);
            m.addSeparator();
            m.addItem (base + 300, "Escolta't per Mibase amb gravar encès"_ca, true, t.escolta);   // 0.71
            return m;
        }
        auto nom = [&] (int e) { return noms[e].isNotEmpty() ? noms[e] : "apagada a les Preferències"_ca; };
        m.addSectionHeader ("Mono"_ca);
        for (int e = 0; e < noms.size(); ++e)
            m.addItem (base + e, juce::String (e + 1) + "   " + nom (e), noms[e].isNotEmpty(), t.canals == 1 && t.entrada == e);
        if (noms.size() >= 2)
        {
            m.addSectionHeader ("Estèreo"_ca);
            for (int e = 0; e + 1 < noms.size(); ++e)
                m.addItem (base + 100 + e, juce::String (e + 1) + "+" + juce::String (e + 2) + "   " + nom (e) + " / " + nom (e + 1),
                           noms[e].isNotEmpty() && noms[e + 1].isNotEmpty(), t.canals == 2 && t.entrada == e);
        }
        // 0.71: amb el botó de gravar encès, el que entra se sent per Mibase (amb els efectes de la pista). Apaga-ho si
        // t'escoltes pel monitor directe de la targeta (si no, et sentiries dues vegades).
        m.addSeparator();
        m.addItem (base + 300, "Escolta't per Mibase amb gravar encès"_ca, true, t.escolta);
        return m;
    }
    /** 0.36: la part OUT del botó E/S (i de la sortida de la taula de mescles): MASTER L+R destacat, FX ▸ i Grups ▸.
        Ids: 1 = màster, 100 + índex de la pista del bus. */
    // ---- 0.40: sortida i enviaments als panells (també a les pistes d'instrument) ----
    static juce::String textSortida (const mibase::Projecte& p, const mibase::Pista& t)
    {
        const int d = mibase::edicio::pistaPerId (p, t.sortida);
        if (d < 0 && t.sortidaTargeta >= 0) return "Sortida: "_ca + textTargeta (t);   // 1.17
        return "Sortida: "_ca + (d >= 0 ? juce::String::fromUTF8 (p.pistes[(size_t) d].nom.c_str()) : "Màster (L+R)"_ca);
    }
    /** 1.17: «Targeta 3-4» o «Targeta 5» (sortida directa); buit si no en té. */
    static juce::String textTargeta (const mibase::Pista& t)
    {
        if (t.sortidaTargeta < 0) return {};
        return "Targeta "_ca + juce::String (t.sortidaTargeta + 1) + (t.canalsTargeta == 2 ? "-" + juce::String (t.sortidaTargeta + 2) : juce::String());
    }
    /** 1.17: on va el so, en curt (per a les caixetes): el bus, la sortida de la targeta o «Sortida» (el màster). */
    static juce::String textDesti (const mibase::Projecte& p, const mibase::Pista& t)
    {
        const int d = mibase::edicio::pistaPerId (p, t.sortida);
        if (d >= 0) return juce::String::fromUTF8 (p.pistes[(size_t) d].nom.c_str());
        if (t.sortidaTargeta >= 0) return textTargeta (t);
        return "Sortida"_ca;
    }
    /** 1.17: aplica una tria del menú OUT (afegeixMenuSortida). Torna el text per a l'historial (buit si no n'era). */
    static juce::String aplicaSortida (mibase::Projecte& p, int pista, int r)
    {
        if (pista < 0 || pista >= (int) p.pistes.size()) return {};
        if (r >= 20000 && r < 20200)
        {
            const bool parell = r >= 20100;
            mibase::edicio::posaSortidaTargeta (p, pista, r - (parell ? 20100 : 20000), parell ? 2 : 1);
            return "sortida directa a la "_ca + textTargeta (p.pistes[(size_t) pista]);
        }
        if (r == 1) { mibase::edicio::posaSortida (p, pista, {}); return "sortida al màster"_ca; }
        if (r >= 100 && r - 100 < (int) p.pistes.size())
        {
            const auto desti = p.pistes[(size_t) (r - 100)];
            if (! mibase::edicio::posaSortida (p, pista, desti.id)) return {};
            return "sortida a «"_ca + juce::String::fromUTF8 (desti.nom.c_str()) + "»"_ca;
        }
        return {};
    }
    static juce::String textNivell (double db) { return db <= -59.9 ? juce::String ("-oo") : (db > 0.0 ? "+" : "") + juce::String (db, 1) + " dB"; }
    static juce::String textEnviaments (const mibase::Projecte& p, const mibase::Pista& t)
    {
        if (t.enviaments.empty()) return "Enviaments: cap"_ca;
        if (t.enviaments.size() > 1) return "Enviaments: "_ca + juce::String ((int) t.enviaments.size());
        const int d = mibase::edicio::pistaPerId (p, t.enviaments[0].desti);
        return "Enviament: "_ca + (d >= 0 ? juce::String::fromUTF8 (p.pistes[(size_t) d].nom.c_str()) : juce::String ("?")) + "  " + textNivell (t.enviaments[0].nivellDb);
    }
    /** El menú dels enviaments d'una pista: cada un amb el seu submenú, i afegir-ne a un retorn. */
    static juce::PopupMenu menuEnviaments (const mibase::Projecte& p, const mibase::Pista& t)
    {
        juce::PopupMenu m;
        m.addSectionHeader ("ENVIAMENTS");
        static constexpr double nivells[] = { 3.0, 0.0, -3.0, -6.0, -9.0, -12.0, -18.0 };
        for (int k = 0; k < (int) t.enviaments.size() && k < 20; ++k)
        {
            const auto& e = t.enviaments[(size_t) k];
            const int d = mibase::edicio::pistaPerId (p, e.desti), base = 3000 + k * 20;
            juce::PopupMenu sub;
            sub.addItem (base, "Encès"_ca, true, e.actiu && ! e.mut);
            sub.addSeparator();
            for (int n = 0; n < 7; ++n) sub.addItem (base + 1 + n, textNivell (nivells[n]), true, std::abs (e.nivellDb - nivells[n]) < 0.05);
            sub.addSeparator();
            sub.addItem (base + 10, "Pre-fader", true, e.mode == 0);
            sub.addItem (base + 11, "Post-fader", true, e.mode == 1);
            sub.addItem (base + 12, "Post-pan", true, e.mode == 2);
            sub.addSeparator();
            sub.addItem (base + 19, "Treu l'enviament");
            m.addSubMenu ((d >= 0 ? juce::String::fromUTF8 (p.pistes[(size_t) d].nom.c_str()) : juce::String ("?")) + "    " + textNivell (e.nivellDb), sub,
                          true, juce::Image(), e.actiu && ! e.mut);
        }
        juce::PopupMenu nous;
        for (int i = 0; i < (int) p.pistes.size(); ++i)
            if (p.pistes[(size_t) i].tipus == "fx" && mibase::edicio::potConnectar (p, t.id, p.pistes[(size_t) i].id))
                nous.addItem (2000 + i, juce::String::fromUTF8 (p.pistes[(size_t) i].nom.c_str()));
        if (nous.getNumItems() == 0) nous.addItem (-1, "No hi ha cap retorn: crea'l a la taula de mescles (+ Retorn)"_ca, false);
        if (! t.enviaments.empty()) m.addSeparator();
        m.addSubMenu ("Afegeix un enviament a"_ca, nous);
        return m;
    }
    /** Aplica una tria de menuEnviaments. Torna el text per a l'historial (buit si «r» no n'era). */
    static juce::String aplicaEnviament (mibase::Projecte& p, int pista, int r)
    {
        if (pista < 0 || pista >= (int) p.pistes.size()) return {};
        auto& t = p.pistes[(size_t) pista];
        const auto nom = juce::String::fromUTF8 (t.nom.c_str());
        if (r >= 2000 && r < 3000 && r - 2000 < (int) p.pistes.size())
        {
            const auto desti = p.pistes[(size_t) (r - 2000)];
            return mibase::edicio::afegeixEnviament (p, pista, desti.id) >= 0 ? "«"_ca + nom + "» envia a «"_ca + juce::String::fromUTF8 (desti.nom.c_str()) + "»"_ca : juce::String();
        }
        if (r < 3000 || r >= 3400) return {};
        const int k = (r - 3000) / 20, que = (r - 3000) % 20;
        if (k >= (int) t.enviaments.size()) return {};
        auto& e = t.enviaments[(size_t) k];
        static constexpr double nivells[] = { 3.0, 0.0, -3.0, -6.0, -9.0, -12.0, -18.0 };
        if (que == 0) { const bool ara = e.actiu && ! e.mut; e.actiu = ! ara; e.mut = false; }
        else if (que >= 1 && que <= 7) e.nivellDb = nivells[que - 1];
        else if (que >= 10 && que <= 12) e.mode = que - 10;
        else if (que == 19) mibase::edicio::treuEnviament (p, pista, k);
        else return {};
        return "«"_ca + nom + "»: enviament canviat"_ca;
    }
    void menuSortidaPista (juce::Component& boto, int pista)
    {
        if (this->pista (pista) == nullptr) return;
        juce::PopupMenu m;
        afegeixMenuSortida (m, projecte, projecte.pistes[(size_t) pista], nomsSortides);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&boto), [this, pista] (int r)
        {
            if (r <= 0 || this->pista (pista) == nullptr) return;
            auto copia = projecte;
            const auto text = aplicaSortida (copia, pista, r);   // 1.17: també la targeta
            if (text.isEmpty()) return;
            desfes.abans (projecte);
            projecte = std::move (copia);
            canviat ("Pista «"_ca + juce::String::fromUTF8 (projecte.pistes[(size_t) pista].nom.c_str()) + "»: "_ca + text);
        });
    }
    void menuEnviamentsPista (juce::Component& boto, int pista)
    {
        if (this->pista (pista) == nullptr) return;
        menuEnviaments (projecte, projecte.pistes[(size_t) pista]).showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&boto), [this, pista] (int r)
        {
            if (r <= 0 || this->pista (pista) == nullptr) return;
            auto copia = projecte;
            const auto text = aplicaEnviament (copia, pista, r);
            if (text.isEmpty()) return;
            desfes.abans (projecte);
            projecte = std::move (copia);
            canviat (text);
        });
    }

    static void afegeixMenuSortida (juce::PopupMenu& m, const mibase::Projecte& p, const mibase::Pista& t,
                                    const juce::StringArray& noms = {})
    {
        m.addSectionHeader ("OUT");
        juce::PopupMenu::Item master ("MASTER L+R");
        master.itemID = 1;
        master.isTicked = t.sortida.empty() && t.sortidaTargeta < 0;
        master.colour = tema::accent;
        m.addItem (master);
        for (const char* tipus : { "fx", "bus" })
        {
            juce::PopupMenu sub;
            bool hiEs = false;
            for (int i = 0; i < (int) p.pistes.size(); ++i)
            {
                const auto& b = p.pistes[(size_t) i];
                if (b.tipus != tipus || b.id == t.id || ! mibase::edicio::potConnectar (p, t.id, b.id)) continue;
                sub.addItem (100 + i, juce::String::fromUTF8 (b.nom.c_str()), true, t.sortida == b.id);
                hiEs = hiEs || t.sortida == b.id;
            }
            const juce::String nom = juce::String (*tipus == 'f' ? "FX" : "Grups");
            if (sub.getNumItems() == 0) sub.addItem (-1, *tipus == 'f' ? "No n'hi ha cap"_ca : "No n'hi ha cap"_ca, false);
            m.addSubMenu (nom, sub, true, juce::Image(), hiEs);
        }
        // 1.17: directa a les sortides de la targeta (sense passar pel màster). Ids: 20100 + c (parell), 20000 + c (mono).
        juce::PopupMenu targ;
        const int n = juce::jmin (noms.size(), 64);
        auto nom = [&] (int c) { return noms[c].isNotEmpty() ? noms[c] : "apagada a les Preferències"_ca; };
        if (n == 0) targ.addItem (-1, "La targeta no té sortides (o està aturada)"_ca, false);
        else
        {
            targ.addSectionHeader ("Estèreo"_ca);
            for (int c = 0; c + 1 < n; c += 2)
                targ.addItem (20100 + c, juce::String (c + 1) + "+" + juce::String (c + 2) + "   " + nom (c) + " / " + nom (c + 1),
                              noms[c].isNotEmpty() && noms[c + 1].isNotEmpty(), t.sortidaTargeta == c && t.canalsTargeta == 2);
            targ.addSectionHeader ("Mono"_ca);
            for (int c = 0; c < n; ++c)
                targ.addItem (20000 + c, juce::String (c + 1) + "   " + nom (c), noms[c].isNotEmpty(), t.sortidaTargeta == c && t.canalsTargeta == 1);
            targ.addSeparator();
            targ.addItem (-1, "Directa: no passa pel màster ni surt a «Exporta la mescla»"_ca, false);
        }
        m.addSubMenu ("Targeta"_ca, targ, true, juce::Image(), t.sortidaTargeta >= 0);
    }

    /** Aplica el que s'ha triat a menuEntrades. Retorna false si «r» no n'és. */
    static bool aplicaEntrada (mibase::Pista& t, int r, int base)
    {
        if (r == base + 300) { t.escolta = ! t.escolta; return true; }   // 0.71
        if (r >= base + 100 && r < base + 200) { t.entrada = r - base - 100; t.canals = 2; return true; }
        if (r >= base && r < base + 100) { t.entrada = r - base; t.canals = 1; return true; }
        return false;
    }

    /** «E1» o «E1-2»: d'on grava la pista. */
    static juce::String textEntrada (const mibase::Pista& t)
    {
        return "E" + juce::String (t.entrada + 1) + (t.canals == 2 ? "-" + juce::String (t.entrada + 2) : juce::String());
    }

    /** «C», «E 40», «D 25». */
    static juce::String textPan (double pan)
    {
        const int v = juce::roundToInt (pan * 100.0);
        if (v == 0) return "C";
        return (v < 0 ? "E " : "D ") + juce::String (std::abs (v));
    }

    /** Demana desar (el fa la pantalla, una mica després) i, si n'hi ha, anota una línia al diari. */
    std::function<void (const juce::String& evolucio)> onCanviat;

    // ---- Ajudes ----
    float x (double t) const noexcept         { return (float) ((t - iniciVista) * pxPerSegon); }
    double t (float px) const noexcept        { return iniciVista + (double) px / pxPerSegon; }
    int numPistes() const noexcept            { return (int) projecte.pistes.size(); }
    // Files de la taula de treball (0.11): amb carpetes plegades o amagades, algunes pistes no es veuen (alçada 0)
    // i la primera d'una carpeta plegada és la fila de la carpeta.
    int modeFila (int i) const noexcept
    {
        if (i < 0 || i >= numPistes()) return 1;
        if (files.size() != projecte.pistes.size()) files = mibase::edicio::filesVisibles (projecte);
        return files[(size_t) i];
    }
    // 0.81: les subpistes de les preses (takes), sota la pista, quan estan desplegades
    int altLane() const noexcept              { return juce::jmax (30, altPista * 3 / 5); }
    int numLanes (int i) const noexcept
    {
        if (i < 0 || i >= numPistes() || modeFila (i) != 1) return 0;
        const auto& t = projecte.pistes[(size_t) i];
        return t.takesObertes ? (int) t.takes.size() : 0;
    }
    /** 1.59: l'alçada de la pista «i» (l'alçada base per la de la pista, que es canvia arrossegant-ne la vora de sota). */
    int altP (int i) const noexcept
    {
        if (i < 0 || i >= numPistes()) return altPista;
        return juce::roundToInt (altPista * juce::jlimit (1.0f, 6.0f, projecte.pistes[(size_t) i].alcada));
    }
    int altDe (int i) const noexcept          { return modeFila (i) == 0 ? 0 : altP (i) + numLanes (i) * altLane(); }
    /** 0.81: a quina subpista cau «y»: {pista, presa}, o {-1, -1} si no és cap subpista. */
    std::pair<int, int> laneA (int y) const noexcept
    {
        const int i = pistaA (y);
        if (i < 0 || i >= numPistes() || numLanes (i) == 0) return { -1, -1 };
        const int dins = y - yPista (i) - altP (i);
        if (dins < 0) return { -1, -1 };
        const int k = dins / altLane();
        return k < numLanes (i) ? std::pair<int, int> { i, k } : std::pair<int, int> { -1, -1 };
    }
    int yLane (int i, int k) const noexcept   { return yPista (i) + altP (i) + k * altLane(); }
    bool filaCarpeta (int i) const noexcept   { return modeFila (i) == 2; }
    // 0.17: la primera fila és la del màster (pistaTriada == master quan és la triada).
    static constexpr int master = -2;
    bool masterTriat() const noexcept         { return pistaTriada == master; }
    int yMaster() const noexcept              { return -desplY; }
    int yPista (int i) const noexcept
    {
        int y = altPista;
        for (int k = 0; k < juce::jmin (i, numPistes()); ++k) y += altDe (k);
        if (i > numPistes()) y += (i - numPistes()) * altPista;
        return y - desplY;
    }
    int pistaA (int y) const noexcept
    {
        const int yy = y + desplY - altPista;
        if (yy < 0) return (int) std::floor ((double) yy / altPista);
        int acc = 0;
        for (int i = 0; i < numPistes(); ++i)
        {
            const int h = altDe (i);
            if (h > 0 && yy < acc + h) return i;
            acc += h;
        }
        return numPistes() + (yy - acc) / altPista;
    }
    /** Alçada de totes les files visibles. */
    int altTotal() const noexcept             { return yPista (numPistes()) + desplY; }
    /** Torna a calcular quines pistes es veuen (després de canviar carpetes). */
    void recalculaFiles() { files = mibase::edicio::filesVisibles (projecte); }

    /** Pistes triades amb Ctrl o Maj (per ids; la pistaTriada n'és la principal). */
    std::vector<std::string> pistesTriades;
    bool pistaEsTriada (int i) const
    {
        if (i == pistaTriada) return true;
        if (i < 0 || i >= numPistes()) return false;
        return std::find (pistesTriades.begin(), pistesTriades.end(), projecte.pistes[(size_t) i].id) != pistesTriades.end();
    }
    /** Índexs de les pistes triades (la principal inclosa), en ordre. */
    std::vector<int> indexsTriades() const
    {
        std::vector<int> r;
        for (int i = 0; i < numPistes(); ++i) if (pistaEsTriada (i)) r.push_back (i);
        return r;
    }
    /** 0.12: s'està triant un clip de la taula de treball per veure'l en fantasma a l'editor d'aquest índex (-1: no). */
    int triantFantasma = -1;
    /** Mostra el panell de carpetes a l'esquerra dels noms de pista. */
    bool panellCarpetes = false;

    mibase::Pista* pista (int i) { return (i >= 0 && i < numPistes()) ? &projecte.pistes[(size_t) i] : nullptr; }
    const mibase::Pista* pista (int i) const { return (i >= 0 && i < numPistes()) ? &projecte.pistes[(size_t) i] : nullptr; }

    bool clipTriat (int p, int c) const
    {
        return std::find (triats.begin(), triats.end(), mibase::edicio::RefClip { p, c }) != triats.end();
    }

    mibase::Clip* clip (mibase::edicio::RefClip r)
    {
        auto* t = pista (r.pista);
        if (t == nullptr || r.clip < 0 || r.clip >= (int) t->clips.size()) return nullptr;
        return &t->clips[(size_t) r.clip];
    }

    mibase::Clip* clipUnicTriat() { return triats.size() == 1 ? clip (triats[0]) : nullptr; }

    /** Tria un sol clip (i la seva pista). */
    void triaClip (int p, int c) { triats = { { p, c } }; pistaTriada = p; rang.actiu = false; }
    void capTriat() { triats.clear(); rang.actiu = false; destiEnganxa.actiu = false; }

    /** Color d'un clip: el seu, si en té; si no, el de la pista. */
    juce::Colour colorClip (int p, const mibase::Clip& c) const
    {
        if (c.rgb != 0) return juce::Colour (c.rgb);
        return (p >= 0 && p < numPistes()) ? colorPista (projecte.pistes[(size_t) p]) : colorPista (0);
    }

    /** Paleta de colors de les pistes (8). */
    static juce::Colour colorPista (int i)
    {
        static const juce::uint32 colors[] = { 0xfff5c445, 0xff59d0d6, 0xffb18cff, 0xff7fd67a, 0xff6fa8ff, 0xffff8fc4, 0xffe8a87c, 0xffc9b8a6 };
        return juce::Colour (colors[(size_t) juce::jlimit (0, 7, i)]);
    }
    static juce::Colour colorPista (const mibase::Pista& t)
    {
        if (t.rgb != 0) return juce::Colour (t.rgb);
        if (t.tipus == "bus") return colorGrup;     // 0.33: els busos tenen el seu color
        if (t.tipus == "fx") return colorRetorn;
        return colorPista (t.color);
    }
    static inline const juce::Colour colorGrup { 0xff5fd3b4 }, colorRetorn { 0xffe07be0 };

    static juce::String nomColor (int i)
    {
        static const char* noms[] = { "Groc", "Turquesa", "Lila", "Verd", "Blau", "Rosa", "Préssec", "Sorra" };
        return juce::String::fromUTF8 (noms[juce::jlimit (0, 7, i)]);
    }

    /** Les seccions es tornen a dibuixar. */
    void avisa() { recalculaFiles(); sendSynchronousChangeMessage(); }

    /** Després d'un canvi fet (ja guardat el «com era» a desfes): avisa, desa i anota. */
    void canviat (const juce::String& evolucio = {})
    {
        mibase::edicio::resAbansDelZero (projecte);   // 0.35: el compàs de compte enrere no és per a clips
        mibase::guitarra::actualitza (projecte);      // 0.41: els blocs de patró llegeixen els acords que hi hagi ara
        mibase::segueix::actualitza (projecte);       // 1.118 (1.125: ara sí): les notes escrites de les pistes que els segueixen
        netejaSeleccio();
        avisa();
        if (onCanviat) onCanviat (evolucio);
    }

    /** Treu de la selecció el que ja no existeix. */
    void netejaSeleccio()
    {
        if (pistaTriada >= numPistes()) pistaTriada = numPistes() - 1;
        pistesTriades.erase (std::remove_if (pistesTriades.begin(), pistesTriades.end(), [this] (const std::string& id)
            { return std::none_of (projecte.pistes.begin(), projecte.pistes.end(), [&id] (const mibase::Pista& t) { return t.id == id; }); }),
            pistesTriades.end());
        triats.erase (std::remove_if (triats.begin(), triats.end(), [this] (mibase::edicio::RefClip r) { return clip (r) == nullptr; }), triats.end());
    }

    // ---- Fader: 0 dB a tres quarts del recorregut; de −60 (silenci) a +6 dB ----
    static float posFader (double db)
    {
        if (db <= -59.95) return 0.0f;
        if (db <= 0.0) return 0.75f * (float) std::pow ((db + 60.0) / 60.0, 2.2);
        return 0.75f + 0.25f * (float) juce::jmin (1.0, db / 6.0);
    }

    static double dbFader (float pos)
    {
        pos = juce::jlimit (0.0f, 1.0f, pos);
        if (pos < 0.004f) return -60.0;
        if (pos <= 0.75f) return 60.0 * std::pow (pos / 0.75, 1.0 / 2.2) - 60.0;
        return (pos - 0.75f) / 0.25f * 6.0;
    }

    static juce::String textDb (double db)
    {
        if (db <= -59.95) return juce::String::fromUTF8 ("-∞ dB");
        return (db > 0.05 ? "+" : "") + juce::String (db, 1).replaceCharacter ('.', ',') + " dB";
    }
};
