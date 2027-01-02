#include "FinestraAssaig.h"

#include "Controls.h"
#include "DeixaAlExtractor.h"
#include "Descarregues.h"
#include "Dibuix.h"
#include "EscGlobal.h"
#include "FinestraFlotant.h"
#include "Pom.h"
#include "ServeiAudio.h"
#include "Tema.h"
#include "Text.h"
#include "Vintage.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <deque>
#include <mibase/Assaig.h>
#include <mutex>

namespace as = mibase::assaig;

namespace
{
    juce::String u8 (const std::string& s) { return juce::String::fromUTF8 (s.c_str(), (int) s.size()); }
    juce::String coma (double x, int d) { return juce::String (x, d).replaceCharacter ('.', ','); }

    juce::File carpetaAssaig()
    {
        return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Mibase").getChildFile ("Assaig");
    }
    /** La carpeta on es recorda una cançó (pel nom, la mida i la data del fitxer). */
    juce::File carpetaDe (const juce::File& f)
    {
        const auto clau = f.getFileName() + "|" + juce::String (f.getSize()) + "|" + juce::String (f.getLastModificationTime().toMilliseconds());
        return carpetaAssaig().getChildFile (juce::String::toHexString (clau.hashCode64()));
    }
    /** Com a molt 12 cançons recordades (les més antigues se n'esborren: els instruments separats ocupen). */
    void netejaAntigues()
    {
        auto dirs = carpetaAssaig().findChildFiles (juce::File::findDirectories, false);
        if (dirs.size() <= 12) return;
        std::sort (dirs.begin(), dirs.end(), [] (const juce::File& a, const juce::File& b) { return a.getLastModificationTime() > b.getLastModificationTime(); });
        for (int i = 12; i < dirs.size(); ++i) dirs.getReference (i).deleteRecursively();
    }

    const char* fitxersStem[] = { "drums", "bass", "vocals", "other" };   // en l'ordre de as::Bateria..as::Resta
    juce::Colour colorFont (int f)
    {
        switch (f)
        {
            case as::Bateria: return tema::bateria;
            case as::Baix: return tema::guitarra;
            case as::Veu: return tema::veu;
            default: return tema::sinte;
        }
    }
    juce::Colour colorPart (const as::PartA& p)
    {
        const auto n = u8 (p.nom).toLowerCase();
        if (n.startsWith ("intro")) return tema::midi;
        if (n.startsWith ("estrofa")) return tema::accent;
        if (n.startsWith ("pont")) return tema::veu;
        if (n.startsWith ("tornada")) return tema::guitarra;
        if (n.startsWith ("final")) return tema::sinte;
        if (n == "c") return tema::bateria;
        static const juce::uint32 c[] = { 0xff6fa8ff, 0xffb18cff, 0xff59d0d6, 0xfff5c445, 0xffff8a2a };
        return juce::Colour (c[(p.lletra - 'A' + 5) % 5]);
    }

    /** Fa la feina llarga d'una en una, en un fil a part (llegir, analitzar, separar, preparar la velocitat). */
    class Treballador : public juce::Thread
    {
    public:
        Treballador() : juce::Thread ("Mibase - Mode assaig") { startThread (juce::Thread::Priority::low); }
        ~Treballador() override
        {
            signalThreadShouldExit();
            mata();
            ev.signal();
            stopThread (8000);
        }
        void afegeix (std::function<void()> f)
        {
            { const std::lock_guard<std::mutex> l (m); cua.push_back (std::move (f)); }
            ev.signal();
        }
        void buida() { const std::lock_guard<std::mutex> l (m); cua.clear(); }
        void run() override
        {
            while (! threadShouldExit())
            {
                std::function<void()> f;
                {
                    const std::lock_guard<std::mutex> l (m);
                    if (! cua.empty()) { f = std::move (cua.front()); cua.pop_front(); }
                }
                if (f) f(); else ev.wait (200);
            }
        }
        /** Atura el separador si està en marxa (en canviar de cançó o tancar). */
        void mata()
        {
            const std::lock_guard<std::mutex> l (mp);
            if (proces != nullptr) proces->kill();
        }
        std::atomic<int> generacio { 0 };
        std::mutex mp;
        juce::ChildProcess* proces = nullptr;
    private:
        std::mutex m;
        std::deque<std::function<void()>> cua;
        juce::WaitableEvent ev;
    };

    //==================================================================================================================
    class PanellAssaig : public juce::Component, private juce::Timer, public juce::FileDragAndDropTarget, public juce::DragAndDropTarget
    {
    public:
        explicit PanellAssaig (ServeiAudio& s) : servei (s)
        {
            setWantsKeyboardFocus (true);
            for (auto* b : { &btObre, &btPlay, &btInici, &btBucle }) addAndMakeVisible (b);
            btObre.setTooltip ("Obre una cançó (mp3, wav, flac…). També la pots arrossegar aquí des de l'Explorador o la Biblioteca."_ca);
            btPlay.setTooltip ("Fa sonar o para la cançó (Espai)"_ca);
            btInici.setTooltip ("Torna a l'inici del bucle o de la cançó (Inici)"_ca);
            btBucle.setTooltip ("Encén o apaga el bucle (L). El bucle es fa arrossegant per la regla de compassos o clicant una part."_ca);
            btBucle.setLlum (tema::accent);
            btPlay.setLlum (tema::accent);   // 1.115: les tecles actives, amb la llumeta taronja
            btObre.onClick = [this] { obreDialeg(); };
            btPlay.onClick = [this] { commutaPlay(); };
            btInici.onClick = [this] { alPrincipi(); };
            btBucle.onClick = [this] { bucleActiu = ! bucleActiu; aplicaBucle(); };
            for (auto* p : { &pomVel, &pomSemi, &pomVol }) addAndMakeVisible (p);
            pomVel.setTooltip ("Velocitat, sense canviar el to (de 5 en 5 %). En deixar-lo anar es prepara en uns segons."_ca);
            pomSemi.setTooltip ("Transport: la cançó més aguda o més greu (en semitons). Els acords també canvien."_ca);
            pomVol.setTooltip ("Volum del Mode assaig"_ca);
            pomVel.onAcaba = [this] { const double v = std::round (pomVel.getValor() / 5.0) * 5.0; pomVel.setValor (v, true); canviaVersio (v / 100.0, semi); };
            pomSemi.onAcaba = [this] { const int st = (int) std::lround (pomSemi.getValor()); pomSemi.setValor (st, true); canviaVersio (vel, st); };
            pomVol.onCanvi = [this] (double v) { servei.assaig().volum.store ((float) v); };
            pomVol.setValor (servei.assaig().volum.load(), true);
            for (int i = 0; i < 4; ++i)
            {
                auto& st = stem[(size_t) i];
                st.mut.setTooltip ("Silencia "_ca + u8 (as::nomFont (i + 1)).toLowerCase());
                st.solo.setTooltip ("Només "_ca + u8 (as::nomFont (i + 1)).toLowerCase() + " (pots deixar-ne sols més d'un)"_ca);
                st.mut.setLlum (tema::accent);
                st.solo.setLlum (tema::accent);
                st.mut.onClick = [this, i] { stem[(size_t) i].m = ! stem[(size_t) i].m; aplicaGuanys(); };
                st.solo.onClick = [this, i] { stem[(size_t) i].s = ! stem[(size_t) i].s; aplicaGuanys(); };
                addAndMakeVisible (st.mut);
                addAndMakeVisible (st.solo);
            }
            setSize (1180, 700);
            startTimerHz (30);
            actualitzaBotons();
        }
        ~PanellAssaig() override
        {
            stopTimer();
            servei.assaig().para();
            feina.generacio.fetch_add (1);
            feina.buida();
            feina.mata();
        }

