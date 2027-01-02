#include "FinestraGuitarraSola.h"
#include "Controls.h"
#include "Descarregues.h"
#include "Dibuix.h"
#include "FinestraFlotant.h"
#include "Tema.h"
#include "Text.h"
#include <mibase/AprenRitme.h>
#include <mibase/Bateria.h>
#include <mibase/EscoltaPart.h>
#include <juce_audio_formats/juce_audio_formats.h>

#include <atomic>
#include <mutex>
#include <thread>

namespace
{
    namespace gt = mibase::guitarra;
    constexpr double fsSep = 44100.0;

    juce::String S (const std::string& s) { return dibuix::utf8 (s); }
    juce::String minuts (double s)
    {
        const int t = juce::jmax (0, juce::roundToInt (s));
        return juce::String (t / 60) + ":" + juce::String (t % 60).paddedLeft ('0', 2);
    }
    juce::String quantTemps (double s)
    {
        if (s < 55.0) return juce::String (juce::jmax (5, juce::roundToInt (s / 5.0) * 5)) + " segons"_ca;
        const int m = juce::jmax (1, juce::roundToInt (s / 60.0));
        return juce::String (m) + (m == 1 ? " minut"_ca : " minuts"_ca);
    }

    /** Les guitarres ja separades: Documents\Mibase\Song Creator\Guitarres (les 30 últimes). */
    juce::File carpetaGuitarres() { return descarregues::carpetaSongCreator().getChildFile ("Guitarres"); }
    juce::File fitxerGuitarra (const mibase::cancons::Fitxa& f, double de, double fins)
    {
        const auto clau = S (f.fitxer) + "|" + juce::String (f.mida)
                        + (descarregues::usaRoformer() ? "|bsroformer" : "");   // 1.147: la de cada separador, a part
        return carpetaGuitarres().getChildFile (juce::String::toHexString (clau.hashCode64()) + "_" + juce::String (juce::roundToInt (de * 1000.0))
                                                + "_" + juce::String (juce::roundToInt (fins * 1000.0)) + ".wav");
    }
    void netejaGuitarres()
    {
        auto v = carpetaGuitarres().findChildFiles (juce::File::findFiles, false, "*.wav");
        std::sort (v.begin(), v.end(), [] (const juce::File& a, const juce::File& b) { return a.getLastModificationTime() > b.getLastModificationTime(); });
        for (int i = 30; i < v.size(); ++i) v[i].deleteFile();
    }

    using So = mibase::bateria::Mostra;

