#include "mibase/GuitarRack.h"

#include <sstream>

// 1.5: els presets de fàbrica del Guitar Rack (cadenes senceres: pedals, ampli, pantalla i micròfons).
// Llenguatge curt: «amp=… clau=valor … | pedal [loop] [off] control=valor … | …».
// Al primer tros: amp, cab, alt i qualsevol paràmetre fix (gain, bass, canal, mica, posa, room…).
namespace mibase::guitarrack
{
    std::string construeix (const std::string& descripcio)
    {
        GuitarRack r;
        r.buidaPlaca();
        std::vector<std::string> trossos;
        {
            std::string t;
            for (char ch : descripcio + "|")
            {
                if (ch == '|') { trossos.push_back (t); t.clear(); }
                else t += ch;
            }
        }
        auto parells = [] (const std::string& s)
        {
            std::vector<std::pair<std::string, std::string>> v;
            std::istringstream is (s);
            std::string w;
            while (is >> w)
            {
                const auto e = w.find ('=');
                if (e == std::string::npos) v.push_back ({ w, "" });
                else v.push_back ({ w.substr (0, e), w.substr (e + 1) });
            }
            return v;
        };
        for (size_t t = 0; t < trossos.size(); ++t)
        {
            const auto ps = parells (trossos[t]);
            if (ps.empty()) continue;
            if (t == 0)
            {
                for (auto& [k, v] : ps) if (k == "amp") r.posaAmpli (std::max (0, indexAmpli (v)), true);
                for (auto& [k, v] : ps) if (k == "cab") r.posaCab (std::max (0, indexCab (v)), true);
                for (auto& [k, v] : ps)
                {
                    if (k == "amp" || k == "cab") continue;
                    if (k == "alt") { r.posaAltaveu (std::max (0, indexAltaveu (v))); continue; }
                    for (int p = 0; p < numFixos; ++p) if (k == infoFix (p).clau) r.posa (p, std::stof (v));
                }
                continue;
            }
            const std::string clau = ps[0].first;
            bool loop = false, off = false;
            for (auto& [k, v] : ps) { if (k == "loop") loop = true; if (k == "off") off = true; }
            const int k = r.afegeix (clau, -1, loop);
            auto* p = r.pedal (k);
            if (p == nullptr) continue;
            p->on.store (! off);
            for (auto& [kk, v] : ps)
            {
                if (v.empty()) continue;
                for (int c = 0; c < p->numControls(); ++c) if (p->model().controls[(size_t) c].clau == kk) p->posa (c, std::stof (v));
            }
        }
        return r.estat();
    }

    const std::vector<std::string>& categories()
    {
        static const std::vector<std::string> c = { "Net", "Crunch", "Rock", "Alt guany", "Ambient", "Indie", "Estils",
                                                "U2", "Radiohead", "Led Zeppelin", "Bon Jovi", "Two Door Cinema Club", "Guitarristes" };
        return c;
    }