        // ---- deixar-hi una cançó ----
        bool isInterestedInFileDrag (const juce::StringArray& f) override { return f.size() == 1 && esAudio (juce::File (f[0])); }
        void filesDropped (const juce::StringArray& f, int, int) override { if (f.size() > 0) carrega (juce::File (f[0])); }
        bool isInterestedInDragSource (const SourceDetails& d) override { return d.description.toString().startsWith ("mibase-sample:"); }
        void itemDropped (const SourceDetails& d) override
        {
            const juce::File f (d.description.toString().fromFirstOccurrenceOf ("mibase-sample:", false, false));
            if (f.existsAsFile()) carrega (f);
        }
        static bool esAudio (const juce::File& f) { return f.hasFileExtension ("mp3;wav;flac;aif;aiff;ogg;m4a"); }

        void carrega (const juce::File& f)
        {
            if (! f.existsAsFile()) return;
            auto& r = servei.assaig();
            r.para();
            r.posaBucle (0.0, 0.0);
            feina.buida();
            feina.mata();
            const int gen = feina.generacio.fetch_add (1) + 1;
            fitxer = f;
            dades = {};
            pics.clear();
            mix = nullptr;
            for (auto& s : stems) s = nullptr;
            for (auto& s : stem) { s.m = s.s = false; }
            estatStems = 0;
            bucleIni = bucleFi = 0.0;
            bucleActiu = false;
            vel = 1.0; semi = 0;
            pomVel.setValor (100.0, true);
            pomSemi.setValor (0.0, true);
            v0 = v1 = 0.0;
            posaEstat ("Llegint la cançó…"_ca, 0.0f);
            aplicaGuanys();
            actualitzaBotons();
            juce::Component::SafePointer<PanellAssaig> sp (this);
            auto* fe = &feina;
            feina.afegeix ([sp, fe, f, gen] { feinaCarrega (sp, *fe, f, gen); });
        }

        void paint (juce::Graphics& g) override
        {
            g.fillAll (tema::fons);
            auto cap = zCap.toFloat();
            vintage::panell (g, cap);
            g.setColour (tema::text);
            g.setFont (dibuix::lletra (17.0f, true));
            auto tx = cap.reduced (14.0f, 6.0f);
            tx.removeFromLeft (btObre.getRight() - (int) tx.getX() + 8.0f);
            g.drawText (fitxer == juce::File() ? "MODE ASSAIG"_ca : fitxer.getFileNameWithoutExtension(), tx.removeFromTop (24.0f), juce::Justification::centredLeft);
            g.setFont (dibuix::lletra (12.5f, true));
            g.setColour (tema::accent);
            juce::String info;
            if (dades.correcte)
            {
                info << coma (dades.bpm * vel, 1) << " BPM";
                if (std::abs (vel - 1.0) > 1e-6) info << " (original " << coma (dades.bpm, 1) << ")";
                info << "   ·   "_ca << u8 (dades.compas) << "   ·   Tonalitat "_ca << u8 (as::ambSostinguts (dades.tonalitat, semi));
                if (semi != 0) info << " (" << (semi > 0 ? "+" : "") << juce::String (semi) << " st)";
                info << "   ·   "_ca << juce::String ((int) dades.compassos.size() - 1) << " compassos"_ca;
            }
            g.drawText (info, tx, juce::Justification::centredLeft);

            pintaTaula (g);
            pintaStems (g);
            // peu: l'estat
            g.setColour (tema::textMig);
            g.setFont (dibuix::lletra (12.0f));
            auto pe = zEstat.toFloat();
            if (progres >= 0.0f)
            {
                auto b = pe.removeFromRight (180.0f).reduced (0.0f, 7.0f);
                g.setColour (tema::superficie);
                g.fillRoundedRectangle (b, 3.0f);
                g.setColour (tema::accent);
                g.fillRoundedRectangle (b.withWidth (b.getWidth() * juce::jlimit (0.0f, 1.0f, progres)), 3.0f);
                g.setColour (tema::textMig);
            }
            g.drawText (estat, pe, juce::Justification::centredLeft);
        }

        void resized() override
        {
            auto r = getLocalBounds();
            zCap = r.removeFromTop (56);
            {
                auto c = zCap.reduced (12, 12);
                btObre.setBounds (c.removeFromLeft (btObre.ampladaIdeal()));
            }
            zEstat = r.removeFromBottom (26).reduced (14, 0);
            auto peu = r.removeFromBottom (96).reduced (14, 6);
            btPlay.setBounds (peu.removeFromLeft (64).withSizeKeepingCentre (64, 44));
            peu.removeFromLeft (6);
            btInici.setBounds (peu.removeFromLeft (44).withSizeKeepingCentre (44, 44));
            peu.removeFromLeft (6);
            btBucle.setBounds (peu.removeFromLeft (90).withSizeKeepingCentre (90, 44));
            peu.removeFromLeft (24);
            pomVel.setBounds (peu.removeFromLeft (90));
            pomSemi.setBounds (peu.removeFromLeft (90));
            pomVol.setBounds (peu.removeFromRight (90));
            zStems = r.removeFromRight (230).reduced (10, 8);
            for (int i = 0; i < 4; ++i)
            {
                auto f = filaStem (i);
                auto b = f.removeFromRight (78).withSizeKeepingCentre (78, 28);
                stem[(size_t) i].solo.setBounds (b.removeFromRight (36));
                b.removeFromRight (6);
                stem[(size_t) i].mut.setBounds (b.removeFromRight (36));
            }
            zTaula = r.reduced (12, 8);
            auto t = zTaula;
            zParts = t.removeFromTop (24);
            t.removeFromTop (3);
            zAcords = t.removeFromTop (30);
            t.removeFromTop (3);
            zRegla = t.removeFromTop (20);
            zOna = t;
        }

