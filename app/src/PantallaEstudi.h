#pragma once
#include <set>
#include <mibase/Diagnosi.h>
#include "DialegExporta.h"

#include <mibase/SeguimentCapcal.h>
#include "DialegText.h"
#include "EditorVeu.h"
#include "EditorSampler.h"
#include "EditorAutomatitzacio.h"
#include "Inserts.h"
#include "ColumnesPista.h"   // 1.19
#include "PanellBiblioteca.h"
#include "PanellPool.h"
#include "MixAssistantUI.h"   // 1.23
#include "FinestraProgres.h"
#include "FeinaAnalisi.h"   // 1.130
#include "PanellsMaster.h"
#include <mibase/AprenRitme.h>
#include <mibase/DeteccioAcords.h>
#include "CarregaPreses.h"
#include "EstatEstudi.h"
#include "Historial.h"
#include "Instruments.h"
#include "PanellCarpetes.h"
#include "TaulaEstructura.h"
#include "PanellColor.h"
#include "PanellHarmonia.h"
#include "PanellBateria.h"
#include "FinestraKits.h"
#include "PianoRoll.h"
#include "Plugins.h"
#include "ServeiAudio.h"
#include "ServeiElastic.h"
#include "VistesEstudi.h"

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_data_structures/juce_data_structures.h>

/** L'estudi: barra d'eines, columna de l'esquerra (taula de treball / de mescles i fader de la pista triada),
    pistes i clips, i el panell de la dreta. Totes les seccions tenen l'amplada ajustable.
    Fa sonar el projecte i grava a la pista que té el botó de gravar encès (amb el motor de l'estudi). */
namespace mibase::creador { struct Proposta; }   // 1.79

