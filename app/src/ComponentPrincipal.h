#pragma once
#include <mibase/Lead.h>

#include "Capcalera.h"
#include "Descarregues.h"
#include "FinestraExtractor.h"
#include "FinestraAssaig.h"
#include "FinestraSongCreator.h"
#include "Historial.h"
#include "PantallaDiagnostic.h"
#include "PantallaEstudi.h"
#include "PantallaInici.h"
#include "Recents.h"
#include "ServeiAudio.h"
#include <thread>

/** Contingut de la finestra: la barra de dalt (amb el menú Fitxer i el transport) i la pantalla que toqui. */
class ComponentPrincipal : public juce::Component
{
public:
    ComponentPrincipal (ServeiAudio& s, Historial& h)
        : servei (s), historial (h), recents (s.getAjustos()), capcalera (s), inici (s.getAjustos(), recents, h)
    {
        carregaPatronsApresos();   // 1.119
        // 1.42: mida de la interfície (Fitxer > Mida de la interfície): tot més petit per aprofitar l'espai, o més gran
        juce::Desktop::getInstance().setGlobalScaleFactor ((float) juce::jlimit (70, 130, s.getAjustos().getIntValue ("interficie.mida", 100)) / 100.0f);
        addAndMakeVisible (capcalera);
        capcalera.onPantalla = [this] (Capcalera::Pantalla p) { mostra (p); };
        capcalera.onFitxer = [this] (juce::Component& on) { menuFitxer (on); };
        capcalera.onSongCreator = [this] (juce::Component& on) { menuSongCreator (on); };
        capcalera.onTransport = [this] (Capcalera::Transport t)
        {
            if (estudi && t == Capcalera::Transport::Bucle) estudi->commutaBucle();
            else if (estudi) estudi->transport ((int) t);
        };
        capcalera.onEstatTransport = [this] { return estudi ? estudi->estatTransport() : 0; };
        capcalera.onBucleActiu = [this] { return estudi != nullptr && estudi->bucleActiu(); };
        capcalera.onRetardMinim = [this] { if (estudi) estudi->commutaRetardMinim(); };
        capcalera.onRetardMinimActiu = [this] { return estudi != nullptr && estudi->retardMinimActiu(); };
        capcalera.onMenuRetardMinim = [this] (juce::Component& on) { if (estudi) estudi->menuRetardMinim (on); };
        capcalera.onPosicio = [this]
        {
            return estudi ? estudi->textPosicio() : std::pair<juce::String, juce::String>();
        };
        capcalera.onTonalitat = [this] { return estudi ? estudi->textTonalitat() : std::pair<juce::String, juce::String>(); };   // 1.2
        capcalera.onMenuTonalitat = [this] (juce::Rectangle<int> z) { if (estudi) estudi->menuTonalitat (z); };

        addChildComponent (inici);
        inici.onObre = [this] (const juce::File& f) { obre (f); };
        inici.onCreat = [this] (const juce::File& f) { obre (f, true); };

        mostra (Capcalera::Pantalla::Inici);
    }

    ~ComponentPrincipal() override { if (obrint != nullptr) obrint->atura = true; }

    void obre (const juce::File& f, bool acabatDeCrear = false)
    {
        if (obrint != nullptr) return;   // 0.28.1: ja se n'està obrint un
        std::string error;
        auto p = mibase::disc::llegeix (dibuix::cami (f), &error);
        if (! p)
        {
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "No s'ha pogut obrir el projecte"_ca,
                                                    f.getFullPathName() + "\n\n" + dibuix::utf8 (error));
            historial.afegeix ("No s'ha pogut obrir "_ca + f.getFullPathName() + ": " + dibuix::utf8 (error));
            return;
        }