        // ---- ratolí ----
        void mouseDown (const juce::MouseEvent& e) override
        {
            grabKeyboardFocus();
            if (! dades.correcte && mix == nullptr) { if (zTaula.contains (e.getPosition())) obreDialeg(); return; }
            const double t = tDeX ((float) e.x);
            arrossegantRegla = false;
            if (zRegla.contains (e.getPosition()) && dades.compassos.size() > 1)
            {
                arrossegantRegla = true;
                compasA0 = juce::jmax (0, as::compasA (dades, t));
                compasA1 = compasA0;
                return;
            }
            if (zParts.contains (e.getPosition()))
            {
                // 1.115: la vora entre dues parts s'arrossega (s'enganxa als compassos; amb Maj, lliure)
                vora = voraA ((float) e.x);
                if (vora >= 0) return;
                if (e.mods.isPopupMenu()) { menuPart (t); return; }
            }
            if (zParts.contains (e.getPosition()))
                for (const auto& p : dades.parts)
                    if (t >= p.ini && t < p.fi) { bucleIni = p.ini; bucleFi = p.fi; bucleActiu = true; aplicaBucle(); servei.assaig().vesA (p.ini); return; }
            if (zAcords.contains (e.getPosition()))
                for (const auto& a : dades.acords)
                    if (t >= a.ini && t < a.fi) { servei.assaig().vesA (a.ini); return; }
            if (zOna.contains (e.getPosition())) servei.assaig().vesA (juce::jmax (0.0, t));
        }
        void mouseMove (const juce::MouseEvent& e) override
        {
            const bool sobreVora = zParts.contains (e.getPosition()) && voraA ((float) e.x) >= 0;
            setMouseCursor (sobreVora ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor);
        }
        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (vora >= 0) { mouVora ((float) e.x, e.mods.isShiftDown()); return; }
            if (! arrossegantRegla) return;
            const int k = as::compasA (dades, tDeX ((float) e.x));
            if (k >= 0) compasA1 = k;
            bucleIni = dades.compassos[(size_t) juce::jmin (compasA0, compasA1)];
            bucleFi = dades.compassos[(size_t) juce::jmin ((int) dades.compassos.size() - 1, juce::jmax (compasA0, compasA1) + 1)];
            bucleActiu = true;
            repaint();
        }
        void mouseUp (const juce::MouseEvent& e) override
        {
            if (vora >= 0) { vora = -1; desaDades(); posaEstat ("Estructura desada."_ca, -1.0f); return; }
            if (! arrossegantRegla) return;
            arrossegantRegla = false;
            if (e.getDistanceFromDragStart() < 4) { servei.assaig().vesA (dades.compassos[(size_t) compasA0]); return; }   // un clic: hi va
            aplicaBucle();
            servei.assaig().vesA (bucleIni);
        }
        void mouseDoubleClick (const juce::MouseEvent& e) override
        {
            if (zRegla.contains (e.getPosition())) { bucleActiu = false; bucleIni = bucleFi = 0.0; aplicaBucle(); }
        }
        void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
        {
            const double dur = durada();
            if (dur <= 0.0 || ! zTaula.contains (e.getPosition())) return;
            if (v1 <= v0) { v0 = 0.0; v1 = dur; }
            const double llarg = v1 - v0;
            if (e.mods.isShiftDown())   // desplaça
            {
                const double d = (w.deltaY != 0.0f ? -w.deltaY : w.deltaX) * llarg * 0.5;
                v0 = juce::jlimit (0.0, dur - llarg, v0 + d);
                v1 = v0 + llarg;
            }
            else   // zoom al voltant del ratolí
            {
                const double c = tDeX ((float) e.x);
                const double nou = juce::jlimit (4.0, dur, llarg * (w.deltaY > 0 ? 0.8 : 1.25));
                double a = c - (c - v0) * nou / llarg;
                a = juce::jlimit (0.0, dur - nou, a);
                v0 = a; v1 = a + nou;
            }
            repaint();
        }

        bool keyPressed (const juce::KeyPress& k) override
        {
            const int c = k.getKeyCode();
            if (k.getModifiers().isAnyModifierKeyDown()) return false;
            if (c == juce::KeyPress::spaceKey) { commutaPlay(); return true; }
            if (c == 'L' || c == 'l') { bucleActiu = ! bucleActiu; aplicaBucle(); return true; }
            if (c == juce::KeyPress::homeKey) { alPrincipi(); return true; }
            if (c == juce::KeyPress::leftKey || c == juce::KeyPress::rightKey)
            {
                const int k0 = as::compasA (dades, servei.assaig().posicio());
                const int k1 = juce::jlimit (0, (int) dades.compassos.size() - 2, (k0 < 0 ? 0 : k0) + (c == juce::KeyPress::rightKey ? 1 : -1));
                if (dades.compassos.size() > 1) servei.assaig().vesA (dades.compassos[(size_t) k1]);
                return true;
            }
            return false;
        }

    private:
        struct Stem
        {
            bool m = false, s = false;
            Boto mut { "M", std::nullopt, Boto::Estil::Tecla }, solo { "S", std::nullopt, Boto::Estil::Tecla };
        };

