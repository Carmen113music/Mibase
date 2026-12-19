// 1.34: MibaseSeparador — separa una cançó en instruments (bateria, baix, veu, guitarra, piano i la resta) amb Demucs v4
// (demucs.cpp, llicència MIT, a extern/demucs). És un programa a part perquè gasta molta memòria i, si falla, Mibase
// continua funcionant: el Lector de cançons el crida, en llegeix el progrés i després n'analitza els fitxers.
//
// 1.37: si el model és un .onnx (HTDemucs de 4 fonts exportat sense l'STFT), la xarxa la fa ONNX Runtime: amb la
// targeta gràfica (DirectML) si n'hi ha una amb memòria pròpia, i si no amb el processador. L'STFT, la màscara, la
// iSTFT i els trossos els continua fent demucs.cpp (el mateix codi de sempre). Escriu «DISPOSITIU …» al principi.
//
// Ús: MibaseSeparador <model.bin|model.onnx> <entrada.f32> <carpeta de sortida> <fils>
//   entrada: mostres float32 estèreo intercalades (L R L R...) a 44 100 Hz
//   sortida: <nom>.f32 per a cada instrument, en mono float32 a 22 050 Hz (drums, bass, other, vocals, guitar, piano)
//   escriu «PROGRES 0.42» a la sortida estàndard de tant en tant, i «FET» al final. Torna 0 si ha anat bé.

#include "model.hpp"
#include "tensor.hpp"
#include "threaded_inference.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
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

#ifdef MIBASE_ORT
 #include <onnxruntime_cxx_api.h>
 #include "ArreglaOnnx.h"
 #include <dml_provider_factory.h>
 #include <dxgi1_4.h>
 #include <chrono>
 #include <memory>
#endif

namespace
{
    // La sortida de threaded_inference escriu línies «[THREAD i] ( 42.000%) …»: les recollim i en fem una de sola.
    class Comptador : public std::streambuf
    {
    public:
        Comptador (int fils) : prog ((size_t) fils, 0.0f) {}

    protected:
        // Els fils de demucs.cpp hi escriuen alhora: cada fil fa la seva línia
        // i el càlcul del progrés va amb un forrellat (abans, el text compartit
        // es corrompia i el programa petava de tant en tant).
        int overflow (int c) override
        {
            thread_local std::string actual;
            if (c == '\n') { std::lock_guard<std::mutex> l (forrellat); linia (actual); actual.clear(); }
            else if (c != EOF) actual += (char) c;
            return c;
        }

    private:
        void linia (const std::string& actual)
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
        std::mutex forrellat;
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

#ifdef MIBASE_ORT
namespace
{
    // La targeta amb més memòria pròpia (a un portàtil, la NVIDIA i no la Intel). -1 si no n'hi ha cap (només WARP).
    int triaTargeta (std::string& nom, std::string& clau)
    {
        IDXGIFactory1* f = nullptr;
        if (FAILED (CreateDXGIFactory1 (__uuidof (IDXGIFactory1), (void**) &f)) || f == nullptr) return -1;
        int millor = -1;
        SIZE_T mem = 0;
        IDXGIAdapter1* a = nullptr;
        for (UINT i = 0; f->EnumAdapters1 (i, &a) != DXGI_ERROR_NOT_FOUND; ++i)
        {
            DXGI_ADAPTER_DESC1 d {};
            a->GetDesc1 (&d);
            const bool programari = (d.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) != 0;
            if (! programari && d.DedicatedVideoMemory > mem)
            {
                mem = d.DedicatedVideoMemory;
                millor = (int) i;
                const auto u8 = std::filesystem::path (std::wstring (d.Description)).u8string();
                nom.assign (u8.begin(), u8.end());
                nom += " (" + std::to_string ((unsigned long long) (d.DedicatedVideoMemory >> 20)) + " MB)";
                // la targeta i la versió del controlador: si canvien, es torna a comprovar
                LARGE_INTEGER umd {};
                a->CheckInterfaceSupport (__uuidof (IDXGIDevice), &umd);
                clau = std::to_string (d.VendorId) + "-" + std::to_string (d.DeviceId) + "-" + std::to_string (d.SubSysId) + "-"
                     + std::to_string (d.Revision) + "-" + std::to_string ((long long) umd.QuadPart);
            }
            a->Release();
        }
        f->Release();
        return millor;
    }

