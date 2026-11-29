// Colours, fonts and text helpers of the Continuo panel.
// 0.2.1 look (approved 2026-11-29): the "gold sections" look of Anamnesis 0.3.1 -- black panel, gold hairline frames
// with their titles set into the top line, flow lines with nodes, cream knob caps in gold range arcs, blue lamps as the
// only colour (they mean "on" or "chosen"), spaced capitals, the title in Marcellus between two ornament lines.

#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace CoStyle
{
    inline juce::Colour panel()       { return juce::Colour (0xFF0B0B0C); }
    inline juce::Colour window()      { return juce::Colour (0xFF0B0B0C); }   // behind the rounded panel corners
    inline juce::Colour gold()        { return juce::Colour (0xFFB08D57); }   // frames, lines, outlines
    inline juce::Colour goldText()    { return juce::Colour (0xFFD4B27A); }   // the title, section and row titles
    inline juce::Colour text()        { return juce::Colour (0xFFE8E1D0); }   // labels, chosen settings
    inline juce::Colour soft()        { return juce::Colour (0xFFB5AC98); }
    inline juce::Colour muted()       { return juce::Colour (0xFFA39886); }   // values, choices not chosen
    inline juce::Colour lamp()        { return juce::Colour (0xFF4C9BFF); }   // lit lamps
    inline juce::Colour lampText()    { return juce::Colour (0xFF7DB6FF); }
    inline juce::Colour lampFill()    { return juce::Colour (0xFF1B3A66); }   // a lit key
    inline juce::Colour skirt()       { return juce::Colour (0xFF121212); }   // knob skirts
    inline juce::Colour skirtLine()   { return juce::Colour (0xFF2E2A22); }
    inline juce::Colour cap()         { return juce::Colour (0xFFE9E2D2); }   // knob caps
    inline juce::Colour capLine()     { return juce::Colour (0xFFBFB6A2); }
    inline juce::Colour pointer()     { return juce::Colour (0xFF161514); }
    inline juce::Colour menu()        { return juce::Colour (0xFF16161A); }   // pop-up menus

    inline constexpr float dimAlpha = 0.38f;        // a control that does nothing at the moment (Quality in Auto, Scale in Perform)

    // The panel is designed at 740 x 460 units and scaled as a whole when the window is resized.
    inline constexpr int panelW = 740;
    inline constexpr int panelH = 596;

    // The title "CONTINUO" is centred at x = 370 and must stay between these two x positions at every size (inside the
    // two gold ornament lines; checked by ContinuoCheck, also in the drawn pixels).
    inline constexpr float titleCentre = 370.0f;
    inline constexpr float titleLeft = 255.0f, titleRight = 485.0f, titleSize = 24.0f, titleBaseline = 33.0f;
    inline constexpr float ornamentLeftEnd = 245.0f, ornamentRightStart = 495.0f;

    // Space Grotesk and Marcellus are built in, so every Mac and the check measure the same.
    // size = the draft's font size; spacing = extra letter spacing in units.
    juce::Font font (float size, bool medium = false, float spacing = 0.0f);
    juce::Font titleFont();

    inline void textIn (juce::Graphics& g, const juce::String& s, const juce::Font& f, float x, float y, juce::Colour c,
                        juce::Justification just)
    {
        g.setColour (c);
        g.setFont (f);
        const float asc = f.getAscent(), h = f.getHeight();
        const float w = 600.0f;
        juce::Rectangle<float> r;
        if (just == juce::Justification::centredLeft)       r = { x, y - asc, w, h };
        else if (just == juce::Justification::centredRight) r = { x - w, y - asc, w, h };
        else                                                 r = { x - w * 0.5f, y - asc, w, h };
        g.drawText (s, r, just, false);
    }

    // Text centred on x (or starting / ending at x), with y as its baseline.
    inline void textAt (juce::Graphics& g, const juce::String& s, float x, float y, juce::Colour c, float size = 11.0f,
                        juce::Justification just = juce::Justification::centred, bool medium = false, float spacing = 0.0f)
    {
        textIn (g, s, font (size, medium, spacing), x, y, c, just);
    }

    inline float widthOf (const juce::String& s, const juce::Font& f)
    {
        juce::GlyphArrangement ga;
        ga.addLineOfText (f, s, 0.0f, 0.0f);
        return ga.getBoundingBox (0, -1, true).getWidth();
    }
    inline float textWidth (const juce::String& s, float size, bool medium = false, float spacing = 0.0f)
    {
        return widthOf (s, font (size, medium, spacing));
    }
    inline float titleWidth() { return widthOf ("CONTINUO", titleFont()); }

    // A lamp: lit = blue with a soft halo; off = a thin ring.
    inline void drawLamp (juce::Graphics& g, float cx, float cy, bool lit, float r = 3.2f)
    {
        if (lit)
        {
            g.setColour (lamp().withAlpha (0.22f));
            g.fillEllipse (cx - r * 2.2f, cy - r * 2.2f, r * 4.4f, r * 4.4f);
            g.setColour (lamp());
            g.fillEllipse (cx - r, cy - r, r * 2.0f, r * 2.0f);
        }
        else
        {
            g.setColour (muted());
            g.drawEllipse (cx - r + 0.3f, cy - r + 0.3f, r * 2.0f - 0.6f, r * 2.0f - 0.6f, 0.9f);
        }
    }

    // The closed menu shows a name without its bracket ("Ultralocrian (Super Locrian bb7)" -> "Ultralocrian"); the
    // pop-up list keeps the full names.
    inline juce::String shortName (const juce::String& s)
    {
        const int i = s.indexOfChar ('(');
        return i > 0 ? s.substring (0, i).trim() : s;
    }
}
