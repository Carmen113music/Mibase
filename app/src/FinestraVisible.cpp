// 1.112: quina finestra es veu de debò en un punt de la pantalla (per decidir on va el que es deixa anar).
#include "DeixaAlExtractor.h"

#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN
 #endif
 #include <windows.h>
#endif

namespace extractor
{
    bool finestraVisibleA (juce::Component& finestra, juce::Point<int> pantalla)
    {
       #if JUCE_WINDOWS
        auto* peer = finestra.getPeer();
        if (peer == nullptr) return false;
        // Windows parla en píxels físics (amb l'escala de la pantalla), JUCE en lògics
        const auto fisic = juce::Desktop::getInstance().getDisplays().logicalToPhysical (pantalla);
        POINT pt { fisic.x, fisic.y };
        HWND h = WindowFromPoint (pt);
        if (h == nullptr) return true;   // no se sap: com abans
        HWND arrel = GetAncestor (h, GA_ROOT);
        return arrel == (HWND) peer->getNativeHandle();
       #else
        juce::ignoreUnused (finestra, pantalla);
        return true;
       #endif
    }
}
