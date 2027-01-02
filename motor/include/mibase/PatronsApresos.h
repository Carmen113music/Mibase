#pragma once
// 1.119: els patrons que Mibase aprèn de les cançons de la biblioteca (el Lector): de l'acompanyament separat de cada
// part (on cauen els cops, si sona sostingut o tallat) en surt un rasgueig de guitarra i una base de piano, amb el
// títol de la cançó i la part. Van a la carpeta «Après per Mibase» dels menús de patrons.

#include "mibase/BibliotecaCancons.h"
#include "mibase/Guitarra.h"
#include "mibase/LectorAcomp.h"
#include "mibase/PartCanco.h"
#include "mibase/Piano.h"

#include <optional>
#include <string>
#include <vector>
#include "mibase/PatronsBateria.h"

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
        std::vector<guitarra::Patro> guitarra;   // un per cançó (el ritme de l'estrofa; si no, de la tornada), amb el títol
        std::vector<piano::Patro> piano;
        // 1.120: les parts de la cançó (estrofa, pre-tornada, tornada, pont) són les variacions d'aquell patró
        std::vector<guitarra::Patro> variacionsGuitarra;   // id: «<id del patró>~tornada»...
        std::vector<piano::Patro> variacionsPiano;
        // 1.138: la bateria de cada cançó (amb les correccions fetes al Lector); les parts de la cançó en són les variacions
        std::vector<bateria::PatroPropi> bateria;
    };
    /** De totes les cançons analitzades en 4/4 de la biblioteca: un patró per cançó, amb les parts com a variacions.
        Els rasgueigs repetits només surten un cop (el de la primera cançó per títol). Van en carpetes pel ritme
        («Après per Mibase: corxeres, obert»...) i, si en una n'hi ha més de 40, per lletres. */
    /** 1.135: només dels ritmes que fa clarament un sol instrument (Fitxa::clars). */
    Patrons dela (const cancons::Biblioteca& b);
    /** 1.148: l'id del patró de guitarra d'una cançó. */
    std::string idGuitarra (const std::string& fitxer);
    /** Els posa als menús (guitarra::posaApresos i piano::posaApresos). */
    void posa (const Patrons& p);
}
