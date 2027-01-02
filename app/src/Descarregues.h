#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <memory>

#include "BancGM.h"
#include "Controls.h"
#include "Dibuix.h"
#include "Kits.h"
#include "Tema.h"
#include "Text.h"

/** 1.53: «Descàrregues essencials» (menú Fitxer). Tot el que Mibase pot baixar, en un sol lloc: què és, quant ocupa,
    si ja hi és i un botó per baixar-ho. També el que ja ve dins del programa (la xarxa de bateria). */
namespace descarregues
{
    inline juce::File carpetaSongCreator()
    {
        return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Mibase").getChildFile ("Song Creator");
    }
    inline juce::File modelGpu() { return carpetaSongCreator().getChildFile ("Models").getChildFile ("htdemucs.onnx"); }
    inline juce::File modelCpu() { return carpetaSongCreator().getChildFile ("Models").getChildFile ("ggml-model-htdemucs-6s-f16.bin"); }
    inline bool separadorAlCostat (bool gpu)
    {
        const auto exe = juce::File::getSpecialLocation (juce::File::currentExecutableFile);
       #if JUCE_WINDOWS
        return exe.getSiblingFile (gpu ? "MibaseSeparadorGPU.exe" : "MibaseSeparador.exe").existsAsFile();
       #else
        return exe.getSiblingFile (gpu ? "MibaseSeparadorGPU" : "MibaseSeparador").existsAsFile();
       #endif
    }
    // ---- 1.147: el separador de 6 instruments amb la targeta gràfica (BS-RoFormer SW) ----
    inline const char* urlRoformer = "https://huggingface.co/studio409/BSRoformer-SW-6Stem-GGUF/resolve/main/bs_roformer_sw_6stem-F16.gguf";
    constexpr juce::int64 midaMinimaRoformer = 300000000;
    inline juce::File modelRoformer() { return carpetaSongCreator().getChildFile ("Models").getChildFile ("bs_roformer_sw_6stem-F16.gguf"); }
    inline juce::File programaRoformer()
    {
        const auto exe = juce::File::getSpecialLocation (juce::File::currentExecutableFile);
       #if JUCE_WINDOWS
        return exe.getSiblingFile ("MibaseSeparadorRoformer.exe");
       #else
        return exe.getSiblingFile ("MibaseSeparadorRoformer");
       #endif
    }
    inline bool roformerInstallat() { return modelRoformer().getSize() > midaMinimaRoformer && programaRoformer().existsAsFile(); }
    /** El separador triat (separador.txt): si hi és i no s'ha triat el Demucs, el BS-RoFormer. */
    inline juce::File fitxerSeparadorTriat() { return carpetaSongCreator().getChildFile ("separador.txt"); }
    inline bool triatDemucs() { return fitxerSeparadorTriat().loadFileAsString().trim() == "demucs"; }
    inline bool usaRoformer() { return roformerInstallat() && ! triatDemucs(); }
    inline void triaSeparador (bool roformer)
    {
        carpetaSongCreator().createDirectory();
        fitxerSeparadorTriat().replaceWithText (roformer ? "bsroformer" : "demucs");
    }

    inline juce::File marcaKitsRiffs() { return kits::carpeta().getChildFile ("kits-de-riffs.txt"); }

    /** Una baixada: a un fitxer «.part» i, si arriba sencera (mida mínima), es posa al seu lloc. */
    class Baixada : private juce::URL::DownloadTaskListener
    {
    public:
        std::function<void (bool, const juce::File&)> enAcabar;   // fil de missatges

        bool comenca (const juce::String& url, const juce::File& desti, juce::int64 minim)
        {
            if (tasca != nullptr) return false;
            fitxer = desti;
            mida = minim;
            desti.getParentDirectory().createDirectory();
            part = juce::File (desti.getFullPathName() + ".part");
            part.deleteFile();
            percent = 0;
            tasca = juce::URL (url).downloadToFile (part, juce::URL::DownloadTaskOptions().withListener (this));
            return tasca != nullptr;
        }
        bool enMarxa() const { return tasca != nullptr; }
        int percentatge() const { return percent.load(); }