    /** Un tros d'un fitxer d'àudio, a 44,1 kHz i en estèreo. */
    std::shared_ptr<So> llegeix (const juce::File& f, double de, double fins)
    {
        juce::AudioFormatManager fm;
        fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (f));
        if (r == nullptr || r->sampleRate <= 0.0) return nullptr;
        const auto i0 = (juce::int64) std::llround (de * r->sampleRate);
        const auto n = std::min<juce::int64> ((juce::int64) std::llround ((fins - de) * r->sampleRate), r->lengthInSamples - i0);
        if (n < 64) return nullptr;
        juce::AudioBuffer<float> b (2, (int) n);
        b.clear();
        r->read (&b, 0, (int) n, i0, true, true);
        if (r->numChannels < 2) b.copyFrom (1, 0, b, 0, 0, (int) n);
        auto s = std::make_shared<So>();
        s->fs = fsSep;
        for (int ch = 0; ch < 2; ++ch)
        {
            auto& d = ch == 0 ? s->L : s->R;
            if (std::abs (r->sampleRate - fsSep) < 1.0) { d.assign (b.getReadPointer (ch), b.getReadPointer (ch) + n); continue; }
            d.resize ((size_t) ((double) n * fsSep / r->sampleRate));
            juce::LagrangeInterpolator li;
            li.process (r->sampleRate / fsSep, b.getReadPointer (ch), d.data(), (int) d.size(), (int) n, 0);
        }
        return s;
    }
    std::shared_ptr<So> talla (const So& s, double de, double fins)
    {
        auto t = std::make_shared<So>();
        t->fs = s.fs;
        const auto a = (size_t) juce::jlimit (0.0, (double) s.L.size(), de * s.fs), b = (size_t) juce::jlimit ((double) a, (double) s.L.size(), fins * s.fs);
        t->L.assign (s.L.begin() + (long) a, s.L.begin() + (long) b);
        t->R.assign (s.R.begin() + (long) a, s.R.begin() + (long) b);
        const size_t baixada = std::min (t->L.size() / 2, (size_t) (0.01 * s.fs));   // que no peti a les vores
        for (size_t i = 0; i < baixada; ++i)
        {
            const float g = (float) i / (float) baixada;
            for (auto* v : { &t->L, &t->R }) { (*v)[v->size() - 1 - i] *= g; if (a > 0) (*v)[i] *= g; }
        }
        return t;
    }
    float pic (const So& s)
    {
        float m = 0.0f;
        for (auto* v : { &s.L, &s.R }) for (float x : *v) m = std::max (m, std::abs (x));
        return m;
    }
    bool desaWav (const So& s, const juce::File& f)
    {
        f.getParentDirectory().createDirectory();
        const auto part = f.getSiblingFile (f.getFileNameWithoutExtension() + ".part");
        part.deleteFile();
        {
            std::unique_ptr<juce::OutputStream> os (part.createOutputStream());
            if (os == nullptr) return false;
            juce::WavAudioFormat wav;
            auto w = wav.createWriterFor (os, juce::AudioFormatWriterOptions().withSampleRate (s.fs).withNumChannels (2).withBitsPerSample (24));
            if (w == nullptr) return false;
            const float* c[2] = { s.L.data(), s.R.data() };
            if (! w->writeFromFloatArrays (c, 2, (int) s.L.size())) return false;
        }
        f.deleteFile();
        return part.moveFileTo (f);
    }
}

class FinestraGuitarraSola::Contingut : public juce::Component, private juce::Timer
{
public:
    Contingut (const mibase::cancons::Fitxa& x, int p, Connexions c) : f (x), con (std::move (c))
    {
        for (auto* b : { &btPart, &btSepara, &btEscolta, &btApren, &btPista }) addAndMakeVisible (*b);
        btPart.onClick = [this] { menuParts(); };
        btSepara.onClick = [this] { if (enMarxa) atura(); else separa(); };
        btEscolta.onClick = [this] { if (sonant) paraSo(); else fesSonar(); };
        btApren.onClick = [this] { apren(); };
        btPista.onClick = [this] { aPista(); };
        btPart.setTooltip ("La part de la cançó que vols separar"_ca);
        btEscolta.setTooltip ("Escolta la guitarra sola dels compassos triats (Espai)"_ca);
        btApren.setTooltip ("Treu el ritme o l'arpegi dels compassos triats i obre'l a l'editor per retocar-lo i desar-lo a «Meus»"_ca);
        btPista.setTooltip ("Posa la guitarra dels compassos triats en una pista nova del projecte"_ca);
        numCompassos = f.seccions.empty() ? (int) f.compassos.size() - 1 : f.seccions.back().compasFi;
        baixada.enAcabar = [this] (bool be, const juce::File&)
        {
            if (be) separa();
            else { avis = "No s'ha pogut baixar el model. Torna-ho a provar"_ca; actualitza(); }
        };
        posaPart (p);
        setSize (760, 360);
        startTimerHz (15);
    }
    ~Contingut() override
    {
        atura();
        if (fil.joinable()) fil.join();
        if (sonant && con.escolta) con.escolta (nullptr);
    }

    void jaNoSona() { sonant = false; actualitza(); }

