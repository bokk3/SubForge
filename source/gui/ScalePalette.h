#pragma once

#include "gui/Theme.h"
#include "theory/MusicTheory.h"

#include <juce_graphics/juce_graphics.h>

namespace subforge::gui::scale_palette
{
// Semantic harmonic colour palette aligned with SubForge's Obsidian / Cyan / Acid Lime theme.
//   Root (I)           -> Primary Electric Cyan accent
//   ChordTone (III/V/7)-> Bright Acid Lime secondary accent
//   ScaleTone          -> Soft Slate-Violet tint
//   OutOfScale         -> Dimmed Obsidian (hidden when Scale-Fold is enabled)

inline const juce::Colour rootAccent { theme::cyan };
inline const juce::Colour rootRow { 0xff0d2230 };

inline const juce::Colour chordAccent { theme::lime };
inline const juce::Colour chordRow { 0xff142116 };

inline const juce::Colour scaleAccent { 0xff6e92d4 };
inline const juce::Colour scaleRow { 0xff101826 };

inline const juce::Colour outAccent { 0xff3b475c };
inline const juce::Colour outRow { 0xff080b11 };

inline const juce::Colour lockAccent { theme::amber };
inline const juce::Colour slideAccent { theme::violet };
inline const juce::Colour ratchetAccent { theme::coral };

inline juce::Colour rowBackground (theory::NoteRole role) noexcept
{
    switch (role)
    {
        case theory::NoteRole::root:
            return rootRow;
        case theory::NoteRole::chordTone:
            return chordRow;
        case theory::NoteRole::scaleTone:
            return scaleRow;
        case theory::NoteRole::outOfScale:
            return outRow;
    }
    return outRow;
}

inline juce::Colour noteFill (theory::NoteRole role) noexcept
{
    switch (role)
    {
        case theory::NoteRole::root:
            return rootAccent;
        case theory::NoteRole::chordTone:
            return chordAccent;
        case theory::NoteRole::scaleTone:
            return scaleAccent;
        case theory::NoteRole::outOfScale:
            return outAccent;
    }
    return outAccent;
}

inline juce::Colour noteText (theory::NoteRole role) noexcept
{
    switch (role)
    {
        case theory::NoteRole::root:
            return theme::cyanBright;
        case theory::NoteRole::chordTone:
            return theme::limeBright;
        case theory::NoteRole::scaleTone:
            return theme::textPrimary.withAlpha (0.85f);
        case theory::NoteRole::outOfScale:
            return theme::textSecondary.withAlpha (0.38f);
    }
    return theme::textSecondary;
}

inline juce::Colour miniKeyColour (theory::NoteRole role, bool isSounding) noexcept
{
    if (isSounding)
        return role == theory::NoteRole::root ? theme::cyanBright : theme::limeBright;

    switch (role)
    {
        case theory::NoteRole::root:
            return rootAccent.withAlpha (0.82f);
        case theory::NoteRole::chordTone:
            return chordAccent.withAlpha (0.62f);
        case theory::NoteRole::scaleTone:
            return scaleAccent.withAlpha (0.45f);
        case theory::NoteRole::outOfScale:
            return theme::bg0.brighter (0.04f);
    }
    return theme::bg0;
}
} // namespace subforge::gui::scale_palette
