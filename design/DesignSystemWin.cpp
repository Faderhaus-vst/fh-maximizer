// Windows-Teil des Designsystems: eigene Datei, damit <windows.h> nicht mit JUCE kollidiert.
#ifdef _WIN32
 #define WIN32_LEAN_AND_MEAN
 #define NOMINMAX
 #include <windows.h>
 #include <dwmapi.h>
 #include <uxtheme.h>
 #include <vector>
 #pragma comment(lib, "dwmapi.lib")
 #pragma comment(lib, "uxtheme.lib")

namespace ds
{
    /** Nahtlose Titelleiste (Windows 11): Leiste in der Fensterfarbe, ohne Titeltext und kleines Symbol.
        DWMWA_CAPTION_COLOR = 35, DWMWA_TEXT_COLOR = 36. Auf älterem Windows bleibt die normale Leiste. */
    void setNativeTitleBarSeamless (void* hwnd, unsigned int backgroundArgb, unsigned int textArgb)
    {
        if (hwnd == nullptr)
            return;

        const auto toColorRef = [] (unsigned int argb) -> COLORREF
        {
            return RGB ((argb >> 16) & 0xff, (argb >> 8) & 0xff, argb & 0xff);
        };

        const COLORREF caption = toColorRef (backgroundArgb), text = toColorRef (textArgb);
        DwmSetWindowAttribute ((HWND) hwnd, 35, &caption, sizeof (caption));
        DwmSetWindowAttribute ((HWND) hwnd, 36, &text, sizeof (text));

        WTA_OPTIONS options { WTNCA_NODRAWCAPTION | WTNCA_NODRAWICON, WTNCA_NODRAWCAPTION | WTNCA_NODRAWICON };
        SetWindowThemeAttribute ((HWND) hwnd, WTA_NONCLIENT, &options, sizeof (options));

        // Das Symbol bleibt am Fenster (Vorschau über der Taskleiste, Alt+Tab) - WTNCA_NODRAWICON blendet es
        // nur in der Titelleiste aus (am echten Bildschirm geprüft; PrintWindow-Bilder zeigen es trotzdem).
        SetWindowPos ((HWND) hwnd, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    }

    /** Titelleiste hell/dunkel (Windows 10 20H1+ / 11: DWMWA_USE_IMMERSIVE_DARK_MODE = 20). */
    void setNativeTitleBarDark (void* hwnd, bool dark)
    {
        if (hwnd == nullptr)
            return;

        const BOOL value = dark ? TRUE : FALSE;
        DwmSetWindowAttribute ((HWND) hwnd, 20, &value, sizeof (value));
    }
}
#endif
