#pragma once

// 1.98: l'actualització automàtica. En obrir-se, Mibase mira a GitHub si hi ha una versió nova; si n'hi ha, pregunta
// «Actualitza ara / Més tard». Si en Roger diu que sí, demana la contrasenya de les baixades (la primera vegada; després
// la recorda), baixa l'instal·lador, l'obre en mode silenciós a la mateixa carpeta i es tanca. L'instal·lador torna a
// obrir Mibase quan ha acabat. Els projectes, els sons i els presets no es toquen (no són a la carpeta del programa).
// De moment, només a Windows.

#include "Text.h"

#include <mibase/Actualitzacio.h>
#include <mibase/Internet.h>

#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>

namespace actualitzacions
{
    inline juce::File fitxerContrasenya()
    {
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("Mibase").getChildFile ("actualitzacions.txt");
    }
    inline juce::String contrasenyaDesada()
    {
        const auto c = fitxerContrasenya().loadFileAsString().trim();
        return mibase::actualitzacio::contrasenyaCorrecta (c.toStdString()) ? c : juce::String();
    }

    /** La baixada de l'instal·lador, amb una finestra de progrés. Quan acaba, l'obre i tanca Mibase. */
    class Baixada : private juce::URL::DownloadTaskListener, private juce::Timer
    {
    public:
        static void comenca (const mibase::actualitzacio::Versio& v, const juce::String& contrasenya)
        {
            auto* b = new Baixada (v, contrasenya);   // s'esborra sola en acabar
            b->engega();
        }

    private:
        Baixada (const mibase::actualitzacio::Versio& v, const juce::String& c) : versio (v), contrasenya (c) {}

        void engega()
        {
            const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("Mibase actualitzacio");
            dir.deleteRecursively();
            dir.createDirectory();
            desti = dir.getChildFile ("Mibase-instalador-" + juce::String (versio.versio) + ".exe");
            finestra = std::make_unique<juce::AlertWindow> ("Actualitzant Mibase"_ca,
                "Baixant la versió "_ca + juce::String (versio.versio) + "… Quan acabi, Mibase es tancarà, s'instal·larà sol (sense cap finestra) i es tornarà a obrir en uns segons."_ca,
                juce::MessageBoxIconType::NoIcon);
            finestra->addProgressBarComponent (progres);
            finestra->addButton ("Cancel·la"_ca, 0, juce::KeyPress (juce::KeyPress::escapeKey));
            finestra->enterModalState (true, juce::ModalCallbackFunction::create ([this, v = std::weak_ptr<bool> (viu)] (int r) { if (r == 0 && ! v.expired()) cancela(); }), false);
            tasca = juce::URL (juce::String (versio.urlInstalador)).downloadToFile (desti, juce::URL::DownloadTaskOptions().withListener (this));
            if (tasca == nullptr) { acaba (false); return; }
            startTimer (100);
        }

        void timerCallback() override { if (finestra != nullptr) finestra->repaint(); }

        void progress (juce::URL::DownloadTask*, juce::int64 baixat, juce::int64 total) override
        {
            progres = total > 0 ? (double) baixat / (double) total : -1.0;
        }
        void finished (juce::URL::DownloadTask* t, bool ok) override
        {
            const bool bo = ok && ! t->hadError() && desti.getSize() > 1000000;
            juce::MessageManager::callAsync ([this, bo, v = std::weak_ptr<bool> (viu)] { if (! v.expired()) acaba (bo); });
        }

        void cancela()
        {
            cancelada = true;
            stopTimer();
            tasca.reset();
            desti.deleteFile();
            finestra = nullptr;
            delete this;
        }

