#include "mibase/VocalMelody.h"
#include <algorithm>
#include <cmath>
#include <memory>
#include <random>
#include <sstream>

/** 1.55: els presets de fàbrica del Vocal Melody. Tots fan servir la mateixa veu sintetitzada (no hi ha cap gravació):
    canvien la veu, les síl·labes, la manera de lligar i l'espai. Llenguatge: «clau=valor» separats per espais sobre l'estat
    inicial (les claus són les de VocalMelody.cpp); la seqüència va entre cometes: seq="Tu-re ta ta-ra".
      veu: 0 femenina 1 masculina · est: 0 Scat 1 Pop 2 Soul 3 Cor 4 Indie · msil: 0 fixa 1 seqüència 2 taral·leig
      sil (mode fixa): 0 Da 1 Du 2 Ba 3 Bi 4 Ra 5 Na 6 La 7 Oh 8 Yeah 9 Hey 10 Ooh 11 Ah 12 Uh 13 Mmm … · mode: 0 solista 1 cor */
namespace mibase::vocal
{
    const std::vector<std::string>& categories()
    {
        static const std::vector<std::string> c { "Melodia", "Scat", "Soul", "Cor", "Ambient" };
        return c;
    }

    namespace
    {
        struct P { const char* cat; const char* nom; const char* desc; const char* canvis; };
        const P taula[] = {
            { "Melodia", "Female Pop Melody", "Veu femenina que taral·leja amb «na», «la» i «da», com una melodia de pop.",
              "veu=0 est=1 msil=2 vib=0.45 leg=0.5 expr=0.6 rvm=0.18 rvs=0.45" },
            { "Melodia", "Male Pop Melody", "Veu masculina que taral·leja amb «na», «la» i «da».",
              "veu=1 est=1 msil=2 vib=0.4 leg=0.5 expr=0.6 rvm=0.18 rvs=0.45" },
            { "Melodia", "Indie Vocal", "Veu masculina, amb aire, que taral·leja «tu-re ta ta-ra», sense gaire vibrato.",
              "veu=1 est=4 msil=2 vib=0.3 ale=0.4 bri=0.45 leg=0.5 rvm=0.15 rvs=0.4" },
            { "Melodia", "Indie Vocal Female", "La mateixa manera de taral·lejar, amb veu femenina i una mica més fosca.",
              "veu=0 est=4 msil=2 vib=0.35 ale=0.4 bri=0.4 timb=-0.15 leg=0.5 rvm=0.15 rvs=0.4" },
            { "Melodia", "Tu-re ta (seqüència)", "Exemple de seqüència escrita: cada frase torna a començar «Tu-re ta ta-ra ti-tu-pam».",
              "veu=1 est=4 msil=1 vib=0.35 leg=0.55 rvm=0.15 seq=\"Tu-re ta ta-ra ti-tu-pam\"" },
            { "Scat", "Scat Jazz", "Veu masculina àgil, de «da», «du», «ba» i «bi», amb consonants marcades i poc vibrato.",
              "veu=1 est=0 msil=2 vib=0.25 vret=200 leg=0.3 port=40 expr=0.8 cons=0.75 hum=0.5 rvm=0.12 rvs=0.3" },
            { "Soul", "Soul Vocal", "Veu femenina de «yeah», «hey» i «ooh», amb vibrato ample, entrades des de sota i lliscaments.",
              "veu=0 est=2 msil=2 vib=0.7 vvel=5.8 vret=220 hum=0.7 port=110 leg=0.7 ale=0.35 expr=0.75 rvm=0.22 rvs=0.5" },
            { "Cor", "Soft Choir", "Cor de quatre veus que canta «ah», ample i suau, amb una sala gran.",
              "mode=1 veu=0 msil=0 sil=11 cveu=4 cdis=14 amp=0.8 vib=0.35 vret=450 leg=0.8 ale=0.35 bri=0.4 rvm=0.4 rvs=0.75" },
            { "Cor", "Male Choir", "Cor de veus masculines que canta «oh», fosc i ple.",
              "mode=1 veu=1 msil=0 sil=7 cveu=4 cdis=12 amp=0.7 vib=0.3 vret=450 leg=0.8 ale=0.3 bri=0.35 timb=-0.2 rvm=0.38 rvs=0.75" },
            { "Ambient", "Ambient Voice", "Tres veus que van fent «ooh», «ah» i «mmm», amb molt d'aire, reverb llarga i delay.",
              "mode=1 veu=0 msil=1 cveu=3 cdis=18 amp=0.9 ale=0.55 bri=0.35 vib=0.3 vret=600 leg=0.9 rvm=0.5 rvs=0.9 dlm=0.25 dln=6 dlf=0.45 seq=\"Ooh Ah Mmm Oh\"" },
            { "Ambient", "Dreamy Melody", "Veu femenina lligada i amb aire, de «ooh» i «ah», que flota sobre la reverb i el delay.",
              "veu=0 msil=1 leg=0.9 port=140 ale=0.55 bri=0.35 vib=0.5 vret=400 rvm=0.35 rvs=0.8 dlm=0.2 dln=6 dlf=0.4 seq=\"Ooh Ah Ooh Oh\"" },
        };