        // 1.131: la còpia del dia: el projecte tal com es va deixar, la primera vegada que s'obre avui
        const auto avui = juce::Time::getCurrentTime();
        if (! acabatDeCrear && dibuix::utf8 (p->creat).substring (0, 10) != avui.formatted ("%Y-%m-%d"))
        {
            std::string errorCopia;
            if (mibase::disc::copiaDelDia (dibuix::cami (f), avui.getDayOfMonth(), avui.getMonth() + 1, avui.getYear(), &errorCopia))
                historial.afegeix ("Còpia del dia feta: "_ca + dibuix::utf8 (p->nom) + " " + avui.formatted ("%d-%m-%Y"));
            else if (! errorCopia.empty())
                historial.afegeix ("No s'ha pogut fer la còpia del dia: "_ca + dibuix::utf8 (errorCopia));
        }

        // 0.89: el sinte bàsic ja no hi és: les pistes que el feien servir passen al LEAD o al SUB & BASS
        if (const int n = mibase::lead::migraSintesAntics (*p); n > 0)
        {
            historial.afegeix (juce::String (n) + " pistes amb el sinte bàsic antic passen al Mibase LEAD / SUB & BASS"_ca);
            mibase::disc::afegeixEvolucio (dibuix::cami (f.getParentDirectory()), dibuix::araText().toStdString(),
                                           std::to_string (n) + " pistes del sinte antic passen al Mibase LEAD / SUB & BASS");
        }
        if (! acabatDeCrear)
            mibase::disc::afegeixEvolucio (dibuix::cami (f.getParentDirectory()), dibuix::araText().toStdString(),
                                           "Obert: " + p->nom);
        recents.afegeix (f);
        historial.afegeix ("Projecte obert: "_ca + f.getFullPathName());

