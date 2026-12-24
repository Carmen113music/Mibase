#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <mibase/Projecte.h>

namespace dibuix
{
    // Colors de les parts de la cançó (0.13).
    inline const juce::Colour coloresParts[] = { juce::Colour (0xffe8743b), juce::Colour (0xff59d0d6), juce::Colour (0xffb18cff), juce::Colour (0xff7fd67a),
                                                 juce::Colour (0xffff8fc4), juce::Colour (0xfff5b445), juce::Colour (0xff6fa8ff), juce::Colour (0xffd9534f) };
    inline juce::Colour colorPart (const mibase::Part& x, int i)
    {
        return x.rgb != 0 ? juce::Colour (0xff000000u | x.rgb) : coloresParts[(size_t) (i % 8)];
    }
}
