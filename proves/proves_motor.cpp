#include "mibase/TempoTap.h"
#include "mibase/EditaEstructura.h"
#include "mibase/LectorMetrica.h"
#include "mibase/Arranjament.h"
// Proves automàtiques del motor de Mibase.
// S'executen a qualsevol sistema (Linux a la sessió de Claude, Windows a GitHub Actions).

#include <tuple>
#include "mibase/ClicDeProva.h"
#include "mibase/CuaSenseBloqueig.h"
#include "mibase/MesuraLatencia.h"
#include "mibase/Mesurador.h"
#include "mibase/MotorDiagnostic.h"
#include "mibase/ProjecteDisc.h"
#include "mibase/Edicio.h"
#include "mibase/Gravadora.h"
#include "mibase/MotorEstudi.h"
#include "mibase/Wav.h"
#include "mibase/SinteSenzill.h"
#include "mibase/Midi.h"
#include "mibase/SubBass.h"
#include "mibase/Lead.h"
#include <functional>
#include "mibase/Harmonia.h"
#include "mibase/Guitarra.h"
#include "mibase/Piano.h"
#include "mibase/GeneralMidi.h"
#include "mibase/PresetsPads.h"
#include "mibase/TeclatAcords.h"
#include "mibase/Bateria.h"
#include "mibase/Elastic.h"
#include "mibase/DeteccioAcords.h"
#include "mibase/LectorCancons.h"
#include "mibase/BibliotecaCancons.h"
#include "mibase/LectorBateria.h"
#include "mibase/LectorBaix.h"
#include "mibase/PatronsBateria.h"
#include "mibase/SeguimentCapcal.h"
#include "mibase/Reverb.h"
#include "mibase/Equalitzador.h"
#include "mibase/Bump.h"
#include "mibase/OneKnobs.h"
#include "mibase/Afinador.h"
#include "mibase/Assaig.h"
#include "mibase/VocalMelody.h"
#include "mibase/Actualitzacio.h"

#include <algorithm>
#include <map>
#include <set>
#include <cmath>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <random>
#include <sstream>
#include <cstdlib>
#include <string>
#include <vector>

namespace
{
    int fallades = 0;
    int comprovacions = 0;

    void comprova (bool condicio, const std::string& que)
    {
        ++comprovacions;
        if (! condicio)
        {
            ++fallades;
            std::printf ("    FALLA: %s\n", que.c_str());
        }
    }

    void prova (const char* nom, const std::function<void()>& f)
    {
        // MIBASE_PROVES=text: només les proves que contenen el text (per anar més de pressa).
        if (const char* filtre = std::getenv ("MIBASE_PROVES"); filtre != nullptr && std::string (nom).find (filtre) == std::string::npos) return;
        const int abans = fallades;
        f();
        std::printf ("%s %s\n", fallades == abans ? "[ok]   " : "[FALLA]", nom);
    }

    float pic (const std::vector<float>& v, size_t des, size_t fins)
    {
        float p = 0.0f;
        for (size_t i = des; i < std::min (fins, v.size()); ++i)
            p = std::max (p, std::abs (v[i]));
        return p;
    }

    bool totFinit (const std::vector<float>& v)
    {
        return std::all_of (v.begin(), v.end(), [] (float x) { return std::isfinite (x); });
    }

    using namespace mibase;

    // Simula un cable de la sortida a l'entrada: el que surt torna 'retard' mostres després, amb soroll.
    MesuraLatencia::Resultat simulaCable (double fs, int bloc, int retard, float guany, float soroll, bool connectat)
    {
        MotorDiagnostic motor;
        motor.prepara (fs, bloc);
        motor.clicActiu = true;   // durant la mesura s'ha de silenciar sol
        comprova (motor.latencia().demana(), "es pot demanar la mesura");

        // Tot el que ha sortit fins ara; l'entrada en llegeix 'retard' mostres enrere.
        // (Com a la realitat, el retard sempre és més gran que el bloc.)
        std::vector<float> historia;
        std::mt19937 gen (1234);
        std::uniform_real_distribution<float> dist (-soroll, soroll);

        std::vector<float> in ((size_t) bloc), outL ((size_t) bloc), outR ((size_t) bloc);
        const float* entrades[] = { in.data() };
        float* sortides[] = { outL.data(), outR.data() };

        for (int iter = 0; iter < 100000 && ! motor.latencia().teDades(); ++iter)
        {
            const long long inici = (long long) historia.size();
            for (int i = 0; i < bloc; ++i)
            {
                const long long t = inici + i - retard;
                const float tornat = (t >= 0 && t < (long long) historia.size()) ? historia[(size_t) t] : 0.0f;
                in[(size_t) i] = (connectat ? guany * tornat : 0.0f) + dist (gen);
            }

            motor.processa (entrades, 1, sortides, 2, bloc);
            historia.insert (historia.end(), outL.begin(), outL.end());
        }

        comprova (motor.latencia().teDades(), "la mesura s'acaba");
        return motor.latencia().calcula();
    }

    /** Instrument de prova: apunta els missatges que rep (amb la mostra absoluta) i fa so mentre té notes enceses. */
    struct InstrumentProva : Instrument
    {
        struct Rebut { long long mostra; int estat, d1, d2; };
        std::vector<Rebut> rebuts;
        long long mostra = 0;
        int enceses = 0, apagaTots = 0;
        void prepara (double, int) override { rebuts.reserve (100000); }
        void processa (const EventInstrument* e, int n, float* L, float* R, int m) noexcept override
        {
            for (int i = 0; i < n; ++i)
            {
                rebuts.push_back ({ mostra + e[i].offset, e[i].estat, e[i].dada1, e[i].dada2 });
                const int t = e[i].estat & 0xF0;
                if (t == 0x90 && e[i].dada2 > 0) ++enceses;
                else if (t == 0x80 || t == 0x90) --enceses;
            }
            for (int i = 0; i < m; ++i) { L[i] = enceses > 0 ? 0.1f : 0.0f; R[i] = L[i]; }
            mostra += m;
        }
        void apagaTot() noexcept override { ++apagaTots; enceses = 0; }
        bool fentSo() const noexcept override { return true; }   // sempre es processa: així el comptador de mostres és exacte
        int ons() const { int k = 0; for (auto& r : rebuts) if ((r.estat & 0xF0) == 0x90 && r.d2 > 0) ++k; return k; }
        int offs() const { int k = 0; for (auto& r : rebuts) if ((r.estat & 0xF0) == 0x80 || ((r.estat & 0xF0) == 0x90 && r.d2 == 0)) ++k; return k; }
    };
}

#include "proves_veu.inc"
#include "proves_sampler.inc"
#include "proves_biblioteca.inc"
#include "proves_tempo.inc"
#include "proves_guitarra.inc"
#include "proves_gm.inc"
#include "proves_031.inc"
#include "proves_032.inc"
#include "proves_034.inc"
#include "proves_036.inc"
#include "proves_033.inc"
#include "proves_040.inc"
#include "proves_042.inc"
#include "proves_043.inc"
#include "proves_045.inc"
#include "proves_047.inc"
#include "proves_048.inc"
#include "proves_049.inc"
#include "proves_050.inc"
#include "proves_051.inc"
#include "proves_053.inc"
#include "proves_054.inc"
#include "proves_055.inc"
#include "proves_056.inc"
#include "proves_057.inc"
#include "proves_059.inc"
#include "proves_060.inc"
#include "proves_061.inc"
#include "proves_062.inc"
#include "proves_063.inc"
#include "proves_065.inc"
#include "proves_066.inc"
#include "proves_067.inc"
#include "proves_068.inc"
#include "proves_069.inc"
#include "proves_070.inc"
#include "proves_071.inc"
#include "proves_073.inc"
#include "proves_081.inc"
#include "proves_083.inc"
#include "proves_085.inc"
#include "proves_086.inc"
#include "proves_087.inc"
#include "proves_088.inc"
#include "proves_089.inc"
#include "proves_090.inc"
#include "proves_091.inc"
#include "proves_093.inc"
#include "proves_094.inc"
#include "proves_095.inc"
#include "proves_096.inc"
#include "proves_097.inc"
#include "proves_098.inc"
#include "proves_099.inc"
#include "proves_100.inc"
#include "proves_101.inc"
#include "proves_102.inc"
#include "proves_103.inc"
#include "proves_104.inc"
#include "proves_105.inc"
#include "proves_106.inc"
#include "proves_110.inc"
#include "proves_112.inc"
#include "proves_113.inc"
#include "proves_114.inc"
#include "proves_115.inc"
#include "proves_116.inc"
#include "proves_117.inc"
#include "proves_118.inc"
#include "proves_123.inc"
#include "proves_124.inc"
#include "proves_125.inc"
#include "proves_126.inc"
#include "proves_127.inc"
#include "proves_128.inc"
#include "proves_129.inc"
#include "proves_130.inc"
#include "proves_131.inc"
#include "proves_132.inc"
#include "proves_133.inc"
#include "proves_134.inc"
#include "proves_135.inc"
#include "proves_136.inc"
#include "proves_141.inc"
#include "proves_143.inc"
#include "proves_144.inc"
#include "proves_147.inc"
#include "proves_149.inc"
#include "proves_150.inc"
#include "proves_152.inc"
#include "proves_154.inc"
#include "proves_157.inc"
#include "proves_158.inc"
#include "proves_159.inc"
#include "proves_160.inc"
#include "proves_161.inc"
#include "proves_162.inc"
#include "proves_163.inc"
#include "proves_164.inc"
#include "proves_166.inc"
#include "proves_167.inc"
#include "proves_169.inc"
#include "proves_170.inc"
#include "proves_171.inc"
#include "proves_172.inc"
#include "proves_173.inc"
#include "proves_174.inc"
#include "proves_175.inc"
#include "proves_176.inc"
#include "proves_177.inc"
#include "proves_178.inc"
#include "proves_179.inc"
#include "proves_180.inc"
#include "proves_181.inc"
#include "proves_182.inc"
#include "proves_183.inc"
#include "proves_185.inc"
#include "proves_186.inc"
#include "proves_187.inc"
#include "proves_188.inc"
#include "proves_190.inc"
#include "proves_191.inc"
#include "proves_192.inc"
#include "proves_193.inc"
#include "proves_1931.inc"
#include "proves_194.inc"
#include "proves_196.inc"
#include "proves_197.inc"
#include "proves_198.inc"
#include "proves_199.inc"
#include "proves_1100.inc"
#include "proves_1101.inc"
#include "proves_1102.inc"
#include "proves_1104.inc"
#include "proves_1105.inc"
#include "proves_1108.inc"
#include "proves_1109.inc"
#include "proves_1110.inc"
#include "proves_1111.inc"
#include "proves_1113.inc"
#include "proves_1117.inc"
#include "proves_1119.inc"
#include "proves_1121.inc"
#include "proves_1122.inc"
#include "proves_1123.inc"
#include "proves_1124.inc"
#include "proves_1125.inc"
#include "proves_1128.inc"
#include "proves_1130.inc"
#include "proves_1132.inc"
#include "proves_1133.inc"
#include "proves_1135.inc"
#include "proves_1138.inc"
#include "proves_1139.inc"
#include "mibase/AprenRitme.h"
#include "proves_1140.inc"
#include "proves_1141.inc"
#include "proves_1142.inc"
#include "proves_1143.inc"
#include "proves_1144.inc"
#include "proves_1145.inc"
#include "proves_1146.inc"
#include "proves_1147.inc"
#include "proves_1148.inc"
#include "proves_155.inc"