    struct XarxaOnnx
    {
        Ort::Env env { ORT_LOGGING_LEVEL_ERROR, "mibase" };
        std::unique_ptr<Ort::Session> sessio;
        std::string dispositiu;
        std::vector<float> mix, mag;

        bool obre (const std::string& model)
        {
            const auto w = std::filesystem::u8path (model).wstring();
            // 1.40: els Split del model, canviats per Slice (DirectML s'equivoca amb els Split d'aquest model)
            {
                std::ifstream f (std::filesystem::u8path (model), std::ios::binary);
                std::ostringstream ss;
                ss << f.rdbuf();
                int canviats = 0;
                arreglat = mibase::onnx::arreglaSplit (ss.str(), canviats);
                std::fprintf (stdout, "ARRANJAMENT %d\n", canviats);
                std::fflush (stdout);
            }
            std::string nomTargeta, clau;
            const int t = triaTargeta (nomTargeta, clau);
            if (t >= 0)
            {
                try
                {
                    targeta = t;
                    nomDeLaTargeta = nomTargeta;
                    fitxer = model;
                    ambTargeta = true;
                    clauTargeta = clau + "-ort" + OrtGetApiBase()->GetVersionString() + "-model" + std::to_string (arreglat.size());
                    // 1.42: si aquesta targeta ja va passar la comprovació, no es torna a fer (es guanya el tros fet amb el processador)
                    const int desat = nivellComprovat();
                    if (desat >= 0)
                    {
                        sessio = obreDml (model, nivells[desat].first);
                        verificat = true;
                        nivellUsat = desat;
                        dispositiu = "Targeta grafica (DirectML" + std::string (desat > 0 ? std::string (", optimitzacio ") + nivells[desat].second : "")
                                   + "): " + nomTargeta;
                        std::fprintf (stdout, "VERIFICACIO ja feta (optimitzacio %s)\n", nivells[desat].second);
                        std::fflush (stdout);
                        return true;
                    }
                    sessio = obreDml (model, GraphOptimizationLevel::ORT_ENABLE_ALL);
                    dispositiu = "Targeta grafica (DirectML): " + nomTargeta;
                    return true;
                }
                catch (const std::exception& e)
                {
                    std::fprintf (stderr, "DirectML no va: %s\n", e.what());
                }
            }
            try
            {
                Ort::SessionOptions so;
                so.SetGraphOptimizationLevel (GraphOptimizationLevel::ORT_ENABLE_ALL);
                so.SetIntraOpNumThreads (std::max (1, (int) std::thread::hardware_concurrency() - 2));
                dispositiu = "Processador (ONNX Runtime)";
                // Per a la prova de la CI (sense targeta): el model arreglat amb el processador, comprovat amb l'original
                if (std::getenv ("MIBASE_VERIFICA") != nullptr)
                {
                    sessio = std::make_unique<Ort::Session> (env, arreglat.data(), arreglat.size(), so);
                    fitxer = model;
                    ambTargeta = true;
                }
                else
                    sessio = std::make_unique<Ort::Session> (env, w.c_str(), so);
                return true;
            }
            catch (const std::exception& e)
            {
                std::fprintf (stderr, "No es pot obrir el model ONNX: %s\n", e.what());
                return false;
            }
        }

        std::unique_ptr<Ort::Session> obreCpu (const std::string& model)
        {
            Ort::SessionOptions so;
            so.SetGraphOptimizationLevel (GraphOptimizationLevel::ORT_ENABLE_ALL);
            so.SetIntraOpNumThreads (std::max (1, (int) std::thread::hardware_concurrency() - 2));
            return std::make_unique<Ort::Session> (env, std::filesystem::u8path (model).wstring().c_str(), so);
        }

        std::string fitxer, nomDeLaTargeta, arreglat, clauTargeta;
        int nivellUsat = 0;
        static constexpr std::pair<GraphOptimizationLevel, const char*> nivells[3] = {
            { GraphOptimizationLevel::ORT_ENABLE_ALL, "completa" },
            { GraphOptimizationLevel::ORT_ENABLE_BASIC, "basica" },
            { GraphOptimizationLevel::ORT_DISABLE_ALL, "cap" } };

