#pragma once
// 1.121: editor de patrons de baix. A cada pas es tria quina nota de l'acord toca (arrel, tercera, quinta…) i com
// (accent, fluixa, curta); el resultat es desa com a patró propi o com a variació d'un patró.
// S'inclou després d'EditorRasgueig.h (fa servir PanellNomRasgueig i CaixaNumero).
#include <mibase/Baix.h>
#include <mibase/Guitarra.h>

namespace baixos
{
    /** Documents\Mibase\Baixos.json: els patrons de baix que ha fet l'usuari. */
    inline juce::File fitxer() { return kits::carpeta().getParentDirectory().getChildFile ("Baixos.json"); }
    inline void carrega()
    {
        const auto f = fitxer();
        if (f.existsAsFile()) mibase::baix::posaPropis (mibase::baix::llegeixPropis (f.loadFileAsString().toStdString()));
    }
    inline bool desa()
    {
        return fitxer().replaceWithText (juce::String::fromUTF8 (mibase::baix::textPropis (mibase::baix::propis()).c_str()));
    }
}

class EditorBaix : public juce::Component, private juce::Timer
{
public:
    using Pas = mibase::baix::Pas;
    using Grau = mibase::baix::Grau;
    static constexpr int maxPassos = 32, ampleNoms = 104, ampleCasella = 24, altFila = 21;
    // files: les notes (de dalt a baix) i, a sota, com es toca
    static constexpr int numNotes = 12, numFiles = numNotes + 4;

    std::function<void (const mibase::baix::Patro&)> onEscolta, onDesa;
    /** 1.127: «Desa i canvia-ho a la pista»: el patró desat va a tots els blocs de la pista que feien servir «arrel». */
    std::function<void (const mibase::baix::Patro&, const std::string& arrel)> onAplica;
    std::function<void (const std::string& id)> onEsborra;
    std::function<void()> onAtura;
    double msPerTick = 0.52;
    ~EditorBaix() override { stopTimer(); if (onAtura) onAtura(); }

