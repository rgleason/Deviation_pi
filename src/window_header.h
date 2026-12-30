// The windows of the plugin on Android, which draws no title bar: a header bar
// to drag the window with, an X to close it, and a corner to resize it. The
// corner is in the row of buttons that the window has already, and does not
// make that row higher. On other systems the windows have all of this.

#ifndef WINDOW_HEADER_H
#define WINDOW_HEADER_H

#include "android_dialog.h"

#ifdef OWN_TITLE_ROW

#include <wx/toplevel.h>

// Sets the sizer of the window: the header bar above its contents.
void SetSizerWithHeader(wxTopLevelWindow* window, wxSizer* contents);

// The row of buttons with this border around it, and the corner at its end.
// Add it with wxEXPAND and no border. Else than with centre, the buttons get
// all of the width.
wxSizer* RowWithCorner(wxTopLevelWindow* window, wxSizer* buttons, int border, bool centre);

// Makes the window as large as it needs to be, and as fits on the screen, in
// the middle of it. The page, if any, scrolls when there is less room, or when it
// would be higher than this.
void FitWithHeader(wxTopLevelWindow* window, android_dialog::ScrolledPage* page = NULL, int highest = 0);

// Call these when the title or the colour scheme has changed
void UpdateHeader(wxTopLevelWindow* window);

#endif

#endif // WINDOW_HEADER_H
