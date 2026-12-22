// 1.123: Song Creator: break de bateria per entrar, final que es deixa sonar, banderetes d'inici i final.
namespace
{
    void proves1123()
    {
        using namespace mibase;
        prova ("Creador: la bateria entra amb un break després d'una part on calla (1.123)", []
        {
            cancons::Biblioteca b;
            std::mt19937 at (7);
            auto r = creador::proposa (b, creador::interpreta ("una cançó canyera", b), at);
            comprova (r.parts.size() >= 3 && ! creador::calla (r, creador::PaperBateria), "una proposta amb bateria");
            if (r.parts.size() < 3) return;
            for (auto& pt : r.parts) { pt.arr = {}; pt.calla[creador::PaperBateria] = false; }
            r.parts[1].calla[creador::PaperBateria] = true;   // un interludi sense bateria
            const auto nn = creador::notesPerPaper (r, -1);
            const auto& bat = nn[creador::PaperBateria];
            const int64_t tc = musics::ticksCompas;
            const int64_t i1 = (int64_t) std::max (1, r.parts[0].compassos) * tc, f1 = i1 + (int64_t) std::max (1, r.parts[1].compassos) * tc;
            int abans = 0, break_ = 0, toms = 0;
            for (auto& x : bat)
            {
                if (x.tick >= i1 && x.tick < f1 - tc) ++abans;
                if (x.tick >= f1 - tc && x.tick < f1) { ++break_; if (x.tick < f1 - tc / 2) abans += 100; if (x.nota == lector::notaGM[lector::Toms] || x.nota == lector::notaGM[lector::Tom2] || x.nota == lector::notaGM[lector::Tom3]) ++toms; }
            }
            comprova (abans == 0, "a l'interludi la bateria calla (i al break, només els dos últims temps)");
            comprova (break_ >= 5 && toms >= 3, "a l'últim compàs, el break (caixa i toms): " + std::to_string (break_));
            // si la part següent tampoc no en té, no hi ha break
            r.parts[2].calla[creador::PaperBateria] = true;
            const auto nn2 = creador::notesPerPaper (r, -1);
            int res2 = 0;
            for (auto& x : nn2[creador::PaperBateria]) if (x.tick >= f1 - tc && x.tick < f1) ++res2;
            comprova (res2 == 0, "si la bateria no torna, no hi ha break");
        });

        prova ("Creador: passa a pistes amb el final que sona i les banderetes (1.123)", []
        {
            cancons::Biblioteca b;
            std::mt19937 at (9);
            auto r = creador::proposa (b, creador::interpreta ("una cançó canyera", b), at);
            for (auto& pt : r.parts) pt.arr = {};
            Projecte p;
            const auto res = creador::passaAPistes (p, r, 1.0, std::vector<Pista> ((size_t) creador::numMusics (r)), true);
            int compassos = 0;
            for (auto& pt : r.parts) compassos += std::max (1, pt.compassos);
            comprova (res.compassos == compassos + 1, "un compàs més, el final");
            const double tIni = edicio::segonsDeCompas (p, 1.0), tFiMusica = edicio::segonsDeCompas (p, 1.0 + compassos + 1);
            comprova (std::abs (p.iniciCanco - tIni) < 1e-6 && p.fiCanco > tFiMusica && p.fiCanco < tFiMusica + 2.0, "INICI al principi i FI al final (amb la cua)");
            const int pa = edicio::pistaAcords (p);
            std::string ultim;
            if (pa >= 0) for (auto& k : p.pistes[(size_t) pa].clips) if (std::abs (k.pos - edicio::segonsDeCompas (p, 1.0 + compassos)) < 1e-3) ultim = k.acord;
            comprova (ultim == creador::acordDeGrau (r.menor ? "i" : "I", r.to, r.menor), "a la pista d'Acords, la tònica al final: " + ultim);
            const long long tF = (long long) compassos * 4 * ticksPerNegra;
            for (auto& t : p.pistes)
            {
                if (t.clips.empty() || t.tipus != "midi") continue;
                int alFinal = 0;
                bool arrel = false, llargues = true;
                for (auto& n : t.clips[0].notes)
                    if (n.ini == tF) { ++alFinal; arrel = arrel || ((n.to - r.to) % 12 + 12) % 12 == 0; if (t.nom != "Bateria" && n.dur < 3 * ticksPerNegra) llargues = false; }
                if (t.nom == "Bateria") comprova (alFinal >= 2, "la bateria: bombo i plat al final");
                else if (t.nom == "Baix") comprova (alFinal == 1 && arrel && llargues, "el baix: l'arrel, llarga");
                else if (! t.clips[0].blocs.empty() && ! t.clips[0].blocs.back().silenciat) comprova (t.clips[0].blocs.back().ini == tF && t.clips[0].blocs.back().passos.empty(), "la guitarra: l'acord sencer al final");
                else if (alFinal > 0) comprova (alFinal == 3 && arrel && llargues, "«" + t.nom + "»: l'acord de la tònica, llarg");
            }
        });
    }
}