        // On es recorda que la targeta ha passat la comprovació: «<model>.comprovada», una línia «clau nivell».
        std::filesystem::path fitxerComprovada() const { return std::filesystem::u8path (fitxer + ".comprovada"); }
        int nivellComprovat() const
        {
            std::ifstream f (fitxerComprovada());
            std::string c;
            int n = -1;
            if (f >> c >> n && c == clauTargeta && n >= 0 && n < 3) return n;
            return -1;
        }
        void desaComprovada (int n) const
        {
            if (clauTargeta.empty()) return;
            std::ofstream f (fitxerComprovada(), std::ios::trunc);
            if (n >= 0) f << clauTargeta << " " << n << "\n";
        }
        int targeta = -1;
        bool ambTargeta = false, verificat = false;

        std::unique_ptr<Ort::Session> obreDml (const std::string& model, GraphOptimizationLevel nivell)
        {
            Ort::SessionOptions so;
            so.DisableMemPattern();
            so.SetExecutionMode (ExecutionMode::ORT_SEQUENTIAL);
            so.SetGraphOptimizationLevel (nivell);
            Ort::ThrowOnError (OrtSessionOptionsAppendExecutionProvider_DML (so, targeta));
            (void) model;
            return std::make_unique<Ort::Session> (env, arreglat.data(), arreglat.size(), so);
        }

        std::vector<Ort::Value> corre (Ort::Session& se, int64_t N, int64_t F, int64_t T)
        {
            auto mem = Ort::MemoryInfo::CreateCpu (OrtArenaAllocator, OrtMemTypeDefault);
            const int64_t fm[3] = { 1, 2, N }, fg[4] = { 1, 4, F, T };
            Ort::Value entrades[2] = { Ort::Value::CreateTensor<float> (mem, mix.data(), mix.size(), fm, 3),
                                       Ort::Value::CreateTensor<float> (mem, mag.data(), mag.size(), fg, 4) };
            const char* noms[2] = { "mix", "mag" };
            const char* sortides[2] = { "freq", "time" };
            return se.Run (Ort::RunOptions { nullptr }, noms, entrades, 2, sortides, 2);
        }

        // Semblança (correlació) més baixa entre dues sortides «time», font per font (les fonts gairebé mudes no compten)
        static double semblanca (const Ort::Value& a, const Ort::Value& b)
        {
            const auto sh = a.GetTensorTypeAndShapeInfo().GetShape();
            const size_t S = (size_t) sh[1], L = (size_t) (sh[2] * sh[3]);
            const float* x = a.GetTensorData<float>();
            const float* y = b.GetTensorData<float>();
            double pitjor = 1.0;
            for (size_t s = 0; s < S; ++s)
            {
                double xy = 0, xx = 0, yy = 0;
                for (size_t i = 0; i < L; ++i) { const double p = x[s * L + i], q = y[s * L + i]; xy += p * q; xx += p * p; yy += q * q; }
                if (yy / (double) L < 1e-7) continue;
                pitjor = std::min (pitjor, xy / std::sqrt (xx * yy + 1e-20));
            }
            return pitjor;
        }

