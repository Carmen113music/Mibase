#pragma once
// 1.121: patrons de baix. Com els de guitarra i de piano: el patró és el ritme i quines notes de l'acord toca
// (arrel, tercera, quinta...); l'acord ve de la pista d'Acords (o del clip). Si canvia l'acord, el baix el segueix.
#include "mibase/Harmonia.h"
#include "mibase/PartCanco.h"
#include "mibase/Projecte.h"
#include <string>
#include <vector>

namespace mibase::baix
{
    /** Quina nota toca un pas. Res: continua sonant la d'abans (o res, si no n'hi havia). */
    enum class Grau { Res, Silenci, Arrel, Segona, Tercera, Quarta, Quinta, Sexta, Setena, Octava,
                      Apropament,       // «A»: un semitò per sota de l'arrel de l'acord que ve (si l'acord canvia d'aquí a un temps; si no, la quinta)
                      ApropamentDalt,   // «a»: un semitò per sobre
                      Morta };          // «x»: nota morta (cop apagat, sense to clar)
    struct Pas
    {
        Grau grau = Grau::Res;
        int octava = 0;          // -1 «-5» (la quinta de sota), +1 «+3»
        bool accent = false;     // «>»
        bool fluix = false;      // «~» (ghost note)
        bool curt = false;       // «!» staccato
        bool operator== (const Pas&) const = default;
    };
    /** Una casella per paraula: «R» arrel · «2» «3» «4» «5» «6» «7» «8» graus (3 i 5 són els de l'acord: menor, major,
        disminuït...; 7, la setena de l'acord o la menor si no en té) · «A» / «a» apropament a l'acord que ve · «x» nota
        morta · «.» continua sonant · «_» silenci. Davant: «-» una octava avall, «+» amunt. Darrere: «>» accent, «~»
        fluix, «!» curt. */
    std::vector<Pas> llegeixPassos (const std::string& text);
    std::string textPassos (const std::vector<Pas>& v);

    struct Patro
    {
        std::string id, nom, grup, compas = "4/4";
        long long pasTicks = 480;
        std::vector<Pas> passos;
        double gate = 0.9;       // quant sona cada nota del tros que li toca (fins a la següent)
        int vel = 96;
        std::string de;          // un patró propi desat com a variació d'aquest (id); buit = patró nou
    };

    const std::vector<Patro>& patrons();
    inline constexpr const char* grupPropis = "Els meus baixos";
    /** Els patrons de baix de l'usuari (id «baix:propi:<nom>»). patro() també els troba. */
    const std::vector<Patro>& propis();
    void posaPropis (std::vector<Patro> v);
    Patro fesPropi (const std::string& nom, long long pasTicks, const std::vector<Pas>& passos, const std::string& de = {});
    std::string textPropis (const std::vector<Patro>& v);
    std::vector<Patro> llegeixPropis (const std::string& json);
    /** Per id; també les variacions per part de la cançó («<id>~tornada»). */
    const Patro* patro (const std::string& id);
    /** La variació per a una part de la cançó. Estrofa: més buit (només els temps, deixant sonar) · Pre-tornada:
        corxeres d'arrel que empenyen · Tornada: ple, amb l'octava als contratemps buits i accent a l'u · Pont: notes
        llargues (arrel i quinta). */
    Patro variacioPart (const Patro& p, PartCanco v);
    /** «R · 5 · 8 · 5 ·» per a les llistes. */
    std::string dibuix (const Patro& p);

    struct Opcions { int vel = 0; double tempo = 120.0; double variacio = 0.0; unsigned llavor = 1; int octava = 0; };
    /** Les notes del patró amb aquest acord durant «durada» ticks (el patró es repeteix; ticks des de zero).
        «seguent»: l'acord que ve (per a l'apropament); «canvi»: a quin tick canvia (-1 si no se sap). L'arrel va a
        l'octava greu del baix (de mi 1 a re# 2); amb un acord amb baix («C/E»), l'arrel és la nota del baix. */
    std::vector<Nota> toca (const harmonia::AcordPad& acord, const harmonia::AcordPad& seguent, long long canvi,
                            const Patro& p, long long durada, const Opcions& o = {});

    BlocPatro blocDe (const Patro* p, long long ini, long long dur, double variacio, unsigned llavor, int vel);
    Patro patroDeBloc (const BlocPatro& b);
}