    private:
        void progress (juce::URL::DownloadTask*, juce::int64 baixat, juce::int64 total) override
        {
            percent = total > 0 ? (int) (100 * baixat / total) : 0;
        }
        void finished (juce::URL::DownloadTask* t, bool ok) override
        {
            const bool bo = ok && ! t->hadError() && part.getSize() >= mida;
            juce::MessageManager::callAsync ([this, bo, viu = std::weak_ptr<bool> (viu)]
            {
                if (viu.expired()) return;
                tasca.reset();
                if (bo) { fitxer.deleteFile(); part.moveFileTo (fitxer); }
                else part.deleteFile();
                if (enAcabar) enAcabar (bo, fitxer);
            });
        }
        std::unique_ptr<juce::URL::DownloadTask> tasca;
        juce::File fitxer, part;
        juce::int64 mida = 0;
        std::atomic<int> percent { 0 };
        std::shared_ptr<bool> viu = std::make_shared<bool> (true);
    };
}

class FinestraDescarregues : public juce::DocumentWindow
{
public:
    explicit FinestraDescarregues (std::function<void()> enTancar)
        : juce::DocumentWindow ("Descàrregues essencials"_ca, tema::fons, juce::DocumentWindow::closeButton), tancar (std::move (enTancar))
    {
        setUsingNativeTitleBar (true);
        setContentOwned (new Contingut(), true);
        setResizable (true, false);
        centreWithSize (760, 540);
        setVisible (true);
    }
    void closeButtonPressed() override { juce::MessageManager::callAsync ([t = tancar] { t(); }); }

private:
    std::function<void()> tancar;

    class Contingut : public juce::Component, private juce::Timer
    {
    public:
        Contingut()
        {
            elements.push_back ({ "Banc de sons General MIDI"_ca, "FluidR3 GM (148 MB, llicència MIT). Els sons dels instruments General MIDI de les pistes MIDI."_ca });
            elements.push_back ({ "Kits de bateria de Riffs"_ca, "Els kits de bateria de l'app Riffs (de GitHub). Es poden fer servir a les pistes de bateria."_ca });
            elements.push_back ({ "Separació d'instruments (targeta gràfica)"_ca,
                                  "Model Demucs v4 (174 MB, ús personal). El Lector separa bateria, baix, veu i la resta; en treu el baix i la veu."_ca });
            elements.push_back ({ "Separació d'instruments (processador)"_ca, "Model Demucs v4 de 6 instruments (55 MB, ús personal). Més lent; només si no va la targeta gràfica."_ca });
            elements.push_back ({ "Transcripció de bateria"_ca, "Xarxa ADTOF (bombo, caixa, charles, plats i toms). Ja ve dins de Mibase: no cal baixar res."_ca });
            elements.push_back ({ "Ambient de les cançons"_ca, "MusiCNN i classificadors d'Essentia (UPF): agressiva, trista, ballable... Ja ve dins de Mibase."_ca });   // 1.63
            elements.push_back ({ "Separació en 6 instruments (BS-RoFormer, targeta gràfica)"_ca,
                                  "Model BS-RoFormer SW (350 MB, ús personal). Més net que el Demucs i amb la guitarra i el piano a part. Cal una targeta gràfica."_ca });   // 1.147
            for (size_t i = 0; i < elements.size(); ++i)
            {
                auto& e = elements[i];
                e.boto = std::make_unique<Boto> ("Baixa"_ca, std::nullopt, Boto::Estil::Primari);
                e.boto->setMidaText (12.5f);
                e.boto->onClick = [this, i] { clic ((int) i); };
                addAndMakeVisible (*e.boto);
            }
            btCarpeta.setMidaText (12.5f);
            btCarpeta.onClick = []
            {
                auto d = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Mibase");
                d.createDirectory();
                d.startAsProcess();
            };
            addAndMakeVisible (btCarpeta);
            baixada.enAcabar = [this] (bool bo, const juce::File& f) { acabada (bo, f); };
            actualitza();
            startTimer (500);
        }