    explicit EditorBaix (const mibase::baix::Patro* inicial)
    {
        const bool propi = inicial != nullptr && inicial->id.rfind ("baix:propi:", 0) == 0;
        idOriginal = propi ? inicial->id : std::string();
        variacioDe = propi ? inicial->de : std::string();
        if (inicial != nullptr && ! inicial->passos.empty())
        {
            passos = inicial->passos;
            if ((int) passos.size() > maxPassos) passos.resize ((size_t) maxPassos);
            pasTicks = inicial->pasTicks;
            nom.setText (juce::String::fromUTF8 (inicial->nom.c_str()) + (propi ? juce::String() : juce::String::fromUTF8 (" (meu)")), false);
        }
        else
        {
            passos = mibase::baix::llegeixPassos ("R . 5 . 8 . 5 .");
            nom.setText ("El meu baix", false);
        }
        // negres, corxeres o semicorxeres (si el patró és d'una altra mida, es queda com és)
        selPas.setTriat (pasTicks >= 960 ? 0 : pasTicks >= 480 ? 1 : 2);
        pasAnterior = selPas.getTriat();
        numPassos.setValor ((int) passos.size());
        for (auto* c : std::initializer_list<juce::Component*> { &nom, &selPas, &numPassos, &btEscolta, &btBucle, &btAtura, &btDesa, &btEsborra }) addAndMakeVisible (c);
        nom.setFont (dibuix::lletra (14.0f));
        nom.setColour (juce::TextEditor::backgroundColourId, juce::Colours::black.withAlpha (0.4f));
        nom.setColour (juce::TextEditor::textColourId, tema::text);
        nom.setColour (juce::TextEditor::outlineColourId, tema::linia2);
        selPas.setLlum (vintage::ledTaronja);
        selPas.setTooltip (juce::String::fromUTF8 ("Quant dura cada pas"));
        selPas.onCanvi = [this] (int quin)
        {
            // els mateixos compassos amb més (o menys) caselles
            if (quin == pasAnterior) return;
            const long long nou = quin == 0 ? 960 : quin == 1 ? 480 : 240;
            std::vector<Pas> v;
            bool perdut = false;
            if (nou < pasTicks)
            {
                const long long k = pasTicks / nou;
                for (auto& p : passos) { v.push_back (p); for (long long j = 1; j < k; ++j) v.push_back (Pas {}); }
            }
            else
            {
                const long long k = std::max (1LL, nou / pasTicks);
                for (size_t i = 0; i < passos.size(); ++i)
                    if ((long long) i % k == 0) v.push_back (passos[i]);
                    else perdut = perdut || passos[i].grau != Grau::Res;
            }
            avis = perdut ? juce::String::fromUTF8 ("S'han perdut les notes que queien entremig.") : juce::String();
            if ((int) v.size() > maxPassos) v.resize ((size_t) maxPassos);
            if (v.size() < 2) v.resize (2);
            passos = std::move (v);
            pasTicks = nou;
            pasAnterior = quin;
            numPassos.setValor ((int) passos.size());
            setSize (ampleTotal(), getHeight());
            canviat();
            repaint();
        };
        numPassos.onCanvi = [this] (int n)
        {
            passos.resize ((size_t) juce::jlimit (2, maxPassos, n));
            setSize (ampleTotal(), getHeight());
            canviat();
            repaint();
        };
        btEscolta.setTooltip (juce::String::fromUTF8 ("Escolta'l una vegada"));
        btBucle.setTooltip (juce::String::fromUTF8 ("Escolta'l en bucle: el que canviïs se sent a la volta següent"));
        btAtura.setTooltip (juce::String::fromUTF8 ("Para l'escolta"));
        btBucle.setLlum (tema::accent);
        btEscolta.onClick = [this] { posaBucle (false); sona(); };
        btBucle.onClick = [this] { posaBucle (! bucle); if (! bucle && onAtura) onAtura(); };
        btAtura.onClick = [this] { posaBucle (false); if (onAtura) onAtura(); };
        btDesa.setTooltip (juce::String::fromUTF8 ("Desa'l com a patró nou o com a variació d'un patró (surt a la columna de variacions)"));
        btDesa.onClick = [this] { menuDesa(); };
        btEsborra.setVisible (propi);
        btEsborra.onClick = [this]
        {
            if (onEsborra && ! idOriginal.empty()) onEsborra (idOriginal);
            idOriginal.clear();
            btEsborra.setVisible (false);
            avis = juce::String::fromUTF8 ("Esborrat dels teus baixos.");
            repaint();
        };
        setSize (ampleTotal(), 12 + 30 + 10 + 16 + numFiles * altFila + 8 + 18 + 8 + 30 + 10);
    }

    mibase::baix::Patro patro() const
    {
        return mibase::baix::fesPropi (nom.getText().trim().toStdString(), pasTicks, passos, variacioDe);
    }
    /** El patró triat a l'eina (per oferir «Desa com a variació de…»). */
    void posaArrel (const std::string& id, const std::string& nomPatro) { arrel = id; nomArrel = nomPatro; }