    bool keyPressed (const juce::KeyPress& k) override
    {
        if (k == juce::KeyPress::spaceKey) { if (so != nullptr) { if (sonant) paraSo(); else fesSonar(); } return true; }
        return false;
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (16);
        r.removeFromTop (28);
        auto dalt = r.removeFromTop (32);
        btSepara.setBounds (dalt.removeFromRight (190));
        dalt.removeFromRight (10);
        btPart.setBounds (dalt.removeFromLeft (juce::jmin (330, dalt.getWidth())));
        r.removeFromTop (10);
        auto baix = r.removeFromBottom (34);
        for (auto [b, w] : { std::pair<Boto*, int> { &btEscolta, 150 }, { &btApren, 240 }, { &btPista, 200 } })
        {
            b->setBounds (baix.removeFromLeft (w));
            baix.removeFromLeft (8);
        }
        r.removeFromBottom (10);
        zAvis = r.removeFromBottom (36);
        r.removeFromBottom (6);
        zOna = r;
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (tema::fons);
        auto r = getLocalBounds().reduced (16);
        g.setColour (tema::text);
        g.setFont (dibuix::lletra (16.0f, true));
        g.drawText (S (f.meta.titol) + (f.meta.grup.empty() ? juce::String() : " · "_ca + S (f.meta.grup)), r.removeFromTop (24), juce::Justification::centredLeft, true);

        g.setColour (tema::superficie);
        g.fillRoundedRectangle (zOna.toFloat(), 6.0f);
        if (enMarxa || baixada.enMarxa()) pintaProgres (g);
        else if (so == nullptr)
        {
            g.setColour (tema::suau);
            g.setFont (dibuix::lletra (14.0f));
            g.drawFittedText (f.compassos.size() < 2 ? "Aquesta cançó es va analitzar amb una versió antiga: prem «Torna a analitzar» a la fitxa i torna aquí"_ca
                              : "Tria la part on la guitarra es distingeix millor i prem «Separa la guitarra».\nTrigarà uns "_ca + quantTemps (segonsEsperats()) + ".",
                              zOna.reduced (20), juce::Justification::centred, 3);
        }
        else pintaOna (g);

        g.setColour (avis.isNotEmpty() ? tema::textMig : tema::suau);
        g.setFont (dibuix::lletra (13.0f));
        g.drawFittedText (avis.isNotEmpty() ? avis : so != nullptr ? "Arrossega sobre l'ona per triar uns compassos. Si hi ha dues guitarres surten juntes: tria els compassos on se senti més neta."_ca : juce::String(),
                          zAvis, juce::Justification::centredLeft, 2);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        grabKeyboardFocus();
        ancora = -1;
        if (so == nullptr || enMarxa || ! zOna.contains (e.getPosition())) return;
        ancora = compasA (e.x);
        tria (ancora, ancora + 1);
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (ancora < 0) return;
        const int k = compasA (e.x);
        tria (std::min (ancora, k), std::max (ancora, k) + 1);
    }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (so != nullptr && ! enMarxa && zOna.contains (e.getPosition())) tria (cIni, cFi);
    }

