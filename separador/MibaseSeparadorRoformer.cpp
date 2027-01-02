// 1.147: MibaseSeparadorRoformer — separa una cançó en 6 instruments amb BS-RoFormer SW i la targeta gràfica (Vulkan).
// La xarxa la fa BSRoformer.cpp (llicència MIT, a extern/bsroformer) amb ggml. És un programa a part: si falla (o si no hi ha
// targeta), Mibase ho torna a provar amb Demucs, que no s'ha tocat.
//
// Ús i sortida: com MibaseSeparador (vegeu MibaseSeparador.cpp), amb un model .gguf:
//   MibaseSeparadorRoformer <model.gguf> <entrada.f32> <carpeta de sortida> <fils> [estereo|bateria44]
// Codis: 2 arguments · 3 entrada · 4 model · 5 sortida · 6 ha fallat separant · 8 no hi ha targeta · 9 la targeta dona un resultat dolent
// Per a les proves: MIBASE_CPU=1 (sense targeta) i MIBASE_TROS=<mostres> (la mida del tros).

#include "bs_roformer/inference.h"

#include <ggml-backend.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

#ifdef _WIN32
 #define NOMINMAX
 #include <windows.h>
 #include <shellapi.h>
#endif

namespace
{
    using So = std::vector<float>;   // estèreo intercalat
    using Pistes = std::vector<So>;

    void diu (const std::string& t) { std::fprintf (stdout, "%s\n", t.c_str()); std::fflush (stdout); }

    void posaEntorn (const char* nom, const char* valor)
    {
       #ifdef _WIN32
        _putenv_s (nom, valor);
       #else
        if (*valor != 0) setenv (nom, valor, 1); else unsetenv (nom);
       #endif
    }

