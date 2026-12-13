#pragma once

#include <juce_graphics/juce_graphics.h>

// SubForge 2027 Design System: Obsidian & Electric Cyan / Acid Lime.
namespace subforge::theme
{
inline const juce::Colour bg0 { 0xff070a0f };        // deep cyber-obsidian canvas & scope wells
inline const juce::Colour bg1 { 0xff0d121b };        // elevated glass card base
inline const juce::Colour bg1Top { 0xff131b29 };     // glass card top highlight
inline const juce::Colour bg2 { 0xff172030 };        // interactive controls
inline const juce::Colour bg2Top { 0xff1e2a3f };     // raised control top
inline const juce::Colour bg2Hover { 0xff24334d };   // hovered control
inline const juce::Colour line { 0xff233047 };       // crisp border
inline const juce::Colour lineBright { 0xff364c70 }; // active outline
inline const juce::Colour specular { 0x1cffffff };   // 1 px glass top light catch

inline const juce::Colour textPrimary { 0xffeef6ff };
inline const juce::Colour textSecondary { 0xff7e92b0 };

inline const juce::Colour cyan { 0xff00e5ff };       // primary wavetable / osc A / active UI glow
inline const juce::Colour cyanBright { 0xff7cf4ff }; // hot cyan highlight
inline const juce::Colour cyanDim { 0xff007a94 };    // deep cyan gradient floor

inline const juce::Colour lime { 0xffa3ff12 }; // acid lime: bass punch / sub / live mod glow
inline const juce::Colour limeBright { 0xffccff70 };
inline const juce::Colour limeDim { 0xff5a9400 };

inline const juce::Colour violet { 0xffa86bff }; // osc B / filter 2 / secondary mod
inline const juce::Colour coral { 0xffff4769 };  // drive / distortion / peak clip
inline const juce::Colour amber { 0xffffb830 };  // warning / mid-band OTT
inline const juce::Colour onAccent { 0xff060a0f };

inline constexpr float radius = 9.0f;
inline constexpr float controlRadius = 5.0f;
inline constexpr float textSmall = 11.0f;
inline constexpr float textBody = 12.5f;
inline constexpr float textLarge = 15.0f;
inline constexpr float textTitle = 20.0f;

juce::Typeface::Ptr uiTypeface (bool bold = false, bool semiBold = false);
juce::Typeface::Ptr monoTypeface (bool semiBold = false);

juce::FontOptions font (float size, bool bold = false);
juce::FontOptions semiBoldFont (float size);
juce::FontOptions monoFont (float size, bool semiBold = false);

void drawCard (juce::Graphics& g, juce::Rectangle<float> bounds, float cornerRadius = radius,
               juce::Colour accentRim = juce::Colours::transparentBlack);
void drawWell (juce::Graphics& g, juce::Rectangle<float> bounds, float cornerRadius = 6.0f);
void drawGlow (juce::Graphics& g, juce::Point<float> centre, float glowRadius, juce::Colour colour,
               float peakAlpha = 0.35f);
void drawSubForgeLogo (juce::Graphics& g, juce::Rectangle<float> bounds);
} // namespace subforge::theme