        void paint (juce::Graphics& g) override
        {
            g.fillAll (tema::fons);
            auto r = getLocalBounds().reduced (20, 16);
            g.setColour (tema::text);
            g.setFont (dibuix::lletra (16.0f, true));
            g.drawText ("Descàrregues essencials"_ca, r.removeFromTop (24), juce::Justification::centredLeft);
            g.setColour (tema::suau);
            g.setFont (dibuix::lletra (12.5f));
            g.drawText ("El que Mibase pot baixar, i si ja ho tens. Tot es desa a Documents\\Mibase."_ca, r.removeFromTop (20), juce::Justification::centredLeft);
            for (auto& e : elements)
            {
                auto z = e.zona;
                g.setColour (tema::superficie);
                g.fillRoundedRectangle (z.toFloat(), 6.0f);
                z = z.reduced (14, 8);
                z.removeFromRight (150);
                auto t = z.removeFromTop (20);
                g.setColour (tema::text);
                g.setFont (dibuix::lletra (13.5f, true));
                g.drawText (e.nom, t, juce::Justification::centredLeft, true);
                g.setColour (e.colorEstat);
                g.setFont (dibuix::lletra (12.0f, true));
                g.drawText (e.estat, t, juce::Justification::centredRight, true);
                g.setColour (tema::suau);
                g.setFont (dibuix::lletra (12.0f));
                g.drawFittedText (e.descripcio, z, juce::Justification::topLeft, 2);
            }
            if (missatge.isNotEmpty())
            {
                g.setColour (tema::textMig);
                g.setFont (dibuix::lletra (12.5f));
                g.drawText (missatge, getLocalBounds().reduced (20, 14).removeFromBottom (30).withTrimmedRight (200), juce::Justification::centredLeft, true);
            }
        }

        void resized() override
        {
            auto r = getLocalBounds().reduced (20, 16);
            r.removeFromTop (52);
            auto baix = r.removeFromBottom (34);
            btCarpeta.setBounds (baix.removeFromRight (btCarpeta.ampladaIdeal()).withSizeKeepingCentre (btCarpeta.ampladaIdeal(), 30));
            r.removeFromBottom (8);
            const int h = juce::jmin (66, (r.getHeight() - 8 * ((int) elements.size() - 1)) / (int) elements.size());
            for (auto& e : elements)
            {
                e.zona = r.removeFromTop (h);
                r.removeFromTop (8);
                const auto zb = e.zona.reduced (14, 0).removeFromRight (130);
                e.boto->setBounds (zb.withSizeKeepingCentre (130, 30));
            }
        }

    private:
        struct Element
        {
            juce::String nom, descripcio, estat;
            juce::Colour colorEstat = tema::suau;
            juce::Rectangle<int> zona;
            std::unique_ptr<Boto> boto;
        };
        std::vector<Element> elements;
        Boto btCarpeta { "Obre la carpeta de Mibase"_ca, std::nullopt, Boto::Estil::Secundari };
        descarregues::Baixada baixada;
        int baixant = -1;
        juce::String missatge;

        void timerCallback() override { actualitza(); }

        void posa (int i, bool hiEs, const juce::String& estat, const juce::String& boto, bool actiu)
        {
            auto& e = elements[(size_t) i];
            e.estat = estat;
            e.colorEstat = hiEs ? tema::sinte : tema::suau;
            e.boto->setButtonText (boto);
            e.boto->setEnabled (actiu);
            e.boto->setVisible (boto.isNotEmpty());
        }

        void actualitza()
        {
            namespace dc = descarregues;
            // 1 banc GM
            if (bancgm::Baixada::una().enMarxa()) posa (0, false, "Baixant..."_ca, "Baixant..."_ca, false);
            else if (bancgm::hiEs()) posa (0, true, "Instal·lat: "_ca + bancgm::fitxer().getFileName(), "Obre la carpeta"_ca, true);
            else posa (0, false, "No instal·lat"_ca, "Baixa (148 MB)"_ca, true);
            // 2 kits de Riffs
            const int nKits = kits::carpeta().getNumberOfChildFiles (juce::File::findDirectories);
            if (baixant == 1) posa (1, false, "Baixant "_ca + juce::String (baixada.percentatge()) + " %", "Baixant..."_ca, false);
            else if (dc::marcaKitsRiffs().existsAsFile()) posa (1, true, "Instal·lats ("_ca + juce::String (nKits) + " kits)", "Obre la carpeta"_ca, true);
            else posa (1, false, nKits > 0 ? "Tens "_ca + juce::String (nKits) + " kits; els de Riffs, no"_ca : "No instal·lats"_ca, "Baixa"_ca, true);
            // 3 i 4 separació
            const bool gpu = dc::modelGpu().getSize() > 150000000, cpu = dc::modelCpu().getSize() > 50000000;
           #if JUCE_WINDOWS
            const bool potGpu = true;
           #else
            const bool potGpu = false;
           #endif
            if (baixant == 2) posa (2, false, "Baixant "_ca + juce::String (baixada.percentatge()) + " %", "Baixant..."_ca, false);
            else if (! potGpu || ! dc::separadorAlCostat (true)) posa (2, false, "No disponible en aquest ordinador"_ca, {}, false);
            else if (gpu) posa (2, true, "Instal·lat"_ca, "Obre la carpeta"_ca, true);
            else posa (2, false, "No instal·lat"_ca, "Baixa (174 MB)"_ca, baixant < 0);
            if (baixant == 3) posa (3, false, "Baixant "_ca + juce::String (baixada.percentatge()) + " %", "Baixant..."_ca, false);
            else if (! dc::separadorAlCostat (false)) posa (3, false, "No disponible en aquest ordinador"_ca, {}, false);
            else if (cpu) posa (3, true, "Instal·lat"_ca, "Obre la carpeta"_ca, true);
            else posa (3, false, gpu ? "No cal (ja tens el de la targeta)"_ca : "No instal·lat"_ca, "Baixa (55 MB)"_ca, baixant < 0);
            // 5 xarxa de bateria
            posa (4, true, "Inclosa"_ca, {}, false);
            posa (5, true, "Inclosa"_ca, {}, false);
            if (baixant == 6) posa (6, false, "Baixant "_ca + juce::String (baixada.percentatge()) + " %", "Baixant..."_ca, false);   // 1.147
            else if (! dc::programaRoformer().existsAsFile()) posa (6, false, "No disponible en aquest ordinador"_ca, {}, false);
            else if (dc::roformerInstallat()) posa (6, true, dc::triatDemucs() ? "Instal·lat (ara es fa servir el Demucs)"_ca : "Instal·lat"_ca, "Obre la carpeta"_ca, true);
            else posa (6, false, "No instal·lat"_ca, "Baixa (350 MB)"_ca, baixant < 0);
            for (auto& e : elements) if (e.boto->getButtonText().startsWith ("Obre")) e.boto->setButtonText ("Obre la carpeta"_ca);
            repaint();
        }