    void resized() override
    {
        auto f = juce::Rectangle<int> (10, 12, getWidth() - 20, 30);
        numPassos.setBounds (f.removeFromRight (96)); f.removeFromRight (8);
        selPas.setBounds (f.removeFromRight (selPas.ampladaIdeal())); f.removeFromRight (8);
        nom.setBounds (f);
        auto b = juce::Rectangle<int> (10, getHeight() - 40, getWidth() - 20, 30);
        btEscolta.setBounds (b.removeFromLeft (78)); b.removeFromLeft (6);
        btBucle.setBounds (b.removeFromLeft (78)); b.removeFromLeft (6);
        btAtura.setBounds (b.removeFromLeft (78));
        btEsborra.setBounds (b.removeFromRight (84)); b.removeFromRight (6);
        btDesa.setBounds (b.removeFromRight (84));
        if (panellNom != nullptr) panellNom->setBounds (getLocalBounds());
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (tema::lateral);
        const auto z = graella();
        const int perTemps = (int) juce::jmax (1LL, (long long) mibase::ticksPerNegra / pasTicks);
        for (int i = 0; i < (int) passos.size(); ++i)
        {
            const auto cap = juce::Rectangle<int> (z.getX() + i * ampleCasella, z.getY() - 16, ampleCasella, 16);
            g.setColour (i % perTemps == 0 ? tema::text : tema::suau);
            g.setFont (dibuix::mono (10.0f));
            g.drawText (i % perTemps == 0 ? juce::String (i / perTemps + 1) : juce::String::fromUTF8 ("\xc2\xb7"), cap, juce::Justification::centred);
        }
        for (int f = 0; f < numFiles; ++f)
        {
            g.setColour (f < numNotes ? tema::textMig : tema::suau);
            g.setFont (dibuix::lletra (11.5f));
            g.drawText (juce::String::fromUTF8 (nomFila (f)), 10, z.getY() + f * altFila, ampleNoms - 8, altFila, juce::Justification::centredLeft);
            if (f == numNotes)
            {
                g.setColour (tema::linia2);
                g.fillRect (10, z.getY() + f * altFila - 1, getWidth() - 20, 1);
            }
            for (int i = 0; i < (int) passos.size(); ++i)
            {
                const auto c = casella (i, f).toFloat().reduced (1.5f);
                const auto& p = passos[(size_t) i];
                const bool ences = encesa (p, f);
                // la nota que continua sonant: una barra fina a la fila de la nota d'abans
                const bool sona = f < numNotes && ! ences && p.grau == Grau::Res && filaDe (notaAbans (i)) == f;
                juce::Colour col = juce::Colours::black.withAlpha (i % perTemps == 0 ? 0.45f : 0.3f);
                if (ences) col = f < numNotes ? (f == filaSilenci ? tema::suau : tema::accent.withAlpha (0.85f)) : vintage::ledGroc.withAlpha (0.8f);
                g.setColour (col);
                g.fillRoundedRectangle (c, 3.0f);
                if (sona) { g.setColour (tema::accent.withAlpha (0.45f)); g.fillRect (c.withSizeKeepingCentre (c.getWidth() + 3.0f, 5.0f)); }
                if (! ences) continue;
                g.setColour (juce::Colours::black);
                g.setFont (dibuix::lletra (11.0f, true));
                g.drawText (juce::String::fromUTF8 (textCasella (f)), c, juce::Justification::centred, false);
            }
        }
        g.setColour (tema::suau);
        g.setFont (dibuix::lletra (11.0f));
        g.drawText (avis.isNotEmpty() ? avis : juce::String::fromUTF8 ("Clica la nota de cada pas (un altre clic la treu: la d'abans continua sonant). Arrossega per repetir."),
                    10, z.getBottom() + 8, getWidth() - 20, 18, juce::Justification::centredLeft, true);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto z = graella();
        filaGest = pasGest = -1;
        if (! z.contains (e.getPosition())) return;
        const int i = (e.x - z.getX()) / ampleCasella, f = (e.y - z.getY()) / altFila;
        if (i < 0 || i >= (int) passos.size() || f < 0 || f >= numFiles) return;
        auto& p = passos[(size_t) i];
        if (f < numNotes)
        {
            if (encesa (p, f)) { p = Pas {}; esborrant = true; }   // treu la nota: continua la d'abans
            else { const Pas vell = p; p = notaDeFila (f); p.accent = vell.accent; p.fluix = vell.fluix; p.curt = vell.curt; netejaArt (p); esborrant = false; }
        }
        else
        {
            if (p.grau == Grau::Res || p.grau == Grau::Silenci) { avis = juce::String::fromUTF8 ("Primer posa-hi una nota."); repaint(); return; }
            switch (f - numNotes)
            {
                case 0: p.accent = ! p.accent; if (p.accent) p.fluix = false; break;
                case 1: p.fluix = ! p.fluix; if (p.fluix) p.accent = false; break;
                case 2: p.curt = ! p.curt; break;
                default:
                    if (p.grau == Grau::Morta || p.grau == Grau::Apropament || p.grau == Grau::ApropamentDalt) { avis = juce::String::fromUTF8 ("Aquesta nota no es pot pujar d'octava."); repaint(); return; }
                    p.octava = p.octava > 0 ? 0 : 1; break;
            }
        }
        filaGest = f; pasGest = ultimGest = i;
        avis.clear();
        repaint();
    }
    // arrossegant de costat, les caselles de la mateixa fila queden com la primera
    void mouseDrag (const juce::MouseEvent& e) override
    {
        const auto z = graella();
        if (filaGest < 0 || pasGest < 0 || pasGest >= (int) passos.size()) return;
        const int i = juce::jlimit (0, (int) passos.size() - 1, (e.x - z.getX()) / ampleCasella);
        if (i == ultimGest) return;
        const Pas model = passos[(size_t) pasGest];
        for (int k = juce::jmin (i, ultimGest); k <= juce::jmax (i, ultimGest); ++k)
        {
            if (k == pasGest) continue;
            auto& p = passos[(size_t) k];
            if (filaGest < numNotes) { p = esborrant ? Pas {} : model; }
            else if (p.grau != Grau::Res && p.grau != Grau::Silenci)
            {
                switch (filaGest - numNotes)
                {
                    case 0: p.accent = model.accent; p.fluix = model.fluix && ! p.accent; break;
                    case 1: p.fluix = model.fluix; if (p.fluix) p.accent = false; break;
                    case 2: p.curt = model.curt; break;
                    default: if (p.grau != Grau::Morta && p.grau != Grau::Apropament && p.grau != Grau::ApropamentDalt) p.octava = model.octava; break;
                }
            }
        }
        ultimGest = i;
        repaint();
    }
    void mouseUp (const juce::MouseEvent&) override
    {
        if (filaGest >= 0) canviat();
        filaGest = pasGest = -1;
    }

private:
    static constexpr int filaSilenci = numNotes - 1;
    static const char* nomFila (int f)
    {
        static const char* const n[numFiles] = { "8 (octava)", "7 (setena)", "6 (sexta)", "5 (quinta)", "4 (quarta)", "3 (tercera)", "2 (segona)",
                                                 "R (arrel)", "5 de sota", "Apropament", "Nota morta", "Silenci",
                                                 "Accent", "Fluixa", "Curta", "Octava amunt" };
        return n[f];
    }
    static Pas notaDeFila (int f)
    {
        Pas p;
        switch (f)
        {
            case 0: p.grau = Grau::Octava; break;
            case 1: p.grau = Grau::Setena; break;
            case 2: p.grau = Grau::Sexta; break;
            case 3: p.grau = Grau::Quinta; break;
            case 4: p.grau = Grau::Quarta; break;
            case 5: p.grau = Grau::Tercera; break;
            case 6: p.grau = Grau::Segona; break;
            case 7: p.grau = Grau::Arrel; break;
            case 8: p.grau = Grau::Quinta; p.octava = -1; break;
            case 9: p.grau = Grau::Apropament; break;
            case 10: p.grau = Grau::Morta; break;
            default: p.grau = Grau::Silenci; break;
        }
        return p;
    }
    static void netejaArt (Pas& p)
    {
        if (p.grau == Grau::Silenci) p = Pas { Grau::Silenci };
        if (p.grau == Grau::Morta || p.grau == Grau::Apropament || p.grau == Grau::ApropamentDalt) p.octava = 0;
    }
    /** La fila de la nota d'un pas (-1 si no en té). */
    static int filaDe (const Pas& p)
    {
        if (p.grau == Grau::Quinta && p.octava < 0) return 8;
        switch (p.grau)
        {
            case Grau::Octava: return 0;
            case Grau::Setena: return 1;
            case Grau::Sexta: return 2;
            case Grau::Quinta: return 3;
            case Grau::Quarta: return 4;
            case Grau::Tercera: return 5;
            case Grau::Segona: return 6;
            case Grau::Arrel: return 7;
            case Grau::Apropament: case Grau::ApropamentDalt: return 9;
            case Grau::Morta: return 10;
            case Grau::Silenci: return 11;
            default: return -1;
        }
    }
    static bool encesa (const Pas& p, int f)
    {
        if (f < numNotes) return filaDe (p) == f;
        switch (f - numNotes)
        {
            case 0: return p.accent;
            case 1: return p.fluix;
            case 2: return p.curt;
            default: return p.octava > 0;
        }
    }
    const char* textCasella (int f) const
    {
        static const char* const t[numFiles] = { "8", "7", "6", "5", "4", "3", "2", "R", "5", "A", "x", "\xe2\x80\x93", ">", "~", "!", "+8" };
        return t[f];
    }
    Pas notaAbans (int i) const
    {
        for (int k = i - 1; k >= 0; --k)
        {
            const auto& p = passos[(size_t) k];
            if (p.grau == Grau::Silenci || p.curt || p.grau == Grau::Morta) return Pas {};
            if (p.grau != Grau::Res) return p;
        }
        return Pas {};
    }

