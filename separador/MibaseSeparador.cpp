// 1.34: MibaseSeparador — separa una cançó en instruments (bateria, baix, veu, guitarra, piano i la resta) amb Demucs v4
// (demucs.cpp, llicència MIT, a extern/demucs). És un programa a part perquè gasta molta memòria i, si falla, Mibase
// continua funcionant: el Lector de cançons el crida, en llegeix el progrés i després n'analitza els fitxers.
//
// Ús: MibaseSeparador <model.bin> <entrada.f32> <carpeta de sortida> <fils>
//   entrada: mostres float32 estèreo intercalades (L R L R...) a 44 100 Hz
//   sortida: <nom>.f32 per a cada instrument, en mono float32 a 22 050 Hz (drums, bass, other, vocals, guitar, piano)
//   escriu «PROGRES 0.42» a la sortida estàndard de tant en tant, i «FET» al final. Torna 0 si ha anat bé.

#include "model.hpp"
#include "tensor.hpp"
#include "threaded_inference.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
 #define NOMINMAX
 #include <windows.h>
 #include <shellapi.h>
#endif

namespace
{
    // La sortida de threaded_inference escriu línies «[THREAD i] ( 42.000%) …»: les recollim i en fem una de sola.
    class Comptador : public std::streambuf
    {
    public:
        Comptador (int fils) : prog ((size_t) fils, 0.0f) {}

    protected:
        int overflow (int c) override
        {
            if (c == '\n') { linia(); actual.clear(); }
            else if (c != EOF) actual += (char) c;
            return c;
        }

    private:
        void linia()
        {
            const auto t = actual.find ("[THREAD ");
            const auto p = actual.find ('(');
            const auto pc = actual.find ('%');
            if (t == std::string::npos || p == std::string::npos || pc == std::string::npos || pc < p) return;
            const int fil = std::atoi (actual.c_str() + t + 8);
            const float v = (float) std::atof (actual.substr (p + 1, pc - p - 1).c_str()) / 100.0f;
            if (fil < 0 || fil >= (int) prog.size()) return;
            prog[(size_t) fil] = std::max (prog[(size_t) fil], std::clamp (v, 0.0f, 1.0f));
            float m = 0.0f;
            for (float x : prog) m += x;
            m /= (float) prog.size();
            if (m - darrer >= 0.01f || m >= 1.0f)
            {
                darrer = m;
                std::fprintf (stdout, "PROGRES %.3f\n", 0.05 + 0.9 * m);
                std::fflush (stdout);
            }
        }

        std::vector<float> prog;
        std::string actual;
        float darrer = 0.0f;
    };

    // De 44 100 a 22 050 Hz: mitja banda simple (filtre de 31 punts) i se'n queda una de cada dues.
    std::vector<float> aMeitat (const std::vector<float>& x)
    {
        constexpr int taps = 31, mig = taps / 2;
        float h[taps];
        double s = 0.0;
        for (int i = 0; i < taps; ++i)
        {
            const double n = i - mig;
            const double sinc = n == 0 ? 0.5 : std::sin (3.14159265358979 * 0.5 * n) / (3.14159265358979 * n);
            const double w = 0.42 - 0.5 * std::cos (2.0 * 3.14159265358979 * i / (taps - 1)) + 0.08 * std::cos (4.0 * 3.14159265358979 * i / (taps - 1));
            h[i] = (float) (sinc * w);
            s += sinc * w;
        }
        for (auto& v : h) v = (float) (v / s);
        std::vector<float> r;
        r.reserve (x.size() / 2 + 1);
        for (size_t i = 0; i < x.size(); i += 2)
        {
            float acc = 0.0f;
            for (int k = 0; k < taps; ++k)
            {
                const long long j = (long long) i + k - mig;
                if (j >= 0 && (size_t) j < x.size()) acc += h[k] * x[(size_t) j];
            }
            r.push_back (acc);
        }
        return r;
    }
}