        void acaba (bool bo)
        {
            if (cancelada) return;
            stopTimer();
            tasca.reset();
            if (finestra != nullptr) { finestra->exitModalState (2); finestra = nullptr; }
            if (! bo)
            {
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Actualització"_ca,
                    "No s'ha pogut baixar la versió nova. Torna-ho a provar més tard (o baixa-la de la pàgina de GitHub)."_ca);
                delete this;
                return;
            }
            // 1.103: l'instal·lador sense cap finestra (ni carpeta, ni «Següent», ni barra), a la mateixa carpeta que ara; quan
            // acaba torna a obrir Mibase. Si alguna cosa falla, queda escrit a «Mibase-actualitzacio.log» (carpeta temporal)
            const auto carpeta = juce::File::getSpecialLocation (juce::File::currentExecutableFile).getParentDirectory();
            const auto registre = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("Mibase-actualitzacio.log");
            const juce::String params = "/VERYSILENT /SP- /SUPPRESSMSGBOXES /NORESTART /NOCANCEL /CLOSEAPPLICATIONS /PASSWORD=" + contrasenya
                                        + " /DIR=\"" + carpeta.getFullPathName() + "\" /LOG=\"" + registre.getFullPathName() + "\"";
            if (! desti.startAsProcess (params))
            {
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Actualització"_ca,
                    "No s'ha pogut obrir l'instal·lador. És a: "_ca + desti.getFullPathName());
                delete this;
                return;
            }
            delete this;
            juce::JUCEApplication::getInstance()->systemRequestedQuit();
        }

        mibase::actualitzacio::Versio versio;
        juce::String contrasenya;
        juce::File desti;
        double progres = 0.0;
        bool cancelada = false;
        std::unique_ptr<juce::AlertWindow> finestra;
        std::unique_ptr<juce::URL::DownloadTask> tasca;
        std::shared_ptr<bool> viu = std::make_shared<bool> (true);
    };

    /** Demana la contrasenya (si no està desada) i baixa la versió nova. */
    inline void demanaContrasenyaIBaixa (const mibase::actualitzacio::Versio& v, bool havia = false)
    {
        if (const auto c = contrasenyaDesada(); c.isNotEmpty()) { Baixada::comenca (v, c); return; }
        auto* w = new juce::AlertWindow ("Contrasenya"_ca,
            (havia ? "Aquesta no és la contrasenya. "_ca : juce::String()) + "Escriu la contrasenya de les baixades de Mibase (només cal la primera vegada)."_ca,
            juce::MessageBoxIconType::NoIcon);
        w->addTextEditor ("c", {}, {}, true);
        w->addButton ("D'acord"_ca, 1, juce::KeyPress (juce::KeyPress::returnKey));
        w->addButton ("Cancel·la"_ca, 0, juce::KeyPress (juce::KeyPress::escapeKey));
        w->enterModalState (true, juce::ModalCallbackFunction::create ([v, w] (int r)
        {
            if (r != 1) return;
            const auto c = w->getTextEditorContents ("c").trim();
            if (! mibase::actualitzacio::contrasenyaCorrecta (c.toStdString()))
            {
                juce::MessageManager::callAsync ([v] { demanaContrasenyaIBaixa (v, true); });
                return;
            }
            fitxerContrasenya().getParentDirectory().createDirectory();
            fitxerContrasenya().replaceWithText (c);
            juce::MessageManager::callAsync ([v, c] { Baixada::comenca (v, c); });
        }), true);
    }

    inline void pregunta (const mibase::actualitzacio::Versio& v)
    {
        juce::String notes = juce::String::fromUTF8 (v.notes.c_str()).trim();
        if (notes.length() > 700) notes = notes.substring (0, 700) + "…"_ca;
        auto* w = new juce::AlertWindow ("Hi ha una versió nova de Mibase"_ca,
            "Hi ha la versió "_ca + juce::String (v.versio) + " (ara tens la " MIBASE_VERSIO ")."
                + (notes.isNotEmpty() ? "\n\nQuè hi ha de nou:\n"_ca + notes : juce::String())
                + "\n\nEls teus projectes, sons i presets no es toquen."_ca,
            juce::MessageBoxIconType::InfoIcon);
        w->addButton ("Actualitza ara"_ca, 1, juce::KeyPress (juce::KeyPress::returnKey));
        w->addButton ("Més tard"_ca, 0, juce::KeyPress (juce::KeyPress::escapeKey));
        w->enterModalState (true, juce::ModalCallbackFunction::create ([v] (int r)
        {
            if (r == 1) juce::MessageManager::callAsync ([v] { demanaContrasenyaIBaixa (v); });
        }), true);
    }

    /** En obrir Mibase: mira a GitHub (en un fil a part) si hi ha una versió nova i, si n'hi ha, pregunta. */
    inline void comprova()
    {
       #if JUCE_WINDOWS
        juce::Thread::launch ([]
        {
            const juce::URL u { juce::String (mibase::actualitzacio::urlUltimaVersio()) };
            auto op = juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                          .withExtraHeaders ("User-Agent: " + juce::String::fromUTF8 (mibase::internet::agentUsuari (MIBASE_VERSIO).c_str())
                                             + "\r\nAccept: application/vnd.github+json")
                          .withConnectionTimeoutMs (8000);
            std::string json;
            if (auto in = u.createInputStream (op)) json = in->readEntireStreamAsString().toStdString();
            const auto v = mibase::actualitzacio::llegeixVersioGitHub (json);
            if (! v || ! mibase::actualitzacio::esMesNova (v->versio, MIBASE_VERSIO)) return;
            juce::MessageManager::callAsync ([vv = *v] { pregunta (vv); });
        });
       #endif
    }
}
