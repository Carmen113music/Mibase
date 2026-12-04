#include "FinestraVocal.h"
#include "SinteUI.h"

using namespace mibase::vocal;
using namespace sinteui;

/* 1.55: Mibase Vocal Melody. Panell de laca fosca amb llums càlides (corall, préssec, lavanda): és l'únic instrument
   que «parla». A baix, al costat del teclat, la síl·laba que canta ara, gran. La seqüència s'escriu a la secció
   Síl·labes (Retorn o sortir del camp l'aplica). */
namespace
{
    juce::Colour colorVocal (int s)
    {
        static const juce::uint32 c[] = { 0xffff8a6b, 0xffffc27a, 0xffb79cff, 0xff7fd6c2, 0xff8fb8ff };
        return juce::Colour (c[juce::jlimit (0, 4, s)]);
    }

    ConfigSinte configVocal()
    {
        ConfigSinte c;
        c.marca = "VOCAL MELODY";
        c.subtitol = "VEU QUE TARAL·LEJA LES MELODIES"_ca;
        c.carpeta = "VocalMelody"; c.extensio = "mbvoc"; c.tipusFitxer = "mibase-vocal";
        c.presets = &presetsFabrica();
        c.categories = &categories();
        c.inicial = [] { return estatInicial(); };
        c.aleatori = [] (unsigned l) { return aleatori (l); };
        c.varia = [] (const std::string& e, unsigned l, float q) { return varia (e, l, q); };
        c.previsualitza = [] (const std::string& e, float* o, int n) { return previsualitza (e, o, n, 60); };
        c.textPrevi = "FORMA D'ONA · «AH» C4"_ca;
        c.akai = { Vibrato, Legato, Portament, Timbre, Ale, Expressio, RvMix, DlMix };
        c.textAkai = "AKAI: K1 vibrato, K2 legato, K3 portament, K4 timbre, K5 alè, K6 expressió, K7 reverb, K8 delay"_ca;
        c.colorSeccio = colorVocal;
        c.accent = juce::Colour (0xffff8a6b);
        c.colorMarca = juce::Colour (0xffffc27a);
        c.colorFranja = juce::Colour (0xffff8a6b);
        c.fons = Textura::Laca; c.galtes = Textura::Fusta; c.capcalera = Textura::Carboni;
        c.seccioDalt = juce::Colour (0xff2a2226);
        c.seccioBaix = juce::Colour (0xff171215);
        c.ample = 1240; c.alt = 800;
        return c;
    }

