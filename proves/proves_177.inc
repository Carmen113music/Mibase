// 1.77: el Creador sona amb els instruments triats (sintes, General MIDI, guitarres, kits).
namespace
{
    // Un instrument de prova: compta les notes i fa un so constant mentre n'hi ha alguna d'encesa
    class InstrumentComptador : public mibase::Instrument
    {
    public:
        int notes = 0, enceses = 0;
        std::vector<int> quines;
        void prepara (double, int) override {}
        void processa (const mibase::EventInstrument* ev, int num, float* L, float* R, int n) noexcept override
        {
            int k = 0;
            for (int i = 0; i < n; ++i)
            {
                while (k < num && ev[k].offset <= i)
                {
                    if ((ev[k].estat & 0xF0) == 0x90 && ev[k].dada2 > 0) { ++notes; ++enceses; quines.push_back (ev[k].dada1); }
                    else if ((ev[k].estat & 0xF0) == 0x80) enceses = std::max (0, enceses - 1);
                    ++k;
                }
                L[i] = R[i] = enceses > 0 ? 0.2f : 0.0f;
            }
        }
        void apagaTot() noexcept override { enceses = 0; }
    };

    void proves177()
    {
        using namespace mibase;
        prova ("1.77 Creador: una nota de bateria que el kit no té va a la més semblant", []
        {
            const std::vector<int> kit { 36, 38, 42, 46, 49, 51, 45 };
            comprova (creador::notaDeKit (35, kit) == 36 && creador::notaDeKit (40, kit) == 38, "bombo i caixa");
            comprova (creador::notaDeKit (44, kit) == 42 && creador::notaDeKit (57, kit) == 49 && creador::notaDeKit (59, kit) == 51, "charles, crash i ride");
            comprova (creador::notaDeKit (41, kit) == 45, "un tom greu");
            comprova (creador::notaDeKit (70, { 36, 38 }) == -1, "una maraca sense percussió: res");
            comprova (creador::notaDeKit (70, {}) == 70, "sense llista: igual");
        });

        prova ("1.77 Creador: el baix i els acords sonen amb l'instrument triat", []
        {
            creador::Proposta r;
            r.bpm = 120.0; r.to = 0;
            creador::Part pt; pt.nom = "Estrofa"; pt.compassos = 4; pt.graus = { "I", "IV", "V", "I" }; pt.intensitat = 2;
            r.parts = { pt };
            cancons::Biblioteca cb;
            creador::Peticio p;
            std::mt19937 at (2);
            creador::dauGroove (r, cb, p, at);   // el groove bàsic de la biblioteca
            auto baix = std::make_shared<InstrumentComptador>();
            auto acords = std::make_shared<InstrumentComptador>();
            r.sons[creador::PaperBaix].instrument = "sinte:subbass";
            r.sons[creador::PaperAcords].instrument = "gm:0";
            creador::CreaInstrument crea = [&] (int paper) -> creador::InstrumentPaper
            {
                if (paper == creador::PaperBaix) return { baix, {} };
                if (paper == creador::PaperAcords) return { acords, {} };
                return {};
            };
            const auto so = creador::sonaProposta (r, -1, 22050.0, crea);
            comprova (so != nullptr, "sona");
            comprova (baix->notes >= 4 * 4, "el baix toca les corxeres de la biblioteca (" + std::to_string (baix->notes) + " notes)");
            comprova (acords->notes == 4 * 3, "un acord de 3 notes per compàs");
            bool greus = true;
            for (int x : baix->quines) greus = greus && x >= 24 && x <= 60;
            comprova (greus, "el baix, greu");
            // sense so triat (o si no es pot crear) sona com abans
            r.sons = {};
            const auto so2 = creador::sonaProposta (r, -1, 22050.0, crea);
            comprova (so2 != nullptr && baix->notes >= 16 && acords->notes == 12, "sense so triat, no es fa servir l'instrument");
        });

        prova ("1.77 Creador: la bateria d'una banda, amb el kit triat", []
        {
            auto bib = std::make_shared<musics::Biblioteca>();
            musics::Music m;
            const auto d = mstyDeProva (0, 480, { { 0, 35, 100, 20, 0x40 }, { 240, 40, 100, 20, 0x40 }, { 120, 70, 90, 20, 0x40 } });
            musics::llegeixMsty (d.data(), d.size(), m, true);
            m.rol = musics::Rol::Bateria; m.estil = "Rock"; m.variant = "K"; m.part = "Groove 1"; m.instrument = "Drummer";
            bib->musics.push_back (m);
            musics::posaActual (bib);
            creador::Proposta r;
            r.bpm = 100.0; r.to = 0;
            creador::Part pt; pt.nom = "Estrofa"; pt.compassos = 2; pt.graus = { "I" }; pt.intensitat = 1;
            r.parts = { pt };
            r.banda = "Rock|K";
            r.sons[creador::PaperBateria].instrument = "intern:bateria";
            auto kit = std::make_shared<InstrumentComptador>();
            creador::CreaInstrument crea = [&] (int paper) -> creador::InstrumentPaper
            {
                if (paper == creador::PaperBateria) return { kit, { 36, 38, 42 } };
                return {};
            };
            comprova (creador::sonaProposta (r, -1, 22050.0, crea) != nullptr, "sona");
            comprova (kit->notes == 4, "bombo i caixa (la maraca no hi és) a cada compàs");
            bool bones = true;
            for (int x : kit->quines) bones = bones && (x == 36 || x == 38);
            comprova (bones, "35 → 36 i 40 → 38");
            musics::posaActual (nullptr);
        });
    }
}
