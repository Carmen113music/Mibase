// 1.61: suggeriments d'internet (MusicBrainz i Last.fm), sense xarxa: llegir respostes i traduir etiquetes.
#include "mibase/Internet.h"

namespace
{
    void proves161()
    {
        using namespace mibase;
        prova ("1.61 MusicBrainz: el disc i els seus gèneres", []
        {
            const std::string cerca = R"({"release-groups":[{"id":"abc-1","score":100,"title":"Louder Than Love"},{"id":"x","score":60}]})";
            comprova (internet::idDelDisc (cerca) == "abc-1", "el disc més semblant");
            comprova (internet::idDelDisc (R"({"release-groups":[{"id":"x","score":50}]})").empty(), "si no s'assembla prou, cap");
            comprova (internet::idDelDisc ("no és json").empty(), "una resposta dolenta no peta");
            const std::string disc = R"({"genres":[{"name":"heavy metal","count":2},{"name":"grunge","count":7}],"tags":[{"name":"seen live","count":9}]})";
            const auto g = internet::generes (disc);
            comprova (g.size() == 2 && g[0] == "grunge", "els gèneres, els més votats primer (les etiquetes, no)");
            const auto t = internet::generes (R"({"artists":[{"tags":[{"name":"alternative rock","count":3}]}]})");
            comprova (t.size() == 1 && t[0] == "alternative rock", "d'un grup, si no hi ha gèneres, les etiquetes");
            comprova (internet::estilSuggerit ({ "alternative rock", "grunge" }, { "Rock", "Grunge" }) == "Grunge", "un estil que ja tens (1.62: el nom sencer, no «rock» dins d'«alternative rock»)");
            comprova (internet::estilSuggerit ({ "grunge" }, { "Indie-pop" }) == "Grunge", "si no, el gènere");
            const auto u = internet::urlCercaDisc ("Soundgarden", "Louder Than Love");
            comprova (u.find ("musicbrainz.org/ws/2/release-group/?query=") != std::string::npos && u.find (' ') == std::string::npos && u.find ("fmt=json") != std::string::npos, "l'adreça");
        });

        prova ("1.61 Last.fm: les etiquetes de la cançó, traduïdes a les d'en Roger", []
        {
            const std::string r = R"({"toptags":{"tag":[{"name":"grunge","count":100},{"name":"Heavy","count":40},{"name":"energetic","count":20},{"name":"mellow","count":5},{"name":"anthem","count":"16"}]}})";
            const auto e = internet::etiquetesLastfm (r);
            comprova (e.size() == 5 && e[0].first == "grunge" && e[1].first == "heavy", "llegides (en minúscules, per pes)");
            const auto t = internet::taula (internet::taulaPerDefecte() + "\n# un comentari\ngrunge = #grunge\n");
            const auto s = internet::tradueix (e, t);
            comprova (std::find (s.begin(), s.end(), "canyera") != s.end() && std::count (s.begin(), s.end(), "canyera") == 1, "heavy i energetic → canyera (una vegada)");
            comprova (std::find (s.begin(), s.end(), "himne") != s.end(), "anthem → himne (el pes en text també)");
            comprova (std::find (s.begin(), s.end(), "íntima") == s.end(), "mellow amb poc pes, no");
            comprova (std::find (s.begin(), s.end(), "grunge") != s.end(), "una línia afegida a la taula");
            const auto una = internet::etiquetesLastfm (R"({"toptags":{"tag":{"name":"sad","count":100}}})");
            comprova (una.size() == 1 && una[0].first == "sad", "amb una sola etiqueta (sense llista)");
            comprova (internet::etiquetesLastfm (R"({"error":6,"message":"Track not found"})").empty(), "cançó no trobada");
        });

        prova ("1.61 MusicBrainz: les etiquetes d'una cançó (sense clau)", []
        {
            comprova (internet::idDeLaCanco (R"({"recordings":[{"id":"r1","score":95},{"id":"r2","score":90}]})") == "r1", "la cançó més semblant");
            const auto e = internet::etiquetesMusicBrainz (R"({"genres":[{"name":"Grunge","count":3}],"tags":[{"name":"grunge","count":1},{"name":"melancholic","count":1}]})");
            comprova (e.size() == 2 && e[0].first == "grunge" && e[0].second == 3, "gèneres i etiquetes junts, sense repetir");
            const auto s = internet::tradueix (e, internet::taula (internet::taulaPerDefecte()), 1);
            comprova (s.size() == 1 && s[0] == "melancòlica", "traduïdes amb la mateixa taula");
        });

        prova ("1.61 Els suggeriments es desen a la fitxa", []
        {
            cancons::Biblioteca b;
            cancons::Fitxa f; f.fitxer = "a.mp3"; f.etiquetesSuggerides = { "canyera", "himne" }; f.estilSuggerit = "Grunge"; f.cercadaInternet = true;
            b.cancons.push_back (f);
            auto r = cancons::llegeix (cancons::desa (b));
            comprova (r && r->cancons[0].etiquetesSuggerides.size() == 2 && r->cancons[0].estilSuggerit == "Grunge" && r->cancons[0].cercadaInternet, "es desen i es llegeixen");
        });
    }
}