    static juce::String u8 (const std::string& s) { return juce::String::fromUTF8 (s.c_str()); }
    juce::String nomLliure (const juce::String& base) const
    {
        auto existeix = [] (const juce::String& n) { return mibase::baix::patro ("baix:propi:" + n.toStdString()) != nullptr; };
        if (base.isEmpty() || ! existeix (base)) return base;
        for (int k = 2; k < 1000; ++k)
            if (! existeix (base + " " + juce::String (k))) return base + " " + juce::String (k);
        return base;
    }

    void menuDesa()
    {
        namespace bx = mibase::baix;
        juce::PopupMenu m;
        const auto* propi = idOriginal.empty() ? nullptr : bx::patro (idOriginal);
        if (propi != nullptr) m.addItem (4, juce::String::fromUTF8 ("Desa els canvis a «") + u8 (propi->nom) + juce::String::fromUTF8 ("»"));
        m.addItem (1, juce::String::fromUTF8 ("Desa com a patró nou (a «Els meus baixos»)…"));
        if (! arrel.empty()) m.addItem (2, juce::String::fromUTF8 ("Desa com a variació de «") + u8 (nomArrel) + juce::String::fromUTF8 ("»…"));
        if (! arrel.empty() && onAplica) m.addItem (5, juce::String::fromUTF8 ("Desa'l i canvia-ho a la pista (on hi ha «") + u8 (nomArrel) + juce::String::fromUTF8 ("»)…"));
        std::vector<const bx::Patro*> tots;
        std::vector<std::string> grups;
        for (auto& p : bx::patrons()) { tots.push_back (&p); if (std::find (grups.begin(), grups.end(), p.grup) == grups.end()) grups.push_back (p.grup); }
        juce::PopupMenu altres;
        for (auto& gr : grups)
        {
            juce::PopupMenu sub;
            for (size_t i = 0; i < tots.size(); ++i) if (tots[i]->grup == gr) sub.addItem (1000 + (int) i, u8 (tots[i]->nom));
            altres.addSubMenu (u8 (gr), sub);
        }
        m.addSubMenu (juce::String::fromUTF8 ("Desa com a variació d'un altre patró"), altres);
        juce::Component::SafePointer<EditorBaix> jo (this);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&btDesa), [jo, tots] (int r)
        {
            if (jo == nullptr || r <= 0) return;
            if (r == 4)
            {
                if (const auto* q = mibase::baix::patro (jo->idOriginal))
                {
                    jo->nom.setText (u8 (q->nom), false);
                    jo->variacioDe = q->de;
                    std::string nomDe;
                    if (const auto* d = q->de.empty() ? nullptr : mibase::guitarra::patro (q->de)) nomDe = d->nom;
                    jo->desaAra (nomDe);
                }
            }
            else if (r == 1) jo->demanaNom ({}, {});
            else if (r == 2) jo->demanaNom (jo->arrel, jo->nomArrel);
            else if (r == 5) { jo->aplicaDespres = true; jo->demanaNom (jo->arrel, jo->nomArrel); }   // 1.127
            else if (r >= 1000 && r - 1000 < (int) tots.size()) jo->demanaNom (tots[(size_t) (r - 1000)]->id, tots[(size_t) (r - 1000)]->nom);
        });
    }

    void demanaNom (const std::string& de, const std::string& nomDe)
    {
        const auto titol = de.empty() ? juce::String::fromUTF8 ("Nom del patró de baix nou")
                                      : juce::String::fromUTF8 ("Nom de la variació de «") + u8 (nomDe) + juce::String::fromUTF8 ("»");
        auto suggerit = nom.getText().trim();
        if (! de.empty() && (suggerit.isEmpty() || suggerit == u8 (nomDe) + juce::String::fromUTF8 (" (meu)"))) suggerit = u8 (nomDe) + juce::String::fromUTF8 (" (la meva)");
        suggerit = nomLliure (suggerit);
        panellNom = std::make_unique<PanellNomRasgueig> (titol, suggerit);
        juce::Component::SafePointer<EditorBaix> jo (this);
        panellNom->onCancella = [jo] { if (jo != nullptr) { jo->aplicaDespres = false; juce::MessageManager::callAsync ([jo] { if (jo != nullptr) jo->panellNom.reset(); }); } };
        panellNom->onDesa = [jo, de, nomDe] (const juce::String& t)
        {
            if (jo == nullptr) return;
            jo->nom.setText (jo->nomLliure (t.trim()), false);
            jo->variacioDe = de;
            jo->desaAra (nomDe);
            juce::MessageManager::callAsync ([jo] { if (jo != nullptr) jo->panellNom.reset(); });
        };
        addAndMakeVisible (*panellNom);
        panellNom->setBounds (getLocalBounds());
        panellNom->comenca();
    }

    void desaAra (const std::string& nomDe)
    {
        const auto p = patro();
        if (onDesa) onDesa (p);
        if (aplicaDespres && onAplica) onAplica (p, arrel);   // 1.127
        aplicaDespres = false;
        idOriginal = p.id;
        btEsborra.setVisible (true);
        avis = p.de.empty() ? juce::String::fromUTF8 ("Desat a «Els meus baixos».")
                            : juce::String::fromUTF8 ("Desat com a variació de «") + u8 (nomDe) + juce::String::fromUTF8 ("»: surt a la columna de variacions.");
        repaint();
    }

    int ampleTotal() const { return juce::jmax (500, 10 + ampleNoms + (int) passos.size() * ampleCasella + 12); }
    juce::Rectangle<int> graella() const { return { 10 + ampleNoms, 12 + 30 + 10 + 16, (int) passos.size() * ampleCasella, numFiles * altFila }; }
    juce::Rectangle<int> casella (int i, int f) const { const auto z = graella(); return { z.getX() + i * ampleCasella, z.getY() + f * altFila, ampleCasella, altFila }; }

    std::vector<Pas> passos;
    long long pasTicks = 480;
    std::string idOriginal, variacioDe, arrel, nomArrel;
    int pasAnterior = 1;
    int filaGest = -1, pasGest = -1, ultimGest = -1;
    bool esborrant = false;
    bool aplicaDespres = false;   // 1.127
    std::unique_ptr<PanellNomRasgueig> panellNom;
    juce::TextEditor nom;
    Segmentat selPas { { "Negres", "Corxeres", "Semicorxeres" } };
    CaixaNumero numPassos { "Passos", 2, maxPassos, 8 };
    Boto btEscolta { "Escolta", std::nullopt, Boto::Estil::Secundari };
    Boto btBucle { "Bucle", std::nullopt, Boto::Estil::Tecla };
    Boto btAtura { "Para", std::nullopt, Boto::Estil::Secundari };
    Boto btDesa { "Desa", std::nullopt, Boto::Estil::Primari };
    Boto btEsborra { "Esborra", std::nullopt, Boto::Estil::Secundari };
    bool bucle = false;
    juce::String avis;
    void sona() { if (onEscolta) onEscolta (patro()); }
    int msVolta() const { return juce::jmax (150, juce::roundToInt ((double) passos.size() * (double) pasTicks * msPerTick)); }
    void posaBucle (bool si)
    {
        bucle = si;
        btBucle.setToggleState (si, juce::dontSendNotification);
        if (si) { sona(); startTimer (msVolta()); } else stopTimer();
    }
    void canviat()
    {
        if (bucle) { if (getTimerInterval() != msVolta()) startTimer (msVolta()); }
        else sona();
    }
    void timerCallback() override { sona(); }
};