    namespace
    {
        struct Def { const char* nom; const char* cat; const char* desc; const char* cadena; };
        const Def defs[] = {
            // ---------------------------------------------------------------- Net
            { "Clean Fender", "Net", "El net americà de referència: brillant, ample i amb molla.",
              "amp=twin gain=4 bass=5 middle=4 treble=6 reverb=3 cab=fender212 mica=0 posa=0.35 dista=0.15 room=12 | keeley sustain=3 level=5 blend=6" },
            { "Indie Rock Clean", "Net", "Net britànic amb campana, compressor suau i una plate curta.",
              "amp=ac30 canal=0 gain=4 bass=5 treble=6 presence=4 cab=vox212 mica=0 posa=0.4 micb=2 mesclab=30 room=15 | keeley sustain=4 blend=6 | plate loop decay=3 mix=2.5" },
            { "Dreamy Chorus", "Net", "Net amb chorus càlid, eco digital i hall: per a arpegis.",
              "amp=twin gain=3.5 treble=6.5 reverb=1 cab=fender212 room=15 | cs3 sustain=4 | ce2 rate=2.5 depth=6 | dd3 loop level=3.5 feedback=4 time=420 | rv6 loop level=4 time=6 mode=1" },
            { "Funky Clean", "Net", "Net sec i percussiu amb compressor de pedal i una mica de phaser.",
              "amp=twin gain=3 bass=4 middle=5 treble=7 bright=1 cab=fender212 room=8 | dynacomp output=6 sens=6 | phase90 off speed=3" },
            { "Jazz Box", "Net", "Net rodó i fosc per a acords amb setenes.",
              "amp=deluxe gain=3 bass=6 treble=3.5 reverb=2 cab=fender112 mica=2 posa=0.5 dista=0.2 room=18" },
            { "Country Snap", "Net", "Net brillant amb compressor i slapback curt.",
              "amp=twin gain=4 bass=4 middle=5 treble=7 bright=1 cab=fender212 room=8 | dynacomp output=6 sens=5 | dd3 loop level=4 feedback=1 time=110" },
            { "Surf 62", "Net", "Molla de caixa que degota i trèmolo a punt.",
              "amp=deluxe gain=4.5 bass=5 treble=6.5 cab=fender112 room=10 | fenderspring dwell=7 mix=5 tone=6 | tr2 off rate=6 wave=3 depth=6" },
            // ---------------------------------------------------------------- Crunch
            { "British Crunch", "Crunch", "El crunch d'un Plexi amb el volum alt: obert i dinàmic.",
              "amp=plexi canal=1 gain=6.5 bass=4 middle=7 treble=6 presence=5 cab=1960 alt=greenback mica=0 posa=0.3 room=12" },
            { "Classic Rock Marshall", "Crunch", "Plexi empès amb un Screamer i un eco analògic fosc.",
              "amp=plexi canal=1 gain=7 bass=4 middle=7 treble=6.5 presence=6 cab=1960 alt=greenback micb=1 mesclab=25 room=12 | ts808 drive=2 tone=6 level=7 | carbon loop regen=3 mix=3 delay=380" },
            { "Vintage Blues", "Crunch", "Tweed que s'esqueixa amb un Centaur per empènyer els solos.",
              "amp=bassman canal=1 gain=5.5 bass=4 middle=6 treble=6 presence=5 cab=fender410 room=15 | klon gain=3 treble=5.5 output=6.5 | rv6 loop level=3 time=4 mode=3" },
            { "Indie Rock Crunch", "Crunch", "Top Boost amb un Blues Driver: crunch brillant de guitarres indie.",
              "amp=ac30 canal=1 gain=5 bass=5 treble=6 presence=3 cab=vox212 mica=0 posa=0.35 room=12 | bd2 gain=4 tone=5.5 level=6 | plate loop decay=3 mix=2" },
            { "Tweed Breakup", "Crunch", "Un Deluxe gairebé al màxim: el crunch més natural.",
              "amp=deluxe gain=7.5 bass=4.5 treble=6 reverb=2 cab=fender112 mica=0 posa=0.4 room=15" },
            { "Radio Rock", "Crunch", "Rock de ràdio: JC 800 net de fang, mitjos al seu lloc.",
              "amp=jcm800 gain=5.5 bass=4.5 middle=6 treble=6 presence=5 master=5 cab=1960 alt=v30 mica=0 posa=0.3 micb=1 mesclab=30 room=10 | ts9 drive=1.5 tone=6 level=7 | dd3 loop level=2.5 feedback=2 time=330" },
            // ---------------------------------------------------------------- Rock
            { "Stadium Rock", "Rock", "Gran i ample: guany mitjà, delay amb tempo i plate.",
              "amp=jcm800 gain=7 bass=5 middle=6 treble=6 presence=6 master=6 cab=1960 alt=v30 micb=2 mesclab=35 room=20 | ts808 drive=2 tone=6 level=7 | timeline loop type=1 repeats=4 mix=3.5 tempo=2 | plate loop decay=5 mix=3" },
            { "80s Lead", "Rock", "Lead dels 80: Screamer, chorus al loop, delay i hall.",
              "amp=jcm800 gain=8 bass=5 middle=6.5 treble=6.5 presence=6 master=6 cab=1960 alt=v30 room=18 | ts808 drive=1.5 tone=6.5 level=8 | ce2 loop rate=2 depth=4 | dd7 loop level=4 feedback=4 time=420 mode=2 | rv6 loop level=4 time=6 mode=1" },
            { "Heavy Rock", "Rock", "Rock dur i gruixut amb un 5150 al canal Rhythm.",
              "amp=5150 canal=0 gain=7 bass=6 middle=5 treble=6 presence=5 master=5 cab=mesa412 alt=v30 mica=0 posa=0.25 micb=1 mesclab=30 room=8 gate=-68 | ts9 drive=1 tone=6 level=7" },
            { "Hard Rock Lead", "Rock", "Lead cremós d'un Solo 100 amb un eco darrere.",
              "amp=slo canal=2 gain=6.5 bass=5 middle=6 treble=6 presence=5 master=5 cab=1960 alt=v30 room=15 | dd3 loop level=3.5 feedback=4 time=450 | plate loop decay=4 mix=2" },
            { "Brown Sound", "Rock", "El «brown sound» calent amb un phaser lent.",
              "amp=evh5150iii canal=2 gain=6 bass=5 middle=6 treble=6 presence=5 master=5 cab=mesa412 alt=g12h room=18 | phase90 speed=2 | plate loop decay=4 mix=2.5" },
            { "Modern Alternative", "Rock", "Recto Vintage amb una RAT: alternatiu modern, gruixut però clar.",
              "amp=rectifier canal=1 gain=5.5 bass=5 middle=5 treble=6 presence=5 master=5 cab=mesa412 alt=v30 micb=2 mesclab=25 room=10 gate=-70 | rat dist=4 filter=4 volume=6" },
            // ---------------------------------------------------------------- Alt guany
            { "Modern Metal", "Alt guany", "Ajustat i precís: Power Bowl, gate i un Screamer de «tight».",
              "amp=powerball canal=2 gain=6.5 bass=6 middle=5 treble=6 presence=6 master=5 extra=5 bright=1 cab=mesa412 alt=v30 mica=0 posa=0.2 dista=0.05 room=6 gate=-62 | ns2 threshold=-60 decay=60 | ts9 drive=0 tone=7 level=8" },
            { "Thrash Mark", "Alt guany", "Lead i ritme amb el Graphic V en V.",
              "amp=markiic canal=1 gain=6 bass=4 middle=5 treble=7 presence=5 master=5 extra=6 cab=mesa112 alt=evm12l mica=0 posa=0.25 room=6 gate=-62 | ns2 threshold=-58" },
            { "Nu Wall", "Alt guany", "Recto Modern: un mur de greus.",
              "amp=rectifier canal=2 gain=6.5 bass=6 middle=4 treble=6 presence=5 master=5 cab=mesa412 alt=v30 micb=1 mesclab=40 room=6 gate=-60 | ns2 threshold=-56 decay=70" },
            { "Diesel Wall", "Alt guany", "El quart canal del Diesel 4 amb un Super Drive davant.",
              "amp=vh4 canal=3 gain=6 bass=5 middle=6 treble=6 presence=5 master=5 cab=mesa412 alt=v30 room=8 gate=-62 | ns2 threshold=-60 | sd1 drive=1 tone=6 level=7" },
            // ---------------------------------------------------------------- Ambient
            { "Shoegaze Atmosphere", "Ambient", "Fuzz, chorus profund, eco fosc i un núvol de reverb.",
              "amp=twin gain=5 bass=5 middle=5 treble=5.5 reverb=0 cab=fender212 room=25 | muff sustain=7 tone=4 volume=5 | smallclone rate=3 depth=1 | memoryman loop level=5 blend=5 feedback=6 delay=420 depth=5 | bigsky loop type=5 decay=8 mix=6 tone=4 mod=6" },
            { "Ambient Guitar", "Ambient", "Entrades amb el volum, ecos modulats i shimmer.",
              "amp=deluxe gain=4 bass=5 treble=5 cab=fender112 mica=2 room=25 | volume pedal=100 | dd7 loop level=5 feedback=6 time=600 mode=2 | bigsky loop type=6 decay=8 mix=5 tone=5 mod=4" },
            { "Post-Rock", "Ambient", "Crescendos: net-crunch amb delay amb tempo i hall llarg.",
              "amp=ac30 canal=1 gain=5 bass=5 treble=6 presence=4 cab=vox212 room=20 | bd2 off gain=6 level=6 | timeline loop type=0 repeats=5 mix=4 filter=5 tempo=2 | bigsky loop type=1 decay=7 mix=4" },
            { "Dub Space", "Ambient", "Eco de cinta que s'acumula i molla.",
              "amp=twin gain=4 treble=6 cab=fender212 room=10 | spaceecho loop rate=5 intensity=6 echo=6 mode=3 reverb=3" },
            { "Vibe Machine", "Ambient", "El vaivé psicodèlic davant d'un tweed.",
              "amp=bassman canal=1 gain=5 middle=6 cab=fender410 room=15 | univibe speed=4 intensity=7 mode=0 | rv6 loop level=3 time=5 mode=3" },
            // ---------------------------------------------------------------- Indie
            { "Britpop 95", "Indie", "Top Boost amb un Obsessive Drive: guitarres de tornada britàniques.",
              "amp=ac30 canal=1 gain=5.5 bass=5 treble=6.5 presence=3 cab=vox212 room=12 | ocd volume=6 drive=4 tone=6 mode=1 | plate loop decay=3 mix=2" },
            { "Garage Fuzz", "Indie", "Brut i senzill: Distortion Plus en un Deluxe.",
              "amp=deluxe gain=6.5 bass=5 treble=6 cab=fender112 room=12 | distplus dist=7 output=6" },
            { "Octave Fuzz", "Indie", "Fuzz amb l'octava baixa: riffs gruixuts a una corda.",
              "amp=rockerverb canal=1 gain=4 bass=5 middle=6 treble=5 master=5 cab=orange412 room=10 | oc2 oct1=6 oct2=2 direct=7 | muff sustain=6 tone=5 volume=5" },
            { "Wah Rhythm", "Indie", "Wah per a ritmes funky (automatitza el pedal).",
              "amp=twin gain=4 treble=6.5 cab=fender212 room=8 | crybaby pedal=45 | dynacomp output=5 sens=4" },
            // ---------------------------------------------------------------- Estils
            { "Desert Stoner", "Estils", "Orange calent amb un fuzz enorme: stoner del desert.",
              "amp=rockerverb canal=1 gain=6 bass=6 middle=7 treble=5 master=5 cab=orange412 alt=v30 room=10 | muff sustain=6 tone=4 volume=6" },
            { "Seattle 92", "Estils", "Grunge: Rodent, JC 900 i molt de greu.",
              "amp=jcm900 canal=1 gain=5 bass=6 middle=5 treble=6 presence=5 master=5 cab=1960 alt=v30 room=8 | rat dist=6 filter=4 volume=6 | smallclone off rate=3" },
            { "Madchester", "Estils", "Wah, chorus i un crunch net per ballar.",
              "amp=twin gain=5 treble=6 bright=1 cab=fender212 room=12 | crybaby pedal=60 | ce2 rate=2 depth=5 | rv6 loop level=3 time=4 mode=1" },
            { "Whammy Dive", "Estils", "Un Whammy d'octava amb una distorsió moderna.",
              "amp=5150 canal=1 gain=5.5 bass=5 middle=6 treble=6 cab=mesa412 alt=v30 room=8 gate=-62 | whammy pedal=0 mode=1 | ns2 threshold=-58" },
            // ---------------------------------------------------------------- 1.142: a l'estil de guitarristes i cançons (equips aproximats)
            { "The Edge · Where the Streets Have No Name", "U2", "Campana britànica i eco a la corxera amb punt: toca corxeres i l'eco fa la resta. L'original va a 126 bpm.",
              "amp=ac30 canal=1 gain=4.5 bass=4 treble=6.5 presence=3 cab=vox212 mica=0 posa=0.35 micb=3 mesclab=25 room=15 | dynacomp output=5.5 sens=3.5 | timeline loop type=0 repeats=4.5 mix=4.5 filter=7 mod=3 tempo=2 | plate loop decay=5 mix=2.5" },
            { "The Edge · Pride", "U2", "Eco analògic amb punt i un punt de crunch: semicorxeres amb la mà morta. L'original va a 106 bpm.",
              "amp=ac30 canal=1 gain=5 bass=4.5 treble=6.5 presence=3 cab=vox212 mica=0 posa=0.35 room=15 | dynacomp output=5.5 sens=3 | timeline loop type=2 repeats=4 mix=4 filter=6 mod=3 tempo=2 | plate loop decay=4 mix=2" },
            { "The Edge · I Will Follow", "U2", "Compressor, Super Drive i el Memory Lad: el so dels primers discos, amb dues cordes que ressonen.",
              "amp=ac30 canal=1 gain=5 bass=4 treble=7 presence=2.5 cab=vox212 mica=0 posa=0.3 room=20 | cs3 sustain=4 level=5.5 | sd1 drive=1.5 tone=6 level=5.5 | memoryman loop level=5 blend=4 feedback=3.5 delay=340 depth=4" },
            { "The Edge · Sunday Bloody Sunday", "U2", "Arpegi sec i tallant, gairebé sense eco: tot l'atac de la pua.",
              "amp=ac30 canal=1 gain=5.5 bass=4 treble=7 presence=2.5 cab=vox212 mica=0 posa=0.25 room=18 | dynacomp output=5.5 sens=4 | memoryman loop level=5 blend=2 feedback=2 delay=180 depth=2" },
            { "The Edge · Bad", "U2", "Net, amb un eco amb punt tan fort com la nota: el bucle infinit de dues notes.",
              "amp=ac30 canal=0 gain=5 bass=4.5 treble=6.5 presence=3 cab=vox212 mica=0 posa=0.4 micb=3 mesclab=30 room=20 | cali76 input=5 output=5 ratio=0 dry=3 | timeline loop type=2 repeats=5 mix=5 filter=6 mod=4 tempo=2 | bigsky loop type=1 decay=5 mix=2.5 tone=5 mod=3" },
            { "The Edge · With or Without You", "U2", "Notes que no s'acaben mai: molt de sustain, entrada amb el pedal de volum i un núvol darrere. Automatitza el volum.",
              "amp=ac30 canal=1 gain=5 bass=5 treble=5.5 presence=4 cab=vox212 mica=2 posa=0.4 room=20 | cali76 input=8 output=5 attack=7 release=5 ratio=2 dry=0 | muff sustain=5 tone=4 volume=4 | volume pedal=100 | timeline loop type=2 repeats=5.5 mix=4.5 filter=5 mod=4 tempo=2 | bigsky loop type=1 decay=7.5 mix=4.5 tone=4.5 mod=4" },
            { "The Edge · The Fly", "U2", "L'Edge brut dels 90: distorsió, un filtre que quaqueja i eco curt.",
              "amp=ac30 canal=1 gain=6 bass=5 treble=6.5 presence=3 cab=vox212 mica=0 posa=0.3 room=12 | autowah sens=4 range=5 reso=4 mode=0 | rat dist=5 filter=3.5 volume=5.5 | ce2 loop rate=3 depth=4 | dd3 loop level=3 feedback=2.5 time=140" },
            { "The Edge · Mysterious Ways", "U2", "Fuzz amb filtre d'envolupant: el riff funky que parla.",
              "amp=ac30 canal=1 gain=5 bass=5 treble=6 presence=4 cab=vox212 mica=0 posa=0.35 room=10 | muff sustain=4 tone=6 volume=5 | envfilter sens=6 peak=6.5 range=1 mode=1 dir=0 | dd3 loop level=2 feedback=1.5 time=110" },
            { "The Edge · Elevation", "U2", "Fuzz gruixut amb wah a mig camí i una octava baixa.",
              "amp=ac30 canal=1 gain=6 bass=5.5 treble=6 presence=3.5 cab=vox212 mica=0 posa=0.3 room=10 | oc2 oct1=4 oct2=0 direct=8 | muff sustain=6 tone=6 volume=5 | crybaby pedal=55 | plate loop decay=3 mix=1.5" },
            { "The Edge · Beautiful Day", "U2", "Brillant i obert: crunch lleuger, eco amb punt i hall.",
              "amp=ac30 canal=1 gain=5.5 bass=4.5 treble=7 presence=2.5 cab=vox212 mica=0 posa=0.3 micb=3 mesclab=25 room=18 | bd2 gain=3 tone=5.5 level=6 | timeline loop type=0 repeats=3.5 mix=3.5 filter=7 mod=3 tempo=2 | rv6 loop level=3.5 time=6 mode=1" },
            { "The Edge · Vertigo", "U2", "Rock directe: l'AC a tot drap i un eco curt que l'engreixa.",
              "amp=ac30 canal=1 gain=7.5 bass=5 treble=6.5 presence=3 cab=vox212 alt=greenback mica=0 posa=0.3 micb=1 mesclab=30 room=12 | ts9 drive=2 tone=6 level=7 | dd3 loop level=2.5 feedback=1 time=90" },
            { "Jonny Greenwood · Creep", "Radiohead", "La tornada: els cops morts i el mur. Apaga el Brown Eye per a l'arpegi net de l'estrofa.",
              "amp=deluxe gain=5 bass=5 middle=6 treble=6 reverb=1 cab=fender112 alt=evm12l mica=0 posa=0.3 room=12 gate=-70 | beod volume=6 gain=7.5 bass=5 treble=6 tight=4 presence=6 | plate loop decay=4 mix=2" },
            { "Jonny Greenwood · Just", "Radiohead", "Distorsió moderna i Whammy de dues octaves: puja el pedal al final de la frase.",
              "amp=twin gain=4 bass=5 middle=6 treble=6 cab=fender212 mica=0 posa=0.3 room=12 gate=-68 | whammy pedal=0 mode=0 | beod volume=6 gain=7 bass=5 treble=6 tight=5 presence=6" },
            { "Jonny Greenwood · My Iron Lung", "Radiohead", "Riff net amb l'octava de dalt del Whammy. Encén el Brown Eye per a l'explosió.",
              "amp=twin gain=4.5 bass=4.5 middle=5 treble=6.5 cab=fender212 mica=0 posa=0.35 room=15 gate=-72 | whammy pedal=100 mode=5 | beod off volume=6 gain=8 bass=5 treble=6 tight=4 presence=6 | plate loop decay=3 mix=2" },
            { "Jonny Greenwood · Paranoid Android", "Radiohead", "El tros dur: Super Drive cap a un Brit amb el Little Stone girant a poc a poc.",
              "amp=ac30 canal=1 gain=6.5 bass=5 treble=6 presence=4 cab=vox212 mica=0 posa=0.3 micb=1 mesclab=30 room=12 gate=-70 | smallstone rate=2 color=0 | beod volume=6 gain=6.5 bass=5 treble=5.5 tight=4 presence=5 | spaceecho loop rate=6 intensity=2 echo=2 mode=1 reverb=2" },
            { "Jonny Greenwood · Planet Telex", "Radiohead", "Phaser marcat, trèmolo i eco de cinta: tot es mou.",
              "amp=ac30 canal=1 gain=5 bass=5 treble=6 presence=4 cab=vox212 mica=0 posa=0.35 room=18 | bd2 gain=5 level=6 | smallstone rate=3.5 color=1 | tr2 rate=6 wave=3 depth=4 | spaceecho loop rate=5 intensity=4 echo=4 mode=3 reverb=3" },
            { "Jonny Greenwood · Subterranean Homesick Alien", "Radiohead", "Net que sura: phaser lent, eco de cinta i un hall enorme.",
              "amp=twin gain=3.5 bass=5 middle=5 treble=6 reverb=2 cab=fender212 mica=3 posa=0.4 room=25 | keeley sustain=4 blend=6 | smallstone rate=2 color=0 | spaceecho loop rate=4 intensity=5 echo=5 mode=4 reverb=4 | bigsky loop type=1 decay=7 mix=4 tone=5 mod=5" },
            { "Jonny Greenwood · Climbing Up the Walls", "Radiohead", "Fosc i malaltís: fuzz tapat, cinta que s'acumula i un núvol.",
              "amp=deluxe gain=5 bass=6 treble=3.5 cab=fender112 mica=2 posa=0.6 room=30 | muff sustain=5 tone=2.5 volume=4.5 | tr2 rate=4 wave=2 depth=4 | spaceecho loop rate=3 intensity=6 echo=5 mode=5 treble=3 reverb=4 | bigsky loop type=5 decay=8 mix=5 tone=3 mod=5" },
            { "Jonny Greenwood · Ambient de cordes", "Radiohead", "La guitarra feta orquestra: octaves de dalt, entrada amb el volum i un núvol. Automatitza el volum.",
              "amp=twin gain=3 bass=5 middle=5 treble=4.5 cab=fender212 mica=2 posa=0.5 room=30 | cali76 input=7 output=5 attack=7 ratio=1 dry=0 | pog dry=4 sub=3 up=5 up2=2 | volume pedal=100 | timeline loop type=1 repeats=5 mix=3.5 filter=4 mod=5 time=620 | bigsky loop type=5 decay=9 mix=6.5 tone=4 mod=6" },
            { "Jonny Greenwood · Ràdio perduda", "Radiohead", "Textura trencada: eco lo-fi, ressonància i phaser. Per fer soroll bonic.",
              "amp=twin gain=5 bass=4 middle=7 treble=6 cab=fender212 mica=1 posa=0.6 room=25 | envfilter sens=5 peak=6 range=1 mode=1 dir=0 | smallstone rate=1.5 color=1 | timeline loop type=4 repeats=7 mix=5 filter=3.5 grit=7 mod=7 time=310 | bigsky loop type=4 decay=8 mix=5 tone=4 mod=7" },
            { "Radiohead · Street Spirit (arpegi)", "Radiohead", "L'arpegi net i fosc, amb una mica de sala. Sense adorns.",
              "amp=ac30 canal=0 gain=4 bass=5 treble=5.5 presence=4.5 cab=vox212 mica=0 posa=0.45 micb=3 mesclab=30 room=22 | keeley sustain=4 level=5 blend=5 | plate loop decay=5 predelay=20 mix=3" },
            { "Radiohead · No Surprises (arpegi)", "Radiohead", "Brillant com una capsa de música: compressió, aguts oberts i plate.",
              "amp=twin gain=3 bass=3.5 middle=4 treble=7.5 bright=1 reverb=1 cab=fender212 mica=3 posa=0.3 room=20 | keeley sustain=6 level=5.5 blend=7 tone=6 | plate loop decay=5.5 mix=3.5 damping=3" },
            { "Radiohead · Let Down (arpegi)", "Radiohead", "Arpegis que s'enreden: eco de corxera amb punt suau, modulació i hall.",
              "amp=twin gain=3.5 bass=4 middle=4.5 treble=7 bright=1 cab=fender212 mica=3 posa=0.35 room=22 | keeley sustain=5 blend=6 | ce2 rate=2 depth=2.5 | timeline loop type=0 repeats=3 mix=3 filter=6 mod=4 tempo=2 | bigsky loop type=1 decay=6 mix=3.5 tone=6 mod=3" },
            { "Radiohead · Weird Fishes (arpegi)", "Radiohead", "Arpegi ràpid, net i eixut, amb el compressor que ho iguala tot.",
              "amp=twin gain=3.5 bass=4.5 middle=5 treble=6 cab=fender212 mica=0 posa=0.4 micb=3 mesclab=40 room=14 | keeley sustain=5.5 level=5.5 blend=7 | plate loop decay=3.5 mix=2" },
            { "Ed O'Brien · Núvols", "Radiohead", "El fons de moltes cançons: volum, eco modulat i shimmer. Acords llargs.",
              "amp=ac30 canal=0 gain=4 bass=4.5 treble=6 presence=4 cab=vox212 mica=3 posa=0.4 room=30 | cali76 input=6 output=5 ratio=1 dry=2 | volume pedal=100 | timeline loop type=2 repeats=6 mix=4.5 filter=5 mod=6 time=540 | bigsky loop type=6 decay=8 mix=5.5 tone=5 mod=5" },
            { "Radiohead · Bodysnatchers", "Radiohead", "Fuzz cru i nasal, sec i a la cara.",
              "amp=deluxe gain=6.5 bass=5 middle=6 treble=6 cab=fender112 mica=1 posa=0.3 room=8 gate=-66 | distplus dist=8.5 output=6 | ge7 b100=-3 b800=4 b1k6=3 b6k4=-3" },
            { "Jimmy Page · Good Times Bad Times", "Led Zeppelin", "El so del primer disc: un ampli petit al límit en una sala gran.",
              "amp=deluxe gain=8.5 bass=4 middle=7 treble=6.5 cab=fender112 alt=greenback mica=1 posa=0.35 dista=0.35 room=30 | distplus dist=3.5 output=5.5" },
            { "Jimmy Page · Whole Lotta Love", "Led Zeppelin", "Plexi gruixut, sala i un punt de molla: el riff.",
              "amp=plexi canal=1 gain=8 bass=5 middle=7.5 treble=6 presence=5 cab=1960 alt=greenback mica=0 posa=0.3 dista=0.25 micb=3 mesclab=35 room=28 | fenderspring loop dwell=3 mix=1.5 tone=5" },
            { "Jimmy Page · Black Dog", "Led Zeppelin", "Riff molt comprimit i directe, amb els mitjos al davant.",
              "amp=hiwatt gain=8.5 bass=5 middle=7 treble=6 presence=5 master=7 cab=1960 alt=g12h mica=1 posa=0.3 room=10 | cali76 input=8.5 output=6 attack=8 release=8 ratio=3 dry=0 | distplus dist=4 output=6" },
            { "Jimmy Page · Dazed and Confused", "Led Zeppelin", "Fuzz, wah i cinta que es repeteix: la part de l'arc i la psicodèlia.",
              "amp=plexi canal=1 gain=6.5 bass=5 middle=6 treble=6 presence=4 cab=1960 alt=greenback mica=0 posa=0.4 room=30 | crybaby pedal=50 | distplus dist=7 output=5.5 | spaceecho loop rate=4 intensity=6 echo=5.5 mode=4 reverb=4" },
            { "Jimmy Page · Since I've Been Loving You", "Led Zeppelin", "Blues lent: tweed calent que plora quan hi piques fort.",
              "amp=bassman canal=1 gain=6 bass=5 middle=6 treble=6 presence=4.5 cab=fender410 mica=0 posa=0.4 dista=0.3 micb=3 mesclab=35 room=28 | klon gain=3 treble=5 output=6 | plate loop decay=5 mix=2.5" },
            { "Jimmy Page · No Quarter", "Led Zeppelin", "Submarí: wah a mig camí, phaser lent i un crunch espès.",
              "amp=plexi canal=0 gain=7 bass=6 middle=6 treble=5 presence=4 cab=1960 alt=greenback mica=2 posa=0.4 room=22 | crybaby pedal=35 | phase90 speed=1.5 | ts808 drive=4 tone=4.5 level=6 | bigsky loop type=1 decay=5 mix=3 tone=4 mod=4" },
            { "Jimmy Page · Kashmir", "Led Zeppelin", "Ampli obert amb un phaser molt lent: el riff que puja.",
              "amp=plexi canal=1 gain=6.5 bass=5.5 middle=6.5 treble=6 presence=5 cab=1960 alt=g12h mica=0 posa=0.3 dista=0.25 micb=3 mesclab=30 room=25 | phase90 speed=1.5 | plate loop decay=4 mix=2" },
            { "Jimmy Page · Stairway to Heaven (solo)", "Led Zeppelin", "El solo: ampli petit que canta, amb sala natural i un eco curt.",
              "amp=deluxe gain=8 bass=4.5 middle=7 treble=6.5 cab=fender112 alt=greenback mica=1 posa=0.3 dista=0.25 room=25 | klon gain=5 treble=6 output=7 | carbon loop regen=2 mix=2 delay=130 | plate loop decay=5.5 mix=3" },
            { "Jimmy Page · The Rain Song", "Led Zeppelin", "Net càlid i ample, per a acords oberts i afinacions estranyes.",
              "amp=hiwatt gain=4 bass=5 middle=5 treble=6 presence=4.5 master=5 cab=hiwatt mica=3 posa=0.4 room=22 | keeley sustain=3.5 blend=5 | plate loop decay=4.5 mix=2.5" },
            { "Richie Sambora · Livin' on a Prayer (riff)", "Bon Jovi", "Mur dels 80. No tenim «talk box»: el filtre automàtic només s'hi acosta; apaga'l per a la tornada.",
              "amp=jcm800 gain=7 bass=4.5 middle=7 treble=6 presence=5.5 master=6 cab=1960 alt=v30 mica=0 posa=0.3 micb=1 mesclab=30 room=15 gate=-68 | envfilter sens=5 peak=7 range=0 mode=1 dir=0 | sd1 drive=1.5 tone=5.5 level=7 | ce2 loop rate=2 depth=3 | plate loop decay=5 mix=2.5" },
            { "Richie Sambora · Livin' on a Prayer (solo)", "Bon Jovi", "Lead que canta amb wah, eco i hall. Mou o automatitza el wah.",
              "amp=jcm800 gain=8 bass=5 middle=7 treble=6 presence=6 master=6 cab=1960 alt=v30 mica=0 posa=0.3 room=18 gate=-70 | crybaby pedal=65 | ts808 drive=2.5 tone=6 level=8 | dd3 loop level=3.5 feedback=3.5 time=400 | rv6 loop level=3.5 time=6 mode=1" },
            { "Richie Sambora · Wanted Dead or Alive", "Bon Jovi", "Net brillant amb octaves de dalt, com si fossin dotze cordes, chorus i plate.",
              "amp=twin gain=3 bass=4 middle=4 treble=7 bright=1 cab=fender212 mica=3 posa=0.3 room=18 | pog dry=8 sub=0 up=2.5 up2=0 | keeley sustain=4.5 blend=6 | ce2 rate=2.5 depth=4 | dd3 loop level=2.5 feedback=2.5 time=400 | plate loop decay=5.5 mix=3" },
            { "Richie Sambora · You Give Love a Bad Name", "Bon Jovi", "Brit calent, Screamer i un chorus que l'eixampla.",
              "amp=jcm800 gain=7.5 bass=5 middle=6 treble=6.5 presence=6 master=6 cab=1960 alt=v30 mica=0 posa=0.25 micb=1 mesclab=30 room=15 gate=-66 | ts808 drive=2 tone=6 level=7.5 | ce2 loop rate=1.5 depth=3.5 | plate loop decay=4 mix=2.5" },
            { "Richie Sambora · Always", "Bon Jovi", "Balada dels 90: el vibe que gira davant d'un crunch cantant, eco i hall.",
              "amp=jcm800 gain=6 bass=5 middle=6.5 treble=5.5 presence=5 master=6 cab=1960 alt=greenback mica=0 posa=0.35 room=20 | univibe speed=3 intensity=6 mode=0 volume=5.5 | ts808 drive=2.5 tone=5 level=7 | dd3 loop level=3.5 feedback=4 time=480 | rv6 loop level=4 time=7 mode=1" },
            { "Richie Sambora · It's My Life", "Bon Jovi", "Més modern i gruixut: Ultra Gain, greus plens i sec.",
              "amp=jcm2000 canal=1 gain=6 bass=5.5 middle=5.5 treble=6 presence=5.5 master=6 extra=4 cab=1960 alt=v30 mica=0 posa=0.25 micb=1 mesclab=35 room=8 gate=-64 | sd1 drive=1 tone=6 level=7 | ns2 threshold=-58" },
            { "Two Door Cinema Club · What You Know", "Two Door Cinema Club", "El riff ballable: net molt comprimit, atac de pua, una mica de chorus i eco curt.",
              "amp=ac30 canal=0 gain=5 bass=3.5 treble=7.5 presence=2.5 cab=vox212 mica=0 posa=0.25 room=10 | dynacomp output=6 sens=6 | ce2 rate=2.5 depth=2.5 | dd3 loop level=2.5 feedback=2 time=110 | plate loop decay=2.5 mix=1.5" },
            { "Two Door Cinema Club · Undercover Martyn", "Two Door Cinema Club", "Línies agudes i ràpides: net brillant amb un punt de crunch i sec.",
              "amp=ac30 canal=1 gain=4.5 bass=3.5 treble=7 presence=2.5 cab=vox212 mica=0 posa=0.25 room=10 gate=-74 | dynacomp output=6 sens=5 | bd2 gain=2.5 tone=6 level=5.5 | plate loop decay=2.5 mix=1.5" },
            { "Two Door Cinema Club · Something Good Can Work", "Two Door Cinema Club", "Net assolellat, compressor i una reverb petita.",
              "amp=twin gain=3.5 bass=4 middle=5 treble=7 bright=1 cab=fender212 mica=0 posa=0.3 room=12 | dynacomp output=5.5 sens=5 | rv6 loop level=2.5 time=3 mode=0" },
            { "Two Door Cinema Club · I Can Talk", "Two Door Cinema Club", "Més brut i nerviós: Top Boost empès, eco a semicorxeres.",
              "amp=ac30 canal=1 gain=6.5 bass=4 treble=7 presence=2.5 cab=vox212 mica=0 posa=0.25 micb=1 mesclab=20 room=10 gate=-68 | ocd volume=6 drive=3.5 tone=6 mode=1 | timeline loop type=0 repeats=2 mix=2.5 filter=6 mod=0 tempo=5" },
            { "Two Door Cinema Club · Sun", "Two Door Cinema Club", "El riff que sembla un sinte: fuzz amb octaves, retallat i sec.",
              "amp=ac30 canal=1 gain=4.5 bass=5 treble=6 presence=4 cab=vox212 mica=0 posa=0.3 room=6 gate=-62 | cali76 input=7 output=5 ratio=2 dry=0 | pog dry=6 sub=4 up=3 up2=0 | muff sustain=6 tone=6.5 volume=5 | ge7 b200=-3 b1k6=4 b6k4=-4" },
            { "Two Door Cinema Club · Sleep Alone", "Two Door Cinema Club", "Net amb eco a la corxera amb punt i un hall discret.",
              "amp=ac30 canal=0 gain=5 bass=4 treble=7 presence=3 cab=vox212 mica=0 posa=0.3 micb=3 mesclab=25 room=14 | dynacomp output=5.5 sens=5 | ce2 rate=2 depth=3 | timeline loop type=0 repeats=3 mix=3 filter=6 mod=2 tempo=2 | rv6 loop level=2.5 time=5 mode=1" },
            { "David Gilmour · Comfortably Numb (solo)", "Guitarristes", "Fuzz que canta dins un Hi-Watt net, eco llarg i un vaivé suau.",
              "amp=hiwatt gain=4.5 bass=5 middle=6 treble=5.5 presence=4.5 master=6 cab=hiwatt mica=3 posa=0.4 room=22 | cs3 sustain=3 level=5 | muff sustain=7 tone=4 volume=5 | bf2 manual=5 depth=2.5 rate=1 res=1.5 | dd7 loop level=4 feedback=3.5 time=480 mode=1 | plate loop decay=6 mix=3" },
            { "David Gilmour · Shine On You Crazy Diamond", "Guitarristes", "Net amb molt de cos: compressor, phaser lent i cinta.",
              "amp=twin gain=4 bass=5 middle=6 treble=6 cab=fender212 alt=evm12l mica=3 posa=0.35 room=25 | dynacomp output=5.5 sens=4.5 | phase90 speed=1 | spaceecho loop rate=4 intensity=4 echo=3.5 mode=3 reverb=2 | plate loop decay=6 mix=3" },
            { "Jimi Hendrix · Little Wing", "Guitarristes", "Net al límit amb el vibe girant i una sala càlida.",
              "amp=plexi canal=0 gain=5 bass=5 middle=6 treble=6 presence=4 cab=1960 alt=greenback mica=3 posa=0.4 room=22 | univibe speed=3.5 intensity=5 mode=0 volume=5 | plate loop decay=4.5 mix=2.5" },
            { "Brian May · Bohemian Rhapsody (solo)", "Guitarristes", "Un booster d'aguts contra un AC al màxim: canta i no fa mal.",
              "amp=ac30 canal=0 gain=9 bass=4.5 treble=5.5 presence=4.5 cab=vox212 alt=greenback mica=1 posa=0.35 room=16 | ge7 b100=-9 b200=-6 b800=3 b1k6=6 b3k2=5 level=6 | plate loop decay=4 mix=2" },
            { "Slash · Sweet Child O' Mine", "Guitarristes", "Brit gras i cantant, amb els mitjos amunt i un eco darrere.",
              "amp=jcm800 gain=7 bass=5.5 middle=7 treble=5.5 presence=5 master=6 cab=1960 alt=v30 mica=0 posa=0.35 micb=2 mesclab=25 room=15 gate=-70 | ts808 drive=1.5 tone=4.5 level=6.5 | dd3 loop level=2.5 feedback=3 time=430 | plate loop decay=4 mix=2" },
            { "Andy Summers · Every Breath You Take", "Guitarristes", "Arpegi amb la mà morta: compressor, chorus ample i eco curt.",
              "amp=hiwatt gain=3.5 bass=4.5 middle=5 treble=6 presence=5 master=5 cab=1960 alt=greenback mica=0 posa=0.35 room=12 | dynacomp output=5.5 sens=6 | bf2 manual=6 depth=4 rate=1.5 res=2 | ce2 loop rate=2 depth=4 | dd3 loop level=2 feedback=2 time=120" },
            { "Johnny Marr · This Charming Man", "Guitarristes", "Campanetes: net brillant molt comprimit i un chorus discret.",
              "amp=twin gain=3.5 bass=3.5 middle=4.5 treble=7.5 bright=1 reverb=1.5 cab=fender212 mica=0 posa=0.3 micb=3 mesclab=30 room=14 | cs3 sustain=6 level=5.5 tone=6 | ce2 rate=2 depth=2.5 | plate loop decay=3.5 mix=2" },
            { "Johnny Marr · How Soon Is Now?", "Guitarristes", "El trèmolo profund que batega. Ajusta el Rate al tempo de la cançó.",
              "amp=twin gain=5 bass=5 middle=5 treble=6 cab=fender212 mica=0 posa=0.35 room=20 | bd2 gain=3 level=5.5 | tr2 rate=7 wave=6 depth=9 | plate loop decay=5 mix=3" },
            { "Robert Smith · A Forest", "Guitarristes", "Fred i boirós: flanger, eco i una sala buida.",
              "amp=twin gain=3.5 bass=4.5 middle=4 treble=6.5 cab=fender212 mica=3 posa=0.4 room=28 | bf2 manual=5 depth=6 rate=1.5 res=4 | dd7 loop level=4 feedback=4 time=380 mode=1 | rv6 loop level=4 time=6 mode=1" },
            { "Kurt Cobain · Come As You Are", "Guitarristes", "El Little Clone aquós sobre un net amb cos. Encén el Dist One per a la tornada.",
              "amp=twin gain=4.5 bass=5 middle=5 treble=5.5 cab=fender212 alt=v30 mica=0 posa=0.35 room=12 gate=-72 | ds1 off level=5 tone=5 dist=7 | smallclone rate=3 depth=1" },
            { "John Frusciante · Under the Bridge", "Guitarristes", "Net nu i càlid: només els dits, l'ampli i una mica de sala.",
              "amp=superreverb gain=4 bass=5 middle=6 treble=5.5 reverb=1.5 cab=fender410 mica=3 posa=0.35 room=16 | keeley sustain=3 blend=5 | plate loop decay=3 mix=1.5" },
            { "John Frusciante · Can't Stop", "Guitarristes", "Riff sec i percussiu amb un punt de brutícia, sense greus de més.",
              "amp=plexi canal=0 gain=5.5 bass=4 middle=7 treble=6 presence=5 cab=1960 alt=greenback mica=0 posa=0.3 room=10 gate=-72 | ds1 level=4.5 tone=4.5 dist=2 | plate loop decay=2.5 mix=1.5" },
            { "Kevin Shields · Only Shallow", "Guitarristes", "Un mur que es torça: fuzz, reverb abans de l'ampli i to que balla.",
              "amp=ac30 canal=1 gain=7 bass=5 treble=6 presence=4 cab=vox212 mica=0 posa=0.35 micb=2 mesclab=40 room=25 | bigsky type=0 decay=4 mix=6 tone=5 mod=7 | muff sustain=8 tone=6 volume=5 | smallclone rate=1.5 depth=1 | bigsky loop type=1 decay=6 mix=3.5 tone=5 mod=6" },
            { "Slowdive · Alison", "Guitarristes", "Dream pop: capes de chorus, eco i núvol sobre un net suau.",
              "amp=twin gain=4 bass=5 middle=4.5 treble=5.5 cab=fender212 mica=3 posa=0.4 room=28 | bd2 gain=4 level=5 | ce2 rate=2 depth=6 | memoryman loop level=5 blend=4.5 feedback=5 delay=430 depth=5 | bigsky loop type=5 decay=8 mix=5 tone=5 mod=5" },
            { "Jack White · Seven Nation Army", "Guitarristes", "Una octava avall amb el Whammy i un ampli petit: el baix que no és baix.",
              "amp=superreverb gain=6 bass=6 middle=6 treble=5 cab=fender410 mica=1 posa=0.3 room=14 | whammy pedal=100 mode=3 | muff off sustain=7 tone=6 volume=5 | plate loop decay=2.5 mix=1" },
            { "Josh Homme · No One Knows", "Guitarristes", "Mitjos tancats i gruixuts, com si l'ampli fos dins d'una caixa.",
              "amp=rockerverb canal=1 gain=5 bass=6 middle=8 treble=4 master=6 cab=orange412 alt=evm12l mica=1 posa=0.45 room=6 gate=-64 | ge7 b100=2 b400=4 b800=6 b1k6=2 b3k2=-4 b6k4=-8 level=1" },
            { "Coldplay · Yellow", "Guitarristes", "Crunch obert i brillant amb plate: acords grans que ressonen.",
              "amp=ac30 canal=1 gain=6.5 bass=5 treble=6 presence=3.5 cab=vox212 mica=0 posa=0.35 micb=3 mesclab=30 room=20 | ocd volume=5.5 drive=3 tone=5.5 mode=0 | plate loop decay=5 mix=3" },
            { "Coldplay · Eco de tornada", "Guitarristes", "Línies agudes amb eco amb punt i molt d'espai.",
              "amp=ac30 canal=1 gain=5 bass=4 treble=6.5 presence=3 cab=vox212 mica=0 posa=0.35 room=18 | bd2 gain=3 level=6 | timeline loop type=0 repeats=4.5 mix=4 filter=6 mod=3 tempo=2 | bigsky loop type=1 decay=6.5 mix=4 tone=5.5 mod=3" },
            { "The Strokes · Last Nite", "Guitarristes", "Un ampli petit cruixint, mitjós i sec: garatge de Nova York.",
              "amp=deluxe gain=6 bass=4 middle=7 treble=6 cab=fender112 mica=0 posa=0.35 room=8 gate=-74 | ocd volume=5 drive=2.5 tone=5 mode=0" },
            { "Arctic Monkeys · Do I Wanna Know?", "Guitarristes", "Riff pesat i vintage: fuzz contingut, octava baixa i molla.",
              "amp=bassman canal=1 gain=6 bass=6 middle=6 treble=5.5 presence=4 cab=fender410 mica=1 posa=0.35 room=14 gate=-68 | oc2 oct1=3 oct2=0 direct=8 | distplus dist=5 output=5.5 | fenderspring loop dwell=5 mix=2.5 tone=4.5" },
            { "Interpol · Obstacle 1", "Guitarristes", "Dues guitarres que piquen: crunch net, eco curt i sala fosca.",
              "amp=twin gain=6.5 bass=5 middle=6 treble=6 cab=fender212 mica=0 posa=0.35 room=22 | ts808 drive=2.5 tone=5 level=6 | holygrail loop reverb=3 mode=1 | dd3 loop level=2 feedback=2 time=250" },
        };
    }