int main (int argc, const char** argv)
{
    if (argc != 5)
    {
        std::fprintf (stderr, "Us: MibaseSeparador <model.bin> <entrada.f32> <carpeta de sortida> <fils>\n");
        return 2;
    }
#ifdef _WIN32
    // Per sota del normal: Mibase i el motor d'àudio sempre passen davant.
    SetPriorityClass (GetCurrentProcess(), BELOW_NORMAL_PRIORITY_CLASS);
#endif
    // Els camins: a Windows es llegeixen en UTF-16 (amb accents i tot) i es passen a UTF-8.
    std::vector<std::string> args;
#ifdef _WIN32
    {
        int na = 0;
        LPWSTR* w = CommandLineToArgvW (GetCommandLineW(), &na);
        for (int i = 0; i < na; ++i)
        {
            const auto u8 = std::filesystem::path (w[i]).u8string();
            args.emplace_back (u8.begin(), u8.end());
        }
        LocalFree (w);
    }
#else
    for (int i = 0; i < argc; ++i) args.emplace_back (argv[i]);
#endif
    if (args.size() != 5) return 2;
    const std::string fitxerModel = args[1], entrada = args[2];
    const std::filesystem::path sortida = std::filesystem::u8path (args[3]);
    const int fils = std::clamp (std::atoi (args[4].c_str()), 1, 16);

    // L'àudio
    std::ifstream in (std::filesystem::u8path (entrada), std::ios::binary | std::ios::ate);
    if (! in) { std::fprintf (stderr, "No es pot obrir l'entrada\n"); return 3; }
    const auto bytes = (size_t) in.tellg();
    in.seekg (0);
    const size_t n = bytes / (2 * sizeof (float));
    if (n < 44100) { std::fprintf (stderr, "L'entrada és massa curta\n"); return 3; }
    std::vector<float> tot (n * 2);
    in.read ((char*) tot.data(), (std::streamsize) (n * 2 * sizeof (float)));
    Eigen::MatrixXf audio (2, (Eigen::Index) n);
    for (size_t i = 0; i < n; ++i) { audio (0, (Eigen::Index) i) = tot[2 * i]; audio (1, (Eigen::Index) i) = tot[2 * i + 1]; }
    std::vector<float>().swap (tot);

    // El model
    std::fprintf (stdout, "PROGRES 0.010\n");
    std::fflush (stdout);
    demucscpp::demucs_model model {};
    {
        // load_demucs_model escriu informació: la desviem
        std::ostringstream brossa;
        auto* abans = std::cout.rdbuf (brossa.rdbuf());
        const bool ok = demucscpp::load_demucs_model (fitxerModel, &model);
        std::cout.rdbuf (abans);
        if (! ok) { std::fprintf (stderr, "No es pot carregar el model\n"); return 4; }
    }
    std::fprintf (stdout, "PROGRES 0.050\n");
    std::fflush (stdout);

    // La separació, amb el progrés recollit
    Comptador comptador (fils);
    auto* abans = std::cout.rdbuf (&comptador);
    Eigen::Tensor3dXf sortides = demucscppthreaded::threaded_inference (model, audio, fils);
    std::cout.rdbuf (abans);

    const int fonts = model.is_4sources ? 4 : 6;
    const char* noms[6] = { "drums", "bass", "other", "vocals", "guitar", "piano" };
    std::filesystem::create_directories (sortida);
    for (int t = 0; t < fonts; ++t)
    {
        std::vector<float> mono (n);
        for (size_t i = 0; i < n; ++i) mono[i] = 0.5f * (sortides (t, 0, (Eigen::Index) i) + sortides (t, 1, (Eigen::Index) i));
        const auto petit = aMeitat (mono);
        std::ofstream out (sortida / (std::string (noms[t]) + ".f32"), std::ios::binary);
        out.write ((const char*) petit.data(), (std::streamsize) (petit.size() * sizeof (float)));
        if (! out) { std::fprintf (stderr, "No es pot escriure la sortida\n"); return 5; }
    }
    std::fprintf (stdout, "PROGRES 1.000\nFET\n");
    std::fflush (stdout);
    return 0;
}