        tancaEstudi();
        comencaObrir (f, std::make_shared<mibase::Projecte> (*p));
    }

    // 0.28.1: els àudios es llegeixen en segon pla (la finestra de càrrega es va pintant i Windows no diu que no respon);
    // quan acaba, es fa la pantalla de l'estudi.
    struct FeinaObrir
    {
        std::atomic<bool> atura { false };
        Precarrega pre;
    };
    std::shared_ptr<FeinaObrir> obrint;
    std::unique_ptr<FinestraProgres> cortina;

    void comencaObrir (const juce::File& f, std::shared_ptr<mibase::Projecte> p)
    {
        if (obrint != nullptr) return;   // ja se n'està obrint un
        obrint = std::make_shared<FeinaObrir>();
        cortina = std::make_unique<FinestraProgres> ("Obrint «"_ca + dibuix::utf8 (p->nom) + "»"_ca, false, this);
        cortina->posa ("Llegint els àudios…"_ca, 0.0);
        struct Fitxer { std::string id; juce::File f; juce::int64 mida; };
        std::vector<Fitxer> fitxers;
        juce::int64 total = 0;
        for (auto& s : p->preses)
        {
            const auto fp = dibuix::fitxer (mibase::disc::camiRelatiu (dibuix::cami (f.getParentDirectory()), s.fitxer));
            const auto mida = juce::jmax ((juce::int64) 1, fp.getSize());
            fitxers.push_back ({ s.id, fp, mida });
            total += mida;
        }
        juce::Component::SafePointer<ComponentPrincipal> jo (this);
        auto feina = obrint;
        std::thread ([jo, feina, fitxers, total, f, p]
        {
            juce::AudioFormatManager fm;
            fm.registerBasicFormats();
            juce::int64 abans = 0;
            auto darrer = juce::Time::getMillisecondCounter();
            for (size_t i = 0; i < fitxers.size(); ++i)
            {
                if (feina->atura) return;
                const auto& x = fitxers[i];
                const auto text = "Llegint els àudios: "_ca + juce::String ((int) i + 1) + " de " + juce::String ((int) fitxers.size())
                                  + juce::String::fromUTF8 (" · ") + x.f.getFileName();
                auto progres = [&] (double fet)
                {
                    const auto ara = juce::Time::getMillisecondCounter();
                    if (ara - darrer < 50) return;
                    darrer = ara;
                    const double frac = 0.9 * ((double) abans + (double) x.mida * fet) / (double) juce::jmax ((juce::int64) 1, total);
                    juce::MessageManager::callAsync ([jo, text, frac] { if (jo != nullptr && jo->cortina != nullptr) jo->cortina->posa (text, frac); });
                };
                progres (0.0);
                auto r = llegeixPresa (fm, x.f, progres, &feina->atura);
                if (r.ona != nullptr) feina->pre[x.id] = std::move (r);
                abans += x.mida;
            }
            juce::MessageManager::callAsync ([jo, feina, f, p]
            {
                if (jo == nullptr || feina->atura) return;
                if (jo->cortina != nullptr) jo->cortina->posa ("Obrint els plugins i els instruments…"_ca, 0.92);
                // un moment perquè es pinti, i després es fa l'estudi (amb els plugins)
                juce::Timer::callAfterDelay (60, [jo, feina, f, p] { if (jo != nullptr) jo->acabaObrir (f, *p, feina); });
            });
        }).detach();
    }

    void acabaObrir (const juce::File& f, const mibase::Projecte& p, std::shared_ptr<FeinaObrir> feina)
    {
        estudi = std::make_unique<PantallaEstudi> (f, p, servei.getAjustos(), historial, servei, &feina->pre);
        estudi->onModeAssaig = [this] { obreAssaig(); };   // 1.113
        estudi->destiExternDeClips = [this] (juce::Point<int> q)   // 1.110.1: els clips es poden deixar al Drumkit Extractor
        {
            return extractor != nullptr && extractor->isShowing() && extractor->getScreenBounds().contains (q);
        };
        cortina = nullptr;
        obrint = nullptr;
        estudi->onObre = [this] (const juce::File& altre) { obre (altre); };
        // 1.117: el Song Creator obert agafa el que hi havia fet en aquest projecte. Si el projecte no en té i el
        // Creador no era de cap projecte (s'hi ha treballat sense cap projecte obert), el projecte nou se'l queda.
        if (songCreator != nullptr)
        {
            const auto s = estudi->sessioCreador();
            if (! s.empty() || creadorDeProjecte) songCreator->posaSessio (s);
            else estudi->posaSessioCreador (songCreator->sessio());
            creadorDeProjecte = true;
        }
        addChildComponent (*estudi);
        capcalera.setProjecte (estudi->getNom());
        mostra (Capcalera::Pantalla::Estudi);
    }

    void tancaEstudi()
    {
        if (estudi == nullptr) return;
        if (songCreator != nullptr) estudi->posaSessioCreador (songCreator->sessio());   // 1.117: l'últim segon també
        estudi->desaAra();
        estudi = nullptr;
        capcalera.setProjecte ({});
    }

    void mostra (Capcalera::Pantalla p)
    {
        if (p == Capcalera::Pantalla::Estudi && estudi == nullptr)
            p = Capcalera::Pantalla::Inici;

        if (estudi && actual == Capcalera::Pantalla::Estudi && p != Capcalera::Pantalla::Estudi)
            estudi->desaAra();

        if (p == Capcalera::Pantalla::Diagnostic && diagnostic == nullptr)
        {
            diagnostic = std::make_unique<PantallaDiagnostic> (servei, historial);
            addChildComponent (*diagnostic);
        }
        else if (p != Capcalera::Pantalla::Diagnostic && diagnostic != nullptr)
        {
            diagnostic = nullptr;
        }

        actual = p;
        inici.setVisible (p == Capcalera::Pantalla::Inici);
        if (estudi) estudi->setVisible (p == Capcalera::Pantalla::Estudi);
        if (diagnostic) diagnostic->setVisible (p == Capcalera::Pantalla::Diagnostic);
        capcalera.setPantalla (p);
        resized();
        if (p == Capcalera::Pantalla::Estudi && estudi) estudi->grabKeyboardFocus();
    }

    void resized() override
    {
        auto r = getLocalBounds();
        capcalera.setBounds (r.removeFromTop (60));
        inici.setBounds (r);
        if (estudi) estudi->setBounds (r);
        if (diagnostic) diagnostic->setBounds (r);
    }

    void paint (juce::Graphics& g) override { g.fillAll (tema::fons); }