private:
    double seg (int k) const { return mibase::cancons::segonsCompas (f, k); }
    double iniciTros() const { return part < 0 ? 0.0 : seg (cIni); }   // tota la cançó, des del principi del fitxer
    double fiTros() const { return seg (cFi); }
    // al processador, més o menys el que dura la cançó i una mica més d'engegada (mesurat a la 1.35: uns 5 minuts per cançó)
    double segonsEsperats() const { return 12.0 + 1.3 * (fiTros() - iniciTros() + 3.0); }

    juce::String nomPart (int p) const
    {
        if (p < 0) return "Tota la cançó"_ca;
        const auto& s = f.seccions[(size_t) p];
        return S (s.nom) + " · compassos "_ca + juce::String (s.compasIni + 1) + "-" + juce::String (s.compasFi);
    }
    juce::String durada (int p) const
    {
        return p < 0 ? minuts (seg (numCompassos)) : minuts (seg (f.seccions[(size_t) p].compasFi) - seg (f.seccions[(size_t) p].compasIni));
    }

    void posaPart (int p)
    {
        paraSo();
        part = p >= 0 && p < (int) f.seccions.size() ? p : -1;
        cIni = part < 0 ? 0 : f.seccions[(size_t) part].compasIni;
        cFi = part < 0 ? juce::jmax (1, numCompassos) : f.seccions[(size_t) part].compasFi;
        triaIni = cIni; triaFi = cFi;
        so = nullptr;
        avis = {};
        // ja separada un altre dia? (la part, o la cançó sencera)
        if (const auto x = fitxerGuitarra (f, iniciTros(), fiTros()); x.existsAsFile()) so = llegeix (x, 0.0, 1.0e5);
        else if (part >= 0)
            if (const auto tot = fitxerGuitarra (f, 0.0, seg (numCompassos)); tot.existsAsFile()) so = llegeix (tot, iniciTros(), fiTros());
        fesCims();
        actualitza();
    }

    void menuParts()
    {
        juce::PopupMenu m;
        for (int i = 0; i < (int) f.seccions.size(); ++i) m.addItem (2 + i, nomPart (i) + "   (" + durada (i) + ")", true, i == part);
        m.addSeparator();
        m.addItem (1, nomPart (-1) + "   (" + durada (-1) + ")", true, part < 0);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (btPart), [sp = juce::Component::SafePointer<Contingut> (this)] (int r)
        {
            if (sp != nullptr && r > 0) sp->posaPart (r - 2);
        });
    }

    void actualitza()
    {
        const bool lliure = ! enMarxa && ! baixada.enMarxa();
        const bool pot = f.compassos.size() >= 2;
        btPart.setButtonText (nomPart (part) + "  (" + durada (part) + ")");
        btPart.setEnabled (lliure);
        btSepara.setButtonText (enMarxa ? "Atura"_ca : so != nullptr ? "Ja està separada"_ca : "Separa la guitarra"_ca);
        btSepara.setEnabled (enMarxa || (lliure && pot && so == nullptr));
        btEscolta.setButtonText (sonant ? "Atura"_ca : "Escolta-la"_ca);
        btEscolta.setIcona (sonant ? dibuix::Icona::Atura : dibuix::Icona::Play);
        const bool hiEs = lliure && so != nullptr;
        for (auto* b : { &btEscolta, &btApren, &btPista }) b->setEnabled (hiEs);
        btPista.setEnabled (hiEs && con.aPista != nullptr);
        repaint();
    }

    // ---- separar ----
    void separa()
    {
        avis = {};
        const auto orig = juce::File (S (f.fitxer));
        if (! f.origen.empty() || ! orig.existsAsFile())
        {
            avis = "No trobo el fitxer de la cançó: "_ca + S (f.fitxer);
            actualitza();
            return;
        }
        const bool rof = descarregues::usaRoformer();   // 1.147: si hi és, el BS-RoFormer (targeta gràfica)
        if (! rof && ! descarregues::separadorAlCostat (false)) { avis = "Falta el programa separador al costat de Mibase"_ca; actualitza(); return; }
        if (! rof && descarregues::modelCpu().getSize() <= 50000000)
        {
            juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, "Falta el model de 6 instruments"_ca,
                "Per separar la guitarra cal un model que encara no tens (uns 53 MB). Es baixa un sol cop."_ca, "Baixa'l"_ca, "Ara no"_ca, this,
                juce::ModalCallbackFunction::create ([sp = juce::Component::SafePointer<Contingut> (this)] (int r)
                {
                    if (sp == nullptr || r != 1) return;
                    if (! sp->baixada.comenca ("https://huggingface.co/datasets/Retrobear/demucs.cpp/resolve/main/ggml-model-htdemucs-6s-f16.bin",
                                               descarregues::modelCpu(), 50000000))
                        sp->avis = "No s'ha pogut començar la baixada"_ca;
                    sp->actualitza();
                }));
            return;
        }
        paraSo();
        if (fil.joinable()) fil.join();
        aturat = false;
        progres = 0.0f;
        enMarxa = true;
        inici = juce::Time::getMillisecondCounterHiRes();
        actualitza();
        fil = std::thread ([this, orig, de = iniciTros(), fins = fiTros(), sp = juce::Component::SafePointer<Contingut> (this)]
        {
            juce::String error;
            auto r = separaTros (orig, de, fins, error);
            if (r != nullptr && ! desaWav (*r, fitxerGuitarra (f, de, fins))) error = "La guitarra està separada, però no s'ha pogut desar al disc"_ca;
            if (r != nullptr) netejaGuitarres();
            juce::MessageManager::callAsync ([sp, r, error]
            {
                if (sp == nullptr) return;
                sp->enMarxa = false;
                sp->so = r;
                sp->avis = r == nullptr && sp->aturat ? "Aturat"_ca : error;
                if (r != nullptr && error.isEmpty() && pic (*r) < 0.01f) sp->avis = "Aquí gairebé no s'hi sent cap guitarra: prova una altra part"_ca;
                sp->fesCims();
                sp->actualitza();
            });
        });
    }

    std::shared_ptr<So> separaTros (const juce::File& orig, double de, double fins, juce::String& error)
    {
        const double context = 1.5, i0 = std::max (0.0, de - context);   // amb context, el separador ho fa millor
        const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("Mibase Guitarra")
                             .getChildFile (juce::String (juce::Time::currentTimeMillis()));
        dir.createDirectory();
        struct Neteja { juce::File d; ~Neteja() { d.deleteRecursively(); } } neteja { dir };
        const auto entrada = dir.getChildFile ("entrada.f32");
        {
            const auto x = llegeix (orig, i0, fins + context);
            if (x == nullptr) { error = "No es pot llegir el fitxer de la cançó"_ca; return nullptr; }
            std::vector<float> inter (std::max (x->L.size(), (size_t) fsSep) * 2, 0.0f);
            for (size_t i = 0; i < x->L.size(); ++i) { inter[2 * i] = x->L[i]; inter[2 * i + 1] = x->R[i]; }
            juce::FileOutputStream out (entrada);
            if (! out.openedOk() || ! out.write (inter.data(), inter.size() * sizeof (float))) { error = "No s'ha pogut escriure el fitxer temporal"_ca; return nullptr; }
        }
        const auto exe = juce::File::getSpecialLocation (juce::File::currentExecutableFile);
       #if JUCE_WINDOWS
        const auto sep = descarregues::usaRoformer() ? descarregues::programaRoformer() : exe.getSiblingFile ("MibaseSeparador.exe");
       #else
        const auto sep = descarregues::usaRoformer() ? descarregues::programaRoformer() : exe.getSiblingFile ("MibaseSeparador");
       #endif
        juce::ChildProcess p;
        {
            const std::lock_guard<std::mutex> l (mProces);
            if (aturat) return nullptr;
            if (! p.start (juce::StringArray { sep.getFullPathName(), (descarregues::usaRoformer() ? descarregues::modelRoformer() : descarregues::modelCpu()).getFullPathName(), entrada.getFullPathName(), dir.getFullPathName(),
                                               juce::String (juce::jlimit (1, 4, juce::SystemStats::getNumCpus() - 2)), "estereo" }, juce::ChildProcess::wantStdOut))
            {
                error = "No s'ha pogut engegar el separador"_ca;
                return nullptr;
            }
            proces = &p;
        }
        std::string linia;
        char buf[1];   // d'un en un: amb un tros més gran, s'espera a omplir-lo i el percentatge no avança
        while (! aturat)
        {
            const int n = p.readProcessOutput (buf, sizeof (buf));
            if (n <= 0) { if (! p.isRunning()) break; juce::Thread::sleep (50); continue; }
            for (int i = 0; i < n; ++i)
            {
                if (buf[i] != '\n') { linia += buf[i]; continue; }
                if (linia.rfind ("PROGRES ", 0) == 0) progres = (float) std::atof (linia.c_str() + 8);
                linia.clear();
            }
        }
        { const std::lock_guard<std::mutex> l (mProces); proces = nullptr; }
        if (aturat) { p.kill(); return nullptr; }
        p.waitForProcessToFinish (5000);
        juce::MemoryBlock mb;
        if (p.getExitCode() != 0 || ! dir.getChildFile ("guitar.f32").loadFileAsData (mb))
        {
            error = "El separador ha fallat (codi "_ca + juce::String ((int) p.getExitCode()) + ")"
                  + (descarregues::usaRoformer() ? ". Al menú del separador (Lector) pots tornar a triar el Demucs."_ca : juce::String());
            return nullptr;
        }
        const auto* x = (const float*) mb.getData();
        const size_t tot = mb.getSize() / (2 * sizeof (float)), a = std::min (tot, (size_t) std::llround ((de - i0) * fsSep)),
                     n = std::min (tot - a, (size_t) std::llround ((fins - de) * fsSep));
        auto s = std::make_shared<So>();
        s->fs = fsSep;
        s->L.resize (n); s->R.resize (n);
        for (size_t i = 0; i < n; ++i) { s->L[i] = x[2 * (a + i)]; s->R[i] = x[2 * (a + i) + 1]; }
        return s;
    }

    void atura()
    {
        aturat = true;
        const std::lock_guard<std::mutex> l (mProces);
        if (proces != nullptr) proces->kill();
    }

    // ---- escoltar, aprendre i portar ----
    void tria (int a, int b)
    {
        paraSo();
        triaIni = juce::jlimit (cIni, cFi - 1, a);
        triaFi = juce::jlimit (triaIni + 1, cFi, b);
        avis = {};
        actualitza();
    }
    // segons dins del tros separat (el primer compàs de tota la cançó agafa també el que hi ha abans)
    double deTria() const { return triaIni == cIni ? 0.0 : seg (triaIni) - iniciTros(); }
    double finsTria() const { return seg (triaFi) - iniciTros(); }

    void fesSonar()
    {
        if (so == nullptr || ! con.escolta) return;
        con.escolta (talla (*so, deTria(), finsTria()));
        sonant = true;
        iniciSo = juce::Time::getMillisecondCounterHiRes();
        actualitza();
    }
    void paraSo()
    {
        if (sonant && con.escolta) con.escolta (nullptr);
        sonant = false;
        actualitza();
    }

    void apren()
    {
        if (so == nullptr || enMarxa) return;
        paraSo();
        avis = "Escoltant els cops i les notes…"_ca;
        enMarxa = aprenent = true;
        inici = juce::Time::getMillisecondCounterHiRes();
        progres = 0.0f;
        aturat = false;
        actualitza();
        if (fil.joinable()) fil.join();
        std::vector<double> compassos;
        for (int k = triaIni; k <= triaFi; ++k) compassos.push_back (seg (k));
        const int num = juce::jlimit (1, 15, S (f.compas).upToFirstOccurrenceOf ("/", false, false).getIntValue());
        const int den = S (f.compas).fromFirstOccurrenceOf ("/", false, false).getIntValue() == 8 ? 8 : 4;
        const double de = compassos.front(), fins = compassos.back();
        const double tempo = 240.0 * num / den * (triaFi - triaIni) / std::max (0.1, fins - de);
        fil = std::thread ([this, compassos, num, den, de, fins, tempo, t = so, t0 = iniciTros(), sp = juce::Component::SafePointer<Contingut> (this)]
        {
            const double a = std::max (0.0, de - t0 - 0.1);
            const auto tros = talla (*t, a, fins - t0 + 0.1);
            std::vector<float> mono (tros->L.size());
            for (size_t i = 0; i < mono.size(); ++i) mono[i] = 0.5f * (tros->L[i] + tros->R[i]);
            auto r = gt::aprenRitme (mono, fsSep, t0 + a, de, fins, gt::graellaDeCompassos (compassos, num, den),
                                     [this] (double x) { progres = (float) x; return ! aturat.load(); });
            if (! r.bo && r.perQue.find ("quadren") != std::string::npos)
                r.perQue = "Els cops no quadren amb els compassos de la cançó. Prova uns altres compassos, on la guitarra se senti més neta, o mira a la fitxa si el tempo és bo.";
            juce::MessageManager::callAsync ([sp, r, tempo]
            {
                if (sp == nullptr) return;
                sp->enMarxa = sp->aprenent = false;
                sp->avis = {};
                sp->actualitza();
                if (sp->aturat) return;
                obreRitmeApres (r, tempo, sp->getScreenBounds(), sp->con.escolta, [sp] (const juce::String& s) { if (sp != nullptr) { sp->avis = s; sp->actualitza(); } });
            });
        });
    }

    void aPista()
    {
        if (so == nullptr || ! con.aPista) return;
        const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("Mibase Guitarra");
        const auto nom = juce::File::createLegalFileName ("Guitarra "_ca + S (f.meta.titol) + (part < 0 ? juce::String() : " "_ca + S (f.seccions[(size_t) part].nom)));
        const auto w = dir.getChildFile (nom + ".wav");
        if (! desaWav (*talla (*so, deTria(), finsTria()), w)) { avis = "No s'ha pogut escriure el fitxer"_ca; actualitza(); return; }
        avis = con.aPista (w);
        if (avis.isEmpty()) avis = "És en una pista nova, al cursor. La cançó va a "_ca + juce::String (f.bpm, 1).replaceCharacter ('.', ',') + " BPM."_ca;
        w.deleteFile();   // (el projecte ja en té la seva còpia)
        actualitza();
    }

    // ---- dibuix ----
    void fesCims()
    {
        cims.assign (800, 0.0f);
        if (so == nullptr || so->L.empty()) return;
        float m = 1.0e-4f;
        for (size_t i = 0; i < cims.size(); ++i)
        {
            const size_t a = i * so->L.size() / cims.size(), b = std::max (a + 1, (i + 1) * so->L.size() / cims.size());
            for (size_t j = a; j < b && j < so->L.size(); ++j) cims[i] = std::max ({ cims[i], std::abs (so->L[j]), std::abs (so->R[j]) });
            m = std::max (m, cims[i]);
        }
        for (auto& c : cims) c /= std::max (0.02f, m);
    }
    float xDe (double t) const { return (float) zOna.getX() + (float) (t / std::max (0.1, fiTros() - iniciTros())) * (float) zOna.getWidth(); }
    int compasA (int x) const
    {
        for (int k = cFi - 1; k > cIni; --k) if ((float) x >= xDe (seg (k) - iniciTros())) return k;
        return cIni;
    }

    void pintaOna (juce::Graphics& g)
    {
        const auto z = zOna.toFloat();
        const float x0 = xDe (deTria()), x1 = xDe (finsTria());
        g.setColour (tema::guitarra.withAlpha (0.13f));
        g.fillRect (x0, z.getY(), x1 - x0, z.getHeight());
        const float mig = z.getCentreY() + 8.0f, alt = z.getHeight() * 0.5f - 14.0f, w = z.getWidth() / (float) cims.size();
        for (size_t i = 0; i < cims.size(); ++i)
        {
            const float x = z.getX() + (float) i * w, h = std::max (0.5f, cims[i] * alt);
            g.setColour (x >= x0 && x < x1 ? tema::guitarra : tema::linia2);
            g.fillRect (x, mig - h, std::max (1.0f, w * 0.8f), 2.0f * h);
        }
        // els compassos (i, amb tota la cançó, el nom de cada part)
        g.setFont (dibuix::lletra (11.0f));
        const float ample = z.getWidth() / (float) std::max (1, cFi - cIni);
        const int cada = ample > 26.0f ? 1 : ample > 13.0f ? 2 : ample > 7.0f ? 4 : 8;
        for (int k = cIni; k < cFi; ++k)
        {
            const float x = xDe (seg (k) - iniciTros());
            juce::String t;
            if (part < 0) { for (auto& s : f.seccions) if (s.compasIni == k) t = S (s.nom); }
            else if ((k - cIni) % cada == 0) t = juce::String (k + 1);
            if (t.isEmpty() && cada > 2) continue;
            g.setColour (tema::linia2.withAlpha (t.isEmpty() ? 0.4f : 0.9f));
            g.drawVerticalLine ((int) x, z.getY(), z.getBottom());
            g.setColour (tema::suau);
            g.drawText (t, juce::Rectangle<float> (x + 3.0f, z.getY() + 2.0f, 90.0f, 14.0f), juce::Justification::centredLeft, true);
        }
        if (sonant)
        {
            const double t = deTria() + (juce::Time::getMillisecondCounterHiRes() - iniciSo) / 1000.0;
            g.setColour (tema::text);
            g.fillRect (xDe (std::min (t, finsTria())), z.getY(), 1.5f, z.getHeight());
        }
    }

    void pintaProgres (juce::Graphics& g)
    {
        const bool baixant = baixada.enMarxa();
        const float p = baixant ? (float) baixada.percentatge() / 100.0f : progres.load();
        auto z = zOna.reduced (40, 10);
        const auto barra = z.withSizeKeepingCentre (z.getWidth(), 10);
        g.setColour (tema::superficie2);
        g.fillRoundedRectangle (barra.toFloat(), 5.0f);
        g.setColour (tema::accent);
        g.fillRoundedRectangle (barra.toFloat().withWidth (juce::jmax (10.0f, (float) barra.getWidth() * juce::jlimit (0.0f, 1.0f, p))), 5.0f);
        g.setColour (tema::text);
        g.setFont (dibuix::lletra (15.0f, true));
        g.drawText (baixant ? "Baixant el model de 6 instruments"_ca : aprenent ? "Aprenent el ritme o l'arpegi"_ca : "Separant la guitarra: "_ca + nomPart (part),
                    barra.translated (0, -32).withHeight (24), juce::Justification::centred, true);
        const double fet = (juce::Time::getMillisecondCounterHiRes() - inici) / 1000.0;
        const double falta = p > 0.08f ? fet / p * (1.0 - p) : segonsEsperats() - fet;
        g.setColour (tema::suau);
        g.setFont (dibuix::lletra (13.0f));
        g.drawText (juce::String (juce::roundToInt (p * 100.0f)) + " %" + (baixant || aprenent ? juce::String() : falta > 3.0 ? "  ·  falten uns "_ca + quantTemps (falta) : "  ·  ja acaba"_ca),
                    barra.translated (0, 18).withHeight (20), juce::Justification::centred, true);
    }

    void timerCallback() override
    {
        if (sonant && juce::Time::getMillisecondCounterHiRes() - iniciSo > (finsTria() - deTria()) * 1000.0 + 150.0) { sonant = false; actualitza(); }
        if (sonant || enMarxa || baixada.enMarxa()) repaint();
    }

    const mibase::cancons::Fitxa f;
    Connexions con;
    int part = -1, cIni = 0, cFi = 1, triaIni = 0, triaFi = 1, numCompassos = 0, ancora = -1;
    std::shared_ptr<So> so;           // la guitarra sola del tros
    std::vector<float> cims;
    juce::String avis;
    bool enMarxa = false, aprenent = false, sonant = false;
    double inici = 0.0, iniciSo = 0.0;
    std::atomic<bool> aturat { false };
    std::atomic<float> progres { 0.0f };
    std::mutex mProces;
    juce::ChildProcess* proces = nullptr;
    std::thread fil;
    descarregues::Baixada baixada;
    juce::Rectangle<int> zOna, zAvis;
    Boto btPart { {}, dibuix::Icona::FletxaAvall, Boto::Estil::Secundari };
    Boto btSepara { "Separa la guitarra", std::nullopt, Boto::Estil::Primari };
    Boto btEscolta { "Escolta-la", dibuix::Icona::Play, Boto::Estil::Secundari };
    Boto btApren { "Aprèn el ritme o l'arpegi"_ca, std::nullopt, Boto::Estil::Secundari };
    Boto btPista { "Porta-la a una pista", dibuix::Icona::Pistes, Boto::Estil::Secundari };
};

FinestraGuitarraSola::FinestraGuitarraSola (const mibase::cancons::Fitxa& f, int part, Connexions c)
    : juce::DocumentWindow ("Guitarra sola", tema::fons, juce::DocumentWindow::closeButton), tancar (c.enTancar)
{
    setUsingNativeTitleBar (true);
    setContentOwned (contingut = new Contingut (f, part, std::move (c)), true);
    setResizable (true, false);
    setResizeLimits (680, 320, 3000, 1200);
    centreWithSize (getWidth(), getHeight());
    setVisible (true);
    quedaSobreMibase (*this);
}
FinestraGuitarraSola::~FinestraGuitarraSola() = default;
void FinestraGuitarraSola::closeButtonPressed() { juce::MessageManager::callAsync ([t = tancar] { if (t) t(); }); }
bool FinestraGuitarraSola::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::escapeKey) { closeButtonPressed(); return true; }
    return contingut->keyPressed (k);
}
void FinestraGuitarraSola::jaNoSona() { contingut->jaNoSona(); }