        void aplica (VocalMelody& s, const std::string& canvis)
        {
            size_t i = 0;
            while (i < canvis.size())
            {
                while (i < canvis.size() && canvis[i] == ' ') ++i;
                const size_t eq = canvis.find ('=', i);
                if (eq == std::string::npos) break;
                const auto clau = canvis.substr (i, eq - i);
                std::string val;
                size_t fi;
                if (eq + 1 < canvis.size() && canvis[eq + 1] == '"')
                {
                    fi = canvis.find ('"', eq + 2);
                    if (fi == std::string::npos) fi = canvis.size();
                    val = canvis.substr (eq + 2, fi - eq - 2);
                    ++fi;
                }
                else
                {
                    fi = canvis.find (' ', eq + 1);
                    if (fi == std::string::npos) fi = canvis.size();
                    val = canvis.substr (eq + 1, fi - eq - 1);
                }
                if (clau == "seq") s.posaSequencia (val);
                else
                    for (int p = 0; p < numParams; ++p)
                        if (clau == info (p).clau) { s.posa (p, (float) std::strtod (val.c_str(), nullptr)); break; }
                i = fi;
            }
        }
    }

    std::string estatInicial() { auto s = std::make_unique<VocalMelody>(); return s->estatSo(); }

    std::string construeix (const std::string& canvis)
    {
        auto s = std::make_unique<VocalMelody>();
        aplica (*s, canvis);
        return s->estatSo();
    }

    const std::vector<Preset>& presetsFabrica()
    {
        static const std::vector<Preset> v = []
        {
            std::vector<Preset> r;
            for (const auto& x : taula) r.push_back ({ x.nom, x.cat, x.desc, construeix (x.canvis) });
            return r;
        }();
        return v;
    }

    std::string aleatori (unsigned llavor)
    {
        std::mt19937 a (llavor);
        auto r = [&] (float lo, float hi) { return std::uniform_real_distribution<float> (lo, hi) (a); };
        auto i = [&] (int lo, int hi) { return std::uniform_int_distribution<int> (lo, hi) (a); };
        std::ostringstream c;
        const bool cor = i (0, 3) == 0;
        c << "veu=" << i (0, 1) << " est=" << i (0, 4) << " msil=" << (cor ? i (0, 1) : 2) << " sil=" << i (0, 13)
          << " comb=" << i (1, 99) << " mode=" << (cor ? 1 : 0) << " timb=" << r (-0.3f, 0.3f) << " ale=" << r (0.1f, 0.6f)
          << " bri=" << r (0.3f, 0.7f) << " leg=" << r (0.2f, 0.9f) << " port=" << r (30.0f, 160.0f) << " vib=" << r (0.15f, 0.7f)
          << " vvel=" << r (4.6f, 6.2f) << " vret=" << r (150.0f, 600.0f) << " hum=" << r (0.2f, 0.7f) << " var=" << r (0.2f, 0.7f)
          << " cons=" << r (0.4f, 0.8f) << " cveu=" << i (2, 4) << " cdis=" << r (6.0f, 20.0f) << " amp=" << r (0.4f, 0.9f)
          << " rvm=" << r (0.1f, 0.45f) << " rvs=" << r (0.3f, 0.9f) << " dlm=" << (i (0, 2) == 0 ? r (0.1f, 0.3f) : 0.0f);
        return construeix (c.str());
    }

    std::string varia (const std::string& estat, unsigned llavor, float quant)
    {
        std::mt19937 a (llavor);
        auto sp = std::make_unique<VocalMelody>();
        auto& s = *sp;
        s.posaEstat (estat);
        for (int p = 0; p < numParams; ++p)
        {
            const auto& i = info (p);
            if (i.escala == sinte::Enter || p == Volum) continue;
            const float salt = 0.15f * quant * std::uniform_real_distribution<float> (-1.0f, 1.0f) (a);
            s.posa (p, sinte::deNormal (i, sinte::normal (i, s.valor (p)) + salt));
        }
        return s.estatSo();
    }

    float previsualitza (const std::string& estat, float* sortida, int n, int nota)
    {
        // la forma d'ona d'una «a» llarga (dos períodes), per a la pantalla de la finestra
        auto sp = std::make_unique<VocalMelody>();
        auto& s = *sp;
        s.posaEstat (estat.empty() ? estatInicial() : estat);
        for (int p : { (int) RvMix, (int) DlMix, (int) Vibrato, (int) Humanitza, (int) Variacio, (int) Anticipa, (int) Mode }) s.posa (p, 0.0f);
        s.posa (ModeSil, (float) Fixa);
        s.posa (Silaba, 11.0f);   // Ah
        const double fs = 48000.0;
        s.prepara (fs, 512);
        EventInstrument on { 0, 0x90, (std::uint8_t) nota, 110 };
        std::vector<float> L (256), R (256);
        s.processa (&on, 1, L.data(), R.data(), 256);
        for (int k = 0; k < 40; ++k) s.processa (nullptr, 0, L.data(), R.data(), 256);
        const double hz = 440.0 * std::pow (2.0, (nota - 69) / 12.0);
        const int periode = (int) std::lround (fs / hz);
        std::vector<float> buf;
        for (int k = 0; k < 4 * periode / 256 + 2; ++k) { s.processa (nullptr, 0, L.data(), R.data(), 256); buf.insert (buf.end(), L.begin(), L.end()); }
        int ini = 0;
        for (int i = 1; i < periode && i + 1 < (int) buf.size(); ++i) if (buf[(size_t) i - 1] < 0.0f && buf[(size_t) i] >= 0.0f) { ini = i; break; }
        float pic = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            const double x = ini + (double) i / std::max (1, n - 1) * 2.0 * periode;
            const int a = std::min ((int) x, (int) buf.size() - 2);
            const float k = (float) (x - a);
            sortida[i] = buf[(size_t) a] + (buf[(size_t) a + 1] - buf[(size_t) a]) * k;
            pic = std::max (pic, std::abs (sortida[i]));
        }
        if (pic > 1e-6f) for (int i = 0; i < n; ++i) sortida[i] /= pic;
        return pic;
    }
}