        // ---- 1.115: editar l'estructura (vores, nom, dividir, unir) ----
        /** La vora més propera a x (a menys de 6 píxels): l'índex de la part que s'hi acaba. -1 si cap. */
        int voraA (float x) const
        {
            int millor = -1;
            float dist = 6.0f;
            for (int i = 0; i + 1 < (int) dades.parts.size(); ++i)
            {
                const float d = std::abs (x - xDeT (dades.parts[(size_t) i].fi));
                if (d < dist) { dist = d; millor = i; }
            }
            return millor;
        }
        double enganxa (double t, bool lliure) const
        {
            if (lliure || dades.compassos.empty()) return t;
            double millor = t, dist = 1e9;
            for (double c : dades.compassos) if (std::abs (c - t) < dist) { dist = std::abs (c - t); millor = c; }
            return millor;
        }
        void mouVora (float x, bool lliure)
        {
            auto& a = dades.parts[(size_t) vora];
            auto& b = dades.parts[(size_t) vora + 1];
            const double minim = 0.5;
            const double t = juce::jlimit (a.ini + minim, b.fi - minim, enganxa (tDeX (x), lliure));
            a.fi = t;
            b.ini = t;
            repaint (zTaula);
        }
        void desaDades()
        {
            if (fitxer == juce::File() || ! dades.correcte) return;
            carpetaDe (fitxer).getChildFile ("dades.json").replaceWithText (u8 (as::aJson (dades)));
        }
        void menuPart (double t)
        {
            int i = -1;
            for (int k = 0; k < (int) dades.parts.size(); ++k) if (t >= dades.parts[(size_t) k].ini && t < dades.parts[(size_t) k].fi) i = k;
            if (i < 0) return;
            static const char* noms[] = { "Intro", "Estrofa", "Pont", "Tornada", "C", "Solo", "Instrumental", "Final" };
            juce::PopupMenu m, nom;
            for (int k = 0; k < 8; ++k) nom.addItem (10 + k, u8 (noms[k]), true, dades.parts[(size_t) i].nom == noms[k]);
            m.addSubMenu ("Canvia el nom"_ca, nom);
            const int k = as::compasA (dades, t);
            const double tall = k >= 0 ? dades.compassos[(size_t) k] : t;
            m.addItem (1, "Divideix aquí (compàs "_ca + juce::String (k + 1) + ")", tall > dades.parts[(size_t) i].ini + 0.4 && tall < dades.parts[(size_t) i].fi - 0.4);
            m.addItem (2, "Uneix amb la següent"_ca, i + 1 < (int) dades.parts.size());
            m.showMenuAsync (juce::PopupMenu::Options(), [sp = juce::Component::SafePointer<PanellAssaig> (this), i, tall] (int r)
            {
                if (sp == nullptr || r <= 0) return;
                auto& v = sp->dades.parts;
                if (i >= (int) v.size()) return;
                if (r >= 10) v[(size_t) i].nom = noms[r - 10];
                else if (r == 1)
                {
                    auto nova = v[(size_t) i];
                    nova.ini = tall;
                    v[(size_t) i].fi = tall;
                    v.insert (v.begin() + i + 1, nova);
                }
                else if (r == 2 && i + 1 < (int) v.size())
                {
                    v[(size_t) i].fi = v[(size_t) i + 1].fi;
                    v.erase (v.begin() + i + 1);
                }
                sp->desaDades();
                sp->posaEstat ("Estructura desada."_ca, -1.0f);
                sp->repaint();
            });
        }

        // ---- la feina llarga (al fil a part) ----
        static void posta (juce::Component::SafePointer<PanellAssaig> sp, std::function<void (PanellAssaig&)> f)
        {
            juce::MessageManager::callAsync ([sp, f = std::move (f)] { if (sp != nullptr) f (*sp); });
        }
        static void estatDes (juce::Component::SafePointer<PanellAssaig> sp, int gen, Treballador& fe, juce::String t, float p)
        {
            if (fe.generacio.load() != gen) return;
            posta (sp, [t, p] (PanellAssaig& x) { x.posaEstat (t, p); });
        }
        static std::shared_ptr<as::So> llegeixSo (const juce::File& f, double maxSeg = 900.0)
        {
            juce::AudioFormatManager fm;
            fm.registerBasicFormats();
            std::unique_ptr<juce::AudioFormatReader> rd (fm.createReaderFor (f));
            if (rd == nullptr || rd->sampleRate <= 0.0 || rd->lengthInSamples <= 0) return nullptr;
            const auto n = (int) std::min<juce::int64> (rd->lengthInSamples, (juce::int64) (maxSeg * rd->sampleRate));
            juce::AudioBuffer<float> b ((int) juce::jmin (2u, rd->numChannels), n);
            if (! rd->read (&b, 0, n, 0, true, true)) return nullptr;
            auto s = std::make_shared<as::So>();
            s->fs = rd->sampleRate;
            s->L.assign (b.getReadPointer (0), b.getReadPointer (0) + n);
            if (b.getNumChannels() > 1) s->R.assign (b.getReadPointer (1), b.getReadPointer (1) + n);
            return s;
        }
        static bool desaFlac (const as::So& s, const juce::File& f)
        {
            juce::FlacAudioFormat flac;
            std::unique_ptr<juce::OutputStream> os = f.createOutputStream();
            if (os == nullptr) return false;
            const int nc = s.R.empty() ? 1 : 2;
            auto w = flac.createWriterFor (os, juce::AudioFormatWriterOptions {}.withSampleRate (s.fs).withNumChannels (nc).withBitsPerSample (16));
            if (w == nullptr) return false;
            const float* ch[2] = { s.L.data(), nc > 1 ? s.R.data() : nullptr };
            return w->writeFromFloatArrays (ch, nc, (int) s.mida());
        }

        static void feinaCarrega (juce::Component::SafePointer<PanellAssaig> sp, Treballador& fe, juce::File f, int gen)
        {
            auto mixS = llegeixSo (f);
            if (fe.generacio.load() != gen) return;
            if (mixS == nullptr) { estatDes (sp, gen, fe, "No s'ha pogut llegir la cançó"_ca, -1.0f); return; }
            // l'ona (per dibuixar-la): el pic de cada tros
            std::vector<float> pics (16000, 0.0f);
            {
                const size_t n = mixS->mida();
                for (size_t i = 0; i < n; ++i)
                {
                    const size_t b = i * pics.size() / n;
                    const float v = std::max (std::fabs (mixS->L[i]), mixS->R.empty() ? 0.0f : std::fabs (mixS->R[i]));
                    if (v > pics[b]) pics[b] = v;
                }
            }
            const auto dir = carpetaDe (f);
            dir.createDirectory();
            dir.setLastModificationTime (juce::Time::getCurrentTime());
            dir.getChildFile ("canco.txt").replaceWithText (f.getFullPathName());
            as::Dades d;
            const auto fj = dir.getChildFile ("dades.json");
            if (! (fj.existsAsFile() && as::deJson (fj.loadFileAsString().toStdString(), d)))
            {
                estatDes (sp, gen, fe, "Buscant els acords, el tempo i les parts…"_ca, 0.05f);
                std::vector<float> mono (mixS->mida());
                for (size_t i = 0; i < mono.size(); ++i) mono[i] = mixS->R.empty() ? mixS->L[i] : 0.5f * (mixS->L[i] + mixS->R[i]);
                const auto a = mibase::lector::analitza (mono.data(), mono.size(), mixS->fs, [&] (float p)
                {
                    estatDes (sp, gen, fe, "Buscant els acords, el tempo i les parts…"_ca, 0.05f + 0.9f * p);
                    return fe.generacio.load() == gen && ! fe.threadShouldExit();
                });
                if (fe.generacio.load() != gen) return;
                d = as::deAnalisi (a);
                if (d.correcte) fj.replaceWithText (u8 (as::aJson (d)));
            }
            std::shared_ptr<const as::So> mixC = mixS;
            posta (sp, [mixC, d, pics, gen] (PanellAssaig& x) { x.rebCanco (mixC, d, pics, gen); });

            // els instruments: els recordats o, si hi ha separador, se separen ara
            std::array<std::shared_ptr<const as::So>, 4> st;
            bool tots = true;
            for (int i = 0; i < 4; ++i)
            {
                const auto ff = dir.getChildFile (juce::String (fitxersStem[i]) + ".flac");
                st[(size_t) i] = ff.existsAsFile() ? llegeixSo (ff) : nullptr;
                tots = tots && st[(size_t) i] != nullptr;
            }
            if (fe.generacio.load() != gen) return;
            if (! tots)
            {
                juce::String avis;
                if (! separa (sp, fe, gen, *mixS, st, avis))
                {
                    posta (sp, [avis, gen] (PanellAssaig& x) { if (x.feina.generacio.load() == gen) { x.estatStems = 3; x.posaEstat (avis, -1.0f); x.actualitzaBotons(); } });
                    return;
                }
                for (int i = 0; i < 4; ++i) desaFlac (*st[(size_t) i], dir.getChildFile (juce::String (fitxersStem[i]) + ".flac"));
                netejaAntigues();
            }
            posta (sp, [st, gen] (PanellAssaig& x) { x.rebStems (st, gen); });
        }