    class PanellVocal : public PanellSinte
    {
    public:
        PanellVocal (std::shared_ptr<VocalMelody> s, EstatEstudi& e, GestorPlugins* gp, std::string idPista,
                     std::function<void (std::uint8_t, std::uint8_t, std::uint8_t)> dir, std::function<void()> tanca)
            : PanellSinte (s, e, gp, std::move (idPista), configVocal(), std::move (dir), std::move (tanca)), vm (*s)
        {
            using E = PomSB::Estil;
            vVeu = sel (Veu, false); vOct = sel (Octava, false);
            vTimbre = pom (Timbre, E::Gran);
            vAle = pom (Ale, E::Petit); vBri = pom (Brillantor, E::Petit);
            sMode = sel (ModeSil, false); sEstil = sel (Estil, false); sSil = sel (Silaba, false);
            sComb = pom (Combinacio, E::Petit);
            iMode = sel (Mode, false); iAnt = intr (Anticipa);
            for (int p : { (int) Legato, (int) Portament, (int) Vibrato, (int) VibVel, (int) VibRetard, (int) Expressio, (int) Humanitza, (int) Variacio, (int) Consonants })
                filaInt.push_back (pom (p, E::Petit));
            for (int p : { (int) CorVeus, (int) CorDispersio, (int) Ample }) filaCor.push_back (pom (p, E::Faldilla));
            for (int p : { (int) RvMix, (int) RvMida, (int) DlMix, (int) DlNota, (int) DlFeedback }) filaFx.push_back (pom (p, E::Petit));
            oVol = pom (Volum, E::Faldilla);

            seq.setMultiLine (false);
            seq.setReturnKeyStartsNewLine (false);
            seq.setFont (dibuix::lletra (15.0f, true));
            seq.setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff120d10));
            seq.setColour (juce::TextEditor::textColourId, juce::Colour (0xffffe2c8));
            seq.setColour (juce::TextEditor::outlineColourId, colorVocal (SSilabes).withAlpha (0.35f));
            seq.setColour (juce::TextEditor::focusedOutlineColourId, colorVocal (SSilabes));
            seq.setColour (juce::CaretComponent::caretColourId, colorVocal (SSilabes));
            seq.setTextToShowWhenEmpty ("Tu-re ta ta-ra ti-tu-pam", juce::Colour (0xff7d6a62));
            seq.setTooltip ("La seqüència del mode Seqüència: síl·labes separades per espais o guions. Cada frase torna a començar. Retorn per aplicar-la."_ca);
            seq.setText (u8 (vm.sequencia()), false);
            seq.onReturnKey = [this] { aplicaSeq(); };
            seq.onFocusLost = [this] { aplicaSeq(); };
            seq.onEscapeKey = [this] { seq.setText (u8 (vm.sequencia()), false); };
            addAndMakeVisible (seq);
            setSize (cfg.ample, cfg.alt);
            pantalla.actualitza();
        }

        void resized() override
        {
            posaCapcalera();
            seccions.clear();
            const int W = getWidth(), H = getHeight();
            const int x0 = cfg.ampleGaltes + 8, x1 = W - cfg.ampleGaltes - 8;
            const int g = 8;
            const int y1 = cfg.altCap + 8, h1 = 300, y2 = y1 + h1 + g, h2 = 200, y3 = y2 + h2 + g;
            const int ampleTot = x1 - x0;
            int x = x0;
            auto posa = [&] (int idS, const juce::String& t, int w, int y, int h) { seccions.push_back ({ idS, t, { x, y, w, h } }); x += w + g; return seccions.back().r; };
            const auto rVeu = posa (SVeu, "VEU", 270, y1, h1);
            const auto rSil = posa (SSilabes, "SÍL·LABES"_ca, 520, y1, h1);
            const auto rOut = posa (SSortida, "SORTIDA", x0 + ampleTot - x, y1, h1);
            x = x0;
            const auto rInt = posa (SInterpretacio, "INTERPRETACIÓ"_ca, 860, y2, h2);
            const auto rCor = posa (SCor, "COR", x0 + ampleTot - x, y2, h2);
            {
                auto r = dins (rVeu);
                vVeu->setBounds (r.removeFromTop (28));
                r.removeFromTop (6);
                vOct->setBounds (r.removeFromTop (26).reduced (14, 0));
                r.removeFromTop (4);
                vTimbre->setBounds (r.removeFromTop (124).withSizeKeepingCentre (120, 124));
                const int w = r.getWidth() / 2;
                vAle->setBounds (r.removeFromLeft (w)); vBri->setBounds (r);
            }
            {
                auto r = dins (rSil);
                auto f1 = r.removeFromTop (28);
                sMode->setBounds (f1.removeFromLeft (f1.getWidth() / 2 - 4));
                f1.removeFromLeft (8);
                sEstil->setBounds (f1);
                r.removeFromTop (8);
                auto f2 = r.removeFromTop (84);
                sComb->setBounds (f2.removeFromRight (96));
                f2.removeFromRight (8);
                sSil->setBounds (f2.removeFromTop (28));
                zonaAjuda = f2.withTrimmedTop (6);
                r.removeFromTop (6);
                titolSeq = r.removeFromTop (14);
                r.removeFromTop (4);
                seq.setBounds (r.removeFromTop (34));
                zonaAjudaSeq = r.withTrimmedTop (4);
            }
            {
                auto r = dins (rOut);
                pantalla.setBounds (r.removeFromTop (92));
                r.removeFromTop (8);
                auto f = r.removeFromTop (78);
                const int w = f.getWidth() / (int) filaFx.size();
                for (auto* p : filaFx) p->setBounds (f.removeFromLeft (w));
                r.removeFromTop (6);
                zonaVu = r.removeFromRight (16).reduced (2, 4);
                oVol->setBounds (r.withSizeKeepingCentre (110, r.getHeight()));
            }
            {
                auto r = dins (rInt);
                auto f = r.removeFromTop (30);
                iMode->setBounds (f.removeFromLeft (200).withSizeKeepingCentre (200, 28));
                f.removeFromLeft (16);
                iAnt->setBounds (f.removeFromLeft (150));
                zonaAjudaInt = f.withTrimmedLeft (10);
                r.removeFromTop (10);
                const int w = r.getWidth() / (int) filaInt.size();
                for (auto* p : filaInt) p->setBounds (r.removeFromLeft (w));
            }
            {
                auto r = dins (rCor);
                zonaAjudaCor = r.removeFromBottom (18);
                const int w = r.getWidth() / (int) filaCor.size();
                for (auto* p : filaCor) p->setBounds (r.removeFromLeft (w).withTrimmedTop (8));
            }
            zonaAra = posaTeclat ({ x0, y3, ampleTot, H - y3 - 26 }, 230);
        }

    private:
        VocalMelody& vm;
        SelectorSB *vVeu = nullptr, *vOct = nullptr, *sMode = nullptr, *sEstil = nullptr, *sSil = nullptr, *iMode = nullptr;
        PomSB *vTimbre = nullptr, *vAle = nullptr, *vBri = nullptr, *sComb = nullptr, *oVol = nullptr;
        InterruptorSB* iAnt = nullptr;
        std::vector<PomSB*> filaInt, filaCor, filaFx;
        juce::TextEditor seq;
        juce::Rectangle<int> zonaVu, zonaAra, titolSeq, zonaAjuda, zonaAjudaSeq, zonaAjudaInt, zonaAjudaCor;
        int darrerCompte = -1;
        juce::String darreraSil;

        void aplicaSeq()
        {
            const auto t = seq.getText().toStdString();
            if (t == vm.sequencia()) return;
            estat.desfes.abans (estat.projecte);
            vm.posaSequencia (t);
            seq.setText (u8 (vm.sequencia()), false);
            desaCanvis();
            info ("Seqüència: "_ca + juce::String ((int) llegeixSeq (vm.sequencia()).size()) + " síl·labes"_ca);
            repaint();
        }

        juce::String etiquetaDe (const std::string& e) override
        {
            VocalMelody s;
            s.posaEstat (e);
            auto opc = [&] (int p) { const auto& i = mibase::vocal::info (p); return u8 (mibase::sinte::opcions (i)[(size_t) std::lround (s.valor (p) - i.mn)]); };
            auto t = opc (Veu) + " · " + opc (Mode) + " · " + opc (ModeSil);
            if (std::lround (s.valor (ModeSil)) == Taraleig) t += " " + opc (Estil);
            return t;
        }

        void canviat() override
        {
            if (! seq.hasKeyboardFocus (true) && seq.getText().toStdString() != vm.sequencia()) seq.setText (u8 (vm.sequencia()), false);
            repaint (zonaAjuda); repaint (zonaAjudaSeq);
        }

        void tic() override
        {
            repaint (zonaVu);
            const int c = vm.comptador();
            const auto s = u8 (vm.silabaAra());
            if (c != darrerCompte || s != darreraSil) { darrerCompte = c; darreraSil = s; repaint (zonaAra); }
        }

        void paint (juce::Graphics& g) override
        {
            PanellSinte::paint (g);
            // la síl·laba que canta ara
            auto z = zonaAra.toFloat().reduced (6.0f, 2.0f);
            const auto col = colorVocal (SSilabes);
            g.setColour (juce::Colour (0xff120d10));
            g.fillRoundedRectangle (z, 6.0f);
            g.setColour (col.withAlpha (0.35f));
            g.drawRoundedRectangle (z, 6.0f, 1.0f);
            g.setFont (dibuix::lletra (9.5f, true));
            g.setColour (sb::serigrafiaSuau);
            textEspaiat (g, "ARA CANTA", z.reduced (10.0f, 6.0f).removeFromTop (12.0f), juce::Justification::centredLeft, 1.6f);
            const bool canta = darreraSil.isNotEmpty();
            g.setFont (dibuix::lletra (canta ? 46.0f : 20.0f, true));
            g.setColour (canta ? col : sb::serigrafiaSuau.withAlpha (0.4f));
            g.drawText (canta ? darreraSil : juce::String ("—"), z.withTrimmedTop (14.0f), juce::Justification::centred);
        }

        void detallsSeccio (juce::Graphics& g, const sinteui::Seccio& s) override
        {
            auto ajuda = [&] (juce::Rectangle<int> r, const juce::String& t)
            {
                g.setFont (dibuix::lletra (11.0f, false));
                g.setColour (sb::serigrafiaSuau);
                g.drawFittedText (t, r, juce::Justification::topLeft, 4, 1.0f);
            };
            if (s.id == SSilabes)
            {
                const int m = (int) std::lround (vm.valor (ModeSil));
                const juce::String t = m == Fixa ? "Fixa: cada nota canta la síl·laba triada."_ca
                                     : m == Sequencia ? "Seqüència: canta la llista d'aquí sota, en ordre; cada frase torna a començar."_ca
                                                      : "Taral·leig: Mibase tria les síl·labes segons l'estil. La melodia sempre sona igual; «Combinació» en canvia les síl·labes."_ca;
                ajuda (zonaAjuda, t);
                g.setFont (dibuix::lletra (9.5f, true));
                g.setColour (colorVocal (SSilabes).withAlpha (m == Sequencia ? 1.0f : 0.45f));
                textEspaiat (g, "SEQÜÈNCIA"_ca, titolSeq.toFloat(), juce::Justification::centredLeft, 1.6f);
                ajuda (zonaAjudaSeq, "Exemples: «Tu-re ta ta-ra ti-tu-pam», «Na na na», «Ooh Ah Mmm». Vocals a e i o u; consonants t d p b n m r l y h; finals en m o n («pam»)."_ca);
            }
            else if (s.id == SInterpretacio)
                ajuda (zonaAjudaInt, "Notes que es toquen o gairebé es toquen van lligades. «Consonants abans»: la vocal cau sobre el temps (apaga-ho per tocar en directe)."_ca);
            else if (s.id == SCor)
                ajuda (zonaAjudaCor, "Només en mode Cor."_ca);
            else if (s.id == SSortida)
                dibuixaVu (g, zonaVu);
        }
    };
}

std::unique_ptr<juce::DocumentWindow> creaFinestraVocal (std::shared_ptr<VocalMelody> sinte, EstatEstudi& estat, GestorPlugins* plugins,
                                                         const std::string& idPista, const juce::String& titol,
                                                         std::function<void (std::uint8_t, std::uint8_t, std::uint8_t)> directe,
                                                         std::function<void()> enTancar)
{
    auto* p = new PanellVocal (std::move (sinte), estat, plugins, idPista, std::move (directe), enTancar);
    return std::make_unique<FinestraSinte> (titol, p, std::move (enTancar));
}