        // mix: 2 × N; x: 4 × F × T (sense normalitzar). Omple x_4d (fonts × 4 × F × T) i xt_3d (fonts × 2 × N).
        bool executa (const Eigen::MatrixXf& m, const Eigen::Tensor3dXf& x, Eigen::Tensor4dXf& x4, std::vector<Eigen::MatrixXf>& xt)
        {
            try
            {
                const int64_t N = m.cols(), F = x.dimension (1), T = x.dimension (2);
                mix.resize ((size_t) (2 * N));
                for (int c = 0; c < 2; ++c) for (int64_t i = 0; i < N; ++i) mix[(size_t) (c * N + i)] = m (c, i);
                mag.resize ((size_t) (4 * F * T));
                for (int c = 0; c < 4; ++c)
                    for (int64_t f = 0; f < F; ++f)
                        for (int64_t t = 0; t < T; ++t) mag[(size_t) ((c * F + f) * T + t)] = x (c, (int) f, (int) t);
                auto r = corre (*sessio, N, F, T);
                // El primer tros amb la targeta es comprova amb el processador: si no coincideix, es continua amb el processador.
                if (ambTargeta && ! verificat)
                {
                    verificat = true;
                    try
                    {
                        auto cpu = obreCpu (fitxer);
                        auto rc = corre (*cpu, N, F, T);
                        double v = semblanca (r[1], rc[1]);
                        std::fprintf (stdout, "VERIFICACIO %.3f (optimitzacio completa)\n", v);
                        std::fflush (stdout);
                        // Si la targeta no coincideix, es torna a provar amb menys optimitzacions del graf
                        // (algunes fusions de DirectML donen resultats dolents en targetes o controladors concrets).
                        if (! (v >= 0.95) && targeta >= 0)
                        {
                            for (int ni = 1; ni < 3; ++ni)
                            {
                                const auto nivell = nivells[ni].first;
                                const char* nom = nivells[ni].second;
                                try
                                {
                                    auto se = obreDml (fitxer, nivell);
                                    auto rs = corre (*se, N, F, T);
                                    const double vs = semblanca (rs[1], rc[1]);
                                    std::fprintf (stdout, "VERIFICACIO %.3f (optimitzacio %s)\n", vs, nom);
                                    std::fflush (stdout);
                                    if (vs >= 0.95)
                                    {
                                        v = vs;
                                        nivellUsat = ni;
                                        sessio = std::move (se);
                                        r = std::move (rs);
                                        dispositiu = "Targeta grafica (DirectML, optimitzacio " + std::string (nom) + "): " + nomDeLaTargeta;
                                        std::fprintf (stdout, "DISPOSITIU %s\n", dispositiu.c_str());
                                        break;
                                    }
                                }
                                catch (const std::exception& e)
                                {
                                    std::fprintf (stderr, "DirectML (%s): %s\n", nom, e.what());
                                }
                            }
                        }
                        if (targeta >= 0) desaComprovada (v >= 0.95 ? nivellUsat : -1);
                        if (! (v >= 0.95))
                        {
                            char t[200];
                            std::snprintf (t, sizeof (t), "Processador (ONNX Runtime); la targeta donava un resultat diferent (%.2f)", v);
                            dispositiu = t;
                            std::fprintf (stdout, "DISPOSITIU %s\n", t);
                            sessio = std::move (cpu);
                            r = std::move (rc);
                        }
                        std::fflush (stdout);
                    }
                    catch (const std::exception& e)
                    {
                        std::fprintf (stderr, "No s'ha pogut comprovar la targeta: %s\n", e.what());
                    }
                }
                const float* fq = r[0].GetTensorData<float>();
                const float* tm = r[1].GetTensorData<float>();
                const auto fs = r[0].GetTensorTypeAndShapeInfo().GetShape();   // 1 × S × 4 × F × T
                const auto ts = r[1].GetTensorTypeAndShapeInfo().GetShape();   // 1 × S × 2 × N
                const int S = (int) std::min<int64_t> (fs[1], x4.dimension (0));
                if (fs.size() != 5 || fs[2] != 4 || fs[3] != F || fs[4] != T || ts.size() != 4 || ts[3] != N) return false;
                for (int s = 0; s < S; ++s)
                    for (int c = 0; c < 4; ++c)
                        for (int64_t f = 0; f < F; ++f)
                            for (int64_t t = 0; t < T; ++t)
                                x4 (s, c, (int) f, (int) t) = fq[(((size_t) s * 4 + (size_t) c) * (size_t) F + (size_t) f) * (size_t) T + (size_t) t];
                for (int s = 0; s < S; ++s)
                    for (int c = 0; c < 2; ++c)
                        for (int64_t i = 0; i < N; ++i) xt[(size_t) s] (c, i) = tm[((size_t) s * 2 + (size_t) c) * (size_t) N + (size_t) i];
                return true;
            }
            catch (const std::exception& e)
            {
                std::fprintf (stderr, "ONNX Runtime: %s\n", e.what());
                return false;
            }
        }
    };
}
#endif

int main (int argc, const char** argv)
{
    if (argc != 5 && argc != 6)
    {
        std::fprintf (stderr, "Us: MibaseSeparador <model.bin> <entrada.f32> <carpeta de sortida> <fils> [estereo|bateria44]\n");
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
    if (args.size() != 5 && args.size() != 6) return 2;
    // 1.113: «estereo» (Mode assaig): la sortida en estèreo intercalat i a 44 100 Hz (per escoltar-la), no en mono a 22 050 Hz
    const bool estereo = args.size() == 6 && args[5] == "estereo";
    // 1.114: «bateria44» (Lector amb la bateria separada): com sempre, i a més «drums44.f32», la bateria en mono a 44 100 Hz
    // (sense perdre el que sona per sobre d'11 kHz: charles, ride i plats)
    const bool bateria44 = args.size() == 6 && args[5] == "bateria44";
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
    const bool esOnnx = fitxerModel.size() > 5 && fitxerModel.substr (fitxerModel.size() - 5) == ".onnx";
    Eigen::Tensor3dXf sortides;
    int fonts = 6;
    const auto t0 = std::chrono::steady_clock::now();
    if (esOnnx)
    {
#ifdef MIBASE_ORT
        auto xarxa = std::make_unique<XarxaOnnx>();
        if (! xarxa->obre (fitxerModel)) return 4;
        std::fprintf (stdout, "DISPOSITIU %s\n", xarxa->dispositiu.c_str());
        std::fflush (stdout);
        demucscpp::xarxa_externa = [&xarxa] (const Eigen::MatrixXf& m, const Eigen::Tensor3dXf& x, Eigen::Tensor4dXf& x4, std::vector<Eigen::MatrixXf>& xt)
        {
            return xarxa->executa (m, x, x4, xt);
        };
        auto model = std::make_unique<demucscpp::demucs_model>();
        model->is_4sources = true;
        fonts = 4;
        float darrer = 0.0f;
        try
        {
            sortides = demucscpp::demucs_inference (*model, audio, [&darrer] (float p, const std::string&)
            {
                if (p - darrer >= 0.01f) { darrer = p; std::fprintf (stdout, "PROGRES %.3f\n", 0.05 + 0.9 * p); std::fflush (stdout); }
            });
        }
        catch (const std::exception& e)
        {
            std::fprintf (stderr, "La separacio ha fallat: %s\n", e.what());
            return 6;
        }
#else
        std::fprintf (stderr, "Aquest MibaseSeparador no te ONNX Runtime\n");
        return 7;
#endif
    }
    else
    {
    std::fprintf (stdout, "DISPOSITIU Processador (demucs.cpp, %d fils)\n", fils);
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
    sortides = demucscppthreaded::threaded_inference (model, audio, fils);
    std::cout.rdbuf (abans);
    fonts = model.is_4sources ? 4 : 6;
    }
    std::fprintf (stdout, "SEGONS %.1f\n", std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count());
    std::fflush (stdout);
    const char* noms[6] = { "drums", "bass", "other", "vocals", "guitar", "piano" };
    std::filesystem::create_directories (sortida);
    for (int t = 0; t < fonts; ++t)
    {
        std::vector<float> dades;
        if (estereo)
        {
            dades.resize (n * 2);
            for (size_t i = 0; i < n; ++i) { dades[2 * i] = sortides (t, 0, (Eigen::Index) i); dades[2 * i + 1] = sortides (t, 1, (Eigen::Index) i); }
        }
        else
        {
            std::vector<float> mono (n);
            for (size_t i = 0; i < n; ++i) mono[i] = 0.5f * (sortides (t, 0, (Eigen::Index) i) + sortides (t, 1, (Eigen::Index) i));
            dades = aMeitat (mono);
        }
        std::ofstream out (sortida / (std::string (noms[t]) + ".f32"), std::ios::binary);
        out.write ((const char*) dades.data(), (std::streamsize) (dades.size() * sizeof (float)));
        if (bateria44 && t == 0)
        {
            std::vector<float> mono (n);
            for (size_t i = 0; i < n; ++i) mono[i] = 0.5f * (sortides (t, 0, (Eigen::Index) i) + sortides (t, 1, (Eigen::Index) i));
            std::ofstream o44 (sortida / "drums44.f32", std::ios::binary);
            o44.write ((const char*) mono.data(), (std::streamsize) (mono.size() * sizeof (float)));
            if (! o44) { std::fprintf (stderr, "No es pot escriure la sortida\n"); return 5; }
        }
        if (! out) { std::fprintf (stderr, "No es pot escriure la sortida\n"); return 5; }
    }
    std::fprintf (stdout, "PROGRES 1.000\nFET\n");
    std::fflush (stdout);
    return 0;
}