        /** MibaseSeparador amb la sortida en estèreo i a 44,1 kHz. */
        static bool separa (juce::Component::SafePointer<PanellAssaig> sp, Treballador& fe, int gen, const as::So& mixS,
                            std::array<std::shared_ptr<const as::So>, 4>& st, juce::String& avis)
        {
           #if JUCE_WINDOWS
            const bool potGpu = true;
           #else
            const bool potGpu = false;
           #endif
            juce::File model;
            bool gpu = false;
            const bool rof = descarregues::usaRoformer();   // 1.147
            if (rof) model = descarregues::modelRoformer();
            else if (potGpu && descarregues::modelGpu().getSize() > 150000000 && descarregues::separadorAlCostat (true)) { model = descarregues::modelGpu(); gpu = true; }
            else if (descarregues::modelCpu().getSize() > 50000000 && descarregues::separadorAlCostat (false)) model = descarregues::modelCpu();
            if (model == juce::File())
            {
                avis = "Per separar els instruments cal el model del separador: baixa'l a Fitxer → Descàrregues essencials."_ca;
                return false;
            }
            estatDes (sp, gen, fe, "Separant els instruments…"_ca, 0.0f);
            const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("Mibase Assaig")
                                 .getChildFile (juce::String (juce::Time::currentTimeMillis()));
            dir.createDirectory();
            struct Neteja { juce::File d; ~Neteja() { d.deleteRecursively(); } } neteja { dir };
            // l'entrada: estèreo intercalat a 44,1 kHz
            {
                const size_t n = mixS.mida();
                const size_t n44 = (size_t) ((double) n * 44100.0 / mixS.fs);
                std::vector<float> inter (n44 * 2);
                for (int ch = 0; ch < 2; ++ch)
                {
                    const auto& x = ch == 0 || mixS.R.empty() ? mixS.L : mixS.R;
                    if (std::abs (mixS.fs - 44100.0) < 1.0) for (size_t i = 0; i < n44; ++i) inter[i * 2 + (size_t) ch] = x[i];
                    else
                    {
                        std::vector<float> y (n44);
                        juce::LagrangeInterpolator li;
                        li.process (mixS.fs / 44100.0, x.data(), y.data(), (int) n44, (int) n, 0);
                        for (size_t i = 0; i < n44; ++i) inter[i * 2 + (size_t) ch] = y[i];
                    }
                }
                juce::FileOutputStream out (dir.getChildFile ("entrada.f32"));
                if (! out.openedOk() || ! out.write (inter.data(), inter.size() * sizeof (float))) { avis = "No s'ha pogut escriure el fitxer temporal"_ca; return false; }
            }
            const auto exe = juce::File::getSpecialLocation (juce::File::currentExecutableFile);
           #if JUCE_WINDOWS
            const auto sep = rof ? descarregues::programaRoformer() : exe.getSiblingFile (gpu ? "MibaseSeparadorGPU.exe" : "MibaseSeparador.exe");
           #else
            const auto sep = rof ? descarregues::programaRoformer() : exe.getSiblingFile (gpu ? "MibaseSeparadorGPU" : "MibaseSeparador");
           #endif
            const int fils = juce::jlimit (1, 4, juce::SystemStats::getNumCpus() - 2);
            juce::ChildProcess p;
            if (! p.start (juce::StringArray { sep.getFullPathName(), model.getFullPathName(), dir.getChildFile ("entrada.f32").getFullPathName(),
                                               dir.getFullPathName(), juce::String (fils), "estereo" }, juce::ChildProcess::wantStdOut))
            {
                avis = "No s'ha pogut engegar el separador d'instruments"_ca;
                return false;
            }
            { const std::lock_guard<std::mutex> l (fe.mp); fe.proces = &p; }
            std::string linia;
            char buf[512];
            for (;;)
            {
                const int n = p.readProcessOutput (buf, sizeof (buf));
                if (n <= 0) { if (! p.isRunning()) break; juce::Thread::sleep (50); if (fe.generacio.load() != gen || fe.threadShouldExit()) break; continue; }
                for (int i = 0; i < n; ++i)
                {
                    if (buf[i] != '\n') { linia += buf[i]; continue; }
                    if (linia.rfind ("PROGRES ", 0) == 0) estatDes (sp, gen, fe, "Separant els instruments…"_ca, (float) std::atof (linia.c_str() + 8));
                    linia.clear();
                }
            }
            { const std::lock_guard<std::mutex> l (fe.mp); fe.proces = nullptr; }
            if (fe.generacio.load() != gen || fe.threadShouldExit()) { p.kill(); return false; }
            p.waitForProcessToFinish (5000);
            if (p.getExitCode() != 0 || ! dir.getChildFile ("drums.f32").existsAsFile())
            {
                avis = "El separador d'instruments ha fallat (codi "_ca + juce::String ((int) p.getExitCode()) + ")";
                return false;
            }
            auto llegeixF32 = [&] (const char* nom) -> std::shared_ptr<as::So>
            {
                juce::MemoryBlock mb;
                if (! dir.getChildFile (juce::String (nom) + ".f32").loadFileAsData (mb)) return nullptr;
                const auto* x = (const float*) mb.getData();
                const size_t n = mb.getSize() / (2 * sizeof (float));
                auto s = std::make_shared<as::So>();
                s->fs = 44100.0;
                s->L.resize (n); s->R.resize (n);
                for (size_t i = 0; i < n; ++i) { s->L[i] = x[2 * i]; s->R[i] = x[2 * i + 1]; }
                return s;
            };
            for (int i = 0; i < 4; ++i) st[(size_t) i] = llegeixF32 (fitxersStem[i]);
            // amb el model de 6 instruments, la guitarra i el piano van amb «la resta»
            if (auto resta = std::const_pointer_cast<as::So> (st[3]); resta != nullptr)
                for (const char* extra : { "guitar", "piano" })
                    if (auto e = llegeixF32 (extra); e != nullptr)
                        for (size_t i = 0; i < std::min (e->mida(), resta->mida()); ++i) { resta->L[i] += e->L[i]; resta->R[i] += e->R[i]; }
            for (auto& s : st) if (s == nullptr) { avis = "Al separador li ha faltat algun instrument"_ca; return false; }
            return true;
        }

