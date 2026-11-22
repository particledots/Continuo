// Colours and text helpers of the Continuo panel (the approved draft, 2026-11-21). Same family as COMPLICATOR.

#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace CoStyle
{
    inline juce::Colour panel()     { return juce::Colour (0xFF16171B); }
    inline juce::Colour window()    { return juce::Colour (0xFF0D0E10); }
    inline juce::Colour section()   { return juce::Colour (0xFF1E1F24); }   // the rounded blocks
    inline juce::Colour control()   { return juce::Colour (0xFF25262C); }   // menus, buttons, knobs
    inline juce::Colour line()      { return juce::Colour (0xFF3A3B42); }
    inline juce::Colour text()      { return juce::Colour (0xFFE8E6DF); }
    inline juce::Colour muted()     { return juce::Colour (0xFF9A9993); }
    inline juce::Colour display()   { return juce::Colour (0xFF0F1013); }   // the live chord area
    inline juce::Colour tagLine()   { return juce::Colour (0xFFEF9F27); }   // "arrives in milestone 2"
    inline juce::Colour tagText()   { return juce::Colour (0xFFFAC775); }
    inline juce::Colour onDark()    { return juce::Colour (0xFF412402); }   // text on the amber Auto button

    // One colour per chord tone: R, 3, 5, 7.
    inline juce::Colour voice (int v)
    {
        static const juce::uint32 c[4] = { 0xFFF0997B, 0xFFFAC775, 0xFF5DCAA5, 0xFFAFA9EC };
        return juce::Colour (c[v & 3]);
    }

    inline juce::Font font (float size, bool bold = false)
    {
        return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
    }
}