    /** El volum de sortida de cada preset (dB), mesurat perquè tots sonin semblant de forts sense passar-se de pics. */
    const std::pair<const char*, float> nivellsPreset[] = {
{ "Clean Fender", -2.4f },
{ "Indie Rock Clean", 3.6f },
{ "Dreamy Chorus", -3.0f },
{ "Funky Clean", -0.9f },
{ "Jazz Box", 7.2f },
{ "Country Snap", -3.9f },
{ "Surf 62", 0.9f },
{ "British Crunch", -0.5f },
{ "Classic Rock Marshall", -2.5f },
{ "Vintage Blues", -1.0f },
{ "Indie Rock Crunch", -1.8f },
{ "Tweed Breakup", -5.0f },
{ "Radio Rock", 2.3f },
{ "Stadium Rock", -0.5f },
{ "80s Lead", -2.4f },
{ "Heavy Rock", -0.3f },
{ "Hard Rock Lead", 1.2f },
{ "Brown Sound", -0.0f },
{ "Modern Alternative", 1.2f },
{ "Modern Metal", -0.2f },
{ "Thrash Mark", 1.0f },
{ "Nu Wall", 2.4f },
{ "Diesel Wall", 0.2f },
{ "Shoegaze Atmosphere", -2.9f },
{ "Ambient Guitar", 1.8f },
{ "Post-Rock", -0.4f },
{ "Dub Space", -2.0f },
{ "Vibe Machine", 3.1f },
{ "Britpop 95", -2.2f },
{ "Garage Fuzz", -7.1f },
{ "Octave Fuzz", 0.3f },
{ "Wah Rhythm", 5.9f },
{ "Desert Stoner", -0.2f },
{ "Seattle 92", 1.0f },
{ "Madchester", 2.1f },
{ "Whammy Dive", 0.6f },
{ "The Edge · Where the Streets Have No Name", 0.2f },
{ "The Edge · Pride", -2.1f },
{ "The Edge · I Will Follow", -3.0f },
{ "The Edge · Sunday Bloody Sunday", -2.4f },
{ "The Edge · Bad", 0.6f },
{ "The Edge · With or Without You", 0.1f },
{ "The Edge · The Fly", -3.3f },
{ "The Edge · Mysterious Ways", -1.4f },
{ "The Edge · Elevation", -2.6f },
{ "The Edge · Beautiful Day", -1.6f },
{ "The Edge · Vertigo", -1.7f },
{ "Jonny Greenwood · Creep", -4.7f },
{ "Jonny Greenwood · Just", -5.9f },
{ "Jonny Greenwood · My Iron Lung", -1.4f },
{ "Jonny Greenwood · Paranoid Android", -1.0f },
{ "Jonny Greenwood · Planet Telex", -2.9f },
{ "Jonny Greenwood · Subterranean Homesick Alien", 0.2f },
{ "Jonny Greenwood · Climbing Up the Walls", -0.2f },
{ "Jonny Greenwood · Ambient de cordes", 11.8f },
{ "Jonny Greenwood · Ràdio perduda", -3.4f },
{ "Radiohead · Street Spirit (arpegi)", 3.5f },
{ "Radiohead · No Surprises (arpegi)", -1.0f },
{ "Radiohead · Let Down (arpegi)", 0.2f },
{ "Radiohead · Weird Fishes (arpegi)", 0.7f },
{ "Ed O'Brien · Núvols", 1.6f },
{ "Radiohead · Bodysnatchers", -7.6f },
{ "Jimmy Page · Good Times Bad Times", -9.2f },
{ "Jimmy Page · Whole Lotta Love", -3.4f },
{ "Jimmy Page · Black Dog", -11.3f },
{ "Jimmy Page · Dazed and Confused", -6.0f },
{ "Jimmy Page · Since I've Been Loving You", -2.4f },
{ "Jimmy Page · No Quarter", -6.0f },
{ "Jimmy Page · Kashmir", 0.0f },
{ "Jimmy Page · Stairway to Heaven (solo)", -9.6f },
{ "Jimmy Page · The Rain Song", 3.5f },
{ "Richie Sambora · Livin' on a Prayer (riff)", 1.1f },
{ "Richie Sambora · Livin' on a Prayer (solo)", -1.1f },
{ "Richie Sambora · Wanted Dead or Alive", 1.2f },
{ "Richie Sambora · You Give Love a Bad Name", -0.6f },
{ "Richie Sambora · Always", -3.6f },
{ "Richie Sambora · It's My Life", 0.0f },
{ "Two Door Cinema Club · What You Know", -1.7f },
{ "Two Door Cinema Club · Undercover Martyn", -2.0f },
{ "Two Door Cinema Club · Something Good Can Work", -3.4f },
{ "Two Door Cinema Club · I Can Talk", -2.1f },
{ "Two Door Cinema Club · Sun", -0.9f },
{ "Two Door Cinema Club · Sleep Alone", -0.0f },
{ "David Gilmour · Comfortably Numb (solo)", -2.6f },
{ "David Gilmour · Shine On You Crazy Diamond", 0.2f },
{ "Jimi Hendrix · Little Wing", 4.2f },
{ "Brian May · Bohemian Rhapsody (solo)", -7.2f },
{ "Slash · Sweet Child O' Mine", -0.4f },
{ "Andy Summers · Every Breath You Take", 3.5f },
{ "Johnny Marr · This Charming Man", -3.4f },
{ "Johnny Marr · How Soon Is Now?", -4.6f },
{ "Robert Smith · A Forest", 1.7f },
{ "Kurt Cobain · Come As You Are", -0.2f },
{ "John Frusciante · Under the Bridge", 1.2f },
{ "John Frusciante · Can't Stop", 1.3f },
{ "Kevin Shields · Only Shallow", -1.0f },
{ "Slowdive · Alison", -1.4f },
{ "Jack White · Seven Nation Army", -3.7f },
{ "Josh Homme · No One Knows", -2.3f },
{ "Coldplay · Yellow", -1.2f },
{ "Coldplay · Eco de tornada", -2.6f },
{ "The Strokes · Last Nite", -3.2f },
{ "Arctic Monkeys · Do I Wanna Know?", -2.1f },
{ "Interpol · Obstacle 1", -7.9f },
    };

    const std::vector<Preset>& presetsFabrica()
    {
        static const std::vector<Preset> v = []
        {
            std::vector<Preset> r;
            for (const auto& d : defs)
            {
                std::string c = d.cadena;
                for (const auto& [n, db] : nivellsPreset)
                    if (std::string (n) == d.nom)
                    {
                        const auto barra = c.find ('|');
                        c.insert (barra == std::string::npos ? c.size() : barra, " sortida=" + std::to_string (db) + " ");
                    }
                r.push_back ({ d.nom, d.cat, d.desc, construeix (c) });
            }
            return r;
        }();
        return v;
    }

    const std::string& estatInicial()
    {
        static const std::string s = construeix (
            "amp=plexi canal=1 gain=5.5 bass=4.5 middle=7 treble=6 presence=5 cab=1960 alt=greenback mica=0 posa=0.3 dista=0.1 room=12 "
            "| ts808 off drive=2 tone=6 level=7 | dd3 loop off level=3 feedback=3 time=380 | rv6 loop level=3 time=4 mode=1");
        return s;
    }
}
