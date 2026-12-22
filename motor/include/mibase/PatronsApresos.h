#pragma once
// 1.119: els patrons que Mibase aprèn de les cançons de la biblioteca (el Lector): de l'acompanyament separat de cada
// part (on cauen els cops, si sona sostingut o tallat) en surt un rasgueig de guitarra i una base de piano, amb el
// títol de la cançó i la part. Van a la carpeta «Après per Mibase» dels menús de patrons.

#include "mibase/BibliotecaCancons.h"
#include "mibase/Guitarra.h"
#include "mibase/LectorAcomp.h"
#include "mibase/Piano.h"

#include <optional>
#include <string>
#include <vector>

namespace mibase::apres
{
    inline constexpr const char* grup = "Après per Mibase";

    /** El rasgueig d'una part (passos de 16 setzenes, o 8 corxeres si no n'hi ha cap a contratemps de setzena).
        Cap si la part no té prou so o prou cops (menys de 2). */
    std::optional<guitarra::Patro> rasgueig (const lector::EstadistiquesAcomp& e, const std::string& id, const std::string& nom);
    /** La base de piano: la mà dreta, l'acord als mateixos cops; l'esquerra, la fonamental al primer i al tercer temps. */
    std::optional<piano::Patro> basePiano (const lector::EstadistiquesAcomp& e, const std::string& id, const std::string& nom);

    struct Patrons
    {
        std::vector<guitarra::Patro> guitarra;
        std::vector<piano::Patro> piano;
    };
    /** De totes les cançons analitzades en 4/4 de la biblioteca, ordenades pel títol. Les parts amb el mateix
        rasgueig dins una cançó només surten un cop. Si n'hi ha molts, van en carpetes de 40 («Après per Mibase (A–F)»). */
    Patrons dela (const cancons::Biblioteca& b);
    /** Els posa als menús (guitarra::posaApresos i piano::posaApresos). */
    void posa (const Patrons& p);
}