class PantallaEstudi : public juce::Component,
                       public juce::DragAndDropContainer,
                       private juce::Timer,
                       private juce::ChangeListener,
                       private juce::ScrollBar::Listener
{
public:
    /** 1.33: la Font d'inspiració des del menú Song Creator (si ja és oberta, només es porta al davant). */
    void obreFontDesDeMenu() { if (finestraFont != nullptr) finestraFont->toFront (true); else obreFont(); }
    std::function<void()> onModeAssaig;   // 1.113: F6 (la finestra és de tot el programa)
    /** 1.79: «Passa a pistes» del Creador: les pistes noves al projecte, des del capçal (o des del principi i amb el
        tempo de la proposta, si el projecte és buit). Es desfà amb Ctrl+Z. Retorna què s'ha fet. */
    juce::String passaDelCreador (const mibase::creador::Proposta& r);
    void netejaTaulell();   // 1.86: Fitxer > Neteja el taulell de treball
    /** 1.109: un clip d'àudio del taulell escrit a un WAV dins «dir» (per al Drumkit Extractor). Buit si no es pot. */
    juce::File trosDeClip (int pista, int clip, const juce::File& dir) { return escriuTros (pista, clip, dir); }
    /** 1.110.1: si el ratolí (pantalla) és a sobre d'una finestra que accepta clips (el Drumkit Extractor). */
    std::function<bool (juce::Point<int>)> destiExternDeClips;
    PantallaEstudi (const juce::File& fitxer, const mibase::Projecte& projecte, juce::PropertiesFile& ajustos,
                    Historial& historial, ServeiAudio& servei, Precarrega* precarrega = nullptr);
    ~PantallaEstudi() override;

    const juce::File& getFitxer() const noexcept { return estat.fitxer; }
    juce::String getNom() const { return dibuix::utf8 (estat.projecte.nom); }

    /** Obre un altre fitxer de projecte (per exemple, una versió nova). */
    std::function<void (const juce::File&)> onObre;

    /** Desa ara mateix. */
    bool desaAra();   // 1.131: torna si ha anat bé
    /** 1.117: la sessió del Song Creator d'aquest projecte (es desa dins el projecte). */
    std::string sessioCreador() const { return estat.projecte.songCreator; }
    void posaSessioCreador (const std::string& s)
    {
        if (s == estat.projecte.songCreator) return;
        estat.projecte.songCreator = s;
        if (estat.onCanviat) estat.onCanviat ({});   // es desa sol (no és un pas del Desfés)
    }

    // Accions del menú Fitxer i del transport.
    void novaVersio();
    void importaDeMenu();
    void exportaProjecte();
    void exportaMescla();
    /** 1.00: l'ANALYZE del Mastering Studio: renderitza el mix (sense màster), el màster i, si cal, cada pista sola. */
    void analitzaMaster (bool ambPistes, const mibase::diagnosi::Context& ctx, FiAnalisiMaster fi);
    /** 1.23: el que cal per escoltar (com en exportar, sense reproduir) només aquestes pistes (buit: tot). 1.130: es prepara
        al fil de la interfície (obre còpies dels plugins) i s'escolta en segon pla (escoltaPerAnalitzar). */
    /** 1.132: les pistes amb instrument VST3 s'han d'esperar que carreguin; es fa en segon pla. */
    using PerEscalfar = std::vector<std::pair<std::shared_ptr<mibase::Instrument>, juce::String>>;
    static bool escalfaTots (FeinaAnalisi& f, const PerEscalfar& v, double segons, double f0, double f1);
    struct SoPerAnalitzar { std::shared_ptr<mibase::Pla> pla; double fs = 48000.0, ini = 0.0, fi = 0.0; juce::String nom, efectes; PerEscalfar escalfar; };
    SoPerAnalitzar preparaPerAnalitzar (const std::vector<int>& pistes, bool ambMaster, double fs);
    static void escoltaPerAnalitzar (FeinaAnalisi& f, const SoPerAnalitzar& so, std::vector<float>& L, std::vector<float>& R, double f0, double f1);
    std::unique_ptr<FeinaAnalisi> feinaAnalisi;   // la finestra que diu què s'està fent
    struct FeinaMaster;
    void pasMaster (std::shared_ptr<FeinaMaster> f);
    void transport (int accio);   // 0 principi, 1 enrere un compàs, 2 endavant un compàs, 3 atura, 4 play, 5 grava
    /** 0 aturat, 1 sonant, 2 comptant, 3 gravant. */
    int estatTransport() const noexcept { return estat.transport; }
    /** Botó del bucle del transport (0.11): encén o apaga el bucle (si no n'hi ha, en marca un de 4 compassos al capçal). */
    void commutaBucle();
    void fesCrossfade();
    bool bucleActiu() const noexcept { return estat.projecte.bucle.marcat && estat.projecte.bucle.actiu; }
    /** 0.68: «Retard mínim» (el botó RM, o sol mentre es grava). */
    void commutaRetardMinim();
    void menuRetardMinim (juce::Component& on);   // 0.69: a partir de quants ms apaga
    bool retardMinimActiu() const noexcept { return retardMinimBoto || estatTransport() >= 2; }
    bool retardMinimBoto = false;
    std::pair<juce::String, juce::String> textPosicio() const;
    /** 1.2: la tonalitat per a la pantalla TO del transport («La m», «Mi M»; buida si encara no se sap) i el seu menú. */
    std::pair<juce::String, juce::String> textTonalitat() const;
    void menuTonalitat (juce::Rectangle<int> zonaPantalla);

    void paint (juce::Graphics& g) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress& k) override;
    void dragOperationEnded (const juce::DragAndDropTarget::SourceDetails& d) override
    {
        if (estat.segell.perArrossegar) { estat.segell = {}; estat.avisa(); }
        if (d.description.toString().startsWith ("mibase-pista:")) { estat.info.clear(); estat.avisa(); }
        zonaEditors.repintaTots();
    }