private:
    /** Preferències (0.12): la pantalla de diagnòstic en una finestra a part, amb el botó de tancar. */
    struct FinestraPreferencies : juce::DocumentWindow
    {
        FinestraPreferencies (ServeiAudio& s, Historial& h, std::function<void()> enTancar)
            : juce::DocumentWindow ("Preferències · Mibase"_ca, tema::fons, juce::DocumentWindow::closeButton), tanca (std::move (enTancar))
        {
            setUsingNativeTitleBar (true);
            setContentOwned (new PantallaDiagnostic (s, h), false);
            setResizable (true, true);
            setResizeLimits (800, 560, 10000, 10000);
            centreWithSize (1100, 760);
            setVisible (true);
        }
        void closeButtonPressed() override { if (tanca) tanca(); }
        std::function<void()> tanca;
    };
    std::unique_ptr<FinestraPreferencies> preferencies;

    void obrePreferencies()
    {
        if (preferencies != nullptr) { preferencies->toFront (true); return; }
        preferencies = std::make_unique<FinestraPreferencies> (servei, historial, [this]
        {
            juce::MessageManager::callAsync ([sp = juce::Component::SafePointer<ComponentPrincipal> (this)] { if (sp) sp->preferencies = nullptr; });
        });
    }

    // 1.33: el menú «Song Creator» (la finestra és de tot el programa, no d'un projecte). 1.109: es diu «Eines».
    void menuSongCreator (juce::Component& on)
    {
        juce::PopupMenu m;
        m.addItem (1, "Song Creator..."_ca);
        m.addItem (2, "Lector de cançons..."_ca);
        m.addSeparator();
        m.addItem (3, "Font d'inspiració...   (F8)"_ca, estudi != nullptr);
        m.addItem (4, "Drumkit Extractor..."_ca);   // 1.109
        m.addItem (5, "Mode assaig...   (F6)"_ca);   // 1.113
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&on), [this] (int r)
        {
            if (r == 1 || r == 2) obreSongCreator (r == 1 ? FinestraSongCreator::Pestanya::Crear : FinestraSongCreator::Pestanya::Lector);
            else if (r == 3 && estudi) { mostra (Capcalera::Pantalla::Estudi); estudi->obreFontDesDeMenu(); }
            else if (r == 4) obreExtractor();
            else if (r == 5) obreAssaig();
        });
    }

    // 1.113: el Mode assaig (una finestra de tot el programa; F6 la porta al davant)
    void obreAssaig()
    {
        if (assaig != nullptr) { assaig->toFront (true); return; }
        assaig = creaFinestraAssaig (servei, [sp = juce::Component::SafePointer<ComponentPrincipal> (this)]
        {
            if (sp != nullptr) sp->assaig = nullptr;
        });
    }

    // 1.109: el Drumkit Extractor (una finestra de tot el programa; un clip del taulell només si hi ha projecte obert)
    void obreExtractor()
    {
        if (extractor != nullptr) { extractor->toFront (true); return; }
        extractor = std::make_unique<FinestraExtractor> ([sp = juce::Component::SafePointer<ComponentPrincipal> (this)]
        {
            if (sp != nullptr) sp->extractor = nullptr;
        }, [this] (std::shared_ptr<const mibase::bateria::Mostra> m) { servei.escoltaSo (std::move (m)); },
        [this] (int pista, int clip, const juce::File& dir) -> juce::File
        {
            return estudi != nullptr ? estudi->trosDeClip (pista, clip, dir) : juce::File();
        });
    }

    void obreSongCreator (FinestraSongCreator::Pestanya p)
    {
        if (songCreator != nullptr) { songCreator->mostraPestanya (p); return; }
        songCreator = std::make_unique<FinestraSongCreator> (p, [sp = juce::Component::SafePointer<ComponentPrincipal> (this)]
        {
            if (sp != nullptr) sp->songCreator = nullptr;
        }, [this] (std::shared_ptr<const mibase::bateria::Mostra> m) { servei.escoltaSo (std::move (m)); },
        [this] (const mibase::creador::Proposta& r) -> juce::String   // 1.79: «Passa a pistes»
        {
            if (estudi == nullptr) return "Obre o crea un projecte i torna a prémer «Passa a pistes»"_ca;
            mostra (Capcalera::Pantalla::Estudi);
            return estudi->passaDelCreador (r);
        },
        [this] (const juce::File& f) -> juce::String   // 1.144: la guitarra separada, a una pista
        {
            if (estudi == nullptr) return "Obre o crea un projecte i torna a prémer «Porta-la a una pista»"_ca;
            return estudi->portaGuitarra (f);
        });
        // 1.117: el Creador recorda el que hi has fet, dins el projecte obert
        creadorDeProjecte = estudi != nullptr;
        if (estudi != nullptr) songCreator->posaSessio (estudi->sessioCreador());
        songCreator->posaOnSessio ([this] (const std::string& s) { if (estudi != nullptr) estudi->posaSessioCreador (s); });
    }

    // 1.131: tornar a com estava el projecte un altre dia
    static juce::String textCopia (const mibase::disc::CopiaDiaria& c)
    {
        static const char* dies[] = { "Diumenge", "Dilluns", "Dimarts", "Dimecres", "Dijous", "Divendres", "Dissabte" };
        const juce::Time t (c.any, c.mes - 1, c.dia, 12, 0);
        auto dos = [] (int n) { return juce::String (n).paddedLeft ('0', 2); };
        return juce::String (dies[t.getDayOfWeek()]) + " " + dos (c.dia) + "/" + dos (c.mes) + "/" + juce::String (c.any)
             + (c.hora < 0 ? " · en obrir-lo"_ca : " · a les "_ca + dos (c.hora) + ":" + dos (c.minut) + ", abans de tornar enrere"_ca);
    }

    void tornaAUnDia (const mibase::disc::CopiaDiaria& c)
    {
        if (estudi == nullptr) return;
        const auto fitxer = estudi->getFitxer();
        juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, "Torna a un dia anterior",
            "«"_ca + estudi->getNom() + "» tornarà a estar com aquest moment:\n\n"_ca + textCopia (c)
                + "\n\nEl que tens ara no es perd: es guarda abans, i el trobaràs en aquest mateix menú amb l'hora."_ca,
            "Torna-hi", "Cancel·la"_ca, this,
            juce::ModalCallbackFunction::create ([sp = juce::Component::SafePointer<ComponentPrincipal> (this), c, fitxer] (int r)
        {
            if (r != 1 || sp == nullptr || sp->estudi == nullptr || sp->estudi->getFitxer() != fitxer) return;
            if (! sp->estudi->desaAra())   // sense desar el d'ara no es torna enrere
            {
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Torna a un dia anterior",
                                                        "No s'ha pogut desar el projecte d'ara, i no s'ha tocat res."_ca);
                return;
            }
            sp->tancaEstudi();
            const auto ara = juce::Time::getCurrentTime();
            const auto res = mibase::disc::tornaACopia (dibuix::cami (fitxer), c.fitxer, ara.getDayOfMonth(), ara.getMonth() + 1, ara.getYear(),
                                                        ara.getHours(), ara.getMinutes());
            if (res.correcte)
            {
                sp->historial.afegeix ("Projecte tornat a: "_ca + textCopia (c));
                mibase::disc::afegeixEvolucio (dibuix::cami (fitxer.getParentDirectory()), dibuix::araText().toStdString(),
                                               ("Tornat a: "_ca + textCopia (c)).toStdString());
            }
            else
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Torna a un dia anterior", dibuix::utf8 (res.error));
            sp->obre (fitxer);
        }));
    }

    void menuFitxer (juce::Component& on)
    {
        const bool hiHaProjecte = estudi != nullptr;
        juce::PopupMenu m;
        m.addItem (1, "Desa   (Ctrl+Maj+S)"_ca, hiHaProjecte);
        m.addItem (2, "Nova versió a partir d'aquí…"_ca, hiHaProjecte);
        std::vector<mibase::disc::CopiaDiaria> copies;   // 1.131
        if (hiHaProjecte) copies = mibase::disc::copiesDiaries (dibuix::cami (estudi->getFitxer()));
        juce::PopupMenu menuCopies;
        for (int k = 0; k < (int) copies.size(); ++k) menuCopies.addItem (1000 + k, textCopia (copies[(size_t) k]));
        m.addSubMenu ("Torna a un dia anterior"_ca, menuCopies, ! copies.empty());
        m.addSeparator();
        m.addItem (3, "Projecte nou…"_ca);
        m.addItem (4, "Obre un projecte…"_ca);
        m.addItem (5, "Tanca el projecte", hiHaProjecte);
        m.addItem (12, "Neteja el taulell de treball (el deixa com nou)"_ca, hiHaProjecte);   // 1.86
        m.addSeparator();
        m.addItem (6, "Importa àudio…   (Ctrl+I)"_ca, hiHaProjecte);
        m.addItem (7, "Exporta el projecte (carpeta per a un altre ordinador)…"_ca, hiHaProjecte);
        m.addItem (8, "Exporta la mescla (WAV)…"_ca, hiHaProjecte);
        m.addSeparator();
        m.addItem (10, "Preferències (targeta d'àudio, MIDI i latència)…"_ca);
        m.addItem (11, "Descàrregues essencials…"_ca);   // 1.53
        {
            juce::PopupMenu mida;
            const int ara = servei.getAjustos().getIntValue ("interficie.mida", 100);
            for (int pc : { 80, 85, 90, 95, 100, 110, 120 })
                mida.addItem (100 + pc, juce::String (pc) + " %" + (pc == 100 ? " (normal)" : ""), true, pc == ara);
            m.addSubMenu ("Mida de la interfície"_ca, mida);
        }
        m.addSeparator();
        m.addItem (9, "Surt");

        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&on), [this, copies] (int r)
        {
            if (r >= 1000 && r - 1000 < (int) copies.size()) { tornaAUnDia (copies[(size_t) (r - 1000)]); return; }
            switch (r)
            {
                case 1: if (estudi) estudi->desaAra(); break;
                case 2: if (estudi) { mostra (Capcalera::Pantalla::Estudi); estudi->novaVersio(); } break;
                case 3: mostra (Capcalera::Pantalla::Inici); inici.obreNou(); break;
                case 4: inici.obreAltre(); break;
                case 5: tancaEstudi(); mostra (Capcalera::Pantalla::Inici); break;
                case 6: if (estudi) { mostra (Capcalera::Pantalla::Estudi); estudi->importaDeMenu(); } break;
                case 7: if (estudi) estudi->exportaProjecte(); break;
                case 8: if (estudi) estudi->exportaMescla(); break;
                case 12: if (estudi) { mostra (Capcalera::Pantalla::Estudi); estudi->netejaTaulell(); } break;
                case 9: juce::JUCEApplication::getInstance()->systemRequestedQuit(); break;
                case 10: obrePreferencies(); break;
                case 11:
                    if (descarregues == nullptr)
                        descarregues = std::make_unique<FinestraDescarregues> ([sp = juce::Component::SafePointer<ComponentPrincipal> (this)]
                        {
                            if (sp != nullptr) sp->descarregues = nullptr;
                        });
                    else descarregues->toFront (true);
                    break;
                default:
                    if (r >= 170 && r <= 230)   // mida de la interfície (100 + %)
                    {
                        servei.getAjustos().setValue ("interficie.mida", r - 100);
                        servei.getAjustos().saveIfNeeded();
                        juce::Desktop::getInstance().setGlobalScaleFactor ((float) (r - 100) / 100.0f);
                    }
                    break;
            }
        });
    }

    ServeiAudio& servei;
    Historial& historial;
    Recents recents;
    Capcalera capcalera;
    PantallaInici inici;
    std::unique_ptr<PantallaEstudi> estudi;
    std::unique_ptr<PantallaDiagnostic> diagnostic;
    std::unique_ptr<FinestraSongCreator> songCreator;   // 1.33
    bool creadorDeProjecte = false;   // 1.117: el que hi ha al Song Creator és d'un projecte (no s'ha de passar a un altre)
    std::unique_ptr<FinestraExtractor> extractor;       // 1.109
    std::unique_ptr<juce::DocumentWindow> assaig;       // 1.113: Mode assaig
    std::unique_ptr<FinestraDescarregues> descarregues;   // 1.53
    juce::TooltipWindow tooltips { this, 600 };
    Capcalera::Pantalla actual = Capcalera::Pantalla::Inici;
};