    // De 44 100 a 22 050 Hz (el mateix filtre que MibaseSeparador)
    So aMeitat (const So& x)
    {
        constexpr int taps = 31, mig = taps / 2;
        constexpr double pi = 3.14159265358979;
        float h[taps];
        double s = 0.0;
        for (int i = 0; i < taps; ++i)
        {
            const double n = i - mig;
            const double sinc = n == 0 ? 0.5 : std::sin (pi * 0.5 * n) / (pi * n);
            const double w = 0.42 - 0.5 * std::cos (2.0 * pi * i / (taps - 1)) + 0.08 * std::cos (4.0 * pi * i / (taps - 1));
            h[i] = (float) (sinc * w);
            s += sinc * w;
        }
        for (auto& v : h) v = (float) (v / s);
        So r;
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

    struct Targeta { bool n_hi_ha = false; std::string nom; size_t lliure = 0, total = 0; };
    Targeta busca()
    {
        // la mateixa que agafa ggml_backend_init_best: la primera amb memòria pròpia
        Targeta t;
        for (size_t i = 0; i < ggml_backend_dev_count(); ++i)
        {
            auto* d = ggml_backend_dev_get (i);
            if (ggml_backend_dev_type (d) != GGML_BACKEND_DEVICE_TYPE_GPU) continue;
            t.n_hi_ha = true;
            t.nom = ggml_backend_dev_description (d);
            ggml_backend_dev_memory (d, &t.lliure, &t.total);
            break;
        }
        return t;
    }

    /** El tros més fort de «segons» segons (per comprovar la targeta amb música, no amb silenci). */
    So trosFort (const So& x, size_t mostres)
    {
        const size_t n = x.size() / 2, pas = 22050;
        size_t millor = 0;
        double mx = -1.0;
        for (size_t i = 0; i + mostres <= n; i += pas)
        {
            double e = 0.0;
            for (size_t k = 0; k < mostres; k += 16) { const double v = x[2 * (i + k)]; e += v * v; }
            if (e > mx) { mx = e; millor = i; }
        }
        So r (mostres * 2, 0.0f);
        for (size_t k = 0; k < mostres * 2 && 2 * millor + k < x.size(); ++k) r[k] = x[2 * millor + k];
        return r;
    }

    /** La semblança (correlació) més baixa entre les pistes; les gairebé mudes no compten. */
    double semblanca (const Pistes& a, const Pistes& b)
    {
        if (a.size() != b.size() || a.empty()) return -1.0;
        double pitjor = 1.0;
        for (size_t s = 0; s < a.size(); ++s)
        {
            double xy = 0, xx = 0, yy = 0;
            const size_t n = std::min (a[s].size(), b[s].size());
            for (size_t i = 0; i < n; ++i) { const double p = a[s][i], q = b[s][i]; xy += p * q; xx += p * p; yy += q * q; }
            if (! std::isfinite (xx)) return -1.0;
            if (yy / (double) std::max<size_t> (1, n) < 1e-7 && xx / (double) std::max<size_t> (1, n) < 1e-7) continue;
            pitjor = std::min (pitjor, xy / std::sqrt (xx * yy + 1e-20));
        }
        return pitjor;
    }

    std::vector<std::string> arguments (int argc, const char** argv)
    {
        std::vector<std::string> args;
       #ifdef _WIN32
        (void) argc; (void) argv;
        int na = 0;
        LPWSTR* w = CommandLineToArgvW (GetCommandLineW(), &na);
        for (int i = 0; i < na; ++i)
        {
            const auto u8 = std::filesystem::path (w[i]).u8string();
            args.emplace_back (u8.begin(), u8.end());
        }
        LocalFree (w);
       #else
        for (int i = 0; i < argc; ++i) args.emplace_back (argv[i]);
       #endif
        return args;
    }

    int fes (const std::vector<std::string>& args)
    {
        const bool estereo = args.size() == 6 && args[5] == "estereo";
        const bool bateria44 = args.size() == 6 && args[5] == "bateria44";
        const std::string& model = args[1];
        const auto sortida = std::filesystem::u8path (args[3]);
        const bool senseTargeta = std::getenv ("MIBASE_CPU") != nullptr;

        So audio;
        {
            std::ifstream in (std::filesystem::u8path (args[2]), std::ios::binary | std::ios::ate);
            if (! in) { std::fprintf (stderr, "No es pot obrir l'entrada\n"); return 3; }
            const size_t n = (size_t) in.tellg() / (2 * sizeof (float));
            if (n < 44100) { std::fprintf (stderr, "L'entrada es massa curta\n"); return 3; }
            audio.resize (n * 2);
            in.seekg (0);
            in.read ((char*) audio.data(), (std::streamsize) (audio.size() * sizeof (float)));
        }
        const size_t n = audio.size() / 2;
        diu ("PROGRES 0.010");

        const auto targeta = senseTargeta ? Targeta {} : busca();
        if (! senseTargeta && ! targeta.n_hi_ha) { std::fprintf (stderr, "No hi ha cap targeta amb Vulkan\n"); return 8; }
        if (senseTargeta) posaEntorn ("BSR_FORCE_CPU", "1");

        const auto t0 = std::chrono::steady_clock::now();
        std::unique_ptr<Inference> xarxa;
        try { xarxa = std::make_unique<Inference> (model); }
        catch (const std::exception& e) { std::fprintf (stderr, "No es pot obrir el model: %s\n", e.what()); return 4; }
        if (xarxa->GetNumStems() != 6) { std::fprintf (stderr, "El model te %d pistes i n'hi ha d'haver 6\n", xarxa->GetNumStems()); return 4; }
        diu ("DISPOSITIU " + (senseTargeta ? std::string ("Processador (BS-RoFormer)")
                                           : "Targeta grafica (BS-RoFormer): " + targeta.nom + " (" + std::to_string (targeta.total >> 20) + " MB)"));
        diu ("PROGRES 0.030");

        // La mida del tros: la del model si hi cap; si no, més curta (menys memòria, una mica menys de qualitat).
        // S'ha de deixar lloc per a la pantalla: si la targeta s'omple, Windows fa servir la memòria de l'ordinador i va molt lent.
        std::vector<int> mides;
        const int normal = xarxa->GetDefaultChunkSize();
        if (const char* m = std::getenv ("MIBASE_TROS")) mides = { std::max (44100, std::atoi (m)) };
        else
            for (const double fr : { 1.0, 0.6, 0.4, 0.25 })
            {
                const int mida = (int) ((double) normal * fr) / 4410 * 4410;
                const double segons = mida / 44100.0;
                const double cal = (MB_FIXOS + MB_PER_SEGON * segons) * 1048576.0;
                if (senseTargeta || targeta.total == 0 || cal < 0.85 * (double) targeta.total || fr == 0.25) mides.push_back (mida);
            }

        // La primera vegada amb aquesta targeta, un tros curt es compara amb el processador (amb DirectML hi va haver resultats dolents)
        if (! senseTargeta)
        {
            const auto marca = std::filesystem::u8path (model + ".comprovada");
            std::error_code ec;
            const std::string clau = targeta.nom + " " + std::to_string (targeta.total >> 20) + " " + std::to_string ((unsigned long long) std::filesystem::file_size (std::filesystem::u8path (model), ec));
            std::string feta;
            { std::ifstream f (marca); std::getline (f, feta); }
            if (feta == clau) diu ("VERIFICACIO ja feta");
            else
            {
                const auto mostra = trosFort (audio, 3 * 44100);
                const auto amb = xarxa->ProcessChunk (mostra);
                posaEntorn ("BSR_FORCE_CPU", "1");
                const auto sense = Inference (model).ProcessChunk (mostra);
                posaEntorn ("BSR_FORCE_CPU", "");
                const double v = semblanca (amb, sense);
                char t[64];
                std::snprintf (t, sizeof (t), "VERIFICACIO %.4f", v);
                diu (t);
                if (! (v >= 0.95)) { std::fprintf (stderr, "La targeta dona un resultat diferent (%.3f)\n", v); return 9; }
                std::ofstream (marca, std::ios::trunc) << clau << "\n";
            }
        }
        diu ("PROGRES 0.050");

        Pistes pistes;
        for (size_t k = 0; k < mides.size() && pistes.empty(); ++k)
        {
            try
            {
                float darrer = 0.0f;
                diu ("TROS " + std::to_string (mides[k]));
                pistes = xarxa->Process (audio, mides[k], 2, [&darrer] (float p)
                {
                    if (p - darrer < 0.01f) return;
                    darrer = p;
                    std::fprintf (stdout, "PROGRES %.3f\n", 0.05 + 0.9 * std::min (1.0f, p));
                    std::fflush (stdout);
                });
            }
            catch (const std::exception& e)
            {
                std::fprintf (stderr, "Tros de %d: %s\n", mides[k], e.what());
                pistes.clear();
            }
        }
        if (pistes.size() != 6) return 6;
        // un resultat buit o amb nombres dolents no s'ha de fer passar per bo
        double energia = 0.0;
        for (auto& p : pistes) for (size_t i = 0; i < p.size(); i += 7) energia += (double) p[i] * p[i];
        if (! std::isfinite (energia)) { std::fprintf (stderr, "Resultat amb nombres dolents\n"); return 9; }
        xarxa.reset();

        char t[64];
        std::snprintf (t, sizeof (t), "SEGONS %.1f", std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count());
        diu (t);

        const char* noms[6] = { "bass", "drums", "other", "vocals", "guitar", "piano" };   // l'ordre del model
        std::filesystem::create_directories (sortida);
        auto escriu = [&] (const std::string& nom, const So& x)
        {
            std::ofstream out (sortida / nom, std::ios::binary);
            out.write ((const char*) x.data(), (std::streamsize) (x.size() * sizeof (float)));
            return (bool) out;
        };
        for (size_t s = 0; s < 6; ++s)
        {
            auto& p = pistes[s];
            p.resize (n * 2, 0.0f);
            bool be = true;
            if (estereo) be = escriu (std::string (noms[s]) + ".f32", p);
            else
            {
                So mono (n);
                for (size_t i = 0; i < n; ++i) mono[i] = 0.5f * (p[2 * i] + p[2 * i + 1]);
                be = escriu (std::string (noms[s]) + ".f32", aMeitat (mono));
                if (bateria44 && s == 1) be = escriu ("drums44.f32", mono) && be;
            }
            So().swap (p);
            if (! be) { std::fprintf (stderr, "No es pot escriure la sortida\n"); return 5; }
        }
        diu ("PROGRES 1.000\nFET");
        return 0;
    }
}

int main (int argc, const char** argv)
{
    const auto args = arguments (argc, argv);
    if (args.size() != 5 && args.size() != 6)
    {
        std::fprintf (stderr, "Us: MibaseSeparadorRoformer <model.gguf> <entrada.f32> <carpeta de sortida> <fils> [estereo|bateria44]\n");
        return 2;
    }
   #ifdef _WIN32
    SetPriorityClass (GetCurrentProcess(), BELOW_NORMAL_PRIORITY_CLASS);   // Mibase i el motor d'àudio passen davant
   #endif
    std::cout.rdbuf (std::cerr.rdbuf());   // el motor escriu informació a cout: a la sortida només hi van les nostres línies
    try { return fes (args); }
    catch (const std::exception& e) { std::fprintf (stderr, "La separacio ha fallat: %s\n", e.what()); return 6; }
}