        void clic (int i)
        {
            namespace dc = descarregues;
            const auto text = elements[(size_t) i].boto->getButtonText();
            if (text.startsWith ("Obre"))
            {
                const auto d = i == 0 ? bancgm::carpeta() : i == 1 ? kits::carpeta() : dc::modelGpu().getParentDirectory();
                d.createDirectory();
                d.startAsProcess();
                return;
            }
            if (i == 0) { bancgm::Baixada::una().comenca(); missatge = "Baixant el banc General MIDI. Pots continuar treballant."_ca; }
            else if (baixant >= 0) return;
            else if (i == 1)
            {
                const auto zip = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("mibase-kits-riffs.zip");
                if (baixada.comenca (kits::urlKitsRiffs().toString (false), zip, 1000)) baixant = 1;
            }
            else if (i == 2 && baixada.comenca ("https://huggingface.co/Ghilda/htdemucs-onnx/resolve/main/htdemucs.onnx", dc::modelGpu(), 150000000)) baixant = 2;
            else if (i == 3 && baixada.comenca ("https://huggingface.co/datasets/Retrobear/demucs.cpp/resolve/main/ggml-model-htdemucs-6s-f16.bin", dc::modelCpu(), 50000000)) baixant = 3;
            else if (i == 6 && baixada.comenca (dc::urlRoformer, dc::modelRoformer(), dc::midaMinimaRoformer)) baixant = 6;   // 1.147
            if (i > 0 && baixant < 0) missatge = "No s'ha pogut començar a baixar (hi ha connexió?)"_ca;
            actualitza();
        }

        void acabada (bool bo, const juce::File& f)
        {
            const int quin = baixant;
            baixant = -1;
            if (! bo) missatge = "No s'ha pogut baixar. Mira la connexió i torna-ho a provar."_ca;
            else if (quin == 1)
            {
                const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("mibase-kits-riffs");
                dir.deleteRecursively();
                dir.createDirectory();
                juce::ZipFile (f).uncompressTo (dir);
                const auto r = kits::importa (dir);
                dir.deleteRecursively();
                f.deleteFile();
                if (! r.kits.isEmpty()) descarregues::marcaKitsRiffs().replaceWithText ("1");
                missatge = r.kits.isEmpty() ? "No s'ha pogut importar cap kit"_ca : juce::String (r.kits.size()) + " kits de Riffs importats"_ca;
            }
            else
            {
                // la separació queda encesa (el Song Creator la llegeix en obrir-se)
                descarregues::carpetaSongCreator().getChildFile ("separa.txt").replaceWithText ("1");
                if (quin == 6) descarregues::triaSeparador (true);   // 1.147
                missatge = "Separació d'instruments instal·lada. Si tens el Song Creator obert, tanca'l i torna'l a obrir."_ca;
            }
            actualitza();
        }
    };
};