        // ---- els resultats (fil de missatges) ----
        void rebCanco (std::shared_ptr<const as::So> m, const as::Dades& d, const std::vector<float>& p, int gen)
        {
            if (feina.generacio.load() != gen) return;
            mix = std::move (m);
            dades = d;
            pics = p;
            v0 = 0.0; v1 = durada();
            originals = {};
            originals.so[as::Mescla] = mix;
            servei.assaig().posaVersio (as::fesVersio (originals, 1.0, 0));
            servei.assaig().vesA (0.0);
            estatStems = 1;
            posaEstat (dades.correcte ? "Llest. Espai per fer-la sonar; arrossega per la regla per fer un bucle."_ca : "No s'han trobat els acords (però es pot escoltar)"_ca, -1.0f);
            actualitzaBotons();
            repaint();
        }
        void rebStems (const std::array<std::shared_ptr<const as::So>, 4>& st, int gen)
        {
            if (feina.generacio.load() != gen) return;
            stems = st;
            for (int i = 0; i < 4; ++i) originals.so[(size_t) i + 1] = st[(size_t) i];
            estatStems = 2;
            if (std::abs (vel - 1.0) < 1e-6 && semi == 0) servei.assaig().posaVersio (as::fesVersio (originals, 1.0, 0));
            else canviaVersio (vel, semi, true);
            posaEstat ("Instruments separats: silencia'ls (M) o deixa'ls sols (S)."_ca, -1.0f);
            aplicaGuanys();
            actualitzaBotons();
            repaint();
        }

        void canviaVersio (double v, int st, bool forca = false)
        {
            if (mix == nullptr) return;
            if (! forca && std::abs (v - vel) < 1e-6 && st == semi) return;
            vel = v; semi = st;
            const int g = ++genVersio;
            const auto o = originals;
            if (std::abs (v - 1.0) < 1e-6 && st == 0) { servei.assaig().posaVersio (as::fesVersio (o, 1.0, 0)); repaint(); return; }
            posaEstat ("Preparant "_ca + juce::String (juce::roundToInt (v * 100.0)) + " %" + (st != 0 ? ", " + juce::String (st) + " st" : juce::String()) + "…", 0.0f);
            juce::Component::SafePointer<PanellAssaig> sp (this);
            auto* fe = &feina;
            const int gen = feina.generacio.load();
            feina.afegeix ([sp, fe, o, v, st, g, gen]
            {
                auto ve = as::fesVersio (o, v, st, [&] (float p)
                {
                    if (fe->generacio.load() != gen) return false;
                    posta (sp, [p, g] (PanellAssaig& x) { if (x.genVersio == g) x.progres = p; });
                    return ! fe->threadShouldExit();
                });
                if (ve == nullptr || fe->generacio.load() != gen) return;
                posta (sp, [ve, g] (PanellAssaig& x)
                {
                    if (x.genVersio != g) return;
                    x.servei.assaig().posaVersio (ve);
                    x.posaEstat ("A punt."_ca, -1.0f);
                });
            });
            repaint();
        }