private:
    void timerCallback() override { stopTimer(); desaAra(); }

    /** Rellotge del transport i dels vúmetres (unes 30 vegades per segon). */
    struct Rellotge : juce::Timer
    {
        std::function<void()> tic;
        void timerCallback() override { if (tic) tic(); }
    };
    void tic();
    void publicaPla();
    void reprodueix();
    void atura();
    void grava (double cursor);
    void acabaGravacio();
    // 0.72: gravació intuïtiva amb el 0 del teclat numèric
    void gravaContextual();               // el 0 i el botó de gravar del transport
    void punchIn (int pista);
    void punchOut();
    int pistaArmada() const;
    int clipPerGravar (int pista) const;   // el clip buit on anirà la gravació (o -1)
    double iniciPreroll (double cursor) const;
    void revisaArmament();               // canviar de pista desarma l'anterior (i no arma la nova)
    bool esNumpad0 (const juce::KeyPress& k) const;
    juce::int64 darrerNumpad0 = 0;
    std::string idTriadaAbans;
    bool esperaExacte = false;            // s'espera exactament «estatEsperat» (punch in/out)
    void avisDeTargeta (const juce::String& titol, const juce::String& text);
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void scrollBarMoved (juce::ScrollBar* barra, double inici) override;

    void roda (const juce::MouseEvent& e, const juce::MouseWheelDetails& w);
    void actualitzaBarres();
    void colocaSeccions();
    void triaEina (Eina e);
    void menuClaqueta();
    void previsualitzaClic (bool encesa);

    void pistaNova (const juce::String& tipus, int canals);
    void obrePianoRoll (int pista, int clip);
    // 0.22: Vocal Editor.
    void obreVeu (int pista, int clip);
    void obreVeuDePista (int pista);
    void tancaVeu();
    // 0.26: samplejador
    void obreSampler (int pista);
    void tancaSampler();
    void obreAutomatitzacio (int pista);   // 0.56
    void tancaAutomatitzacio();
    void tancaTot();   // 0.27: Esc global
    void demanaSample();
    void carregaSample (const std::string& idPista, const juce::File& f);
    // 0.27: biblioteca
    void deixaSample (const juce::File& f, int fila, double temps);
    void sampleAFila (int fila, const juce::File& f);
    int pistaSamplerNova (const juce::File& f);
    void enviaAlSampler (int pista, int clip, bool nomesBiblioteca);   // 0.28
    juce::File escriuTros (int pista, int clip, const juce::File& dir);   // 0.29
    void clipAlSampler (int pista, int clip);                            // 0.29
    void samplerABiblioteca();                                           // 0.29
    void gravaSampler();                                               // 0.28
    void commutaVeuAB();
    /** Envia al ServeiVeu l'estat de les preses que fan servir les pistes amb el Vocal Editor. */
    void sincronitzaVeu();
    /** Recull el que el ServeiVeu ha acabat (anàlisis i so corregit). */
    void recullVeu();
    /** 0.86: Elastic Audio. Demana el so estirat dels clips que en tenen i refà el mapa de sons per al pla
        (Vocal Editor + Elastic). «ara»: els que falten es fan al moment (abans d'exportar o fer un Print). */
    void sincronitzaElastic (bool ara = false);
    void recullElastic();
    /** El menú d'Elastic Audio del clip triat (algorisme, marcadors als cops, quantitzar, restaurar). */
    void menuElastic (juce::Component& boto);
    /** 0.87: escolta el clip d'àudio i en posa els acords a la pista d'Acords (els dubtosos, marcats). */
    void treuAcords (const mibase::Clip& c, const juce::String& nom);
    void aprenRitme (int pista, int clip);   // 1.140
public:
    /** 1.144: un àudio a una pista nova, al cursor. Torna l'error (buit si ha anat bé). */
    juce::String portaGuitarra (const juce::File& f);
