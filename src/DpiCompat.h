#ifndef DEVIATION_DPI_COMPAT_H
#define DEVIATION_DPI_COMPAT_H

#include <wx/window.h>
#include <wx/gdicmn.h>
#include <wx/math.h>
#include "ocpn_plugin.h"

// Sizes in this plugin are written in design pixels: pixels of a 96 dpi
// desktop display. DeviationFromDIP() turns them into pixels of the display
// that the window is on.
//
// - Windows (wx 3.1 and later): wx's FromDIP(), which also follows a window
//   that is moved to a monitor with another DPI.
// - GTK3 and macOS: wx works in logical pixels already, FromDIP() keeps them.
// - Android (wxQt): wx works in physical pixels and has no DPI support, so
//   use the scale with which OpenCPN sizes its own toolbar there. OpenCPN
//   derives it from the pixel density of the display and the user's GUI
//   scale setting.
// - wx 3.0: no DPI support, the sizes are used as they are.
//
// Sizes of 0 or less (wxDefaultCoord) are never scaled.

inline double DeviationAndroidScale()
{
#ifdef __OCPN__ANDROID__
    const double scale = GetOCPNGUIToolScaleFactor_PlugIn();
    // Guard against an unknown or absurd answer
    return wxMax(1.0, wxMin(scale, 6.0));
#else
    return 1.0;
#endif
}

inline int DeviationFromDIP(wxWindow *window, int size)
{
    if ( size <= 0 )
        return size;
#if defined(__OCPN__ANDROID__)
    (void)window;
    return wxRound(size * DeviationAndroidScale());
#elif wxCHECK_VERSION(3, 1, 0)
    return window->FromDIP(size);
#else
    (void)window;
    return size;
#endif
}

inline wxSize DeviationFromDIP(wxWindow *window, const wxSize &size)
{
    return wxSize(DeviationFromDIP(window, size.x), DeviationFromDIP(window, size.y));
}

#endif
