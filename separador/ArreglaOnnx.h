// Mibase: arregla htdemucs.onnx per a DirectML, directament sobre els bytes del fitxer (format protobuf).
//
// DirectML (ONNX Runtime 1.20) dona un resultat equivocat amb els nodes Split d'aquest model (onnxruntime #21007;
// a Mibase ho vam veure a la GTX 1050 i a la RTX 3060). Són 48 Split, tots de les GLU de HTDemucs: eix 1 en dues
// meitats iguals. Cada Split es canvia per dos Slice amb els límits constants, que fan exactament el mateix.
// El nombre de canals surt del nom del node: «/encoder.K/…» i «/tencoder.K/…» tenen 96·2^K canals (abans de la GLU,
// el doble de la meitat que en surt), i «/decoder.K/…» i «/tdecoder.K/…» 768/2^K. Si un Split no és d'aquests,
// es deixa com està. Tot el que no és un Split es copia byte a byte.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace mibase::onnx
{
    namespace detall
    {
        inline bool llegeixVarint (std::string_view s, size_t& p, uint64_t& v)
        {
            v = 0;
            for (int sh = 0; sh < 64 && p < s.size(); sh += 7)
            {
                const auto b = (uint8_t) s[p++];
                v |= (uint64_t) (b & 0x7f) << sh;
                if ((b & 0x80) == 0) return true;
            }
            return false;
        }

        inline void escriuVarint (std::string& o, uint64_t v)
        {
            while (v >= 0x80) { o.push_back ((char) (uint8_t) (v | 0x80)); v >>= 7; }
            o.push_back ((char) (uint8_t) v);
        }

        struct Camp
        {
            uint32_t num = 0, tipus = 0;
            std::string_view dades;   // per als LEN: el contingut
            std::string_view cru;     // el camp sencer (clau inclosa), per copiar-lo tal qual
        };

        // Llegeix el camp següent; false si s'acaba o està mal format.
        inline bool camp (std::string_view s, size_t& p, Camp& c)
        {
            const size_t ini = p;
            uint64_t clau = 0;
            if (! llegeixVarint (s, p, clau)) return false;
            c.num = (uint32_t) (clau >> 3);
            c.tipus = (uint32_t) (clau & 7);
            uint64_t v = 0;
            switch (c.tipus)
            {
                case 0: if (! llegeixVarint (s, p, v)) return false; break;
                case 1: if (p + 8 > s.size()) return false; p += 8; break;
                case 5: if (p + 4 > s.size()) return false; p += 4; break;
                case 2:
                    if (! llegeixVarint (s, p, v) || v > s.size() - p) return false;
                    c.dades = s.substr (p, (size_t) v);
                    p += (size_t) v;
                    break;
                default: return false;
            }
            c.cru = s.substr (ini, p - ini);
            return true;
        }

        inline void escriuLen (std::string& o, uint32_t num, std::string_view dades)
        {
            escriuVarint (o, ((uint64_t) num << 3) | 2);
            escriuVarint (o, dades.size());
            o.append (dades.data(), dades.size());
        }

        // Canals de l'entrada del Split, pel nom del node (0 si no és cap dels de HTDemucs)
        inline int64_t canalsPelNom (std::string_view nom)
        {
            struct Prefix { std::string_view p; bool decoder; };
            const Prefix prefixos[4] = { { "/encoder.", false }, { "/tencoder.", false }, { "/decoder.", true }, { "/tdecoder.", true } };
            for (auto& pr : prefixos)
            {
                if (nom.substr (0, pr.p.size()) != pr.p || nom.size() < pr.p.size() + 2) continue;
                const char k = nom[pr.p.size()];
                if (k < '0' || k > '3' || nom[pr.p.size() + 1] != '/') continue;
                const int K = k - '0';
                return pr.decoder ? (int64_t) (768 >> K) : (int64_t) (96 << K);
            }
            return 0;
        }

        // Un TensorProto INT64 d'una dimensió amb un sol valor
        inline std::string tensorInt64 (const std::string& nom, int64_t valor)
        {
            std::string t;
            escriuVarint (t, (1u << 3) | 0); escriuVarint (t, 1);        // dims = [1]
            escriuVarint (t, (2u << 3) | 0); escriuVarint (t, 7);        // data_type = INT64
            std::string vals; escriuVarint (vals, (uint64_t) valor);
            escriuLen (t, 7, vals);                                      // int64_data (empaquetat)
            escriuLen (t, 8, nom);                                       // name
            return t;
        }

        inline std::string nodeSlice (std::string_view entrada, const std::string& ini, const std::string& fi,
                                      std::string_view sortida, const std::string& nom)
        {
            std::string n;
            escriuLen (n, 1, entrada);
            escriuLen (n, 1, ini);
            escriuLen (n, 1, fi);
            escriuLen (n, 1, "mibase_eix_1");
            escriuLen (n, 2, sortida);
            escriuLen (n, 3, nom);
            escriuLen (n, 4, "Slice");
            return n;
        }
    }

    /** Torna el model amb els Split de HTDemucs canviats per Slice. «canviats» diu quants n'ha canviat
        (0 si no és el model esperat o no s'ha pogut llegir: llavors torna el model tal qual). */
    inline std::string arreglaSplit (const std::string& model, int& canviats)
    {
        using namespace detall;
        canviats = 0;
        std::string_view s (model);
        std::string sortida;
        sortida.reserve (model.size() + 65536);
        size_t p = 0;
        Camp c;
        bool hiHaGraf = false;
        while (p < s.size())
        {
            if (! camp (s, p, c)) { canviats = 0; return model; }
            if (c.num != 7 || c.tipus != 2) { sortida.append (c.cru.data(), c.cru.size()); continue; }

            // GraphProto
            hiHaGraf = true;
            std::string graf;
            graf.reserve (c.dades.size() + 65536);
            std::vector<int64_t> meitats;   // les meitats que necessiten constant
            size_t q = 0;
            Camp g;
            while (q < c.dades.size())
            {
                if (! camp (c.dades, q, g)) { canviats = 0; return model; }
                if (g.num != 1 || g.tipus != 2) { graf.append (g.cru.data(), g.cru.size()); continue; }

                // NodeProto: és un Split de HTDemucs?
                std::vector<std::string_view> entrades, sortides;
                std::string_view nom, op, domini;
                size_t r = 0;
                Camp n;
                bool bo = true;
                while (r < g.dades.size())
                {
                    if (! camp (g.dades, r, n)) { bo = false; break; }
                    if (n.tipus != 2) continue;
                    if (n.num == 1) entrades.push_back (n.dades);
                    else if (n.num == 2) sortides.push_back (n.dades);
                    else if (n.num == 3) nom = n.dades;
                    else if (n.num == 4) op = n.dades;
                    else if (n.num == 7) domini = n.dades;
                }
                const int64_t C = (bo && op == "Split" && domini.empty()) ? canalsPelNom (nom) : 0;
                if (C <= 0 || entrades.size() != 1 || sortides.size() != 2)
                {
                    graf.append (g.cru.data(), g.cru.size());
                    continue;
                }
                const int64_t m = C / 2;
                bool ja = false;
                for (auto x : meitats) ja = ja || x == m;
                if (! ja) meitats.push_back (m);
                const std::string nm = "mibase_m_" + std::to_string (m), nc = "mibase_c_" + std::to_string (C);
                const std::string base = "mibase_slice_" + std::to_string (canviats);
                escriuLen (graf, 1, nodeSlice (entrades[0], "mibase_zero", nm, sortides[0], base + "_a"));
                escriuLen (graf, 1, nodeSlice (entrades[0], nm, nc, sortides[1], base + "_b"));
                ++canviats;
            }
            if (canviats > 0)
            {
                escriuLen (graf, 5, tensorInt64 ("mibase_zero", 0));
                escriuLen (graf, 5, tensorInt64 ("mibase_eix_1", 1));
                for (auto m : meitats)
                {
                    escriuLen (graf, 5, tensorInt64 ("mibase_m_" + std::to_string (m), m));
                    escriuLen (graf, 5, tensorInt64 ("mibase_c_" + std::to_string (2 * m), 2 * m));
                }
            }
            escriuLen (sortida, 7, graf);
        }
        if (! hiHaGraf) { canviats = 0; return model; }
        return sortida;
    }
}
