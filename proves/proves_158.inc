// 1.58: canviar el nom d'un grup o d'un disc (i ajuntar-los).
namespace
{
    void proves158()
    {
        using namespace mibase;
        prova ("1.58 Canviar el nom d'un grup ajunta els dos grups (i els seus estils)", []
        {
            cancons::Biblioteca b;
            auto fitxa = [] (std::string g, std::string d, std::string t) { cancons::Fitxa f; f.fitxer = g + d + t; f.meta.grup = g; f.meta.disc = d; f.meta.titol = t; return f; };
            b.cancons = { fitxa ("Audio Slave", "Out of Exile", "1"), fitxa ("Audio Slave", "Out of Exile", "2"), fitxa ("Audioslave", "Audioslave", "3"), fitxa ("Soundgarden", "Badmotorfinger", "4") };
            b.estilsDeGrup["Audio Slave"] = { "Rock" };
            b.estilsDeGrup["Audioslave"] = { "Hard rock" };
            comprova (cancons::reanomenaGrup (b, "Audio Slave", "Audioslave") == 2, "2 cançons");
            auto d = b.discs();
            int deAudioslave = 0;
            for (auto& x : d) deAudioslave += x.grup == "Audioslave";
            comprova (d.size() == 3 && deAudioslave == 2, "un sol grup amb els dos discs");
            comprova (b.estilsDeGrup.count ("Audio Slave") == 0 && b.estilsDeGrup["Audioslave"].size() == 2, "els estils del grup s'ajunten");
            comprova (cancons::reanomenaDisc (b, "Audioslave", "Out of Exile", "Audioslave", "Out Of Exile") == 2, "el disc");
            comprova (cancons::reanomenaDisc (b, "Soundgarden", "Badmotorfinger", "Chris Cornell", "Badmotorfinger") == 1 && b.cancons[3].meta.grup == "Chris Cornell", "moure un disc a un altre grup");
            comprova (cancons::reanomenaGrup (b, "Audioslave", "") == 0, "sense nom, res");
        });
    }
}
