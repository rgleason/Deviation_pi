#ifndef DEVIATION_DPI_COMPAT_H
#define DEVIATION_DPI_COMPAT_H

#include <wx/window.h>

// Convert a size meant for a 96 DPI display to this window's display.
// wx 3.0 and the Android wxQt have no FromDIP; sizes stay unscaled there.
template <typename T>
T DeviationFromDIP(wxWindow *window, T size)
{
#if wxCHECK_VERSION(3, 1, 0) && !defined(__OCPN__ANDROID__)
    return window->FromDIP(size);
#else
    (void)window;
    return size;
#endif
}

#endif