private:
    void mostraRitmeApres (const mibase::guitarra::RitmeApres& r, double tempo);
    // 0.24: solo dels editors.
    std::string pistaEditor() const;
    void commutaSoloEditor();
    void seguixSoloEditor();
    void restauraSolos();
    void configuraEditor (PianoRoll& pr);
    void tancaEditor (int index);
    void mostraPianoRoll (bool visible);
    void desenganxaPianoRoll (bool desenganxa);
    void acabaGravacioMidi();
    void canviaNom (int pista);
    void busNou (bool fx, int pista, bool comSortida);
    juce::File sampleEscoltat;               // 0.40: el sample de la biblioteca que s'està escoltant
    juce::uint32 sampleEscoltatFins = 0;     // fins quan sona (ms del comptador)
    void canviaTempo();
    // 1.3: tempo i nom de pista editables al mateix lloc
    void canviaNomEnLinia (int pista);
    void editaTempoEnLinia();
    void menuTempo();
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    int clicsTempo = 0;
    bool arrossegantTempo = false, tempoArrossegat = false;
    double tempoInicial = 120.0;
    mibase::Projecte projecteAbansTempo;
    void demanaImportar (int pista, double on);
    void importa (const juce::StringArray& fitxers, int pista, double on);
    bool importaUn (const juce::File& f, int& pista, double on, double& final, juce::String& error);
    void consolida (int pista, int a, int b);
    void consolidaComp (int pista);   // 0.81
    void printPista (int pista);      // 0.82: amb els efectes aplicats
    void fesExportacio (const DialegExporta::Resultat& r, const juce::File& desti);   // 0.83
    std::unique_ptr<DialegExporta> dialegExporta;                                     // 0.83
    /** 1.132: obre la finestra de progrés (nul si ja n'hi ha una o s'està gravant). */
    bool comencaFeina (const juce::String& titol);
    struct RenderPista
    {
        std::shared_ptr<mibase::Pla> pla;
        PerEscalfar escalfar;
        juce::String nom, efectes;
        juce::File desti, temporal;
        double fs = 48000.0, ini = 0.0, fi = 0.0, minFi = 0.0, escalfa = 0.0;
        int canals = 2;
        long long frames = 0;
        std::string error;
        float pic = 0.0f;
        bool fet = false;
    };
    /** En segon pla, amb la finestra de progrés ja oberta; «despres» rep el resultat (i si s'ha aturat). */
    void renderitzaPista (const mibase::Pista& t, bool ambEfectes, double ini, double fi, int canals, const juce::File& desti,
                          double minFi, double escalfa, std::function<void (const RenderPista&, bool aturada)> despres);
    static void feRender (FeinaAnalisi& f, RenderPista& r);
    void acabaPrint (int pista, const RenderPista& r);
    struct FeinaExporta;
    void pasExporta (std::shared_ptr<FeinaExporta> f);
    void acabaExporta (const FeinaExporta& f, bool aturada);
    void posaAcordsTrobats (const std::vector<mibase::acordsAudio::AcordTrobat>& trobats, const juce::String& nom);
    void carregaOna (const mibase::Presa& s);
    std::function<void (double)> progresOna;   // 0.28: mentre es llegeix un àudio (0..1)
    juce::File fitxerPresa (const mibase::Presa& s) const;
    juce::File audios() const;

    void duplica();
    void treu();
    void copia (bool retalla);
    void enganxa();
    void canviaModeRang (bool rang);
    void canviaInsereix (bool ins);
    void silenciaTriat();
    void demanaNomCarpeta (std::vector<int> pistes, const std::string& idACanviar);
    void zoomA (double a, double b, int pistaDe, int pistaFins);
    void zoomTot();
    void zoomTriat();
    void triaColor();
    void desfes (bool refer);

    juce::PropertiesFile& ajustos;
    Historial& historial;
    bool eraDavant = true;
    unsigned int noValidsVistos = 0;   // 0.64: trossos silenciats per valors no vàlids (sonda del mesclador)   // 0.62.1: Mibase era la finestra de davant (per refrescar el so en tornar-hi)
    void refrescaSo();
    ServeiAudio& servei;
    EstatEstudi estat;
    ServeiVeu serveiVeu;       // 0.22: abans dels components que el fan servir
    ServeiElastic serveiElastic;   // 0.86
    mibase::MapaAudios mapaSo;     // 0.86: el que es dona al pla: preses del Vocal Editor i sons estirats
    std::map<std::string, std::string> clauDeClip;   // 0.86: «pista#clip» -> la clau del darrer so estirat que s'ha fet
    Instruments instruments;   // els de les pistes MIDI (viu abans que el pla que els fa servir)
    GestorPlugins plugins { servei.escaner().llista() };   // 0.19: VST3 (inserts i instruments)
    juce::AudioFormatManager formats;

    // Barra d'eines.
    juce::OwnedArray<Boto> eines;
    Boto btClic { {}, dibuix::Icona::Metronom, Boto::Estil::Tecla };
    Boto btClicMenu { {}, dibuix::Icona::FletxaAvall, Boto::Estil::Secundari };
    Boto btTempo { "120 bpm · 4/4"_ca, std::nullopt, Boto::Estil::Secundari };
    Segmentat snap { { "Compàs"_ca, "Graella", "Lliure" } };
    Boto btGraella { "1/4", std::nullopt, Boto::Estil::Secundari };   // 0.42: subdivisió de la taula de treball
    void menuGraella();
    Boto btRequadre { {}, dibuix::Icona::Requadre, Boto::Estil::Tecla };
    Boto btInsereix { {}, dibuix::Icona::Insereix, Boto::Estil::Tecla };
    BotoColor btColor;
    Boto btDesfes { {}, dibuix::Icona::Desfes, Boto::Estil::Secundari };
    Boto btRefes { {}, dibuix::Icona::Refes, Boto::Estil::Secundari };
    Boto btFont { {}, dibuix::Icona::Font, Boto::Estil::Tecla };   // 0.97: Font d'inspiració
    // 1.21: taula de mescles (F9) i taula d'estructura, a la dreta de la barra d'eines (la columna esquerra s'amaga)
    Boto btBarraMescles { {}, dibuix::Icona::Mescla, Boto::Estil::Tecla };
    Boto btBarraEstructura { {}, dibuix::Icona::Notes, Boto::Estil::Tecla };
    Boto btBarraMix { {}, dibuix::Icona::Assistent, Boto::Estil::Tecla };   // 1.23: Mix Assistant (F7)
    std::unique_ptr<juce::DocumentWindow> finestraFont;
    std::unique_ptr<juce::DocumentWindow> finestraAfinador;   // 1.113
    Boto btAfinador { {}, dibuix::Icona::Diapaso, Boto::Estil::Tecla };   // 1.113
    void commutaAfinador();
    void obreFont();
    juce::Rectangle<int> zonaBarra, zonaEines, zonaInfo;

    // Seccions.
    ColumnaEsquerra esquerra { estat };
    Capcaleres capcaleres { estat };
    PanellCarpetes carpetes { estat };
    Boto btCarpetes { {}, dibuix::Icona::Carpeta, Boto::Estil::Tecla };
    // 1.19: columnes a l'estil de Pro Tools (inserts, enviaments, E/S, vol i pan) al costat dels noms
    ColumnesPista columnes { estat };
    Boto btColumnes { {}, dibuix::Icona::Mescla, Boto::Estil::Tecla };
    bool ambColumnes = false;
    Regla regla { estat };
    VistaPistes pistes { estat };
    TaulaMescles mescles { estat };
    TaulaEstructura taulaEstructura { estat };
    /** 0.16: qui té el focus (Piano Roll o les pistes) segons on s'ha clicat l'últim cop. */
    struct Focus : juce::MouseListener
    {
        std::function<void()> f;
        std::function<void (juce::Component*)> entra;   // 0.27: el ratolí hi entra (sense clicar)
        void mouseDown (const juce::MouseEvent&) override { if (f) f(); }
        void mouseEnter (const juce::MouseEvent& e) override { if (entra) entra (e.eventComponent); }
    };
    bool potAgafarFocus() const;
    Focus focusEditor, focusPistes;
    PanellPista panell { estat };
    PanellBiblioteca biblioteca { ajustos };                          // 0.27
    Segmentat pestDreta { { "Info", "Biblioteca", "Pool", "Mix" } };   // 0.92: «Clip» → «Info» (clip i pista); 1.23: «Mix»
    int dreta = 0;                                                    // 0.85: 0 clip, 1 biblioteca, 2 Pool; 1.23: 3 Mix Assistant
    PanellPool pool { estat };                                        // 0.85
    std::string presaEscoltada;                                       // 0.85
    juce::uint32 presaEscoltadaFins = 0;
    void escoltaPresa (const std::string& id);
    void localitzaPresa (const std::string& id);
    void canviaNomPresa (const std::string& id);
    void canviaNomPresaEnLinia (const std::string& id, juce::Rectangle<int> zona);   // 1.7
    void menuGrup (std::vector<int> v);   // 1.7: Ctrl+G
    void desfesGrup (std::vector<int> v);   // 1.7: Ctrl+Maj+G
    void aplicaNomPresa (const std::string& id, const juce::String& nom);
    void buscaPresa (const std::string& id);
    void aLaPaperera (const std::vector<std::string>& ids);
    void buidaPaperera();
    void importaAlPool();
    void deixaPresa (const std::string& id, int fila, double temps);
    std::string copiaAlPool (const juce::File& f, const juce::String& nomBase, juce::String& error);
    juce::File paperera() const { return audios().getChildFile ("Paperera"); }
    Divisor divEsquerra, divNoms, divPanell, divCarpetes;
    Divisor divColumnes;   // 1.20: la vora dreta de les columnes de Pro Tools
    ZonaEditors zonaEditors { estat, [this] (PianoRoll& pr) { configuraEditor (pr); } };
    PanellHarmonia panellHarmonia { estat, [this] { return zonaEditors.actiu(); }, ajustos, [this] { return servei.getTeclatsMidi(); } };
    PanellBateria panellBateria { estat, [this] { return zonaEditors.actiu(); } };   // 0.20
    EditorVeu editorVeu { estat, serveiVeu };            // 0.22
    EditorSampler editorSampler { estat };               // 0.26
    EditorAutomatitzacio editorAuto { estat, plugins };  // 0.56
    inserts::ServeiScEstudi serveiSc { estat, plugins };  // 0.57
    PanellEditor panellEditor { estat, panellHarmonia, panellBateria, [this] { return zonaEditors.actiu(); } };
    std::unique_ptr<FinestraKits> finestraKits;
    void obreKits();
    int ampleEsquerraEditor = 270;   // la columna esquerra amb el panell d'harmonia (més ampla que amb el fader)
    Divisor divPianoRoll { true };
    std::unique_ptr<FinestraPianoRoll> finestraPianoRoll;
    // 1.16: la taula de mescles en una finestra a part (F9), que l'Esc no tanca
    std::unique_ptr<juce::DocumentWindow> finestraMescles;
    void commutaMescles();
    void tancaFinestraMescles();
    // 1.23: el Mix Assistant (finestra pròpia amb F7, que l'Esc no tanca, i la pestanya «Mix» del panell de la dreta)
    ModelMix modelMix;
    PanellMix panellMix { modelMix };
    std::unique_ptr<juce::DocumentWindow> finestraMix;
    VistaMixAssistant* vistaMix = nullptr;
    std::vector<int> cuaMix;
    size_t totalMix = 0;
    void commutaMixAssistant();
    void obreMixAssistant (const std::string& idPista);
    void tancaFinestraMix();
    void analitzaMix();
    void pasMix();
    void aturaMix (const juce::String& motiu);
    /** 1.130: els resultats d'abans, per si s'atura l'anàlisi. */
    struct MixAnterior
    {
        std::vector<ModelMix::Fila> files;
        std::vector<mibase::mix::Incidencia> globals;
        std::vector<mibase::mix::CanviBalanc> balanc;
        std::vector<mibase::mix::Evolucio> seguiment;
        std::shared_ptr<mibase::mix::AnalisiPista> mescla;
        juce::String quan;
        bool fet = false;
    } mixAnterior;
    void menuInstrumentMix (const std::string& idPista);
    void posaInstrumentMix (const std::string& idPista, mibase::mix::Instrument i, bool perDefecte = false);
    void rediagnosticaMix (const std::string& idPista);
    std::vector<mibase::mix::Tram> tramsMix (double inici) const;
    // 1.24: fase 2 (la mescla sencera, Balanç proposat amb A/B, mode Creació/Mescla, puntets a les capçaleres)
    bool mixSencera = false;                                   // falta el pas de la mescla sencera
    std::shared_ptr<mibase::mix::AnalisiPista> analisiMescla;
    std::vector<mibase::mix::PistaMescla> pistesMescla();
    void calculaMescla();
    void escoltaBalanc();
    void acceptaBalanc();
    void descartaBalanc();
    void tornaBalancOriginal();
    void posaBalanc (bool proposat);
    void actualitzaPuntsMix();
    // 1.25: fase 3 (correccions preparades amb A/B, versions de mescla, seguiment)
    std::vector<mibase::mix::Incidencia> abansMix;
    bool fotoMixFeta = false;
    const mibase::mix::Incidencia* incidenciaMix (const std::string& id) const;
    int estatCorreccioMix (const std::string& idInc) const;
    void correccioMix (const std::string& accio, const std::string& idInc);
    void menuVersionsMix (juce::Component* on);
    void desaVersioMix (const juce::String& nom);
    void recuperaVersioMix (int k);
    void fotoMixAutomatica();
    // 1.26: un sol efecte de cada mena per pista, historial i Ctrl+Z dels efectes del Mix Assistant
    std::set<std::size_t> passosMix;   // nivells del Desfés que són passos del Mix Assistant
    void apuntaMix (const std::string& pista, const juce::String& text);
    void preguntaCoach (const juce::String& pregunta);   // 1.27: Mix Coach
    mibase::mix::Estil estilMix() const { return mibase::mix::estilDeClau (estat.projecte.estilMescla); }   // 1.30
    void posaEstilMix (mibase::mix::Estil e);
    void menuEstilMix (juce::Component* on);
    void aplicaTotMix();
    void fesAplicaTotMix (bool ambBalanc);
    // 1.29: els resultats del Mix Assistant es desen al costat del projecte («<cançó>.mixassistant.json»)
    juce::File fitxerMix() const;
    void desaMix();
    void carregaMix();
    // 1.16: marcadors F1–F4
    void desaMarcador (int m);
    void vesAMarcador (int m);
    int altPianoRoll = 430, altInici = 0;
    juce::ScrollBar barraV { true }, barraH { false };
    int ampleEsquerra = 132, ampleNoms = 190, ampleCarpetes = 190, amplePanell = 270, ampleInici = 0;
    juce::Rectangle<int> zonaTitolNoms;

    // So i gravació.
    mibase::MapaAudios audioPreses;          // les preses a la memòria, per sonar
    Rellotge rellotge;
    double iniciPlay = 0.0;
    bool esperantMotor = false;         // s'ha enviat una ordre i el fil d'àudio encara no l'ha feta
    int estatEsperat = 0;
    juce::int64 tempsOrdre = 0;
    struct Gravacio
    {
        int pista = -1;
        juce::File fitxer;
        double desDe = 0.0, cursor = 0.0, retard = 0.0;
        bool retardMesurat = false;
        bool midi = false;                                   // grava el teclat MIDI (no la targeta)
        bool punch = false;                                  // 0.72: començada amb Punch In (sonant)
        bool perSampler = false;                             // 0.28: grava dins el samplejador (un sample nou, no un clip)
        double fins = 0.0;                                   // MIDI: on s'ha aturat
        std::vector<mibase::MotorEstudi::MidiGravat> missatges;
    } gravacio;
    void recullMidiGravat();

    std::unique_ptr<DialegText> dialeg;
    std::unique_ptr<juce::FileChooser> selector;
    juce::int64 ultimaCopia = 0, tempsZoom = 0;
    double anclaZoom = 0.0;
    // 0.54: seguiment suau del capçal mentre sona
    mibase::SeguimentCapcal seguiment;
    double darrerTicMs = 0.0;
    int transportAbans = 0;
    double segonsPerCentrar() const;
    juce::Point<int> posZoom;
    bool calDesar = false;
};
