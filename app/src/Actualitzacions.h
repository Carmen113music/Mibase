#pragma once

// 1.98: l'actualització automàtica. 1.103: tota en segon pla i silenciosa. En obrir-se, Mibase mira a GitHub si hi ha
// una versió nova; si n'hi ha, la baixa sense dir res mentre treballes (només la primera vegada demana la contrasenya
// de les baixades, i després la recorda). Quan tanques Mibase, s'instal·la sense finestres a la mateixa carpeta on ja
// és. La propera vegada que l'obris, ja tens la versió nova. Els projectes, els sons i els presets no es toquen (no són
// a la carpeta del programa). De moment, només a Windows.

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
    inline juce::File carpetaBaixada()
    {
        return juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("Mibase actualitzacio");
    }

    /** L'instal·lador baixat i a punt (buit si no n'hi ha cap). */
    inline juce::File& instaladorLlest() { static juce::File f; return f; }

    /** La baixada de l'instal·lador, en segon pla (sense cap finestra). */
    class Baixada : private juce::URL::DownloadTaskListener
    {
    public:
        static std::unique_ptr<Baixada>& actual() { static std::unique_ptr<Baixada> b; return b; }

        static void comenca (const mibase::actualitzacio::Versio& v)
        {
            if (actual() != nullptr) return;
            const auto dir = carpetaBaixada();
            const auto desti = dir.getChildFile ("Mibase-instalador-" + juce::String (v.versio) + ".exe");
            if (desti.getSize() > 1000000) { instaladorLlest() = desti; return; }   // ja es va baixar
            dir.deleteRecursively();
            dir.createDirectory();
            actual().reset (new Baixada (desti));
            actual()->tasca = juce::URL (juce::String (v.urlInstalador)).downloadToFile (desti, juce::URL::DownloadTaskOptions().withListener (actual().get()));
            if (actual()->tasca == nullptr) actual().reset();
        }

        /** En tancar Mibase: si encara baixa, es deixa córrer (i el que s'ha baixat a mitges s'esborra). */
        static void atura()
        {
            if (auto& b = actual(); b != nullptr)
            {
                const auto d = b->desti;
                b->tasca.reset();
                b.reset();
                d.deleteFile();
            }
        }

    private:
        explicit Baixada (const juce::File& d) : desti (d) {}

        void finished (juce::URL::DownloadTask* t, bool ok) override
        {
            const bool bo = ok && ! t->hadError() && desti.getSize() > 1000000;
            juce::MessageManager::callAsync ([bo, d = desti]
            {
                if (bo) instaladorLlest() = d; else d.deleteFile();
                actual().reset();
            });
        }

        juce::File desti;
        std::unique_ptr<juce::URL::DownloadTask> tasca;
    };

    /** Demana la contrasenya de les baixades (només si no està desada) i, quan és bona, baixa la versió nova. */
    inline void demanaContrasenyaIBaixa (const mibase::actualitzacio::Versio& v, bool havia = false)
    {
        if (contrasenyaDesada().isNotEmpty()) { Baixada::comenca (v); return; }
        auto* w = new juce::AlertWindow ("Hi ha una versió nova de Mibase"_ca,
            (havia ? "Aquesta no és la contrasenya. "_ca : juce::String())
                + "Hi ha la versió "_ca + juce::String (v.versio) + ". Escriu la contrasenya de les baixades (només cal aquesta vegada): "
                + "a partir d'ara les versions noves es baixaran soles mentre treballes i s'instal·laran quan tanquis Mibase."_ca,
            juce::MessageBoxIconType::NoIcon);
        w->addTextEditor ("c", {}, {}, true);
        w->addButton ("D'acord"_ca, 1, juce::KeyPress (juce::KeyPress::returnKey));
        w->addButton ("Ara no"_ca, 0, juce::KeyPress (juce::KeyPress::escapeKey));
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
            juce::MessageManager::callAsync ([v] { Baixada::comenca (v); });
        }), true);
    }

    /** En obrir Mibase: mira a GitHub (en un fil a part) si hi ha una versió nova i, si n'hi ha, la baixa en segon pla. */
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
            juce::MessageManager::callAsync ([vv = *v] { demanaContrasenyaIBaixa (vv); });
        });
       #endif
    }

    /** En tancar Mibase: si hi ha una versió nova baixada, s'instal·la sense cap finestra a la mateixa carpeta (no torna a
        obrir Mibase). Si alguna cosa falla, queda escrit a «Mibase-actualitzacio.log», a la carpeta temporal. */
    inline void instalaEnTancar()
    {
        Baixada::atura();
       #if JUCE_WINDOWS
        const auto inst = instaladorLlest();
        if (inst == juce::File() || ! inst.existsAsFile() || contrasenyaDesada().isEmpty()) return;
        const auto carpeta = juce::File::getSpecialLocation (juce::File::currentExecutableFile).getParentDirectory();
        const auto registre = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("Mibase-actualitzacio.log");
        const juce::String params = "/VERYSILENT /SP- /SUPPRESSMSGBOXES /NORESTART /NOCANCEL /CLOSEAPPLICATIONS /NOREOBRE /PASSWORD="
                                    + contrasenyaDesada() + " /DIR=\"" + carpeta.getFullPathName() + "\" /LOG=\"" + registre.getFullPathName() + "\"";
        inst.startAsProcess (params);
       #endif
    }
}