        // ---- transport ----
        void commutaPlay()
        {
            auto& r = servei.assaig();
            if (mix == nullptr) return;
            if (r.sonant()) r.para();
            else
            {
                if (r.posicio() >= durada() - 0.05) r.vesA (bucleActiu && bucleFi > bucleIni ? bucleIni : 0.0);
                r.toca();
            }
            actualitzaBotons();
        }
        void alPrincipi() { servei.assaig().vesA (bucleActiu && bucleFi > bucleIni ? bucleIni : 0.0); }
        void aplicaBucle()
        {
            if (bucleActiu && bucleFi > bucleIni + 0.05) servei.assaig().posaBucle (bucleIni, bucleFi);
            else servei.assaig().posaBucle (0.0, 0.0);
            btBucle.setToggleState (bucleActiu && bucleFi > bucleIni, juce::dontSendNotification);
            repaint();
        }
        void aplicaGuanys()
        {
            bool algunSolo = false;
            for (auto& s : stem) algunSolo = algunSolo || s.s;
            for (int i = 0; i < 4; ++i)
            {
                const auto& s = stem[(size_t) i];
                const float g = algunSolo ? (s.s ? 1.0f : 0.0f) : (s.m ? 0.0f : 1.0f);
                servei.assaig().guany[(size_t) i + 1].store (estatStems == 2 ? g : 1.0f);
                stem[(size_t) i].mut.setToggleState (s.m, juce::dontSendNotification);
                stem[(size_t) i].solo.setToggleState (s.s, juce::dontSendNotification);
            }
            repaint (zStems);
        }
        void actualitzaBotons()
        {
            const bool hi = mix != nullptr;
            btPlay.setEnabled (hi);
            btInici.setEnabled (hi);
            btBucle.setEnabled (hi && dades.correcte);
            pomVel.setEnabled (hi);
            pomSemi.setEnabled (hi);
            btPlay.setButtonText (servei.assaig().sonant() ? "Para" : "Sona");
            btPlay.setToggleState (servei.assaig().sonant(), juce::dontSendNotification);
            for (auto& s : stem) { s.mut.setEnabled (estatStems == 2); s.solo.setEnabled (estatStems == 2); }
        }
        void posaEstat (const juce::String& t, float p) { estat = t; progres = p; repaint (zEstat); }
        void obreDialeg()
        {
            chooser = std::make_unique<juce::FileChooser> ("Tria una cançó"_ca, juce::File::getSpecialLocation (juce::File::userMusicDirectory), "*.mp3;*.wav;*.flac;*.aif;*.aiff;*.ogg;*.m4a");
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                  [sp = juce::Component::SafePointer<PanellAssaig> (this)] (const juce::FileChooser& c)
                                  { if (sp != nullptr && c.getResult().existsAsFile()) sp->carrega (c.getResult()); });
        }
        void timerCallback() override
        {
            auto& r = servei.assaig();
            const double t = r.posicio();
            if (r.sonant() != eraSonant) { eraSonant = r.sonant(); actualitzaBotons(); }
            // si el capçal surt de la vista (amb zoom), la vista el segueix
            if (r.sonant() && v1 > v0 && (t > v1 || t < v0) && durada() > 0.0)
            {
                const double llarg = v1 - v0;
                v0 = juce::jlimit (0.0, juce::jmax (0.0, durada() - llarg), t - llarg * 0.1);
                v1 = v0 + llarg;
            }
            if (std::abs (t - posAnt) > 1e-4 || r.sonant()) { posAnt = t; repaint (zTaula); }
            if (progres >= 0.0f) repaint (zEstat);
        }

        // ---- dibuix ----
        double durada() const { return mix != nullptr && mix->fs > 0.0 ? (double) mix->mida() / mix->fs : 0.0; }
        float xDeT (double t) const
        {
            const double a = v0, b = v1 > v0 ? v1 : juce::jmax (1.0, durada());
            return (float) zTaula.getX() + (float) ((t - a) / (b - a)) * (float) zTaula.getWidth();
        }
        double tDeX (float x) const
        {
            const double a = v0, b = v1 > v0 ? v1 : juce::jmax (1.0, durada());
            return a + (double) (x - (float) zTaula.getX()) / (double) zTaula.getWidth() * (b - a);
        }
        juce::Rectangle<int> filaStem (int i) const { return zStems.withTrimmedTop (34).withHeight (56).translated (0, i * 62); }

        void pintaTaula (juce::Graphics& g)
        {
            const auto zt = zTaula.toFloat();
            g.setColour (juce::Colour (0xff111115));
            g.fillRoundedRectangle (zt.expanded (4.0f), 6.0f);
            if (mix == nullptr)
            {
                g.setColour (tema::suau);
                g.setFont (dibuix::lletra (15.0f));
                g.drawFittedText ("Arrossega aquí una cançó (mp3, wav, flac…) des de l'Explorador o la Biblioteca, o clica per triar-ne una.\n"
                                  "Mibase en treu els acords, el tempo i les parts, i separa la bateria, el baix, la veu i la resta."_ca,
                                  zTaula.reduced (40), juce::Justification::centred, 4);
                return;
            }
            g.saveState();
            g.reduceClipRegion (zTaula);
            // el bucle, de dalt a baix
            if (bucleFi > bucleIni)
            {
                const float a = xDeT (bucleIni), b = xDeT (bucleFi);
                g.setColour (tema::accent.withAlpha (bucleActiu ? 0.13f : 0.05f));
                g.fillRect (juce::Rectangle<float> (a, zt.getY(), b - a, zt.getHeight()));
                g.setColour (tema::accent.withAlpha (bucleActiu ? 0.9f : 0.35f));
                g.fillRect (juce::Rectangle<float> (a, (float) zRegla.getY(), b - a, (float) zRegla.getHeight()).reduced (0.0f, 4.0f));
            }
            // les parts
            for (const auto& p : dades.parts)
            {
                auto r = juce::Rectangle<float> (xDeT (p.ini), (float) zParts.getY(), xDeT (p.fi) - xDeT (p.ini), (float) zParts.getHeight()).reduced (1.0f, 1.0f);
                const auto c = colorPart (p);
                g.setColour (c.withAlpha (0.30f));
                g.fillRoundedRectangle (r, 4.0f);
                g.setColour (c);
                g.drawRoundedRectangle (r, 4.0f, 1.0f);
                g.setColour (tema::text);
                g.setFont (dibuix::lletra (11.5f, true));
                g.drawText (u8 (p.nom), r.reduced (5.0f, 0.0f), juce::Justification::centredLeft, true);
            }
            // els acords (transportats si cal)
            for (const auto& a : dades.acords)
            {
                auto r = juce::Rectangle<float> (xDeT (a.ini), (float) zAcords.getY(), xDeT (a.fi) - xDeT (a.ini), (float) zAcords.getHeight()).reduced (1.0f, 1.0f);
                if (r.getRight() < zt.getX() || r.getX() > zt.getRight()) continue;
                g.setColour (tema::superficie);
                g.fillRoundedRectangle (r, 4.0f);
                g.setColour (tema::linia);
                g.drawRoundedRectangle (r, 4.0f, 1.0f);
                g.setColour (tema::text);
                g.setFont (dibuix::lletra (r.getWidth() > 36.0f ? 14.0f : 11.0f, true));
                g.drawText (u8 (as::ambSostinguts (a.nom, semi)), r.reduced (4.0f, 0.0f), juce::Justification::centredLeft, true);
            }
            // la regla de compassos
            {
                const auto& c = dades.compassos;
                const double pxCompas = c.size() > 2 ? (double) (xDeT (c[1]) - xDeT (c[0])) : 100.0;
                const int pas = pxCompas >= 26.0 ? 1 : (pxCompas >= 13.0 ? 2 : (pxCompas >= 6.0 ? 4 : 8));
                g.setFont (dibuix::lletra (10.0f, true));
                for (size_t k = 0; k + 1 < c.size(); ++k)
                {
                    const float x = xDeT (c[k]);
                    g.setColour (tema::linia.withAlpha (k % 4 == 0 ? 0.9f : 0.45f));
                    g.drawVerticalLine ((int) x, (float) zRegla.getY(), (float) zOna.getBottom());
                    if (k % (size_t) pas == 0)
                    {
                        g.setColour (tema::textMig);
                        g.drawText (juce::String ((int) k + 1), juce::Rectangle<float> (x + 3.0f, (float) zRegla.getY(), 30.0f, (float) zRegla.getHeight()), juce::Justification::centredLeft);
                    }
                }
            }
            // l'ona
            if (! pics.empty())
            {
                const auto zo = zOna.toFloat().reduced (0.0f, 6.0f);
                const float mig = zo.getCentreY(), alt = zo.getHeight() * 0.5f;
                const double dur = durada();
                g.setColour (tema::accent.withAlpha (0.55f));
                for (int x = zOna.getX(); x < zOna.getRight(); ++x)
                {
                    const double ta = tDeX ((float) x), tb = tDeX ((float) x + 1.0f);
                    if (tb < 0.0 || ta > dur) continue;
                    size_t ia = (size_t) juce::jlimit (0.0, (double) pics.size() - 1.0, ta / dur * (double) pics.size());
                    size_t ib = (size_t) juce::jlimit ((double) ia + 1.0, (double) pics.size(), tb / dur * (double) pics.size());
                    float v = 0.0f;
                    for (size_t i = ia; i < ib; ++i) v = juce::jmax (v, pics[i]);
                    const float h = juce::jmin (1.0f, v) * alt;
                    g.fillRect ((float) x, mig - h, 1.0f, juce::jmax (1.0f, 2.0f * h));
                }
            }
            // el capçal
            {
                const float x = xDeT (servei.assaig().posicio());
                g.setColour (tema::text);
                g.fillRect (x - 1.0f, zt.getY(), 2.0f, zt.getHeight());
            }
            g.restoreState();
            // el compàs i l'acord d'ara, en gran
            const double t = servei.assaig().posicio();
            const int k = as::compasA (dades, t);
            juce::String ara;
            for (const auto& a : dades.acords) if (t >= a.ini && t < a.fi) ara = u8 (as::ambSostinguts (a.nom, semi));
            g.setColour (tema::text);
            g.setFont (dibuix::lletra (13.0f, true));
            g.drawText ((k >= 0 ? "Compàs "_ca + juce::String (k + 1) : juce::String()) + (ara.isNotEmpty() ? "   ·   "_ca + ara : juce::String()),
                        zCap.reduced (14, 8).removeFromRight (260), juce::Justification::centredRight);
        }

        void pintaStems (juce::Graphics& g)
        {
            g.setColour (tema::suau);
            g.setFont (dibuix::lletra (11.0f, true));
            g.drawText ("INSTRUMENTS"_ca, zStems.withHeight (28), juce::Justification::centredLeft);
            for (int i = 0; i < 4; ++i)
            {
                auto r = filaStem (i).toFloat();
                const auto c = colorFont (i + 1);
                const auto& s = stem[(size_t) i];
                bool algunSolo = false;
                for (auto& x : stem) algunSolo = algunSolo || x.s;
                const bool sona = estatStems != 2 || (algunSolo ? s.s : ! s.m);
                g.setColour (tema::superficie.withAlpha (sona ? 1.0f : 0.5f));
                g.fillRoundedRectangle (r, 6.0f);
                g.setColour (c.withAlpha (sona ? 1.0f : 0.35f));
                g.fillRoundedRectangle (r.withWidth (5.0f), 2.0f);
                g.setColour (sona ? tema::text : tema::suau);
                g.setFont (dibuix::lletra (14.0f, true));
                g.drawText (u8 (as::nomFont (i + 1)), r.withTrimmedLeft (14.0f).withTrimmedRight (84.0f), juce::Justification::centredLeft);
            }
            juce::String peu;
            if (estatStems == 1) peu = "Separant…"_ca;
            else if (estatStems == 3) peu = "Sense separar: se sent la cançó sencera"_ca;
            else if (estatStems == 0 && mix == nullptr) peu = {};
            g.setColour (tema::suau);
            g.setFont (dibuix::lletra (11.0f));
            g.drawFittedText (peu, zStems.withTrimmedTop (34 + 4 * 62).withHeight (40), juce::Justification::topLeft, 3);
        }

        ServeiAudio& servei;
        Treballador feina;
        juce::File fitxer;
        as::Dades dades;
        std::shared_ptr<const as::So> mix;
        std::array<std::shared_ptr<const as::So>, 4> stems;
        as::Versio originals;
        std::vector<float> pics;
        double vel = 1.0, v0 = 0.0, v1 = 0.0, bucleIni = 0.0, bucleFi = 0.0, posAnt = -1.0;
        int semi = 0, genVersio = 0, estatStems = 0, compasA0 = 0, compasA1 = 0;
        bool bucleActiu = false, arrossegantRegla = false, eraSonant = false;
        int vora = -1;   // 1.115: la vora de l'estructura que s'arrossega
        float progres = -1.0f;
        juce::String estat;
        std::array<Stem, 4> stem;
        juce::Rectangle<int> zCap, zEstat, zStems, zTaula, zParts, zAcords, zRegla, zOna;
        Boto btObre { "Obre una cançó..."_ca, dibuix::Icona::Obre, Boto::Estil::Secundari };
        Boto btPlay { "Sona", dibuix::Icona::Play, Boto::Estil::Tecla };
        Boto btInici { {}, dibuix::Icona::Principi, Boto::Estil::Secundari };
        Boto btBucle { "Bucle", dibuix::Icona::Bucle, Boto::Estil::Tecla };
        Pom pomVel { "Velocitat", 50.0, 100.0, 100.0, false, [] (double v) { return juce::String (juce::roundToInt (v / 5.0) * 5) + " %"; } };
        Pom pomSemi { "Transport", -6.0, 6.0, 0.0, true, [] (double v) { const int s = (int) std::lround (v); return (s > 0 ? "+" : "") + juce::String (s) + " st"; } };
        Pom pomVol { "Volum", 0.0, 1.0, 0.8, false, [] (double v) { return juce::String (juce::roundToInt (v * 100.0)) + " %"; } };
        std::unique_ptr<juce::FileChooser> chooser;
        juce::TooltipWindow tips { this, 600 };
    };

    class FinestraAssaig : public juce::DocumentWindow
    {
    public:
        FinestraAssaig (ServeiAudio& s, std::function<void()> enTancar)
            : juce::DocumentWindow ("Mode assaig", tema::fons, juce::DocumentWindow::allButtons), tancar (std::move (enTancar))
        {
            setUsingNativeTitleBar (true);
            auto* p = new PanellAssaig (s);
            setContentOwned (p, true);
            setResizable (true, true);
            setResizeLimits (900, 560, 3000, 2000);
            centreWithSize (getWidth(), getHeight());
            setVisible (true);
            quedaSobreMibase (*this);
            extractor::registraDesti (*this);   // el que s'hi deixa no ha d'anar a parar a l'estudi de sota
            p->grabKeyboardFocus();
        }
        void closeButtonPressed() override { juce::MessageManager::callAsync ([t = tancar] { t(); }); }
        bool keyPressed (const juce::KeyPress& k) override { return cridaTeclaGlobal (k); }
    private:
        std::function<void()> tancar;
    };
}

std::unique_ptr<juce::DocumentWindow> creaFinestraAssaig (ServeiAudio& servei, std::function<void()> enTancar)
{
    return std::make_unique<FinestraAssaig> (servei, std::move (enTancar));
}