int main()
{
    std::printf ("Proves del motor de Mibase\n\n");
    // 1.96: MIBASE_NOMES=196 fa només les proves de la versió 1.96 (per anar de pressa mentre es fa)
    if (const char* nomes = std::getenv ("MIBASE_NOMES"); nomes != nullptr && (std::string (nomes) == "1139" || std::string (nomes) == "1140" || std::string (nomes) == "1141" || std::string (nomes) == "1142" || std::string (nomes) == "1143" || std::string (nomes) == "1144" || std::string (nomes) == "1145" || std::string (nomes) == "1146" || std::string (nomes) == "1147" || std::string (nomes) == "1148" || std::string (nomes) == "196" || std::string (nomes) == "197" || std::string (nomes) == "198" || std::string (nomes) == "199" || std::string (nomes) == "1100" || std::string (nomes) == "1101" || std::string (nomes) == "1102" || std::string (nomes) == "1104" || std::string (nomes) == "1105" || std::string (nomes) == "11062" || std::string (nomes) == "1107" || std::string (nomes) == "1108" || std::string (nomes) == "1109" || std::string (nomes) == "1110" || std::string (nomes) == "1111" || std::string (nomes) == "1113" || std::string (nomes) == "1117" || std::string (nomes) == "1119" || std::string (nomes) == "1121" || std::string (nomes) == "1122" || std::string (nomes) == "1123" || std::string (nomes) == "1124" || std::string (nomes) == "1125" || std::string (nomes) == "1128" || std::string (nomes) == "1130" || std::string (nomes) == "1132" || std::string (nomes) == "1133" || std::string (nomes) == "1135" || std::string (nomes) == "1138"))
    {
        if (std::string (nomes) == "196") proves196(); else if (std::string (nomes) == "197") proves197(); else if (std::string (nomes) == "198") proves198(); else if (std::string (nomes) == "199") proves199(); else if (std::string (nomes) == "1100") proves1100(); else if (std::string (nomes) == "1101") proves1101(); else if (std::string (nomes) == "1104") proves1104(); else if (std::string (nomes) == "1105") proves1105(); else if (std::string (nomes) == "11062") proves11062(); else if (std::string (nomes) == "1107") proves1107(); else if (std::string (nomes) == "1108") proves1108(); else if (std::string (nomes) == "1109") proves1109(); else if (std::string (nomes) == "1110") proves1110(); else if (std::string (nomes) == "1111") proves1111(); else if (std::string (nomes) == "1113") proves1113(); else if (std::string (nomes) == "1117") proves1117(); else if (std::string (nomes) == "1119") proves1119(); else if (std::string (nomes) == "1121") proves1121(); else if (std::string (nomes) == "1122") proves1122(); else if (std::string (nomes) == "1123") proves1123(); else if (std::string (nomes) == "1124") proves1124(); else if (std::string (nomes) == "1128") { proves1128(); proves1129(); } else if (std::string (nomes) == "1130") proves1130(); else if (std::string (nomes) == "1132") { proves1131(); proves1132(); } else if (std::string (nomes) == "1133") proves1133(); else if (std::string (nomes) == "1138") proves1138(); else if (std::string (nomes) == "1140") proves1140(); else if (std::string (nomes) == "1141") proves1141(); else if (std::string (nomes) == "1142") proves1142(); else if (std::string (nomes) == "1143") proves1143(); else if (std::string (nomes) == "1144") proves1144(); else if (std::string (nomes) == "1145") proves1145(); else if (std::string (nomes) == "1146") proves1146(); else if (std::string (nomes) == "1148") { proves1140(); proves1141(); proves1144(); proves1119(); proves1147(); proves1148(); } else if (std::string (nomes) == "1147") { proves1135(); proves1119(); proves1147(); } else if (std::string (nomes) == "1139") { proves1135(); proves1139(); } else if (std::string (nomes) == "1135") { proves1119(); proves1133(); proves1135(); } else if (std::string (nomes) == "1125") { proves1125(); proves1125b(); proves1127(); } else proves1102();
        std::printf ("\n%d comprovacions, %d fallades\n", comprovacions, fallades);
        return fallades == 0 ? 0 : 1;
    }

    prova ("Cua sense bloqueig: ordre i capacitat", []
    {
        CuaSenseBloqueig<int, 8> cua;
        for (int i = 0; i < 8; ++i)
            comprova (cua.posa (i), "hi cap l'element " + std::to_string (i));
        comprova (! cua.posa (99), "la cua plena no accepta més");

        int v = -1;
        for (int i = 0; i < 8; ++i)
        {
            comprova (cua.treu (v) && v == i, "surt en ordre " + std::to_string (i));
        }
        comprova (! cua.treu (v), "la cua queda buida");

        for (int volta = 0; volta < 100; ++volta)
        {
            cua.posa (volta);
            comprova (cua.treu (v) && v == volta, "dona voltes bé");
        }
    });

    prova ("Clic: sona a cada temps (120 bpm) i calla entre temps", []
    {
        const double fs = 48000.0;
        ClicDeProva clic;
        clic.prepara (fs);
        std::vector<float> b ((size_t) fs * 2, 0.0f);
        for (size_t i = 0; i < b.size(); i += 256)
            clic.processa (b.data() + i, (int) std::min<size_t> (256, b.size() - i));

        const size_t temps = 24000;
        for (size_t t = 0; t < 4; ++t)
        {
            comprova (pic (b, t * temps, t * temps + 1000) > 0.1f, "el clic sona al temps " + std::to_string (t));
            comprova (pic (b, t * temps + 3000, t * temps + 20000) < 0.0001f, "silenci després del temps " + std::to_string (t));
        }
        comprova (pic (b, 0, 1000) > pic (b, temps, temps + 1000), "el primer temps és més fort");
        comprova (pic (b, 0, b.size()) <= 1.0f, "no satura");
        comprova (totFinit (b), "valors vàlids");
    });

    prova ("So de prova: nota, final de nota i 8 notes alhora", []
    {
        const double fs = 48000.0;
        SinteSenzill s;
        s.prepara (fs);

        std::vector<float> b (48000, 0.0f);
        s.midi (0x90, 60, 100);
        s.processa (b.data(), 24000);
        comprova (pic (b, 1000, 24000) > 0.1f, "la nota sona");
        comprova (s.veusSonant() == 1, "una veu");

        s.midi (0x80, 60, 0);
        s.processa (b.data() + 24000, 24000);
        comprova (pic (b, 47000, 48000) < 0.001f, "la nota s'apaga en mig segon");
        comprova (s.veusSonant() == 0, "cap veu");

        std::vector<float> c (4800, 0.0f);
        for (int n = 0; n < 10; ++n)
            s.notaOn (48 + n * 3, 127);
        comprova (s.veusSonant() == SinteSenzill::numVeus, "com a molt 8 veus");
        s.processa (c.data(), (int) c.size());
        comprova (pic (c, 0, c.size()) < 3.0f && totFinit (c), "8 notes fortes, valors raonables");

        s.midi (0xB0, 123, 0);
        comprova (s.veusSonant() == 0, "«tot apagat» silencia");

        s.midi (0x90, 64, 0);   // nota amb velocitat 0 = final de nota
        comprova (s.veusSonant() == 0, "velocitat 0 no fa sonar res");
    });

    prova ("Vúmetre: pic i saturacions", []
    {
        Mesurador m;
        std::vector<float> b = { 0.1f, -0.5f, 0.25f };
        m.processa (b.data(), 3);
        comprova (std::abs (m.llegeixIReinicia() - 0.5f) < 1e-6f, "pic 0,5");
        comprova (m.llegeixIReinicia() == 0.0f, "es reinicia en llegir");
        std::vector<float> s = { 1.0f };
        m.processa (s.data(), 1);
        comprova (m.getSaturacions() == 1, "compta la saturació");
    });

    prova ("Latència: troba el retard exacte amb un cable simulat", []
    {
        struct Cas { double fs; int bloc; int retard; float guany; float soroll; };
        const Cas casos[] = {
            { 48000.0,  32,    37, 0.8f,  0.001f },
            { 48000.0, 128,   300, 0.5f,  0.01f  },
            { 44100.0, 256,  1234, 0.2f,  0.02f  },
            { 96000.0, 512,  5000, -0.7f, 0.005f },   // amb la polaritat girada
            { 48000.0, 480, 11000, 0.05f, 0.005f },   // senyal fluix i retard llarg (WASAPI)
        };

        for (auto& c : casos)
        {
            const auto r = simulaCable (c.fs, c.bloc, c.retard, c.guany, c.soroll, true);
            const std::string nom = "retard " + std::to_string (c.retard) + " a " + std::to_string ((int) c.fs) + " Hz";
            comprova (r.correcte, nom + ": correcte (" + r.missatge + ")");
            comprova (r.mostres == c.retard, nom + ": mesurat " + std::to_string (r.mostres));
            comprova (r.dispersio == 0, nom + ": estable");
            comprova (std::abs (r.ms - 1000.0 * c.retard / c.fs) < 0.01, nom + ": ms correctes");
        }
    });

    prova ("Latència: sense cable, ho diu", []
    {
        const auto r = simulaCable (48000.0, 128, 300, 0.5f, 0.01f, false);
        comprova (! r.correcte, "no dona un resultat inventat");
        comprova (! r.missatge.empty(), "explica què passa");
    });

    prova ("Motor: el teclat sona i es pot apagar; la sortida sempre plena", []
    {
        MotorDiagnostic motor;
        motor.prepara (48000.0, 128);

        std::vector<float> in (128, 0.0f), l (128, 7.0f), r (128, 7.0f);
        const float* entrades[] = { in.data() };
        float* sortides[] = { l.data(), r.data() };

        motor.processa (entrades, 1, sortides, 2, 128);
        comprova (pic (l, 0, 128) == 0.0f && pic (r, 0, 128) == 0.0f, "sense res, silenci (i esborra el que hi havia)");

        motor.enviaMidi ({ 0x90, 69, 100 });
        float maxim = 0.0f;
        for (int i = 0; i < 20; ++i)
        {
            motor.processa (entrades, 1, sortides, 2, 128);
            maxim = std::max (maxim, pic (l, 0, 128));
        }
        comprova (maxim > 0.1f, "la nota del teclat sona");
        comprova (l == r, "les dues sortides iguals");

        motor.sinteActiu = false;
        motor.processa (entrades, 1, sortides, 2, 128);
        motor.processa (entrades, 1, sortides, 2, 128);
        comprova (pic (l, 0, 128) == 0.0f, "en apagar el so de prova, calla");

        // Un bloc més gran del previst no ha de petar.
        std::vector<float> gran (4096, 0.0f), granIn (4096, 0.0f);
        const float* eg[] = { granIn.data() };
        float* sg[] = { gran.data() };
        motor.clicActiu = true;
        motor.processa (eg, 1, sg, 1, 4096);
        comprova (pic (gran, 0, 1000) > 0.1f && totFinit (gran), "bloc gran: el clic sona i no peta");
    });


    prova ("Noms: es validen com a Windows", []
    {
        using namespace mibase::disc;
        comprova (validaNom ("Tornada amb slide").correcte, "nom normal");
        comprova (validaNom ("Cançó d'estiu · 2").correcte, "accents i punts volats");
        comprova (! validaNom ("").correcte, "buit");
        comprova (! validaNom ("   ").correcte, "només espais");
        comprova (! validaNom ("A/B").correcte, "barra");
        comprova (! validaNom ("Què?").correcte, "interrogant");
        comprova (! validaNom ("Final.").correcte, "acaba amb punt");
        comprova (! validaNom ("Final ").correcte, "acaba amb espai");
        comprova (! validaNom ("con").correcte && ! validaNom ("COM1.txt").correcte, "noms reservats");
        comprova (validaNom ("Concert").correcte, "«Concert» sí que val");
        comprova (netejaNom ("Solo: part 2?") == "Solo_ part 2_", "neteja caràcters");
        comprova (netejaNom ("  ") == "Pista", "neteja d'un nom buit");
    });

    prova ("Projecte: es crea amb la seva carpeta, Àudios, Còpies i el diari", []
    {
        namespace fs = std::filesystem;
        using namespace mibase::disc;
        const auto arrel = fs::temp_directory_path() / "mibase_proves";
        fs::remove_all (arrel);
        fs::create_directories (arrel);

        mibase::Projecte p;
        p.nom = "Tornada amb accents àèéíòóú";
        p.tempo = 100;
        p.compasNum = 6; p.compasDen = 8;

        auto r = creaProjecte (arrel, p, "2026-11-03T09:45:00", "03/11/2026 09:45");
        comprova (r.correcte, "creat (" + r.error + ")");
        const auto carpeta = carpetaDe (arrel, p.nom);
        comprova (fs::is_directory (carpeta), "carpeta del projecte");
        comprova (fs::is_regular_file (carpeta / cami (p.nom + ".mibase")), "fitxer del projecte");
        comprova (fs::is_directory (carpeta / cami ("Àudios")), "carpeta Àudios");
        comprova (fs::is_directory (carpeta / cami ("Còpies")), "carpeta Còpies");
        comprova (esCarpetaDeProjecte (carpeta), "es reconeix com a projecte");
        comprova (comptaProjectes (arrel) == 1, "la carpeta mare té 1 projecte");

        auto e = llegeixEvolucio (carpeta, 10);
        comprova (e.size() == 1 && e[0].quan == "03/11/2026 09:45", "diari amb una entrada");
        comprova (! e.empty() && e[0].text.find ("Projecte creat (buit)") == 0 && e[0].text.find ("6/8") != std::string::npos, "text de creació");

        auto r2 = creaProjecte (arrel, p, "2026-11-03T09:46:00", "03/11/2026 09:46");
        comprova (! r2.correcte && ! r2.error.empty(), "no trepitja un projecte que ja existeix");

        auto llegit = llegeix (r.fitxer);
        comprova (llegit.has_value(), "es llegeix");
        if (llegit)
        {
            comprova (llegit->nom == p.nom, "nom amb accents");
            comprova (llegit->tempo == 100 && llegit->compasNum == 6 && llegit->compasDen == 8, "tempo i compàs");
            comprova (llegit->creat == "2026-11-03T09:45:00", "data de creació");
        }
    });

    prova ("Projecte: desar fa còpies (només 10) i conserva el que no coneix", []
    {
        namespace fs = std::filesystem;
        using namespace mibase::disc;
        const auto arrel = fs::temp_directory_path() / "mibase_proves2";
        fs::remove_all (arrel);
        fs::create_directories (arrel);

        mibase::Projecte p;
        p.nom = "Còpies";
        auto r = creaProjecte (arrel, p, "2026-11-03T10:00:00", "03/11/2026 10:00");
        comprova (r.correcte, "creat");

        // Un camp d'una versió futura.
        {
            std::string contingut;
            { std::ifstream f (r.fitxer); std::ostringstream ss; ss << f.rdbuf(); contingut = ss.str(); }
            auto pos = contingut.find ("\"nom\"");
            contingut.insert (pos, "\"campFutur\": 42,\n  ");
            std::ofstream f (r.fitxer, std::ios::trunc); f << contingut;
        }

        for (int i = 0; i < 14; ++i)
        {
            auto llegit = llegeix (r.fitxer);
            comprova (llegit.has_value(), "es llegeix " + std::to_string (i));
            if (! llegit) return;
            llegit->tempo = 90 + i;
            char ara[32]; std::snprintf (ara, sizeof (ara), "2026-11-03 10%04d", i);
            auto d = desa (r.fitxer, *llegit, "2026-11-03T10:00:00", ara);
            comprova (d.correcte, "desat " + std::to_string (i));
        }

        int copies = 0;
        for (auto& e : fs::directory_iterator (r.fitxer.parent_path() / cami ("Còpies")))
            if (e.path().extension() == ".mibase") ++copies;
        comprova (copies == 10, "10 còpies (n'hi ha " + std::to_string (copies) + ")");

        auto final = llegeix (r.fitxer);
        comprova (final && final->tempo == 103, "l'últim tempo desat");
        comprova (final && final->jsonOriginal.find ("campFutur") != std::string::npos, "conserva el camp desconegut");

        int temporals = 0;
        for (auto& e : fs::directory_iterator (r.fitxer.parent_path()))
            if (e.path().extension() == ".tmp") ++temporals;
        comprova (temporals == 0, "no queden fitxers temporals");
    });

    prova ("Diari: el més recent a dalt", []
    {
        namespace fs = std::filesystem;
        using namespace mibase::disc;
        const auto carpeta = fs::temp_directory_path() / "mibase_proves3" / "Diari";
        fs::remove_all (carpeta.parent_path());
        fs::create_directories (carpeta);

        afegeixEvolucio (carpeta, "01/11/2026 19:00", "Primer");
        afegeixEvolucio (carpeta, "02/11/2026 20:00", "Segon");
        afegeixEvolucio (carpeta, "03/11/2026 21:00", "Tercer · amb punt volat");
        auto e = llegeixEvolucio (carpeta, 10);
        comprova (e.size() == 3, "tres entrades");
        comprova (e.size() == 3 && e[0].text == "Tercer · amb punt volat" && e[2].text == "Primer", "ordre i text");
        comprova (llegeixEvolucio (carpeta, 2).size() == 2, "es pot limitar");
    });

    prova ("Preses: «Pista - presa 01.wav», 02, 03…", []
    {
        namespace fs = std::filesystem;
        using namespace mibase::disc;
        const auto audios = fs::temp_directory_path() / "mibase_proves4";
        fs::remove_all (audios);
        fs::create_directories (audios);

        comprova (nomPresa (audios, "Guitarra") == "Guitarra - presa 01.wav", "primera presa");
        std::ofstream (audios / cami ("Guitarra - presa 01.wav")) << "x";
        std::ofstream (audios / cami ("Guitarra - presa 07.wav")) << "x";
        std::ofstream (audios / cami ("Guitarra rítmica - presa 12.wav")) << "x";
        comprova (nomPresa (audios, "Guitarra") == "Guitarra - presa 08.wav", "la següent a la més alta");
        comprova (nomPresa (audios, "Guitarra rítmica") == "Guitarra rítmica - presa 13.wav", "una altra pista, amb accent");
        comprova (nomPresa (audios, "Veu: tornada") == "Veu_ tornada - presa 01.wav", "nom de pista netejat");
    });


    prova ("Estudi: graella, posició i compassos (−1, 0, 1…)", []
    {
        using namespace mibase::edicio;
        mibase::Projecte p; p.tempo = 120; p.compasNum = 4;
        comprova (std::abs (segonsPerTemps (p) - 0.5) < 1e-9 && std::abs (segonsPerCompas (p) - 2.0) < 1e-9, "120 bpm 4/4");
        comprova (std::abs (enganxa (p, 2.9, mibase::Snap::Compas) - 2.0) < 1e-9, "s'enganxa al compàs");
        comprova (std::abs (enganxa (p, 3.1, mibase::Snap::Compas) - 4.0) < 1e-9, "s'enganxa al compàs següent");
        comprova (std::abs (enganxa (p, 2.74, mibase::Snap::Temps) - 2.5) < 1e-9, "s'enganxa al temps");
        comprova (std::abs (enganxa (p, 2.74, mibase::Snap::Lliure) - 2.74) < 1e-9, "lliure no s'enganxa");
        comprova (textPosicio (p, 0.0) == "-1.1", "l'inici és el compàs −1");
        comprova (textPosicio (p, 2.0) == "0.1", "després, el compàs 0");
        comprova (textPosicio (p, 5.5) == "1.4", "compàs 1, temps 4");
        comprova (textPosicio (p, 4.045, true) == "1.1 +45 ms", "amb mil·lisegons");
    });

    prova ("Estudi: moure clips amb la bandera, retallar, fades i volum", []
    {
        using namespace mibase::edicio;
        mibase::Projecte p; p.tempo = 120;
        auto& s = afegeixPresa (p, "Àudios/Guitarra - presa 01.wav", "Guitarra", 10.0);
        const auto idPresa = s.id;
        afegeixPista (p, "Guitarra", "guitarra");
        auto& c = afegeixClip (p, 0, idPresa, 2.0);
        comprova (std::abs (c.iniciVisible() - 2.0) < 1e-9 && std::abs (c.longitud() - 10.0) < 1e-9, "clip sencer");

        // Sense bandera, s'enganxa l'inici; amb bandera, la bandera.
        mouClipA (p, c, 4.0);
        comprova (std::abs (c.pos - 4.0) < 1e-9, "mou per l'inici");
        presa (p, idPresa)->primer = 0.3;
        comprova (banderaVisible (p, c), "bandera visible");
        mouClipA (p, c, 6.0);
        comprova (std::abs (c.pos - 5.7) < 1e-9, "mou per la bandera");

        // Bandera fixa (mode Lliure): l'àudio llisca i la bandera es queda.
        comprova (mouAmbBanderaFixa (p, c, 5.65, 6.0), "bandera fixa");
        comprova (std::abs (presa (p, idPresa)->primer - 0.35) < 1e-9, "la bandera ara és 50 ms més tard dins el fitxer");
        comprova (! mouAmbBanderaFixa (p, c, 20.0, 6.0), "si quedaria fora, no es fa");

        // Retallar (fins i tot més enllà del so: silenci).
        retallaInici (c, c.pos + 1.0);
        comprova (std::abs (c.inici - 1.0) < 1e-9, "retall de l'inici");
        retallaFi (c, c.pos + 12.0);
        comprova (std::abs (c.fi - 12.0) < 1e-9, "s'allarga més enllà del so");
        retallaFi (c, c.pos + 0.5);
        comprova (c.fi > c.inici, "el final no passa mai per davant de l'inici");
        retallaFi (c, c.pos + 9.0);
        comprova (! banderaVisible (p, c), "la bandera queda fora si es retalla");

        fadeIn (c, c.iniciVisible() + 0.5);
        fadeOut (c, c.fiVisible() - 2.0);
        comprova (std::abs (c.fadeIn - 0.5) < 1e-9 && std::abs (c.fadeOut - 2.0) < 1e-9, "fades");
        fadeIn (c, c.fiVisible() + 50.0);
        comprova (c.fadeIn + c.fadeOut <= c.longitud() + 1e-9, "els fades no es trepitgen");
        guany (c, -40.0);
        comprova (c.guanyDb == guanyMinDb, "volum mínim −24 dB");
        guany (c, 3.0);
        comprova (c.guanyDb == 0.0, "volum màxim 0 dB");
    });

    prova ("Estudi: duplicar, treure, passar de pista, ordenar pistes", []
    {
        using namespace mibase::edicio;
        mibase::Projecte p; p.tempo = 120;
        const auto id = afegeixPresa (p, "a.wav", "a", 2.0).id;
        afegeixPista (p, "Guitarra", "guitarra");
        afegeixPista (p, "Veu", "veu");
        afegeixClip (p, 0, id, 2.0);
        auto noves = duplica (p, 0, { 0 });
        comprova (p.pistes[0].clips.size() == 2 && noves.size() == 1, "duplicat");
        comprova (std::abs (p.pistes[0].clips[1].iniciVisible() - 4.0) < 1e-9, "la còpia va just a continuació");
        noves = duplica (p, 0, { 0, 1 });
        comprova (p.pistes[0].clips.size() == 4 && std::abs (p.pistes[0].clips[2].iniciVisible() - 6.0) < 1e-9, "un grup es duplica sencer");

        auto passats = passaAPista (p, 0, { 3 }, 1);
        comprova (p.pistes[0].clips.size() == 3 && p.pistes[1].clips.size() == 1 && passats.size() == 1, "passa a una altra pista");
        comprova (std::abs (p.pistes[1].clips[0].iniciVisible() - 8.0) < 1e-9, "sense moure's en el temps");

        treuClips (p, 0, { 0, 2 });
        comprova (p.pistes[0].clips.size() == 1 && p.preses.size() == 1, "es treuen clips però no la presa");

        mouPista (p, 1, 0);
        comprova (p.pistes[0].nom == "Veu", "ordenar pistes");
        triaGravacio (p, 1);
        comprova (p.pistes[1].grava && ! p.pistes[0].grava, "gravar a una pista");
        triaGravacio (p, 0);
        comprova (p.pistes[0].grava && ! p.pistes[1].grava, "només una pista grava");
        comprova (nomPistaLliure (p, "Veu") == "Veu 2" && nomPistaLliure (p, "Baix") == "Baix", "noms de pista sense repetir");
        comprova (std::abs (final (p) - 10.0) < 1e-9 || final (p) > 0.0, "final del projecte");
    });

    prova ("Estudi: bucle i desfés", []
    {
        using namespace mibase::edicio;
        mibase::Projecte p; p.tempo = 120;
        marcaBucle (p, 5, 2);
        comprova (p.bucle.de == 2 && p.bucle.a == 6 && p.bucle.actiu, "bucle de 2 a 5 (inclosos)");
        comprova (std::abs (iniciBucle (p) - 4.0) < 1e-9 && std::abs (fiBucle (p) - 12.0) < 1e-9, "segons del bucle");
        comprova (compasA (p, 3.9) == 1 && compasA (p, -1.0) == 0, "compàs d'un temps");

        Desfes d;
        afegeixPista (p, "A", "audio");
        d.abans (p);
        afegeixPista (p, "B", "audio");
        d.abans (p);
        p.pistes[0].nom = "Canviat";
        comprova (d.desfes (p) && p.pistes[0].nom == "A" && p.pistes.size() == 2, "desfés 1");
        comprova (d.desfes (p) && p.pistes.size() == 1, "desfés 2");
        comprova (! d.desfes (p), "no hi ha més per desfer");
        comprova (d.refes (p) && p.pistes.size() == 2, "refés");
        comprova (d.refes (p) && p.pistes[0].nom == "Canviat", "refés 2");
    });

    prova ("Estudi: es desa i es torna a llegir igual", []
    {
        namespace fs = std::filesystem;
        using namespace mibase::edicio;
        const auto arrel = fs::temp_directory_path() / "mibase_proves5";
        fs::remove_all (arrel);
        fs::create_directories (arrel);

        mibase::Projecte p; p.nom = "Estudi"; p.tempo = 96;
        auto r = mibase::disc::creaProjecte (arrel, p, "2026-11-03T11:00:00", "03/11/2026 11:00");
        auto q = *mibase::disc::llegeix (r.fitxer);
        const auto id = afegeixPresa (q, "Àudios/Veu - presa 01.wav", "Veu de prova", 3.25).id;
        presa (q, id)->primer = 0.4;
        afegeixPista (q, "Veu", "veu").faderDb = -3.5;
        auto& c = afegeixClip (q, 0, id, 1.0);
        c.fadeIn = 0.1; c.guanyDb = -6;
        q.snap = mibase::Snap::Lliure;
        marcaBucle (q, 1, 2);
        comprova (mibase::disc::desa (r.fitxer, q, "2026-11-03T11:01:00", "x", false).correcte, "desat");

        auto l = mibase::disc::llegeix (r.fitxer);
        comprova (l.has_value(), "llegit");
        if (! l) return;
        comprova (l->preses.size() == 1 && l->preses[0].nom == "Veu de prova" && l->preses[0].primer == 0.4, "preses");
        comprova (l->pistes.size() == 1 && l->pistes[0].faderDb == -3.5 && l->pistes[0].tipus == "veu", "pistes");
        comprova (l->pistes.size() == 1 && l->pistes[0].clips.size() == 1 && l->pistes[0].clips[0].guanyDb == -6
                  && l->pistes[0].clips[0].fadeIn == 0.1, "clips");
        comprova (l->snap == mibase::Snap::Lliure && l->bucle.de == 1 && l->bucle.a == 3, "graella i bucle");
        comprova (l->comptador == q.comptador, "comptador d'identificadors");
        int copies = 0;
        for (auto& e : fs::directory_iterator (r.fitxer.parent_path() / mibase::disc::cami ("Còpies"))) { (void) e; ++copies; }
        comprova (copies == 0, "amb ferCopia = false no es fa còpia");
    });


    prova ("Claqueta: quatre sons, volum i accent", []
    {
        for (int so = 0; so < ClicDeProva::numSons; ++so)
        {
            ClicDeProva clic;
            clic.prepara (48000.0);
            clic.setSo (so);
            clic.setTempsPerCompas (4);
            std::vector<float> b (96000, 0.0f);
            clic.processa (b.data(), (int) b.size());
            const std::string nom = "so " + std::to_string (so);
            comprova (totFinit (b), nom + ": valors vàlids");
            comprova (pic (b, 0, 3000) > 0.05f, nom + ": sona el primer temps");
            comprova (pic (b, 24000, 27000) > 0.03f, nom + ": sona el segon temps");
            comprova (pic (b, 0, 3000) > pic (b, 24000, 27000), nom + ": el primer temps és més fort");
            comprova (pic (b, 0, b.size()) <= 1.0f, nom + ": no satura");
            comprova (pic (b, 12000, 20000) < 0.001f, nom + ": silenci entre temps");

            ClicDeProva fluix;
            fluix.prepara (48000.0);
            fluix.setSo (so);
            fluix.setVolum (0.5f);
            std::vector<float> c (3000, 0.0f);
            fluix.processa (c.data(), (int) c.size());
            comprova (std::abs (pic (c, 0, c.size()) - 0.5f * pic (b, 0, 3000)) < 0.02f, nom + ": el volum funciona");
        }
    });

    prova ("Eines: llapis, tisores, cola i colors de pista", []
    {
        using namespace mibase::edicio;
        mibase::Projecte p; p.tempo = 120;
        const auto id = afegeixPresa (p, "a.wav", "a", 8.0).id;
        afegeixPista (p, "A", "audio");
        afegeixPista (p, "B", "audio");
        comprova (p.pistes[0].color != p.pistes[1].color, "pistes seguides, colors diferents");

        // Llapis.
        const int f = creaFinestra (p, 1, 4.0, 2.0);
        comprova (f == 0 && p.pistes[1].clips[0].presa.empty() && std::abs (p.pistes[1].clips[0].iniciVisible() - 2.0) < 1e-9
                  && std::abs (p.pistes[1].clips[0].longitud() - 2.0) < 1e-9, "finestra buida de 2 a 4");

        // Tisores.
        auto& c = afegeixClip (p, 0, id, 0.0);
        c.fadeIn = 0.5; c.fadeOut = 0.5;
        comprova (! talla (p, 0, 0, 0.0) && ! talla (p, 0, 0, 8.0), "no es talla a les vores");
        comprova (talla (p, 0, 0, 3.0), "tallat a 3 s");
        auto& cl = p.pistes[0].clips;
        comprova (cl.size() == 2 && std::abs (cl[0].fiVisible() - 3.0) < 1e-9 && std::abs (cl[1].iniciVisible() - 3.0) < 1e-9, "dos trossos");
        comprova (cl[0].fadeIn == 0.5 && cl[0].fadeOut == 0.0 && cl[1].fadeIn == 0.0 && cl[1].fadeOut == 0.5, "els fades queden a fora");

        // Cola: els dos trossos tornen a ser un (sense fitxer nou).
        auto r = enganxaClips (p, 0, 1, 0);
        comprova (r.fet && ! r.calConsolidar && cl.size() == 1 && std::abs (cl[0].longitud() - 8.0) < 1e-9, "cola de dos trossos contigus");

        // Amb un forat entre mig, cal un fitxer nou.
        talla (p, 0, 0, 3.0);
        cl[1].pos += 1.0;
        r = enganxaClips (p, 0, 0, 1);
        comprova (! r.fet && r.calConsolidar && cl.size() == 2, "amb forat, cal consolidar");

        // Preses diferents: cal consolidar.
        const auto id2 = afegeixPresa (p, "b.wav", "b", 2.0).id;
        afegeixClip (p, 1, id2, 4.0);
        r = enganxaClips (p, 1, 0, 1);
        comprova (r.fet && p.pistes[1].clips.size() == 1, "finestra buida + àudio just al costat: s'ajunten");
        comprova (std::abs (p.pistes[1].clips[0].iniciVisible() - 2.0) < 1e-9 && std::abs (p.pistes[1].clips[0].fiVisible() - 6.0) < 1e-9,
                  "l'àudio s'allarga amb silenci");

        // Dues finestres buides.
        creaFinestra (p, 1, 10.0, 11.0);
        creaFinestra (p, 1, 13.0, 14.0);
        r = enganxaClips (p, 1, 1, 2);
        comprova (r.fet && std::abs (p.pistes[1].clips[1].longitud() - 4.0) < 1e-9, "dues finestres buides en fan una");
    });

    prova ("Projecte: nova versió i exportar (recopilar) amb només els àudios que calen", []
    {
        namespace fs = std::filesystem;
        using namespace mibase::edicio;
        const auto arrel = fs::temp_directory_path() / "mibase_proves6";
        fs::remove_all (arrel);
        fs::create_directories (arrel / "desti");

        mibase::Projecte p; p.nom = "Cançó";
        auto r = mibase::disc::creaProjecte (arrel, p, "2026-11-03T12:00:00", "03/11/2026 12:00");
        auto q = *mibase::disc::llegeix (r.fitxer);
        const auto carpeta = r.fitxer.parent_path();
        std::ofstream (carpeta / mibase::disc::cami ("Àudios") / mibase::disc::cami ("Usada - presa 01.wav")) << "u";
        std::ofstream (carpeta / mibase::disc::cami ("Àudios") / mibase::disc::cami ("Vella - presa 01.wav")) << "v";
        const auto usada = afegeixPresa (q, "Àudios/Usada - presa 01.wav", "usada", 1.0).id;
        afegeixPresa (q, "Àudios/Vella - presa 01.wav", "vella", 1.0);
        afegeixPista (q, "Veu", "audio").canals = 2;
        afegeixClip (q, 0, usada, 0.0).mut = true;
        q.clicSo = 2; q.clicVolum = 0.7;
        mibase::disc::desa (r.fitxer, q, "x", "x", false);

        auto v = mibase::disc::novaVersio (r.fitxer, q, "Cançó v2", "2026-11-03T12:01:00", "03/11/2026 12:01");
        comprova (v.correcte && fs::exists (v.fitxer), "nova versió creada");
        auto lv = mibase::disc::llegeix (v.fitxer);
        comprova (lv && lv->nom == "Cançó v2" && lv->pistes.size() == 1, "la versió té el mateix contingut i el nom nou");
        comprova (! mibase::disc::novaVersio (r.fitxer, q, "Cançó v2", "x", "x").correcte, "no trepitja una versió que ja hi és");
        comprova (mibase::disc::llegeixEvolucio (carpeta, 1)[0].text.find ("Nova versió") == 0, "s'anota al diari");

        auto e = mibase::disc::recopila (carpeta, q, arrel / "desti", "2026-11-03T12:02:00", "03/11/2026 12:02");
        comprova (e.correcte && e.avisos.empty(), "recopilat (" + e.error + ")");
        const auto nova = arrel / "desti" / mibase::disc::cami ("Cançó");
        comprova (fs::exists (nova / mibase::disc::cami ("Àudios") / mibase::disc::cami ("Usada - presa 01.wav")), "hi ha l'àudio que es fa servir");
        comprova (! fs::exists (nova / mibase::disc::cami ("Àudios") / mibase::disc::cami ("Vella - presa 01.wav")), "no hi ha l'àudio obsolet");
        auto le = mibase::disc::llegeix (e.fitxer);
        comprova (le && le->preses.size() == 1 && le->pistes[0].canals == 2 && le->pistes[0].clips[0].mut, "el projecte recopilat està sanejat i complet");
        comprova (le && le->clicSo == 2 && std::abs (le->clicVolum - 0.7) < 1e-9, "la claqueta es desa");
        comprova (! mibase::disc::recopila (carpeta, q, arrel / "desti", "x", "x").correcte, "no trepitja una carpeta que ja hi és");
    });


    // ======================= 0.5: sonar, gravar i exportar =======================
    using namespace mibase::edicio;
    namespace fs5 = std::filesystem;
    const auto arrel5 = fs5::temp_directory_path() / mibase::disc::cami ("mibase-proves-0.5 àèí");

    prova ("0.6: copiar i enganxar (trepitjant i inserint), buidar un tros, moure de pista", [&]
    {
        using mibase::edicio::RefClip;
        Projecte q;
        q.tempo = 120.0;   // 2 s per compàs
        afegeixPista (q, "A", "audio");
        afegeixPista (q, "B", "audio");
        afegeixPista (q, "C", "audio");
        const auto s1 = afegeixPresa (q, "Àudios/a.wav", "a", 8.0).id;
        afegeixClip (q, 0, s1, 0.0);           // A: 0..8
        afegeixClip (q, 1, s1, 2.0).fi = 2.0;  // B: 2..4

        auto r = mibase::edicio::copiaRang (q, 0, 1, 1.0, 3.0);
        comprova (std::abs (r.durada - 2.0) < 1e-9 && r.clips.size() == 2, "el tros té els dos clips retallats");
        comprova (std::abs (r.clips[0].second.iniciVisible() - 0.0) < 1e-9 && std::abs (r.clips[0].second.fiVisible() - 2.0) < 1e-9
                  && std::abs (r.clips[1].second.iniciVisible() - 1.0) < 1e-9 && std::abs (r.clips[1].second.fiVisible() - 2.0) < 1e-9,
                  "les posicions són relatives al començament del tros");

        auto c = mibase::edicio::copiaClips (q, { { 1, 0 } });
        comprova (std::abs (c.durada - 2.0) < 1e-9 && c.clips.size() == 1 && c.clips[0].first == 1, "copia el clip sencer amb la seva pista");

        auto q2 = q;
        auto nous = mibase::edicio::enganxaRetall (q2, c, 5.0, false);
        comprova (nous.size() == 1 && nous[0].pista == 1 && std::abs (q2.pistes[1].clips[(size_t) nous[0].clip].iniciVisible() - 5.0) < 1e-9,
                  "enganxa al cursor, a la mateixa pista");
        nous = mibase::edicio::enganxaRetall (q2, mibase::edicio::copiaRang (q, 0, 0, 4.0, 6.0), 1.0, false);
        const auto& pa = q2.pistes[0].clips;
        comprova (pa.size() == 3, "trepitjant: el clip de sota es parteix (" + std::to_string (pa.size()) + ")");
        bool forat = true;
        for (size_t k = 0; k + 1 < pa.size(); ++k)
            if (pa[k].iniciVisible() < 3.0 - 1e-9 && pa[k].fiVisible() > 1.0 + 1e-9) forat = false;
        comprova (forat, "i sota el tros enganxat no hi queda res");

        auto q3 = q;
        nous = mibase::edicio::enganxaRetall (q3, c, 2.0, true);
        comprova (q3.pistes[0].clips.size() == 2 && std::abs (q3.pistes[0].clips[1].iniciVisible() - 4.0) < 1e-9
                  && std::abs (q3.pistes[0].clips[1].fiVisible() - 10.0) < 1e-9, "inserint: a totes les pistes, el que hi ha després s'aparta");
        comprova (std::abs (q3.pistes[1].clips[0].iniciVisible() - 4.0) < 1e-9 && std::abs (q3.pistes[1].clips[1].iniciVisible() - 2.0) < 1e-9,
                  "el clip de B s'aparta i el nou ocupa el seu lloc");

        auto q4 = q;
        mibase::edicio::buidaRang (q4, 0, 3.0, 5.0);
        comprova (q4.pistes[0].clips.size() == 2 && std::abs (q4.pistes[0].clips[0].fiVisible() - 3.0) < 1e-9
                  && std::abs (q4.pistes[0].clips[1].iniciVisible() - 5.0) < 1e-9, "buidar un tros del mig parteix el clip");

        auto q5 = q;
        auto moguts = mibase::edicio::mouDePista (q5, { { 0, 0 }, { 1, 0 } }, 5);
        comprova (moguts.size() == 2 && moguts[0].pista + moguts[1].pista == 3 && q5.pistes[0].clips.empty(), "es mou tan avall com es pot (una pista)");
        auto dup = mibase::edicio::duplicaTriats (q5, moguts);
        comprova (dup.size() == 2 && q5.pistes[1].clips.size() == 2 && q5.pistes[2].clips.size() == 2, "duplica a cada pista");
        mibase::edicio::treuTriats (q5, dup);
        comprova (q5.pistes[1].clips.size() == 1 && q5.pistes[2].clips.size() == 1, "treu de diverses pistes");
    });
    fs5::remove_all (arrel5);
    fs5::create_directories (arrel5);

    auto audioConstant = [] (double fs, double segons, float valor, int canals = 1)
    {
        auto a = std::make_shared<AudioPresa>();
        a->fs = fs;
        a->canals = canals;
        a->longitud = (long long) std::llround (fs * segons);
        for (int c = 0; c < canals; ++c) a->dades[c].assign ((size_t) a->longitud, c == 0 ? valor : -valor);
        return a;
    };
    provesCrossfade (audioConstant);   // 0.31.1

    prova ("WAV: escriure i tornar a llegir (24 bits, estèreo, accents al camí)", [&]
    {
        EscriptorWav w;
        const auto f = arrel5 / mibase::disc::cami ("prova ç.wav");
        comprova (w.obre (f, 2, 44100.0), "s'obre");
        std::vector<float> d;
        for (int i = 0; i < 1001; ++i) { d.push_back ((float) i / 1001.0f); d.push_back (-0.25f); }
        comprova (w.escriu (d.data(), 1001), "s'escriu");
        comprova (w.tanca(), "es tanca");
        auto r = llegeixWav (f);
        comprova (r.correcte && r.canals == 2 && std::abs (r.fs - 44100.0) < 0.5 && r.frames() == 1001, "capçalera correcta");
        float err = 0.0f;
        for (size_t i = 0; i < d.size(); ++i) err = std::max (err, std::abs (d[i] - r.mostres[i]));
        comprova (err < 1.0e-5f, "les mostres hi són (error " + std::to_string (err) + ")");
    });

    prova ("Pla: silenci, solo, clips sense àudio, canal de la taula", [&]
    {
        Projecte q;
        afegeixPista (q, "A", "audio");
        afegeixPista (q, "B", "audio");
        afegeixPista (q, "C", "audio");
        const auto s1 = afegeixPresa (q, "Àudios/a.wav", "a", 1.0).id;
        afegeixClip (q, 0, s1, 0.0);
        afegeixClip (q, 1, s1, 0.0).mut = true;
        afegeixClip (q, 2, "res", 0.0);
        q.pistes[1].solo = true;
        q.pistes[2].solo = true;
        q.pistes[2].mut = true;
        MapaAudios m { { s1, audioConstant (48000.0, 1.0, 0.5f) } };
        auto pla = construeixPla (q, m);
        comprova (pla->pistes.size() == 3, "tres pistes");
        comprova (! pla->pistes[0].sona && pla->pistes[1].sona && ! pla->pistes[2].sona, "solo i silenci");
        comprova (pla->pistes[0].clips.size() == 1 && pla->pistes[1].clips.empty() && pla->pistes[2].clips.empty(),
                  "els clips silenciats i sense àudio no hi són");
        comprova (pla->audios.size() == 1, "l'àudio es guarda una vegada");
        comprova (slotDePista (q.pistes[0]) != slotDePista (q.pistes[1]), "cada pista el seu canal");
    });

    prova ("Mesclador: lloc, volum, pan, fade i freqüència diferent", [&]
    {
        Projecte q;
        afegeixPista (q, "A", "audio");
        const auto s1 = afegeixPresa (q, "Àudios/a.wav", "a", 1.0).id;
        afegeixClip (q, 0, s1, 1.0);
        q.clic = false;
        MapaAudios m { { s1, audioConstant (48000.0, 1.0, 0.5f) } };

        auto sona = [&] (const Projecte& pr, double fsSortida, std::vector<float>& L, std::vector<float>& R)
        {
            auto pla = construeixPla (pr, m);
            Mesclador mx;
            mx.prepara (fsSortida, 512);
            const int total = (int) (fsSortida * 2.5);
            L.assign ((size_t) total, 0.0f);
            R.assign ((size_t) total, 0.0f);
            for (int p = 0; p < total; p += 512)
                mx.processa (*pla, p, std::min (512, total - p), L.data() + p, R.data() + p, false, nullptr);
        };

        std::vector<float> L, R;
        sona (q, 48000.0, L, R);
        comprova (pic (L, 0, 48000) == 0.0f, "res abans del clip");
        comprova (std::abs (L[60000] - 0.5f) < 1.0e-6f && std::abs (R[60000] - 0.5f) < 1.0e-6f, "el clip sona a les dues bandes");
        comprova (pic (L, 96001, L.size()) == 0.0f, "res després del clip");
        comprova (std::abs (L[47999]) == 0.0f && std::abs (L[48000] - 0.5f) < 1.0e-6f, "comença a la mostra exacta");

        auto q2 = q;
        q2.pistes[0].faderDb = -6.0;
        q2.pistes[0].pan = -1.0;
        sona (q2, 48000.0, L, R);
        comprova (std::abs (L[60000] - 0.5f * 0.50119f) < 1.0e-4f, "el fader baixa 6 dB");
        comprova (pic (R, 0, R.size()) == 0.0f, "tot a l'esquerra: la dreta no sona");

        auto q3 = q;
        q3.pistes[0].clips[0].fadeIn = 0.5;
        sona (q3, 48000.0, L, R);
        comprova (std::abs (L[48000]) < 0.01f && std::abs (L[48000 + 12000] - 0.25f) < 0.01f && std::abs (L[48000 + 30000] - 0.5f) < 1.0e-6f,
                  "el fade d'entrada puja de 0 al volum");

        sona (q, 44100.0, L, R);
        comprova (pic (L, 0, 44099) == 0.0f && std::abs (L[44100 + 1000] - 0.5f) < 1.0e-5f && pic (L, 88202, L.size()) == 0.0f,
                  "un àudio de 48 kHz sona al seu lloc amb la targeta a 44,1 kHz");

        auto q4 = q;
        q4.pistes[0].canals = 2;
        m[s1] = audioConstant (48000.0, 1.0, 0.5f, 2);
        sona (q4, 48000.0, L, R);
        comprova (std::abs (L[60000] - 0.5f) < 1.0e-6f && std::abs (R[60000] + 0.5f) < 1.0e-6f, "pista estèreo: cada canal al seu costat");
        q4.pistes[0].canals = 1;
        sona (q4, 48000.0, L, R);
        comprova (std::abs (L[60000]) < 1.0e-6f, "pista mono amb àudio estèreo: es barregen els canals");
    });

    prova ("Clips un damunt de l'altre: sona el de dalt", [&]
    {
        Projecte q;
        q.clic = false;
        afegeixPista (q, "A", "audio");
        const auto s1 = afegeixPresa (q, "Àudios/a.wav", "a", 4.0).id;
        const auto s2 = afegeixPresa (q, "Àudios/b.wav", "b", 1.0).id;
        afegeixClip (q, 0, s1, 0.0);
        afegeixClip (q, 0, s2, 1.0);
        MapaAudios m { { s1, audioConstant (48000.0, 4.0, 0.25f) }, { s2, audioConstant (48000.0, 1.0, 0.5f) } };
        auto sona = [&]
        {
            auto pla = construeixPla (q, m);
            Mesclador mx;
            mx.prepara (48000.0, 1000);
            std::vector<float> L (48000 * 4, 0.0f), R (48000 * 4, 0.0f);
            for (int p = 0; p < 48000 * 4; p += 1000)
                mx.processa (*pla, p, 1000, L.data() + p, R.data() + p, false, nullptr);
            return L;
        };
        auto L = sona();
        comprova (std::abs (L[24000] - 0.25f) < 1.0e-6f && std::abs (L[72000] - 0.5f) < 1.0e-6f && std::abs (L[120000] - 0.25f) < 1.0e-6f,
                  "abans i després sona el de sota; al mig, només el de dalt (sense sumar)");
        q.pistes[0].clips[1].mut = true;
        L = sona();
        comprova (std::abs (L[72000] - 0.25f) < 1.0e-6f, "si el de dalt està silenciat, torna a sonar el de sota");
    });

    prova ("Claqueta enganxada als temps (blocs de mida rara)", [&]
    {
        Projecte q;
        q.tempo = 120.0;
        q.compasNum = 3;
        auto pla = construeixPla (q, {});
        Mesclador mx;
        mx.prepara (48000.0, 333);
        const int total = 24000 * 7;
        std::vector<float> L ((size_t) total, 0.0f), R ((size_t) total, 0.0f);
        for (int p = 0; p < total; p += 333)
            mx.processa (*pla, p, std::min (333, total - p), L.data() + p, R.data() + p, true, nullptr);
        std::vector<int> cops;
        for (int i = 0; i < total; ++i)
            if (L[(size_t) i] != 0.0f && (i == 0 || L[(size_t) i - 1] == 0.0f) && (cops.empty() || i - cops.back() > 5000))
                cops.push_back (i);
        bool llocs = cops.size() == 7;
        for (size_t k = 0; llocs && k < cops.size(); ++k)
            llocs = std::abs (cops[k] - (int) k * 24000) <= 1;
        comprova (llocs, "set cops, un a cada temps (" + std::to_string (cops.size()) + ")");
        comprova (pic (L, 0, 2000) > pic (L, 24000, 26000) * 1.2f && pic (L, 72000, 74000) > pic (L, 24000, 26000) * 1.2f,
                  "el primer temps de cada compàs (de 3) és més fort");
    });

    prova ("Motor: sona on toca, situa i bucle", [&]
    {
        Projecte q;
        q.clic = false;
        afegeixPista (q, "A", "audio");
        const auto s1 = afegeixPresa (q, "Àudios/a.wav", "a", 1.0).id;
        afegeixClip (q, 0, s1, 1.0);
        MapaAudios m { { s1, audioConstant (48000.0, 1.0, 0.5f) } };

        MotorEstudi motor;
        motor.prepara (48000.0, 256);
        motor.publica (construeixPla (q, m));
        std::vector<float> o0 (256), o1 (256);
        float* sort[2] { o0.data(), o1.data() };
        auto bloc = [&]
        {
            std::fill (o0.begin(), o0.end(), 0.0f);
            std::fill (o1.begin(), o1.end(), 0.0f);
            motor.processa (nullptr, 0, sort, 2, 256);
        };

        bloc();
        comprova (motor.getEstat() == MotorEstudi::Estat::Aturat && pic (o0, 0, 256) == 0.0f, "aturat no sona");
        motor.reprodueix (1.0);
        bloc();
        comprova (motor.getEstat() == MotorEstudi::Estat::Sonant && std::abs (o0[0] - 0.5f) < 1.0e-6f, "comença a sonar al punt demanat");
        comprova (std::abs (motor.getPosicio() - (1.0 + 256.0 / 48000.0)) < 1.0e-9, "la posició avança");
        motor.situa (3.0);
        bloc();
        comprova (pic (o0, 0, 256) == 0.0f && motor.getPosicio() > 3.0, "situa salta");
        comprova (motor.vuSortida (0).llegeixIReinicia() > 0.4f, "el vúmetre de la sortida s'ha mogut");
        motor.atura();
        bloc();
        comprova (motor.getEstat() == MotorEstudi::Estat::Aturat, "s'atura");

        // Bucle del compàs 0 (de 0 a 2 s a 120 bpm, 4/4).
        q.bucle = { true, true, 0, 1 };
        motor.publica (construeixPla (q, m));
        motor.reprodueix (1.5);
        for (int i = 0; i < 400; ++i) bloc();   // uns 2,1 s
        comprova (motor.getPosicio() < 2.0 && motor.getPosicio() >= 0.0, "amb el bucle encès torna a començar");
        motor.atura();
        bloc();
        for (int i = 0; i < 10; ++i) { motor.publica (construeixPla (q, m)); motor.recull(); }
        bloc();
        motor.recull();
        comprova (true, "publicar i recollir molts plans no peta");
    });

    prova ("Estructura: el capçal salta de part en part i silencia pistes (0.15)", [&]
    {
        namespace ed = mibase::edicio;
        Projecte q;   // 120 bpm, 4/4: 2 s per compàs
        q.clic = false;
        afegeixPista (q, "A", "audio");
        const auto s1 = afegeixPresa (q, "Àudios/a.wav", "a", 10.0).id;
        afegeixClip (q, 0, s1, 0.0);
        MapaAudios m { { s1, audioConstant (48000.0, 10.0, 0.5f) } };
        const auto pa = ed::creaPart (q, "A", 0.0, 1.0, 0);   // 0–2 s
        const auto pb = ed::creaPart (q, "B", 2.0, 3.0, 0);   // 4–6 s
        const auto e = ed::creaEstructura (q, "1");
        ed::estructura (q, e)->peces = { { pb, {} }, { pa, { q.pistes[0].id } } };   // B, i A sense la pista
        q.estructuraActiva = e;
        comprova (ed::estructuraActiva (q) != nullptr, "estructura activa");
        MotorEstudi motor;
        motor.prepara (48000.0, 256);
        motor.publica (construeixPla (q, m));
        std::vector<float> o0 (256), o1 (256);
        float* sort[2] { o0.data(), o1.data() };
        auto bloc = [&] { std::fill (o0.begin(), o0.end(), 0.0f); std::fill (o1.begin(), o1.end(), 0.0f); motor.processa (nullptr, 0, sort, 2, 256); };
        motor.reprodueix (3.0);   // fora de cap part de l'estructura → comença a B (4 s)
        bloc();
        comprova (motor.getPosicio() > 4.0 && motor.getPosicio() < 4.1 && pic (o0, 0, 256) > 0.2f, "comença a la primera peça (B)");
        for (int i = 0; i < 380; ++i) bloc();   // ~2 s: ha passat a A (0 s), que no sona
        comprova (motor.getPosicio() < 1.0 && pic (o0, 0, 256) < 0.01f, "salta a A, amb la pista silenciada (" + std::to_string (motor.getPosicio()) + " " + std::to_string (pic (o0, 0, 256)) + ")");
        for (int i = 0; i < 400; ++i) bloc();
        comprova (motor.getEstat() == MotorEstudi::Estat::Aturat, "al final de l'estructura s'atura");
        q.estructuraActiva.clear();
        comprova (ed::estructuraActiva (q) == nullptr, "lineal");
    });

    prova ("Gravar: compte d'entrada, entrada triada i fitxer", [&]
    {
        Projecte q;
        q.clic = true;
        auto pla = construeixPla (q, {});
        MotorEstudi motor;
        motor.prepara (48000.0, 480);
        motor.setMapaEntrades ({ 0, 1 });
        motor.publica (std::move (pla));

        const auto f = arrel5 / mibase::disc::cami ("Guitarra - presa 01.wav");
        comprova (motor.gravadora().comenca (f, 1, 48000.0), "la gravadora s'engega");
        motor.grava (0.0, 0.5, 1, 1);

        std::vector<float> e0 (480, 0.9f), e1 (480), o0 (480), o1 (480);
        const float* ent[2] { e0.data(), e1.data() };
        float* sort[2] { o0.data(), o1.data() };
        long long n = 0;
        bool comptava = false, gravava = false;
        for (int b = 0; b < 100; ++b)   // 1 s
        {
            for (int i = 0; i < 480; ++i) e1[(size_t) i] = (float) ((n + i) % 1000) / 1000.0f - 0.5f;
            std::fill (o0.begin(), o0.end(), 0.0f);
            motor.processa (ent, 2, sort, 2, 480);
            n += 480;
            if (b == 10) comptava = motor.getEstat() == MotorEstudi::Estat::Comptant;
            if (b == 80) gravava = motor.getEstat() == MotorEstudi::Estat::Gravant;
        }
        comprova (comptava && gravava, "primer compta i després grava");
        comprova (motor.vuEntrada (1).llegeixIReinicia() > 0.4f, "el vúmetre de l'entrada 2 es mou");
        motor.atura();
        motor.processa (ent, 2, sort, 2, 480);
        comprova (motor.getEstat() == MotorEstudi::Estat::Aturat, "s'atura");
        const auto r = motor.gravadora().acaba();
        comprova (r.correcte && r.frames == 48000 && r.perdudes == 0, "s'ha gravat 1 s sencer (" + std::to_string (r.frames) + ")");
        auto w = llegeixWav (f);
        bool igual = w.correcte && w.frames() == 48000;
        for (long long i = 0; igual && i < 48000; ++i)
            igual = std::abs (w.mostres[(size_t) i] - ((float) (i % 1000) / 1000.0f - 0.5f)) < 1.0e-5f;
        comprova (igual, "el fitxer té exactament el que entrava per l'entrada 2");
    });

    prova ("0.72: Punch In / Punch Out sonant, amb pregravació", [&]
    {
        Projecte q;
        MotorEstudi motor;
        motor.prepara (48000.0, 480);
        motor.setMapaEntrades ({ 0, 1 });
        motor.publica (construeixPla (q, {}));
        motor.setPregravacio (1, 1);   // la pista armada grava de l'entrada 2

        std::vector<float> e0 (480), e1 (480), o0 (480), o1 (480);
        const float* ent[2] { e0.data(), e1.data() };
        float* sort[2] { o0.data(), o1.data() };
        long long n = 0;   // mostra de la línia de temps (comença a 0)
        auto bloc = [&]
        {
            for (int i = 0; i < 480; ++i) e1[(size_t) i] = (float) ((n + i) % 997) / 997.0f - 0.5f;
            motor.processa (ent, 2, sort, 2, 480);
            n += 480;
        };
        motor.reprodueix (0.0);
        for (int b = 0; b < 600; ++b) bloc();   // 6 s sonant
        comprova (motor.getEstat() == MotorEstudi::Estat::Sonant, "sona");

        const auto f = arrel5 / mibase::disc::cami ("Punch - presa 01.wav");
        comprova (motor.gravadora().comenca (f, 1, 48000.0), "la gravadora s'engega");
        motor.entra (1, 1);
        bloc();
        comprova (motor.getEstat() == MotorEstudi::Estat::Gravant, "Punch In: grava sense aturar");
        comprova (std::abs (motor.getPuntGravacio() - 6.0) < 1e-9, "el punt d'entrada és on era el capçal (6 s)");
        comprova (std::abs (motor.getIniciFitxer() - 2.0) < 1e-9, "el fitxer comença 4 s abans (pregravació)");
        for (int b = 0; b < 99; ++b) bloc();   // 1 s gravant
        motor.surt();
        bloc();
        comprova (motor.getEstat() == MotorEstudi::Estat::Sonant, "Punch Out: continua sonant");
        comprova (std::abs (motor.getFiGravacio() - 7.0) < 1e-9, "on s'ha deixat de gravar (7 s)");
        for (int b = 0; b < 10; ++b) bloc();
        const auto r = motor.gravadora().acaba();
        comprova (r.correcte && r.frames == 5 * 48000 && r.perdudes == 0, "4 s de pregravació + 1 s gravat (" + std::to_string (r.frames) + ")");
        auto w = llegeixWav (f);
        bool igual = w.correcte && w.frames() == 5 * 48000;
        const long long ini = 2 * 48000;
        for (long long i = 0; igual && i < w.frames(); ++i)
            igual = std::abs (w.mostres[(size_t) i] - ((float) ((ini + i) % 997) / 997.0f - 0.5f)) < 1.0e-5f;
        comprova (igual, "el fitxer és continu i al seu lloc de la línia de temps");

        // Un salt del capçal: la pregravació torna a començar (no es barreja àudio d'un altre lloc).
        motor.situa (20.0);
        n = 20 * 48000;
        for (int b = 0; b < 50; ++b) bloc();   // 0,5 s des del salt
        const auto f2 = arrel5 / mibase::disc::cami ("Punch - presa 02.wav");
        comprova (motor.gravadora().comenca (f2, 1, 48000.0), "la gravadora s'engega (2)");
        motor.entra (1, 1);
        bloc();
        comprova (std::abs (motor.getIniciFitxer() - 20.0) < 1e-9, "després d'un salt, la pregravació només és el que hi ha des del salt");
        motor.surt();
        bloc();
        motor.gravadora().acaba();

        // Punch In aturat: no fa res.
        motor.atura();
        bloc();
        motor.entra (1, 1);
        bloc();
        comprova (motor.getEstat() == MotorEstudi::Estat::Aturat, "aturat, el Punch In no fa res");
        // Gravar des d'aturat (pre-roll): el punt de gravació és el cursor.
        motor.grava (1.0, 3.0, 1, 1);
        bloc();
        comprova (motor.getEstat() == MotorEstudi::Estat::Comptant && std::abs (motor.getPuntGravacio() - 3.0) < 1e-9
                  && std::abs (motor.getIniciFitxer() - 1.0) < 1e-9, "pre-roll: el fitxer comença al pre-roll i la gravació al cursor");
        motor.surt();
        bloc();
        comprova (motor.getEstat() == MotorEstudi::Estat::Sonant, "Punch Out durant el pre-roll: continua sonant");
        motor.atura();
        bloc();
    });

    prova ("Gravació a la pista: bandera, finestra i retard", [&]
    {
        Projecte q;
        afegeixPista (q, "Guitarra", "audio");
        const int c = mibase::edicio::afegeixGravacio (q, 0, "Àudios/Guitarra - presa 01.wav", "Guitarra - presa 01", 6.0, 2.0, 4.0, 0.010);
        comprova (c == 0 && q.preses.size() == 1, "s'afegeix la presa i el clip");
        const auto& k = q.pistes[0].clips[0];
        comprova (std::abs (k.pos - 1.990) < 1.0e-9 && std::abs (k.iniciVisible() - 4.0) < 1.0e-9 && std::abs (k.fiVisible() - 7.990) < 1.0e-9,
                  "es mou enrere el retard i la finestra comença al cursor");
        comprova (std::abs (q.preses[0].primer - 2.010) < 1.0e-9, "la bandera és al cursor");
        comprova (mibase::edicio::afegeixGravacio (q, 0, "x.wav", "x", 1.5, 2.0, 4.0, 0.0) == -1 && q.preses.size() == 1,
                  "si s'atura durant el compte, no queda res");
    });

    prova ("Exportar la mescla", [&]
    {
        Projecte q;
        afegeixPista (q, "A", "audio");
        afegeixPista (q, "B", "audio");
        const auto s1 = afegeixPresa (q, "Àudios/a.wav", "a", 1.0).id;
        afegeixClip (q, 0, s1, 2.0);
        afegeixClip (q, 1, s1, 2.5);
        q.pistes[1].pan = 1.0;
        auto tros = trosPerExportar (q);
        comprova (std::abs (tros.first - 2.0) < 1.0e-9 && std::abs (tros.second - 3.5) < 1.0e-9, "del primer clip al darrer");
        q.pistes[1].mut = true;
        comprova (std::abs (trosPerExportar (q).second - 3.0) < 1.0e-9, "les pistes silenciades no compten");
        q.pistes[1].mut = false;

        MapaAudios m { { s1, audioConstant (48000.0, 1.0, 0.25f) } };
        std::string error;
        const auto f = arrel5 / mibase::disc::cami ("Cançó - mescla.wav");
        comprova (exportaMescla (*construeixPla (q, m), 48000.0, tros.first, tros.second, f, error), "s'exporta (" + error + ")");
        auto w = llegeixWav (f);
        comprova (w.correcte && w.canals == 2 && w.frames() == 72000, "estèreo i de la llargada justa");
        comprova (w.correcte && std::abs (w.mostres[2 * 12000] - 0.25f) < 1.0e-4f && std::abs (w.mostres[2 * 12000 + 1] - 0.25f) < 1.0e-4f,
                  "al principi només sona A (al mig)");
        comprova (w.correcte && std::abs (w.mostres[2 * 36000] - 0.25f) < 1.0e-4f && std::abs (w.mostres[2 * 36000 + 1] - 0.5f) < 1.0e-4f,
                  "després s'hi suma B (a la dreta)");
        q.bucle = { true, true, 1, 2 };
        comprova (std::abs (trosPerExportar (q).first - 2.0) < 1.0e-9 && std::abs (trosPerExportar (q).second - 4.0) < 1.0e-9, "amb el bucle encès, el bucle");
    });

    prova ("Projecte al disc: pan, entrada i volum de sortida", [&]
    {
        Projecte nou;
        nou.nom = "Pan";
        auto r = mibase::disc::creaProjecte (arrel5, nou, "x", "x");
        auto q = *mibase::disc::llegeix (r.fitxer);
        afegeixPista (q, "A", "audio");
        q.pistes[0].pan = -0.4;
        q.pistes[0].entrada = 1;
        q.masterDb = -3.0;
        q.pistes[0].rgb = 0xff112233;
        mibase::disc::desa (r.fitxer, q, "x", "x", false);
        auto l = mibase::disc::llegeix (r.fitxer);
        comprova (l && std::abs (l->pistes[0].pan + 0.4) < 1.0e-9 && l->pistes[0].entrada == 1 && std::abs (l->masterDb + 3.0) < 1.0e-9
                  && l->pistes[0].rgb == 0xff112233,
                  "es desen i es llegeixen");
    });
    fs5::remove_all (arrel5);


    // ======================================================================
    // MIDI i piano roll (0.7)
    // ======================================================================
    prova ("MIDI: noms de les notes, tecles negres i graella", []
    {
        comprova (midi::nomNota (60) == "C4" && midi::nomNota (69) == "A4" && midi::nomNota (61) == "C#4" && midi::nomNota (0) == "C-1", "noms (do central = C4)");
        comprova (midi::esNegra (61) && ! midi::esNegra (60) && midi::esNegra (70) && ! midi::esNegra (64), "tecles negres");
        comprova (midi::enganxa (500, 480) == 480 && midi::enganxa (730, 480) == 960 && midi::enganxa (731, 0) == 731, "enganxa a la graella");
        comprova (midi::enganxaAvall (959, 480) == 480, "enganxa cap avall");
        comprova (midi::valorsGraella()[3].ticks == ticksPerNegra && midi::valorsGraella()[8].ticks == ticksPerNegra / 3, "negra i corxera de treset");
    });

    prova ("MIDI: afegir, moure, durada, quantitzar, transposar", []
    {
        Clip c = midi::clipNou (0.0, 2.0);
        comprova (c.midi && c.notes.empty(), "clip MIDI buit");
        midi::afegeix (c, { 960, 480, 64, 100, 0 });
        midi::afegeix (c, { 0, 480, 60, 90, 0 });
        const int k = midi::afegeix (c, { 480, 480, 62, 80, 0 });
        comprova (c.notes.size() == 3 && c.notes[0].to == 60 && c.notes[1].to == 62 && c.notes[2].to == 64 && k == 1, "ordenades per inici");

        std::vector<int> t { 2 };
        midi::mou (c, t, -1000, 3);
        comprova (c.notes[(size_t) t[0]].ini == 960 - 960 && c.notes[(size_t) t[0]].to == 67, "es mou (i no passa del començament)");
        comprova (t.size() == 1 && c.notes[(size_t) t[0]].to == 67, "la selecció segueix la nota després d'ordenar");

        std::vector<int> totes { 0, 1, 2 };
        midi::mou (c, totes, 0, 100);
        int maxim = 0; for (auto& n : c.notes) maxim = std::max (maxim, n.to);
        comprova (maxim == 127, "el grup no passa de 127 (s'atura tot junt)");
        midi::mou (c, totes, 0, -(maxim - 67));

        Clip q = midi::clipNou (0.0, 4.0);
        midi::afegeix (q, { 470, 300, 60, 100, 0 });
        midi::afegeix (q, { 1000, 300, 62, 100, 0 });
        std::vector<int> s2 { 0, 1 };
        midi::quantitza (q, s2, 480);
        comprova (q.notes[0].ini == 480 && q.notes[1].ini == 960 && q.notes[0].dur == 300, "quantitza l'inici (la durada es manté)");
        midi::quantitza (q, s2, 480, 1.0, true);
        comprova (q.notes[0].dur == 480, "quantitza també el final");
        q.notes[0].ini = 500;
        midi::quantitza (q, s2, 480, 0.5);
        comprova (q.notes[0].ini == 490, "força del 50 %: la meitat del camí");

        std::vector<int> u { 0 };
        midi::canviaDurada (q, u, 100);
        comprova (q.notes[0].dur == 580, "allarga");
        midi::canviaDurada (q, u, -10000);
        comprova (q.notes[0].dur == 1, "no queda mai a zero");
        q.notes[0].dur = 480; q.notes[0].ini = 480;
        midi::canviaDurada (q, u, -240, true);
        comprova (q.notes[(size_t) u[0]].ini == 240 && q.notes[(size_t) u[0]].dur == 720, "allarga per l'inici (el final no es mou)");

        std::vector<int> v { 0, 1 };
        midi::transposa (q, v, 12);
        comprova (q.notes[0].to == 72 && q.notes[1].to == 74, "transposa una octava");
        midi::velocitat (q, v, 200);
        comprova (q.notes[0].vel == 127, "velocitat limitada a 127");
        midi::sumaVelocitat (q, v, -500);
        comprova (q.notes[0].vel == 1, "velocitat mínima 1");
    });

    prova ("MIDI: duplicar, copiar, enganxar, notes dins un requadre i trepitjades", []
    {
        Clip c = midi::clipNou (0.0, 8.0);
        midi::afegeix (c, { 0, 400, 60, 100, 0 });
        midi::afegeix (c, { 480, 400, 64, 100, 0 });
        auto d = midi::duplica (c, { 0, 1 }, 960);
        comprova (c.notes.size() == 4 && d.size() == 2 && c.notes[(size_t) d[0]].ini == 960 && c.notes[(size_t) d[1]].ini == 1440,
                  "duplica just després, arrodonit a la graella");
        auto r = midi::copia (c, { 1, 2 });
        comprova (r.notes.size() == 2 && r.notes[0].ini == 0 && r.notes[1].ini == 480, "copia (relatiu a la primera)");
        auto e = midi::enganxa (c, r, 3840);
        comprova (c.notes.size() == 6 && c.notes[(size_t) e[0]].ini == 3840, "enganxa on es demana");
        auto dins = midi::notesDins (c, 0, 960, 60, 60);
        comprova (dins.size() == 1 && c.notes[(size_t) dins[0]].to == 60, "notes dins un requadre");

        Clip t = midi::clipNou (0.0, 4.0);
        midi::afegeix (t, { 0, 960, 60, 100, 0 });
        midi::afegeix (t, { 480, 960, 60, 100, 0 });
        midi::afegeix (t, { 480, 100, 62, 100, 0 });
        auto tr = midi::trepitjades (t.notes);
        comprova (tr[0] && tr[2] == false && std::count (tr.begin(), tr.end(), true) == 2, "dues notes iguals que es trepitgen");
        midi::esborra (t, { 0, 2 });
        comprova (t.notes.size() == 1 && t.notes[0].ini == 480 && t.notes[0].to == 60, "esborra");
    });

    prova ("MIDI: clips (llapis, tisores, cola, moure de pista, enganxar i canvi de tempo)", []
    {
        Projecte p;
        p.tempo = 120.0;
        afegeixPista (p, "Àudio", "audio");
        auto& m = afegeixPista (p, "Piano", "midi");
        m.instrument = "intern:piano";
        const int k = edicio::creaFinestra (p, 1, 2.0, 4.0);
        auto& c = p.pistes[1].clips[(size_t) k];
        comprova (c.midi, "el llapis a una pista MIDI fa un clip MIDI");
        midi::afegeix (c, { 0, 480, 60, 100, 0 });          // 2,0 s
        midi::afegeix (c, { 1920, 480, 62, 100, 0 });       // 3,0 s
        comprova (std::abs (midi::segonsAbs (p, c, 1920) - 3.0) < 1e-9, "ticks a segons (120 bpm: 960 ticks = 0,5 s)");

        comprova (edicio::talla (p, 1, 0, 3.0) && p.pistes[1].clips.size() == 2 && p.pistes[1].clips[1].notes.size() == 2,
                  "les tisores parteixen la finestra (les notes es conserven a les dues meitats)");
        auto rc = edicio::enganxaClips (p, 1, 0, 1);
        comprova (rc.fet && p.pistes[1].clips.size() == 1 && p.pistes[1].clips[0].notes.size() == 2, "la cola torna a ajuntar les notes");

        auto res = edicio::mouDePista (p, { { 1, 0 } }, -1);
        comprova (res.size() == 1 && res[0].pista == 1 && p.pistes[0].clips.empty(), "un clip MIDI no passa a una pista d'àudio");

        auto ret = edicio::copiaClips (p, { { 1, 0 } });
        auto nous = edicio::enganxaRetall (p, ret, 10.0, false);
        comprova (nous.size() == 1 && p.pistes[1].clips.size() == 2 && p.pistes[1].clips[1].midi, "copiar i enganxar clips MIDI");

        // Canvi de tempo: la nota de 3,0 s (compàs intern 1, temps 3) queda al mateix compàs i temps.
        const double abans = edicio::segonsPerCompas (p);
        const auto& c0 = p.pistes[1].clips[0];
        const double compasAbans = midi::segonsAbs (p, c0, 1920) / abans;
        midi::canviaTempo (p, 60.0);
        const double compasDespres = midi::segonsAbs (p, p.pistes[1].clips[0], 1920) / edicio::segonsPerCompas (p);
        comprova (std::abs (compasAbans - compasDespres) < 1e-9 && std::abs (p.pistes[1].clips[0].pos - 4.0) < 1e-9,
                  "amb el tempo nou les notes queden al mateix compàs");

        Clip llarg = midi::clipNou (0.0, 0.5);
        midi::afegeix (llarg, { 0, 4 * 960, 60, 100, 0 });
        midi::encabeix (p, llarg);
        comprova (std::abs (llarg.fi - 4.0) < 1e-9, "la finestra s'allarga perquè hi càpiga la nota");
        comprova (midi::soIntern ("intern:baix") == 4 && midi::soIntern ("vst3:x") == -1 && midi::nomInstrument ("intern:pad") == "Pad", "sons interns");
    });

    prova ("MIDI: es desa i es llegeix (notes, controladors, instrument)", []
    {
        namespace fs = std::filesystem;
        const auto arrel = fs::temp_directory_path() / "mibase_proves_midi";
        fs::remove_all (arrel);
        fs::create_directories (arrel);
        Projecte nou;
        nou.nom = "Midi";
        auto r = mibase::disc::creaProjecte (arrel, nou, "x", "x");
        auto q = *mibase::disc::llegeix (r.fitxer);
        auto& t = afegeixPista (q, "Piano", "midi");
        t.instrument = "intern:epiano";
        Clip c = midi::clipNou (1.0, 3.0);
        midi::afegeix (c, { 0, 480, 60, 99, 0 });
        midi::afegeix (c, { 960, 240, 67, 30, 9 });
        c.events.push_back ({ 100, 0xB0, 64, 127, 0 });
        c.events.push_back ({ 200, 0xE0, 0, 12000, 0 });
        q.pistes[0].clips.push_back (c);
        mibase::disc::desa (r.fitxer, q, "x", "x", false);
        auto l = mibase::disc::llegeix (r.fitxer);
        comprova (l && l->pistes.size() == 1 && l->pistes[0].tipus == "midi" && l->pistes[0].instrument == "intern:epiano", "pista i instrument");
        comprova (l && l->pistes[0].clips.size() == 1 && l->pistes[0].clips[0].midi && l->pistes[0].clips[0].notes == c.notes, "les notes, iguals");
        comprova (l && l->pistes[0].clips[0].events == c.events, "els controladors i el pitch bend, iguals");
        fs::remove_all (arrel);
    });

    prova ("MIDI: el pla (notes en segons, retallades a la finestra i tapades per un clip de sobre)", []
    {
        Projecte p;
        p.tempo = 120.0;
        auto& t = afegeixPista (p, "Piano", "midi");
        t.instrument = "intern:piano";
        Clip a = midi::clipNou (0.0, 2.0);
        midi::afegeix (a, { 0, 480, 60, 100, 0 });       // 0,0 – 0,25 s
        midi::afegeix (a, { 1920, 9600, 62, 100, 0 });   // 1,0 s, molt llarga: es talla al final de la finestra (2,0 s)
        midi::afegeix (a, { 3000, 100, 64, 100, 0 });    // 1,5625 s: queda tapada pel clip B
        Clip b = midi::clipNou (1.5, 1.6);
        p.pistes[0].clips = { a, b };
        auto inst = std::make_shared<InstrumentProva>();
        auto pla = construeixPla (p, {}, [&] (const Pista&) { return inst; });
        const auto& pp = pla->pistes[0];
        comprova (pp.instrument == inst && pp.notes.size() == 2, "dues notes sonen (la tapada no)");
        comprova (pp.notes.size() == 2 && std::abs (pp.notes[0].fi - 0.25) < 1e-9 && std::abs (pp.notes[1].ini - 1.0) < 1e-9
                  && std::abs (pp.notes[1].fi - 1.5) < 1e-9, "acaben on toca (la llarga, on comença el clip que la tapa)");
        auto plaSense = construeixPla (p, {});
        comprova (plaSense->pistes[0].notes.empty(), "sense instrument, no sona");
    });

    prova ("MIDI: el mesclador envia les notes a la mostra justa i no en deixa cap de penjada", []
    {
        const double fs = 48000.0;
        Projecte p;
        p.tempo = 120.0;
        auto& t = afegeixPista (p, "Piano", "midi");
        t.instrument = "intern:piano";
        Clip a = midi::clipNou (0.0, 4.0);
        midi::afegeix (a, { 960, 960, 60, 100, 0 });      // 0,5 s a 1,0 s
        midi::afegeix (a, { 1920, 4800, 64, 90, 0 });     // 1,0 s a 3,5 s
        a.events.push_back ({ 960, 0xB0, 64, 127, 0 });
        p.pistes[0].clips = { a };
        auto inst = std::make_shared<InstrumentProva>();
        inst->prepara (fs, 256);
        auto pla = construeixPla (p, {}, [&] (const Pista&) { return inst; });

        Mesclador m;
        m.prepara (fs, 256);
        std::vector<float> L (256), R (256);
        for (long long pos = 0; pos < (long long) (2.0 * fs); pos += 256)
            m.processa (*pla, pos, 256, L.data(), R.data(), false, nullptr);
        bool onBe = false, offBe = false, ccBe = false;
        for (auto& r : inst->rebuts)
        {
            if ((r.estat & 0xF0) == 0x90 && r.d1 == 60 && r.mostra == 24000) onBe = true;
            if ((r.estat & 0xF0) == 0x80 && r.d1 == 60 && r.mostra == 48000) offBe = true;
            if ((r.estat & 0xF0) == 0xB0 && r.d1 == 64 && r.mostra == 24000) ccBe = true;
        }
        comprova (onBe && offBe && ccBe, "note-on, note-off i controlador a la mostra exacta");
        comprova (m.notesEnceses (slotDePista (p.pistes[0])) == 1, "la nota llarga encara sona");

        // Aturar: s'apaga tot.
        m.apagaNotes();
        m.processa (*pla, 0, 256, L.data(), R.data(), false, nullptr, false);
        comprova (inst->apagaTots >= 1 && m.notesEnceses (slotDePista (p.pistes[0])) == 0, "en aturar, no queda cap nota encesa");

        // Silenciada: no hi entra cap nota nova.
        const int onsAbans = inst->ons();
        auto pla2 = construeixPla ([&] { auto q = p; q.pistes[0].mut = true; return q; }(), {}, [&] (const Pista&) { return inst; });
        m.reinicia();
        for (long long pos = 0; pos < (long long) (2.0 * fs); pos += 256)
            m.processa (*pla2, pos, 256, L.data(), R.data(), false, nullptr);
        comprova (inst->ons() == onsAbans, "pista silenciada: cap nota nova");

        // Canvi de pla amb un altre instrument: el vell s'apaga.
        m.reinicia();
        for (long long pos = 0; pos < (long long) (1.2 * fs); pos += 256)
            m.processa (*pla, pos, 256, L.data(), R.data(), false, nullptr);
        auto altre = std::make_shared<InstrumentProva>();
        auto pla3 = construeixPla (p, {}, [&] (const Pista&) { return altre; });
        const int apagatsAbans = inst->apagaTots;
        m.canviDePla (pla.get(), pla3.get());
        comprova (inst->apagaTots == apagatsAbans + 1 && m.notesEnceses (slotDePista (p.pistes[0])) == 0, "l'instrument que se'n va s'apaga");
        m.canviDePla (pla3.get(), pla3.get());
        comprova (altre->apagaTots == 0, "el mateix instrument no s'apaga en publicar un pla nou");

        // Mateixa nota dues vegades seguides (trepitjades): sempre una apagada abans de tornar-la a encendre.
        Projecte p2 = p;
        p2.pistes[0].clips[0].notes = { { 0, 960, 60, 100, 0 }, { 480, 960, 60, 100, 0 } };
        auto i2 = std::make_shared<InstrumentProva>();
        auto pl = construeixPla (p2, {}, [&] (const Pista&) { return i2; });
        Mesclador m2;
        m2.prepara (fs, 512);
        std::vector<float> L2 (512), R2 (512);
        for (long long pos = 0; pos < (long long) (2.0 * fs); pos += 512)
            m2.processa (*pl, pos, 512, L2.data(), R2.data(), false, nullptr);
        int sonant = 0, maxim = 0;
        for (auto& r : i2->rebuts)
        {
            if ((r.estat & 0xF0) == 0x90) ++sonant;
            else if ((r.estat & 0xF0) == 0x80) --sonant;
            maxim = std::max (maxim, sonant);
        }
        comprova (sonant == 0 && maxim == 1 && i2->ons() == 2, "notes trepitjades: cap queda penjada");
    });

    prova ("MIDI: el motor de l'estudi (sonar, aturar, bucle i teclat en directe)", []
    {
        const double fs = 48000.0;
        const int bloc = 256;
        Projecte p;
        p.tempo = 120.0;
        auto& t = afegeixPista (p, "Piano", "midi");
        t.instrument = "intern:piano";
        Clip a = midi::clipNou (0.0, 4.0);
        midi::afegeix (a, { 0, 7680, 60, 100, 0 });      // tota la finestra
        midi::afegeix (a, { 960, 480, 67, 100, 0 });
        p.pistes[0].clips = { a };
        p.bucle = { true, true, 0, 1 };                    // el primer compàs (2 s)
        auto inst = std::make_shared<InstrumentProva>();
        inst->prepara (fs, 2048);
        MotorEstudi motor;
        motor.prepara (fs, 2048);
        motor.publica (construeixPla (p, {}, [&] (const Pista&) { return inst; }));
        std::vector<float> outL (bloc), outR (bloc);
        float* sortides[] = { outL.data(), outR.data() };
        auto corre = [&] (double segons)
        {
            for (long long k = 0; k < (long long) (segons * fs / bloc); ++k)
            {
                std::fill (outL.begin(), outL.end(), 0.0f);
                std::fill (outR.begin(), outR.end(), 0.0f);
                motor.processa (nullptr, 0, sortides, 2, bloc);
                motor.recull();
            }
        };
        motor.reprodueix (0.0);
        corre (5.0);   // dues voltes i mitja de bucle
        comprova (inst->ons() >= 6, "el bucle torna a tocar les notes");
        comprova (inst->enceses <= 2, "mai més de dues notes alhora (les del bucle s'apaguen en tornar)");
        motor.atura();
        corre (0.1);
        comprova (motor.getEstat() == MotorEstudi::Estat::Aturat && inst->enceses == 0, "aturat: cap nota penjada");

        // Teclat en directe, amb el transport aturat.
        const int slot = slotDePista (p.pistes[0]);
        comprova (! motor.enviaTeclat (0x90, 72, 100), "sense pista triada, el teclat no va a l'estudi");
        motor.setSlotTeclat (slot);
        comprova (motor.enviaTeclat (0x90, 72, 100), "amb pista triada, sí");
        motor.setSlotTeclat (-1);                          // es canvia de pista amb la tecla premuda
        comprova (motor.enviaTeclat (0x80, 72, 0), "l'apagada va a la mateixa pista que l'encesa");
        corre (0.05);
        bool rebut = false; for (auto& r : inst->rebuts) if (r.d1 == 72 && (r.estat & 0xF0) == 0x80) rebut = true;
        comprova (rebut && inst->enceses == 0, "el teclat sona aturat i s'apaga");
        comprova (! motor.enviaTeclat (0x90, 40, 100), "sense pista, l'encesa va al Diagnòstic");
        motor.setSlotTeclat (slot);
        comprova (! motor.enviaTeclat (0x80, 40, 0), "i l'apagada també hi va, encara que ara hi hagi pista triada");
        motor.setSlotTeclat (-1);

        motor.enviaDirecte ({ slot, 0x90, 50, 90 });
        corre (0.02);
        comprova (inst->enceses == 1, "una nota des del piano roll");
        motor.enviaDirecte ({ slot, 0x80, 50, 0 });
        corre (0.02);
        comprova (inst->enceses == 0, "i s'apaga");

        // Treure la pista mentre sona: no queda res encès.
        motor.reprodueix (0.0);
        corre (0.6);
        Projecte buit = p;
        buit.pistes.clear();
        motor.publica (construeixPla (buit, {}));
        corre (0.05);
        comprova (inst->enceses == 0, "esborrar la pista mentre sona l'apaga");
        motor.atura();
        corre (0.05);
    });

    prova ("MIDI: gravar el teclat", []
    {
        const double fs = 48000.0;
        MotorEstudi motor;
        motor.prepara (fs, 2048);
        Projecte p;
        auto& t = afegeixPista (p, "Piano", "midi");
        t.instrument = "intern:piano";
        auto inst = std::make_shared<InstrumentProva>();
        motor.publica (construeixPla (p, {}, [&] (const Pista&) { return inst; }));
        const int slot = slotDePista (p.pistes[0]);
        motor.setSlotTeclat (slot);
        motor.setSlotGravaMidi (slot);
        std::vector<float> L (480), R (480);
        float* s[] = { L.data(), R.data() };
        motor.grava (0.0, 0.0, 0, 1);
        for (int k = 0; k < 100; ++k) motor.processa (nullptr, 0, s, 2, 480);   // 1 s
        motor.enviaTeclat (0x90, 60, 100);
        for (int k = 0; k < 50; ++k) motor.processa (nullptr, 0, s, 2, 480);
        motor.enviaTeclat (0x80, 60, 0);
        motor.processa (nullptr, 0, s, 2, 480);
        MotorEstudi::MidiGravat g;
        std::vector<MotorEstudi::MidiGravat> v;
        while (motor.treuMidiGravat (g)) v.push_back (g);
        comprova (v.size() == 2 && std::abs (v[0].t - 1.0) < 0.011 && std::abs (v[1].t - 1.5) < 0.011, "es grava amb el temps de la línia de temps");
    });

    prova ("0.89 sinte bàsic retirat: els projectes antics passen al LEAD i al SUB & BASS", []
    {
        Projecte p;
        afegeixPista (p, "Piano", "midi"); afegeixPista (p, "Baix", "midi"); afegeixPista (p, "Res", "midi"); afegeixPista (p, "Bateria", "midi");
        p.pistes[0].instrument = "intern:piano"; p.pistes[1].instrument = "intern:baix"; p.pistes[2].instrument.clear(); p.pistes[3].instrument = instrumentKit;
        comprova (lead::migraSintesAntics (p) == 3, "tres pistes canviades (el kit no)");
        comprova (lead::esLead (p.pistes[0]) && subbass::esSubBass (p.pistes[1]) && lead::esLead (p.pistes[2]) && p.pistes[3].instrument == instrumentKit, "a on toca");
        lead::Lead l;
        l.posaEstat (p.pistes[0].estatInstrument);
        comprova (l.nomPreset == "Pluck" && l.valor (lead::Mode) == 2.0f, "el piano és un preset poli");
        comprova (lead::migraSintesAntics (p) == 0, "un projecte ja passat no canvia");
    });

    prova ("MIDI: exportar la mescla amb un sinte", []
    {
        namespace fs = std::filesystem;
        Projecte p;
        p.tempo = 120.0;
        auto& t = afegeixPista (p, "Piano", "midi");
        t.instrument = "intern:piano";
        Clip a = midi::clipNou (0.0, 2.0);
        midi::afegeix (a, { 0, 960, 60, 100, 0 });
        midi::afegeix (a, { 960, 960, 64, 100, 0 });
        p.pistes[0].clips = { a };
        const auto tros = trosPerExportar (p);
        comprova (std::abs (tros.first) < 1e-9 && tros.second > 1.0 && tros.second <= 3.0, "el tros va de la primera nota a l'última (més la cua)");
        auto pla = construeixPla (p, {}, [] (const Pista& x)
        {
            (void) x;
            auto s = std::make_shared<lead::Lead>();
            s->prepara (48000.0, 4096);
            return s;
        });
        const auto desti = fs::temp_directory_path() / "mibase_midi_mescla.wav";
        std::string error;
        comprova (exportaMescla (*pla, 48000.0, tros.first, tros.second, desti, error), "s'exporta");
        auto w = llegeixWav (desti);
        float maxim = 0.0f;
        for (float x : w.mostres) maxim = std::max (maxim, std::abs (x));
        comprova (w.correcte && maxim > 0.02f, "el WAV té el so del sinte");
        fs::remove (desti);
    });


    // ======================================================================
    // Harmonia (0.8)
    // ======================================================================
    prova ("Harmonia: escales, noms i ajust a l'escala", []
    {
        using namespace harmonia;
        comprova (escales().size() == 13, "13 escales");
        const Tonalitat am { 9, 1 };   // La menor natural
        comprova (nomTonalitat (am) == "A Menor natural", "nom de la tonalitat");
        comprova (aEscala (60, am) && aEscala (69, am) && ! aEscala (61, am) && ! aEscala (68, am), "notes de l'escala");
        comprova (ajusta (61, am) == 60 && ajusta (61, am, +1) == 62 && ajusta (68, am) == 67, "ajusta a la més propera (empat: la de sota o la direcció)");
        comprova (ajusta (66, am) == 65 || ajusta (66, am) == 67, "F# a La menor va a F o G");
        comprova (grau (60, am, 1) == 62 && grau (60, am, -1) == 59 && grau (64, am, 2) == 67, "graus de l'escala");
        comprova (nomTo (10, { 5, 0 }) == "Bb" && nomTo (10, { 4, 0 }) == "A#", "bemolls a les tonalitats que en porten");
        const Tonalitat blues { 4, 12 };
        comprova (aEscala (64 + 6, blues) && ! aEscala (64 + 4, blues), "blues de E: té la blue note i no la tercera major");
        comprova (escalaPerId ("dorica") == 4 && escalaPerId ("x") == -1, "escales per id");
    });

    prova ("Harmonia: acords, inversions i voicings", []
    {
        using namespace harmonia;
        comprova (tipusAcords().size() == 18, "18 tipus d'acord");
        comprova (acord (60, 0) == std::vector<int> ({ 60, 64, 67 }), "C");
        comprova (acord (57, 1) == std::vector<int> ({ 57, 60, 64 }), "Am");
        comprova (acord (60, 0, 1) == std::vector<int> ({ 64, 67, 72 }), "C, primera inversió");
        comprova (acord (60, 0, 2) == std::vector<int> ({ 67, 72, 76 }), "C, segona inversió");
        comprova (acord (60, 8, 0, Voicing::Obert) == std::vector<int> ({ 55, 60, 64, 70 }), "C7 obert (drop 2)");
        comprova (acord (60, 0, 0, Voicing::Tancat, 2).size() == 6 && acord (60, 0, 0, Voicing::Tancat, 1, true).front() == 48,
                  "dues octaves i baix");
        comprova (nomAcord (9, 1) == "Am" && nomAcord (0, 0, 4) == "C/E" && nomAcord (7, 8) == "G7", "noms");
    });

    prova ("Harmonia: acords de la tonalitat i reconèixer acords", []
    {
        using namespace harmonia;
        auto c = acordsDeTonalitat ({ 0, 0 });
        comprova (c.size() == 7 && c[0].nom == "C" && c[1].nom == "Dm" && c[4].nom == "G" && c[5].nom == "Am" && c[6].nom == "Bdim",
                  "C major: C Dm Em F G Am Bdim");
        comprova (c[5].roma == "vi" && c[6].roma == "vii°" && c[4].roma == "V", "xifres romanes");
        auto s = acordsDeTonalitat ({ 0, 0 }, true);
        comprova (s[0].nom == "Cmaj7" && s[4].nom == "G7" && s[6].nom == "Bm7b5", "amb setenes");
        auto am = acordsDeTonalitat ({ 9, 1 });
        comprova (am[0].nom == "Am" && am[2].nom == "C" && am[5].nom == "F" && am[6].nom == "G", "La menor: Am … C … F G");
        auto pm = acordsDeTonalitat ({ 9, 11 });
        comprova (pm[0].nom == "Am", "la pentatònica menor fa servir la menor");
        auto hm = acordsDeTonalitat ({ 9, 2 });
        comprova (hm[4].nom == "E", "menor harmònica: el V és major");

        comprova (reconeix ({ 57, 60, 64 }).nom == "Am", "Am");
        comprova (reconeix ({ 52, 60, 67 }).nom == "C/E", "C amb la E al baix");
        comprova (reconeix ({ 55, 59, 62, 65 }).nom == "G7", "G7");
        comprova (reconeix ({ 60, 64 }).nom == "C", "dues notes: C (sense quinta)");
        comprova (! reconeix ({ 60 }).trobat && ! reconeix ({}).trobat, "una nota no és un acord");
    });

    prova ("Harmonia: detectar la tonalitat i notes que sonen", []
    {
        using namespace harmonia;
        Projecte p;
        p.tempo = 120.0;
        auto& t = afegeixPista (p, "Piano", "midi");
        t.instrument = "intern:piano";
        Clip c = midi::clipNou (0.0, 16.0);
        // Am – F – C – G, i una melodia de La menor.
        const int acords[4][3] = { { 57, 60, 64 }, { 53, 57, 60 }, { 55, 60, 64 }, { 55, 59, 62 } };
        for (int k = 0; k < 4; ++k)
            for (int n : acords[k]) midi::afegeix (c, { k * 3840LL, 3840, n, 90, 0 });
        for (int k = 0; k < 8; ++k) midi::afegeix (c, { k * 960LL, 960, (k % 2 == 0) ? 69 : 72, 90, 0 });
        p.pistes[0].clips.push_back (c);
        auto d = detecta (p);
        comprova (d.fiable && d.tonalitat.to == 9 && d.tonalitat.escala == 1, "detecta La menor (" + nomTonalitat (d.tonalitat) + ")");
        comprova (tonalitatEfectiva (p).to == 9, "en automàtic, fa servir la detectada");
        p.tonalitatAuto = false;
        p.tonalitat = { 2, 4 };
        comprova (tonalitatEfectiva (p).to == 2 && tonalitatEfectiva (p).escala == 4, "a mà, la triada");
        auto ara = notesSonant (p, 2.25);   // dins el segon acord (F) i la segona nota de la melodia
        comprova (reconeix (ara).trobat && reconeix (ara).nom.substr (0, 1) == "F", "l'acord que sona ara: " + reconeix (ara).nom);
        Projecte buit;
        comprova (! detecta (buit).fiable, "sense notes no es pot detectar");
    });

    prova ("Harmonia: moviment mínim, progressions i acords sobre les notes", []
    {
        using namespace harmonia;
        auto g = enllaca ({ 60, 64, 67 }, acord (65, 0));   // de C a F: millor C-F-A (segona inversió)
        comprova (g == std::vector<int> ({ 60, 65, 69 }), "C → F amb el mínim moviment");
        auto pr = generaProgressio ({ 9, 1 }, 1, 8, false, Voicing::Tancat, true, 4);
        comprova (pr.size() == 8, "8 compassos");
        comprova (reconeix (pr[0]).nom.substr (0, 2) == "Am" && reconeix (pr[1]).nom.substr (0, 1) == "F" && reconeix (pr[2]).nom.substr (0, 1) == "C",
                  "Balada a La menor: Am F C G (amb la relativa major)");
        auto pop = acordsProgressio ({ 9, 1 }, 0, false);
        comprova (pop[0].nom == "C" && pop[1].nom == "G" && pop[2].nom == "Am" && pop[3].nom == "F", "Pop a La menor: C G Am F");
        auto and_ = acordsProgressio ({ 0, 0 }, 8, false);
        comprova (and_[0].nom == "Am" && and_[1].nom == "G" && and_[3].nom == "E", "Andalusa a Do major (la relativa menor): Am G F E");
        comprova (relativaMajor ({ 2, 4 }).to == 0, "la major de Re dòric és Do");
        int salt = 0;
        for (size_t k = 1; k < pr.size(); ++k)
        {
            int s0 = 0, s1 = 0;
            for (int x : pr[k - 1]) s0 += x;
            for (int x : pr[k]) s1 += x;
            salt = std::max (salt, std::abs (s1 - s0) / (int) pr[k].size());
        }
        comprova (salt <= 5, "amb moviment mínim, cap acord salta lluny");
        auto blues = generaProgressio ({ 4, 0 }, 10, 12, true, Voicing::Tancat, false);
        comprova (blues.size() == 12 && reconeix (blues[4]).nom.substr (0, 1) == "A", "blues de 12 en E (el compàs 5, A)");

        Clip c = midi::clipNou (0.0, 4.0);
        auto noves = afegeixAcord (c, acord (60, 0), 0, 1920, 90);
        comprova (c.notes.size() == 3 && noves.size() == 3, "afegeix un acord");
        std::vector<int> totes { 0, 1, 2 };
        inverteix (c, totes, true);
        comprova (c.notes[0].to == 64 && c.notes[2].to == 72, "inversió amunt");
        inverteix (c, totes, false);
        comprova (c.notes[0].to == 60 && c.notes[2].to == 67, "i avall");

        Clip d = midi::clipNou (0.0, 4.0);
        midi::afegeix (d, { 0, 960, 57, 100, 0 });     // A
        midi::afegeix (d, { 960, 960, 53, 100, 0 });   // F
        auto r = ferAcords (d, { 0, 1 }, { 9, 1 }, 0, true);
        std::vector<int> primer, segon;
        for (auto& n : d.notes) (n.ini == 0 ? primer : segon).push_back (n.to);
        comprova (reconeix (primer).nom == "Am" && reconeix (segon).nom == "F", "cada nota es converteix en l'acord de la tonalitat");
        comprova (r.size() == 4, "s'hi afegeixen dues notes per acord");

        Clip e = midi::clipNou (0.0, 8.0);
        afegeixAcord (e, acord (60, 0), 0, 960, 90);
        afegeixAcord (e, acord (65, 0, 0), 960, 960, 90);   // F en posició fonamental: salta
        std::vector<int> t2 { 0, 1, 2, 3, 4, 5 };
        enllacaTriades (e, t2);
        std::vector<int> f;
        for (auto& n : e.notes) if (n.ini == 960) f.push_back (n.to);
        comprova (f == std::vector<int> ({ 60, 65, 69 }), "enllaça els acords triats");
    });

    prova ("Harmonia: es desa la tonalitat, el mode i els canvis", []
    {
        namespace fs = std::filesystem;
        const auto arrel = fs::temp_directory_path() / "mibase_proves_harmonia";
        fs::remove_all (arrel);
        fs::create_directories (arrel);
        Projecte nou;
        nou.nom = "Ton";
        auto r = mibase::disc::creaProjecte (arrel, nou, "x", "x");
        auto q = *mibase::disc::llegeix (r.fitxer);
        comprova (q.tonalitatAuto && q.modeEscala == ModeEscala::Visual, "per defecte, automàtica i visual");
        q.tonalitatAuto = false;
        q.tonalitat = { 7, 7 };
        q.modeEscala = ModeEscala::Bloquejat;
        q.ressaltaAcord = false;
        q.canvisTonalitat.push_back ({ 8, { 2, 0 } });
        mibase::disc::desa (r.fitxer, q, "x", "x", false);
        auto l = mibase::disc::llegeix (r.fitxer);
        comprova (l && ! l->tonalitatAuto && l->tonalitat == Tonalitat { 7, 7 } && l->modeEscala == ModeEscala::Bloquejat && ! l->ressaltaAcord,
                  "tonalitat, mode i acord");
        comprova (l && l->canvisTonalitat.size() == 1 && l->canvisTonalitat[0].compas == 8 && l->canvisTonalitat[0].tonalitat == Tonalitat { 2, 0 },
                  "els canvis de tonalitat (per a més endavant) es conserven");
        fs::remove_all (arrel);
    });


    // ======================================================================
    // Pads d'acords (0.9)
    // ======================================================================
    prova ("Pads: llegir i escriure noms d'acord", []
    {
        using namespace harmonia;
        auto a = llegeixAcord ("Ebmaj7");
        comprova (a.arrel == 3 && a.tipus == 0 && a.tensions == TMaj7 && nomPad (a) == "D#maj7", "Ebmaj7 (" + nomPad (a) + ")");
        comprova (nomPad (llegeixAcord ("C#m7")) == "C#m7", "C#m7");
        comprova (nomPad (llegeixAcord ("Bb/D")) == "A#/D", "Bb/D amb la D al baix");
        auto g = llegeixAcord ("G7(b9)");
        comprova (g.tensions == (T7 | Tb9) && nomPad (g) == "G7/b9", "G7(b9) → G7/b9");
        comprova (nomPad (llegeixAcord ("F#m7b5")) == "F#m7b5" && nomPad (llegeixAcord ("Dsus4")) == "Dsus4", "m7b5 i sus4");
        comprova (nomPad (llegeixAcord ("E9")) == "E9" && nomPad (llegeixAcord ("Fmaj7/9")) == "Fmaj9" && nomPad (llegeixAcord ("Cadd9")) == "Cadd9", "novenes");
        comprova (nomPad (llegeixAcord ("A♭7")) == "G#7", "el bemoll ♭ també");
        comprova (llegeixAcord ("Hola").buit() && llegeixAcord ("Cxyz").buit() && llegeixAcord ("").buit(), "el que no s'entén, buit");
        comprova (notesPad (llegeixAcord ("Am")) == std::vector<int> ({ 57, 60, 64 }), "notes d'Am (A3 C4 E4)");
        comprova (notesPad (llegeixAcord ("C/E")).front() == 52, "C/E: la E al baix");
        comprova (notesPad (llegeixAcord ("G7/b9")).size() == 5, "G7/b9: 5 notes");
        comprova (reconeix (notesPad (llegeixAcord ("Dm7"))).nom == "Dm7", "el que sona es reconeix com el mateix acord");
        // Tots els noms que fa nomPad es tornen a llegir igual.
        bool tot = true;
        for (int r = 0; r < 12; ++r)
            for (int tp = 0; tp < numTipusPad; ++tp)
                for (unsigned t : { 0u, (unsigned) T7, (unsigned) TMaj7, (unsigned) (T7 | T9), (unsigned) (T7 | Tb9), (unsigned) T13, (unsigned) T9 })
                {
                    AcordPad x { r, tp, t, -1 };
                    if (notesPad (llegeixAcord (nomPad (x))) != notesPad (x)) { tot = false; std::printf ("    %s\n", nomPad (x).c_str()); }
                }
        comprova (tot, "anada i tornada dels noms (mateixes notes)");
    });

    prova ("Pads: els 50 presets", []
    {
        using namespace harmonia;
        comprova (pads::presets().size() == 50, "50 presets");
        bool tots = true;
        for (int i = 0; i < (int) pads::presets().size(); ++i)
        {
            const auto p = pads::padsDePreset (i);
            if ((int) p.size() != pads::numPads) tots = false;
            for (int k = 0; k < pads::numPads; ++k)
                if (! p[(size_t) k].empty() && llegeixAcord (p[(size_t) k]).buit()) { tots = false; std::printf ("    no s'entén: %s\n", p[(size_t) k].c_str()); }
        }
        comprova (tots, "tots els acords dels presets s'entenen");
        const auto c = pads::padsDePreset (0);
        // Creep: G B C Cm G Em Am D → C=G, C#=B, D=C, D#=Cm, E=Em, F=Am, F#=D; la resta, buits.
        comprova (c.size() == 12 && c[0] == "G" && c[1] == "B" && c[2] == "C" && c[3] == "Cm" && c[4] == "Em" && c[5] == "Am" && c[6] == "D"
                  && c[7].empty() && c[11].empty(), "Creep: per ordre a partir de la C, sense repetir, la resta buits");
    });

    prova ("Pads com un piano (0.10): 12, blanques i negres", []
    {
        using namespace harmonia;
        comprova (pads::numPads == 12 && pads::esNegre (1) && pads::esNegre (10) && ! pads::esNegre (4) && ! pads::esNegre (5), "disposició");
        const auto t = pads::padsDeTonalitat ({ 9, 1 });
        comprova (t.size() == 12 && t[0] == "Am" && t[2] == "Bdim" && t[4] == "C" && t[5] == "Dm" && t[7] == "Em" && t[9] == "F" && t[11] == "G",
                  "La menor: graus i a vii a les blanques");
        comprova (t[1] == "E7" && t[6] == "D" && t[10] == "A#", "La menor: negres E7, D, Bb");
        const auto m = pads::padsDeTonalitat ({ 0, 0 });
        comprova (m[0] == "C" && m[2] == "Dm" && m[11] == "Bdim" && m[1] == "G7" && m[6] == "Fm" && m[8] == "G#" && m[10] == "A#",
                  "Do major: C Dm … Bdim; negres G7, Dm7, Fm, Ab, Bb");
        // Adaptar els 16 de la 0.9.
        std::vector<std::string> vells (16, "Am");
        comprova (pads::adapta (vells, "Creep") == pads::padsDePreset (0), "16 pads d'un preset: es refan amb la disposició nova");
        comprova (pads::adapta (vells, "Acords de la tonalitat").empty(), "16 pads de la tonalitat: tornen a ser de la tonalitat");
        vells[0] = "F"; vells[7] = "E7";
        const auto a = pads::adapta (vells, "");
        comprova (a.size() == 12 && a[0] == "F" && a[1] == "E7", "16 pads fets a mà: es conserven els primers");
    });

    prova ("Pads: inversions (0.10)", []
    {
        using namespace harmonia;
        auto c = llegeixAcord ("C");
        comprova (notesPad (c) == std::vector<int> ({ 60, 64, 67 }), "C en posició fonamental");
        c.inversio = 1;
        comprova (notesPad (c) == std::vector<int> ({ 64, 67, 72 }) && textPad (c) == "C^1" && nomPad (c) == "C", "1a inversió (E G C)");
        c.inversio = 2;
        comprova (notesPad (c) == std::vector<int> ({ 67, 72, 76 }), "2a inversió (G C E)");
        c.inversio = -1;
        comprova (notesPad (c) == std::vector<int> ({ 55, 60, 64 }), "-1: la de dalt baixa (G C E, avall)");
        comprova (llegeixAcord ("Am7^1").inversio == 1 && llegeixAcord ("Am7^1").tensions == T7 && llegeixAcord ("G/B^-2").inversio == -2
                  && llegeixAcord ("G/B^-2").baix == 11, "llegir «^n»");
        comprova (llegeixAcord ("C^9").inversio == maxInversio && llegeixAcord ("C^x").buit(), "límits i errors");
        auto b = llegeixAcord ("C/E^1");
        comprova (notesPad (b).front() == 52 && notesPad (b).size() == 4, "amb nota greu: la greu continua a baix");
    });

    prova ("Teclat d'acords (0.10): una tecla, un acord", []
    {
        TeclatAcords t;
        t.setAcord (0, { 60, 64, 67 });      // C
        t.setAcord (9, { 57, 60, 64 });      // Am
        std::vector<std::array<int, 3>> v;
        auto envia = [&v] (std::uint8_t e, std::uint8_t a, std::uint8_t b) { v.push_back ({ e, a, b }); };
        t.tradueix (0x90, 48, 100, true, envia);   // C3 → C
        comprova (v.size() == 3 && v[0] == std::array<int, 3> { 0x90, 60, 100 } && v[2][1] == 67, "la tecla C (de qualsevol octava) toca C");
        v.clear();
        t.tradueix (0x90, 69, 90, true, envia);    // A4 → Am: C i E ja sonen
        comprova (v.size() == 1 && v[0][1] == 57, "Am amb C sonant: només s'encén la A");
        v.clear();
        t.tradueix (0x80, 48, 0, true, envia);     // amollo C: G s'apaga; C i E no (els manté Am)
        comprova (v.size() == 1 && v[0] == std::array<int, 3> { 0x80, 67, 0 }, "amollar C: només s'apaga la G");
        v.clear();
        t.setAcord (9, { 50, 53, 57 });            // canvio el pad mentre sona
        t.tradueix (0x80, 69, 0, false, envia);    // i desactivo: s'apaga el que va encendre
        comprova (v.size() == 3 && t.teclesAmbAcord() == 0, "l'apagada apaga el que es va encendre (encara que el pad hagi canviat)");
        v.clear();
        t.tradueix (0x90, 62, 80, false, envia);   // desactivat: passa tal qual
        t.tradueix (0x80, 62, 0, true, envia);     // i l'apagada també (encara que ara estigui actiu)
        comprova (v.size() == 2 && v[0][1] == 62 && v[1] == std::array<int, 3> { 0x80, 62, 0 }, "desactivat: les notes passen");
        v.clear();
        t.tradueix (0x90, 61, 80, true, envia);    // pad buit (C#): res
        t.tradueix (0x80, 61, 0, true, envia);
        comprova (v.empty(), "pad buit: no sona res");
        t.tradueix (0x91, 60, 70, true, envia);
        t.tradueix (0x91, 60, 70, true, envia);    // tornada a prémer sense amollar
        t.tradueix (0x81, 60, 0, true, envia);
        int enceses = 0, apagades = 0;
        for (auto& x : v) { if ((x[0] & 0xF0) == 0x90) ++enceses; else if ((x[0] & 0xF0) == 0x80) ++apagades; }
        comprova (enceses == 6 && apagades == 6 && (v[0][0] & 0x0F) == 1, "prémer dos cops sense amollar: no queda res penjat (i es manté el canal)");
        v.clear();
        t.tradueix (0x90, 60, 70, true, envia);
        t.tradueix (0xB0, 123, 0, true, envia);
        t.tradueix (0x80, 60, 0, true, envia);
        comprova (t.teclesAmbAcord() == 0 && v.back()[0] == 0xB0, "«tot apagat» ho buida");
        t.tradueix (0xE0, 0, 64, true, envia);
        comprova (v.back()[0] == 0xE0, "els altres missatges passen");
    });

    prova ("Carpetes de pistes (0.11)", []
    {
        namespace ed = mibase::edicio;
        Projecte p;
        for (auto* n : { "Bombo", "Guitarra", "Caixa", "Veu", "Charles" }) ed::afegeixPista (p, n, "audio");
        const auto nom = [&p] (int i) { return p.pistes[(size_t) i].nom; };
        const auto id = ed::creaCarpeta (p, "Bateria", { 0, 2, 4 });
        comprova (p.carpetes.size() == 1 && ed::carpeta (p, id) != nullptr && ed::carpeta (p, id)->nom == "Bateria", "carpeta creada");
        comprova (nom (0) == "Bombo" && nom (1) == "Caixa" && nom (2) == "Charles" && nom (3) == "Guitarra" && nom (4) == "Veu",
                  "les pistes de la carpeta queden seguides, en el seu ordre");
        comprova (ed::pistesDeCarpeta (p, id) == std::vector<int> ({ 0, 1, 2 }), "pistes de la carpeta");
        const int on = ed::posaACarpeta (p, 4, id);
        comprova (on == 3 && nom (3) == "Veu" && ed::pistesDeCarpeta (p, id).size() == 4, "posar-ne una altra: va al final de la carpeta");
        ed::posaACarpeta (p, 3, "");
        comprova (p.pistes[3].carpeta.empty() && ed::pistesDeCarpeta (p, id).size() == 3, "treure-la de la carpeta");
        comprova (ed::filesVisibles (p) == std::vector<int> ({ 1, 1, 1, 1, 1 }), "oberta: totes visibles");
        ed::carpeta (p, id)->plegada = true;
        comprova (ed::filesVisibles (p) == std::vector<int> ({ 2, 0, 0, 1, 1 }), "plegada: una fila de carpeta");
        ed::carpeta (p, id)->amagada = true;
        comprova (ed::filesVisibles (p) == std::vector<int> ({ 0, 0, 0, 1, 1 }), "amagada: no es veu");
        comprova (ed::posaACarpeta (p, 0, "f999") == 0 && p.pistes[0].carpeta == id, "una carpeta que no existeix: res");

        namespace fs = std::filesystem;
        const auto arrel = fs::temp_directory_path() / "mibase_proves_carpetes";
        fs::remove_all (arrel);
        fs::create_directories (arrel);
        Projecte nou;
        nou.nom = "Carp";
        auto r = mibase::disc::creaProjecte (arrel, nou, "x", "x");
        mibase::disc::desa (r.fitxer, p, "x", "x", false);
        auto l = mibase::disc::llegeix (r.fitxer);
        comprova (l && l->carpetes.size() == 1 && l->carpetes[0].nom == "Bateria" && l->carpetes[0].plegada && l->carpetes[0].amagada
                  && l->pistes[1].carpeta == id && l->pistes[4].carpeta.empty(), "es desen i es llegeixen");
        ed::esborraCarpeta (p, id);
        comprova (p.carpetes.empty() && p.pistes.size() == 5 && p.pistes[0].carpeta.empty(), "esborrar la carpeta no esborra les pistes");
        fs::remove_all (arrel);
    });

    prova ("Parts de la cançó i bucle amb decimals (0.13)", []
    {
        namespace ed = mibase::edicio;
        Projecte p;   // 120 bpm, 4/4: 2 s per compàs
        const auto a = ed::creaPart (p, "Intro", 3.0, 1.0, 0xff3366);
        const auto b = ed::creaPart (p, "Tornada", 3.0, 5.5, 0);
        comprova (p.parts.size() == 2 && ed::part (p, a)->de == 1.0 && ed::part (p, a)->a == 3.0, "part creada (ordre de/a arreglat)");
        comprova (ed::partA (p, 2.5) == 0 && ed::partA (p, 7.0) == 1 && ed::partA (p, 1.0) == -1 && ed::partA (p, 11.0) == -1, "part en un temps");
        p.bucle = { true, true, 1.25, 2.5 };
        comprova (std::abs (ed::iniciBucle (p) - 2.5) < 1e-9 && std::abs (ed::fiBucle (p) - 5.0) < 1e-9, "bucle amb decimals");
        namespace fs = std::filesystem;
        const auto arrel = fs::temp_directory_path() / "mibase_proves_parts";
        fs::remove_all (arrel);
        fs::create_directories (arrel);
        Projecte nou;
        nou.nom = "Parts";
        auto r = mibase::disc::creaProjecte (arrel, nou, "x", "x");
        mibase::disc::desa (r.fitxer, p, "x", "x", false);
        auto l = mibase::disc::llegeix (r.fitxer);
        comprova (l && l->parts.size() == 2 && l->parts[1].nom == "Tornada" && l->parts[1].a == 5.5 && l->parts[0].rgb == 0xff3366
                  && l->bucle.de == 1.25 && l->bucle.a == 2.5, "es desen i es llegeixen");
        ed::esborraPart (p, a);
        comprova (p.parts.size() == 1 && p.parts[0].id == b, "esborrar una part");
        fs::remove_all (arrel);
    });

    prova ("Moure grups per graus i crossfade (0.14)", []
    {
        using namespace harmonia;
        const Tonalitat doM { 0, 0 };
        comprova (grausEntre (60, 64, doM) == 2 && grausEntre (64, 60, doM) == -2 && grausEntre (60, 72, doM) == 7, "graus entre notes");
        // C E G (Do major) dos graus amunt → E G B: la distància canvia (tercera major → menor).
        comprova (mouGraus (60, doM, 2) == 64 && mouGraus (64, doM, 2) == 67 && mouGraus (67, doM, 2) == 71, "acord C → Em per graus");
        comprova (mouGraus (71, doM, -1) == 69 && mouGraus (61, doM, 1) == 62, "avall, i una nota fora de l'escala s'hi ajusta");

        namespace ed = mibase::edicio;
        Projecte p;
        auto& t = ed::afegeixPista (p, "Guitarra", "audio");
        Clip a; a.presa = "s1"; a.pos = 0; a.inici = 0; a.fi = 10;
        Clip b; b.presa = "s2"; b.pos = 6; b.inici = 0; b.fi = 10;   // de 6 a 16, a sobre
        t.clips = { a, b };
        comprova (ed::crossfade (p, 0, 5.9, 6.1), "crossfade a l'entrada del de dalt");
        const auto& c = p.pistes[0].clips;
        comprova (c.size() == 2 && std::abs (c[0].fiVisible() - 6.1) < 1e-9 && std::abs (c[0].fadeOut - 0.2) < 1e-9
                  && std::abs (c[1].iniciVisible() - 5.9) < 1e-9 && std::abs (c[1].fadeIn - 0.2) < 1e-9, "sota: fade out; dalt: fade in");
        // Un clip de dalt dins d'un de sota, a la sortida: el de sota es parteix.
        Projecte q;
        auto& u = ed::afegeixPista (q, "Veu", "audio");
        Clip x; x.presa = "s1"; x.pos = 0; x.fi = 20;
        Clip y; y.presa = "s2"; y.pos = 5; y.fi = 5;   // de 5 a 10, a sobre
        u.clips = { x, y };
        comprova (ed::crossfade (q, 0, 9.95, 10.0), "crossfade a la sortida");
        const auto& d = q.pistes[0].clips;
        comprova (d.size() == 3 && std::abs (d[1].iniciVisible() - 9.95) < 1e-9 && d[1].fadeIn > 0.04 && std::abs (d[2].fiVisible() - 10.0) < 1e-9
                  && d[2].fadeOut > 0.04 && std::abs (d[0].fiVisible() - 9.95) < 1e-9, "el de sota es parteix; dalt fade out, sota fade in");
        comprova (! ed::crossfade (q, 0, 15.0, 16.0), "sense sobreposició: res");
    });

    prova ("Teclat amb l'escala: bloquejat i assistit (0.17)", []
    {
        EscalaTeclat t;
        const std::array<bool, 12> doM { true, false, true, false, true, true, false, true, false, true, false, true };
        std::vector<std::array<int, 3>> v;
        auto envia = [&v] (std::uint8_t e, std::uint8_t a, std::uint8_t b) { v.push_back ({ e, a, b }); };
        t.set (2, doM);
        t.tradueix (0x90, 61, 100, envia); t.tradueix (0x80, 61, 0, envia);
        comprova (v.empty(), "bloquejat: C# no sona (ni s'apaga res)");
        t.tradueix (0x90, 60, 100, envia); t.tradueix (0x80, 60, 0, envia);
        comprova (v.size() == 2 && v[0][1] == 60 && v[1][0] == 0x80, "bloquejat: C sona");
        v.clear();
        t.set (1, doM);
        t.tradueix (0x90, 64, 90, envia); t.tradueix (0x80, 64, 0, envia);   // E
        t.tradueix (0x90, 63, 90, envia);                                    // D# venint de dalt → D
        comprova (v.size() == 3 && v[2][1] == 62, "assistit: venint de dalt, la de sota (D)");
        t.tradueix (0x80, 63, 0, envia);
        comprova (v.back()[0] == 0x80 && v.back()[1] == 62, "l'apagada apaga la que va sonar");
        t.tradueix (0x90, 60, 90, envia); t.tradueix (0x80, 60, 0, envia);   // C
        t.tradueix (0x90, 61, 90, envia);                                    // C# venint de baix → D
        comprova (v.back()[1] == 62, "assistit: venint de baix, la de sobre (D)");
        t.tradueix (0x80, 61, 0, envia);
        v.clear();
        t.set (0, doM);
        t.tradueix (0x90, 61, 90, envia);
        comprova (v.size() == 1 && v[0][1] == 61, "visual: tal qual");
    });

    prova ("Sortida del màster per un altre parell (0.17)", [&]
    {
        Projecte q;
        q.clic = false;
        afegeixPista (q, "A", "audio");
        const auto s1 = afegeixPresa (q, "Àudios/a.wav", "a", 10.0).id;
        afegeixClip (q, 0, s1, 0.0);
        MapaAudios m { { s1, audioConstant (48000.0, 10.0, 0.5f) } };
        q.sortidaMaster = 1;   // 3/4
        MotorEstudi motor;
        motor.prepara (48000.0, 256);
        motor.publica (construeixPla (q, m));
        std::vector<std::vector<float>> o (4, std::vector<float> (256));
        float* sort[4] { o[0].data(), o[1].data(), o[2].data(), o[3].data() };
        auto bloc = [&] (int n) { for (auto& c : o) std::fill (c.begin(), c.end(), 0.0f); motor.processa (nullptr, 0, sort, n, 256); };
        motor.reprodueix (1.0);
        bloc (4); bloc (4);
        comprova (pic (o[2], 0, 256) > 0.2f && pic (o[3], 0, 256) > 0.2f && pic (o[0], 0, 256) == 0.0f, "surt per 3/4 i no per 1/2");
        bloc (2);
        comprova (pic (o[0], 0, 256) > 0.2f, "si la targeta no té el 3/4, surt per l'1/2");
        namespace fs = std::filesystem;
        const auto arrel = fs::temp_directory_path() / "mibase_proves17";
        fs::remove_all (arrel);
        fs::create_directories (arrel);
        q.nom = "Master";
        auto rc = mibase::disc::creaProjecte (arrel, q, "2026-11-07T11:00:00", "07/11/2026 11:00");
        auto l = mibase::disc::llegeix (rc.fitxer);
        comprova (l && l->sortidaMaster == 1, "es desa al projecte");
    });

    prova ("Inserts d'efectes a les pistes i al màster (0.19)", [&]
    {
        struct Meitat : mibase::Efecte
        {
            int cops = 0;
            void prepara (double, int) override {}
            void processa (float* L, float* R, int n) noexcept override { ++cops; for (int i = 0; i < n; ++i) { L[i] *= 0.5f; R[i] *= 0.5f; } }
        };
        Projecte q;
        q.clic = false;
        afegeixPista (q, "A", "audio");
        const auto s1 = afegeixPresa (q, "Àudios/a.wav", "a", 10.0).id;
        afegeixClip (q, 0, s1, 0.0);
        MapaAudios m { { s1, audioConstant (48000.0, 10.0, 0.5f) } };
        auto efPista = std::make_shared<Meitat>(), efMaster = std::make_shared<Meitat>();
        q.pistes[0].inserts.push_back ({ "i1", "proves:meitat", "Meitat", true, "" });
        q.insertsMaster.push_back ({ "i2", "proves:meitat", "Meitat", true, "" });
        q.insertsMaster.push_back ({ "i3", "proves:meitat", "Apagat", false, "" });
        mibase::ProveidorEfectes prov = [&] (const mibase::Insert& x) -> std::shared_ptr<mibase::Efecte>
        {
            if (x.id == "i1") return efPista;
            if (x.id == "i2") return efMaster;
            return std::make_shared<Meitat>();
        };
        auto mesura = [&] (bool ambEfectes)
        {
            MotorEstudi motor;
            motor.prepara (48000.0, 256);
            motor.publica (construeixPla (q, m, {}, ambEfectes ? prov : mibase::ProveidorEfectes {}));
            std::vector<float> o0 (256), o1 (256);
            float* sort[2] { o0.data(), o1.data() };
            motor.reprodueix (1.0);
            for (int k = 0; k < 3; ++k) { std::fill (o0.begin(), o0.end(), 0.0f); std::fill (o1.begin(), o1.end(), 0.0f); motor.processa (nullptr, 0, sort, 2, 256); }
            return pic (o1, 0, 256);
        };
        const float sense = mesura (false), amb = mesura (true);
        comprova (sense > 0.2f && std::abs (amb - sense * 0.25f) < 0.01f, "pista mono amb inserts: a la dreta (R) també, i a un quart (" + std::to_string (sense) + " → " + std::to_string (amb) + ")");
        comprova (efPista->cops > 0 && efMaster->cops > 0, "els dos efectes han treballat");

        namespace fs = std::filesystem;
        const auto arrel = fs::temp_directory_path() / "mibase_proves19";
        fs::remove_all (arrel);
        fs::create_directories (arrel);
        q.nom = "Inserts";
        q.pistes[0].inserts[0].estat = "QUJD";
        auto rc = mibase::disc::creaProjecte (arrel, q, "2026-11-07T12:00:00", "07/11/2026 12:00");
        auto l = mibase::disc::llegeix (rc.fitxer);
        comprova (l && l->pistes[0].inserts.size() == 1 && l->pistes[0].inserts[0].estat == "QUJD" && l->insertsMaster.size() == 2
                  && ! l->insertsMaster[1].actiu, "els inserts es desen al projecte");
    });


    // ===================== 0.20: bateria =====================
    prova ("bateria: classificació pel nom", []
    {
        using namespace mibase::bateria;
        const std::pair<const char*, const char*> casos[] = {
            { "Kick 01.wav", "kick" }, { "BD_Hard.wav", "kick" }, { "SD_rimshot.wav", "rim" }, { "Snare Tight.wav", "snare" },
            { "HH open.wav", "hihat-obert" }, { "OHH 2.wav", "hihat-obert" }, { "hihat_closed.wav", "hihat" }, { "HH Pedal.wav", "hihat-pedal" },
            { "Tom Floor.wav", "tom-greu" }, { "Tom Hi.wav", "tom-agut" }, { "tom mid 2.wav", "tom-mig" }, { "Tom.wav", "tom" },
            { "Ride Bell.wav", "ride" }, { "Crash16.wav", "crash" }, { "Clap.wav", "clap" }, { "Cowbell.wav", "perc" },
            { "carpeta/Bombo.mp3", "kick" }, { "pad lluminós.wav", "" } };
        for (auto& [nom, t] : casos)
            comprova (classificaNom (nom) == t, std::string (nom) + " → " + t + " (diu «" + classificaNom (nom) + "»)");
    });

    prova ("bateria: classificació pel so (sons interns)", []
    {
        using namespace mibase::bateria;
        const std::pair<const char*, const char*> casos[] = {
            { "kick", "kick" }, { "hihat", "hihat" }, { "hihat-obert", "hihat-obert" }, { "crash", "crash" }, { "snare", "snare" },
            { "tom-greu", "tom" } };
        for (auto& [so, esperat] : casos)
        {
            auto m = mostraInterna (std::string ("intern:") + so, 44100.0);
            const auto r = m ? classificaSo (m->L.data(), (int) m->L.size(), 44100.0) : std::string ("(cap)");
            comprova (r == esperat, std::string (so) + " sona com " + esperat + " (diu «" + r + "»)");
        }
        comprova (classificaSo (nullptr, 0, 44100.0) == "perc", "sense so: percussió");
    });

    prova ("bateria: kits al disc", []
    {
        using namespace mibase::bateria;
        namespace fs = std::filesystem;
        const auto arrel = fs::temp_directory_path() / "mibase_kits20";
        fs::remove_all (arrel);
        const auto dir = arrel / mibase::disc::cami ("Kit Àcid");
        fs::create_directories (dir);
        for (auto* n : { "Kick 1.wav", "Snare.wav", "OH.wav", "HH.wav", "raro.wav" })
        {
            EscriptorWav w;
            w.obre (dir / n, 1, 44100.0, 16);
            std::vector<float> x (441, 0.3f);
            w.escriu (x.data(), 441);
            w.tanca();
        }
        auto k = llegeixKit (mibase::disc::text (dir));
        comprova (k && k->sons.size() == 5 && k->nom == "Kit Àcid", "kit sense kit.json: els 5 WAV");
        if (! k) return;
        for (auto& s : k->sons) if (s.fitxer == "raro.wav") s.tipus = "perc";
        comprova (desaKit (*k), "es desa el kit.json");
        auto kits = llegeixKits (mibase::disc::text (arrel));
        comprova (kits.size() == 1 && std::any_of (kits[0].sons.begin(), kits[0].sons.end(), [] (const SoKit& s) { return s.fitxer == "raro.wav" && s.tipus == "perc"; }),
                  "es llegeix amb els tipus corregits");
        auto f = filesDeKit (kits[0]);
        comprova (f.size() == 5 && f[0].tipus == "kick" && f[0].so == "Kit Àcid/Kick 1.wav" && f[0].nota == 36, "files: una per tipus, bombo a dalt");
        auto hh = std::find_if (f.begin(), f.end(), [] (const FilaBateria& x) { return x.tipus == "hihat-obert"; });
        comprova (hh != f.end() && hh->talla == 1 && hh->nota == 46, "hihat obert: nota 46 i talla el tancat");
        f[0].volumDb = -6.0;
        auto f2 = filesDeKit (kits[0], f);
        comprova (f2.size() == 5 && f2[0].volumDb == -6.0, "canviar de kit manté els ajustos de la fila");
        comprova (filesInternes().size() >= 12, "kit intern amb totes les files");
    });

    prova ("bateria: sampler (cops, tall del hihat, silenci, afinació, decaïment)", []
    {
        using namespace mibase::bateria;
        auto files = filesInternes();
        std::vector<SamplerBateria::So> sons;
        for (auto& f : files) sons.push_back ({ f.nota, mostraInterna (f.so, 48000.0) });
        auto toca = [&] (std::vector<FilaBateria> fs_, std::vector<std::pair<int, EventInstrument>> evs, int blocs) -> std::vector<float>
        {
            SamplerBateria s (sons);
            s.prepara (48000.0, 512);
            s.posaParams (fs_);
            std::vector<float> tot, L (512), R (512);
            for (int b = 0; b < blocs; ++b)
            {
                std::vector<EventInstrument> v;
                for (auto& [bloc, e] : evs) if (bloc == b) v.push_back (e);
                s.processa (v.data(), (int) v.size(), L.data(), R.data(), 512);
                tot.insert (tot.end(), L.begin(), L.end());
            }
            return tot;
        };
        auto o = toca (files, { { 0, { 100, 0x99, 36, 127 } } }, 4);
        comprova (pic (o, 0, 100) == 0.0f && pic (o, 100, 120) > 0.05f, "el bombo sona a la mostra exacta");
        comprova (totFinit (o), "sense valors estranys");
        // Hihat obert i, 0,1 s després, el tancat: l'obert queda tallat.
        auto obert = toca (files, { { 0, { 0, 0x90, 46, 120 } } }, 40);
        auto tallat = toca (files, { { 0, { 0, 0x90, 46, 120 } }, { 10, { 0, 0x90, 42, 1 } } }, 40);
        comprova (pic (obert, 512 * 20, 512 * 21) > 0.01f && pic (tallat, 512 * 20, 512 * 21) < 0.002f, "el hihat tancat talla l'obert");
        auto f2 = files;
        for (auto& f : f2) if (f.nota == 36) f.mut = true;
        comprova (pic (toca (f2, { { 0, { 0, 0x90, 36, 127 } } }, 4), 0, 2048) == 0.0f, "fila silenciada: no sona");
        for (auto& f : f2) if (f.nota == 36) { f.mut = false; f.decai = 0.2; }
        auto curt = toca (f2, { { 0, { 0, 0x90, 36, 127 } } }, 40);
        auto llarg = toca (files, { { 0, { 0, 0x90, 36, 127 } } }, 40);
        comprova (pic (curt, 512 * 15, 512 * 16) < pic (llarg, 512 * 15, 512 * 16) * 0.2f, "decaïment curt: el so s'acaba abans");
        for (auto& f : f2) if (f.nota == 36) { f.decai = 1.0; f.afina = 12.0; }
        auto agut = toca (f2, { { 0, { 0, 0x90, 36, 127 } } }, 60);
        auto acaba = [] (const std::vector<float>& v) { size_t u = 0; for (size_t i = 0; i < v.size(); ++i) if (std::abs (v[i]) > 1e-4f) u = i; return u; };
        comprova (acaba (agut) < acaba (llarg) * 0.6, "una octava amunt: dura la meitat");
        comprova (pic (toca (files, { { 0, { 0, 0x90, 36, 127 } }, { 1, { 0, 0xB0, 123, 0 } } }, 6), 512 * 4, 512 * 6) == 0.0f, "apaga-ho tot");
        Pista t;
        t.files = files;
        auto sig = SamplerBateria::signatura (t);
        t.files[0].volumDb = -3;
        comprova (sig == SamplerBateria::signatura (t), "el volum no canvia la signatura (no cal sampler nou)");
        t.files[0].so = "Kit/altre.wav";
        comprova (sig != SamplerBateria::signatura (t), "el so sí");
    });

    prova ("bateria: humanitzar, swing, redoble i flam", []
    {
        using namespace mibase::bateria;
        Clip c;
        c.midi = true;
        for (int k = 0; k < 16; ++k) c.notes.push_back ({ (long long) k * 240, 240, k % 4 == 0 ? 36 : 42, 100, 0 });
        auto a = c, b = c;
        std::vector<int> sel;
        humanitza (a, sel, 10.0, 10.0, 7, true, 120.0, 3840, 3840);
        humanitza (b, sel, 10.0, 10.0, 7, true, 120.0, 3840, 3840);
        comprova (a.notes == b.notes, "mateixa llavor, mateix resultat");
        comprova (a.notes != c.notes, "s'ha mogut alguna cosa");
        comprova (std::any_of (a.notes.begin(), a.notes.end(), [] (const Nota& n) { return n.ini == 0 && n.to == 36; }), "el primer temps no es mou");
        bool dinsMarge = true;
        for (auto& n : a.notes) if (n.vel < 89 || n.vel > 111) dinsMarge = false;
        comprova (dinsMarge, "velocitats dins el ±10 %");
        long long maxD = 0;
        for (size_t i = 0; i < a.notes.size(); ++i)
        {
            long long millor = 1 << 30;
            for (auto& o : c.notes) if (o.to == a.notes[i].to) millor = std::min (millor, std::abs (o.ini - a.notes[i].ini));
            maxD = std::max (maxD, millor);
        }
        comprova (maxD <= 20, "temps dins el ±10 ms (19 ticks a 120)");

        auto s = c;
        swing (s, sel, 66.67, 240, 0);
        comprova (s.notes[1].ini == 320 && s.notes[2].ini == 480 && s.notes[0].ini == 0, "swing 66 %: la semicorxera parella-senar va al treset");
        auto s2 = s;
        swing (s2, sel, 66.67, 240, 0);
        comprova (s2.notes == s.notes, "tornar-hi no ho acumula");

        Clip r;
        r.notes = { { 0, 240, 38, 120, 0 } };
        std::vector<int> t1 = { 0 };
        redoble (r, t1, 4, 240, 0.5);
        comprova (r.notes.size() == 4 && r.notes[1].ini == 60 && r.notes[3].ini == 180 && r.notes[0].vel == 120 && r.notes[3].vel == 60 && t1.size() == 4,
                  "redoble de 4 dins la casella, de 120 a 60");
        Clip f;
        f.notes = { { 480, 240, 38, 100, 0 } };
        std::vector<int> t2 = { 0 };
        flam (f, t2, 40, 0.5);
        comprova (f.notes.size() == 2 && f.notes[0].ini == 440 && f.notes[0].vel == 50 && f.notes[1].ini == 480, "flam: un cop de gràcia abans i més fluix");
    });

    prova ("bateria: ritmes de partida i fills", []
    {
        using namespace mibase::bateria;
        comprova (ritmes().size() >= 15, "hi ha ritmes de partida");
        bool mides = true;
        for (auto& r : ritmes()) for (auto& [t, p] : r.files) if ((int) std::string (p).size() != r.caselles || tipusPerId (t) == nullptr) mides = false;
        comprova (mides, "tots els patrons tenen les caselles justes i tipus coneguts");
        auto files = filesInternes();
        auto n = notesDeRitme (ritmes()[0], 2, 3840, files, 0);
        const auto bombos = std::count_if (n.begin(), n.end(), [] (const Nota& x) { return x.to == 36; });
        comprova (bombos == 6 && n.front().ini == 0, "rock bàsic, 2 compassos: 6 bombos");
        std::vector<FilaBateria> senseRide;
        for (auto& f : files) if (f.tipus != "ride") senseRide.push_back (f);
        auto n2 = notesDeRitme (ritmes()[1], 1, 3840, senseRide, 0);
        comprova (std::count_if (n2.begin(), n2.end(), [] (const Nota& x) { return x.to == 42; }) == 8, "sense ride, el fa el hihat");

        Clip c;
        c.notes = notesDeRitme (ritmes()[0], 8, 3840, files, 0);
        // El clip comença al compàs intern 1 (on comença la cançó): fills als compassos interns 4 i 8.
        const int quants = fill (c, files, 3840, 960, 3840, 0, 8 * 3840, 4, 1, false, 3);
        comprova (quants == 2, "dos fills en 8 compassos, cada 4 → " + std::to_string (quants));
        const long long a = 3 * 3840 + 2880;
        const bool hiHaToms = std::any_of (c.notes.begin(), c.notes.end(), [&] (const Nota& x) { return x.ini >= a && x.ini < a + 960 && (x.to == 50 || x.to == 47 || x.to == 43); });
        const bool senseHihat = std::none_of (c.notes.begin(), c.notes.end(), [&] (const Nota& x) { return x.ini >= a && x.ini < a + 960 && x.to == 42; });
        const bool crash = std::any_of (c.notes.begin(), c.notes.end(), [&] (const Nota& x) { return x.ini == 4 * 3840 && x.to == 49; });
        comprova (hiHaToms && senseHihat && crash, "el fill és de toms, sense hihat, i crash al compàs següent");
    });

    prova ("bateria: es desa al projecte i sona al motor", []
    {
        namespace fs = std::filesystem;
        using namespace mibase::bateria;
        Projecte q;
        q.nom = "Bateria";
        auto& t = q.pistes.emplace_back();
        t.id = "t1"; t.nom = "Bateria"; t.tipus = "bateria"; t.instrument = "intern:bateria"; t.kit = "Intern"; t.canals = 2;
        t.files = filesInternes();
        t.files[1].afina = -2.5; t.files[1].mut = true; t.padsPerOrdre = true; t.escalaTeclat = false;
        Clip c;
        c.midi = true; c.pos = 0.0; c.inici = 0.0; c.fi = 2.0;
        c.notes = notesDeRitme (ritmes()[0], 1, 3840, t.files, 0);
        t.clips.push_back (c);
        const auto arrel = fs::temp_directory_path() / "mibase_proves20";
        fs::remove_all (arrel);
        fs::create_directories (arrel);
        auto rc = mibase::disc::creaProjecte (arrel, q, "2026-11-07T12:00:00", "07/11/2026 12:00");
        auto l = mibase::disc::llegeix (rc.fitxer);
        comprova (l && l->pistes.size() == 1 && l->pistes[0].tipus == "midi" && mibase::esKit (l->pistes[0]) && l->pistes[0].files == q.pistes[0].files
                  && l->pistes[0].padsPerOrdre && ! l->pistes[0].escalaTeclat && l->pistes[0].clips[0].notes.size() == c.notes.size(),
                  "la pista de bateria es desa i es llegeix igual (0.39: un projecte antic amb tipus «bateria» es converteix en pista d'instrument amb el kit)");
        comprova (mibase::esMidi (t) && mibase::midi::compatible (t, c), "una pista de bateria és MIDI");

        auto sampler = [&] (const Pista& p) -> std::shared_ptr<Instrument>
        {
            std::vector<SamplerBateria::So> sons;
            for (auto& f : p.files) sons.push_back ({ f.nota, mostraInterna (f.so, 48000.0) });
            auto s = std::make_shared<SamplerBateria> (sons);
            s->posaParams (p.files);
            s->prepara (48000.0, 256);
            return s;
        };
        std::map<std::string, std::shared_ptr<const AudioPresa>> m;
        MotorEstudi motor;
        motor.prepara (48000.0, 256);
        motor.publica (construeixPla (q, m, sampler));
        std::vector<float> o0 (256), o1 (256), tot;
        float* sort[2] { o0.data(), o1.data() };
        motor.reprodueix (0.0);
        for (int k = 0; k < 40; ++k) { std::fill (o0.begin(), o0.end(), 0.0f); std::fill (o1.begin(), o1.end(), 0.0f); motor.processa (nullptr, 0, sort, 2, 256); tot.insert (tot.end(), o0.begin(), o0.end()); }
        comprova (pic (tot, 0, tot.size()) > 0.05f && totFinit (tot), "el ritme sona");
    });

    provesVeu();
    provesSampler();
    provesBiblioteca();
    provesTempo();
    provesGuitarra();
    provesGeneralMidi();
    proves031();
    proves032();
    proves034();
    proves036();
    proves033();
    proves040();
    proves042();
    proves043();
    proves045();
    proves047();
    proves048();
    proves049();
    proves050();
    proves051();
    proves053();
    proves054();
    proves055();
    proves056();
    proves057();
    proves059();
    proves060();
    proves061();
    proves062();
    proves063();
    proves065();
    proves066();
    proves067();
    proves068();
    proves069();
    proves070();
    proves071();
    proves071b();
    proves073();
    proves081();
    proves083();
    proves085();
    proves086();
    proves087();
    proves088();
    proves089();
    proves090();
    proves091();
    proves093();
    proves094();
    proves095();
    proves096();
    proves097();
    proves098();
    proves099();
    proves100();
    proves101();
    proves102();
    proves103();
    proves104();
    proves105();
    proves106();
    proves110();
    proves112();
    proves113();
    proves114();
    proves115();
    proves116();
    proves117();
    proves118();
    proves123();
    proves124();
    proves125();
    proves126();
    proves127();
    proves128();
    proves129();
    proves130();
    proves131();
    proves132();
    proves133();
    proves133b();
    proves134();
    proves135();
    proves136();
    proves141();
    proves143();
    proves144();
    proves147();
    proves149();
    proves150();
    proves152();
    proves154();
    proves157();
    proves158();
    proves159();
    proves160();
    proves161();
    proves162();
    proves163();
    proves164();
    proves166();
    proves167();
    proves169();
    proves170();
    proves171();
    proves172();
    proves173();
    proves174();
    proves175();
    proves176();
    proves177();
    proves178();
    proves179();
    proves180();
    proves181();
    proves182();
    proves183();
    proves185();
    proves186();
    proves187();
    proves188();
    proves189();
    proves190();
    proves191();
    proves192();
    proves193();
    proves1931();
    proves194();
    proves155();
    proves196();
    proves197();
    proves198();
    proves199();
    proves1100();
    proves1101();
    proves1102();
    proves1104();
    proves1105();
    proves11062();
    proves1107();
    proves1108();
    proves1109();
    proves1110();
    proves1111();
    proves1113();
    proves1117();
    proves1119();
    proves1121();
    proves1122();
    proves1123();
    proves1124();
    proves1125();
    proves1125b();
    proves1127();
    proves1128();
    proves1129();
    proves1130();
    proves1131();
    proves1132();
    proves1133();
    proves1135();
    proves1138();
    proves1139();
    proves1140();
    proves1141();
    proves1142();
    proves1143();
    proves1144();
    proves1145();
    proves1146();
    proves1147();
    proves1148();

    std::printf ("\n%d comprovacions, %d fallades\n", comprovacions, fallades);
    return fallades == 0 ? 0 : 1;
}
