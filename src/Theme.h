#pragma once

// Dark PACS palette derived from the CTViewerA_.html mockup.
// UI fidelity target = "layout / tone match" (plan decision), so we reuse
// these tones for the MFC shell chrome and the VTK viewport backgrounds.
namespace theme
{
    // Window / panel backgrounds
    constexpr COLORREF kBgWindow   = RGB(0x0a, 0x0d, 0x10);  // #0a0d10 app background
    constexpr COLORREF kBgPanel    = RGB(0x0f, 0x0f, 0x0f);  // #0f0f0f side panels
    constexpr COLORREF kBgViewport = RGB(0x08, 0x0a, 0x0c);  // near-black viewport bezel
    constexpr COLORREF kBorder     = RGB(0x22, 0x30, 0x39);  // #223039 panel borders

    // Text
    constexpr COLORREF kText       = RGB(0xd0, 0xd6, 0xda);  // primary label text
    constexpr COLORREF kTextDim    = RGB(0x7a, 0x7a, 0x7a);  // secondary / captions

    // Accents
    constexpr COLORREF kAccent     = RGB(0x4a, 0xde, 0x80);  // #4ade80 green accent
    constexpr COLORREF kAccentCyan = RGB(0x38, 0xbd, 0xf8);  // #38bdf8 info/selection

    // Measurement overlay conventions (기획서 §5)
    constexpr COLORREF kMeasureLength = RGB(0x4a, 0xde, 0x80);  // distance = green
    constexpr COLORREF kMeasureHu     = RGB(0xff, 0xd1, 0x66);  // HU probe = amber/yellow

    // VTK render-window background as normalized RGB (0..1)
    constexpr double kViewportBgR = 0x08 / 255.0;
    constexpr double kViewportBgG = 0x0a / 255.0;
    constexpr double kViewportBgB = 0x0c / 255.0;
}
