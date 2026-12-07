// 1.78: triar el músic d'acords dins la banda (guitarra, piano...) i un segon instrument d'acords.
namespace
{
    void proves178()
    {
        using namespace mibase;
        prova ("1.78 Creador: dos músics d'acords de la mateixa banda", []
        {
            auto bib = std::make_shared<musics::Biblioteca>();
            auto afegeix = [&] (musics::Rol rol, const char* instrument, std::vector<NotaMsty> notes)
            {
                musics::Music m;
                const auto d = mstyDeProva (0, 480, notes);
                musics::llegeixMsty (d.data(), d.size(), m, true);
                m.rol = rol; m.estil = "Blues"; m.variant = "Upbeat"; m.part = "Groove 1"; m.instrument = instrument;
                bib->musics.push_back (m);
            };
            afegeix (musics::Rol::Bateria, "Drummer", { { 0, 36, 100, 20, 0x40 } });
            afegeix (musics::Rol::Baix, "Bass", { { 0, 36, 90, 400, 0x70 } });
            afegeix (musics::Rol::Ritme, "Acoustic Guitar steel", { { 0, 48, 80, 100, 0x70 } });                         // 1 nota per compàs
            afegeix (musics::Rol::Ritme, "Acoustic Grand Piano", { { 0, 60, 80, 100, 0x70 }, { 240, 64, 80, 100, 0x70 } });   // 2 notes
            musics::posaActual (bib);

            const auto llista = creador::musicsAcords ("Blues|Upbeat");
            comprova (llista.size() == 2 && llista[0] == "Acoustic Guitar steel", "la guitarra primer");

            creador::Proposta r;
            r.bpm = 110.0; r.to = 0;
            creador::Part pt; pt.nom = "Estrofa"; pt.compassos = 4; pt.graus = { "I" }; pt.intensitat = 1;
            r.parts = { pt };
            r.banda = "Blues|Upbeat";
            auto compta = [&] (int grup) { int c = 0; for (auto& x : creador::notesDeBanda (r, -1)) c += x.grup == grup; return c; };
            comprova (compta (creador::PaperAcords) == 4 && compta (creador::PaperAcords2) == 0, "per defecte, només la guitarra");
            r.fonts[creador::PaperAcords2] = "=";
            comprova (creador::musicDe (r, creador::PaperAcords2) == "Acoustic Grand Piano", "el segon, el piano");
            comprova (compta (creador::PaperAcords) == 4 && compta (creador::PaperAcords2) == 8, "guitarra i piano alhora");
            r.musicsBanda[creador::PaperAcords] = "Acoustic Grand Piano";
            comprova (creador::musicDe (r, creador::PaperAcords2) == "Acoustic Guitar steel", "si el primer és el piano, el segon és la guitarra");
            comprova (compta (creador::PaperAcords) == 8 && compta (creador::PaperAcords2) == 4, "i toquen el que toca cadascun");
            comprova (creador::descripcioBanda (r).find ("acoustic grand piano + acoustic guitar steel") != std::string::npos, "la descripció");

            // el segon d'acords amb el seu so; el primer, de la biblioteca (so suau): continua sonant
            r.fonts[creador::PaperAcords] = "-";
            r.musicsBanda = {};
            auto acords1 = std::make_shared<InstrumentComptador>();
            auto acords2 = std::make_shared<InstrumentComptador>();
            r.sons[creador::PaperAcords].instrument = "gm:0";
            r.sons[creador::PaperAcords2].instrument = "gm:16";
            creador::CreaInstrument crea = [&] (int paper) -> creador::InstrumentPaper
            {
                if (paper == creador::PaperAcords) return { acords1, {} };
                if (paper == creador::PaperAcords2) return { acords2, {} };
                return {};
            };
            comprova (creador::sonaProposta (r, -1, 22050.0, crea) != nullptr, "sona");
            comprova (acords1->notes == 4 * 3, "els acords 1, de la biblioteca (tríades)");
            comprova (acords2->notes == 4, "els acords 2, el que toca el músic de la banda (la guitarra)");
            musics::posaActual (nullptr);
        });
    }
}
