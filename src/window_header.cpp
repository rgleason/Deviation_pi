// Header bar and resize corner on Android: see window_header.h

#include "window_header.h"

#ifdef OWN_TITLE_ROW

#include <wx/dialog.h>

using namespace android_dialog;

// Smaller than this something would be cut off
static wxSize LeastSize(wxTopLevelWindow* window)
{
    wxSize least = window->GetSizer()->CalcMin();
    least.y = wxMax(least.y, 6 * LineHeight());
    least = window->ClientToWindowSize(least);
    least.DecTo(UsableScreen().GetSize());
    return least;
}

static Frame FrameOf(wxTopLevelWindow* window)
{
    Frame frame;
    frame.rect = [window]() { return window->GetRect(); };
    frame.move = [window](const wxPoint& pos) { window->Move(pos); };
    frame.resize = [window](const wxSize& wanted) {
        wxSize size = wanted;
        size.IncTo(LeastSize(window));
        if ( size == window->GetSize() ) return;
        window->SetSize(size);
        window->Layout();
    };
    frame.close = [window]() {
        wxDialog* dialog = wxDynamicCast(window, wxDialog);
        if ( dialog && dialog->IsModal() )
            dialog->EndModal(wxID_CANCEL);
        else
            window->Close();
    };
    return frame;
}

static TitleRow* HeaderOf(wxTopLevelWindow* window)
{
    for ( wxWindow* child : window->GetChildren() )
        if ( TitleRow* row = dynamic_cast<TitleRow*>(child) ) return row;
    return NULL;
}

void SetSizerWithHeader(wxTopLevelWindow* window, wxSizer* contents)
{
    // The window's own pan gesture would take the drags on the header bar
    IgnorePan(window);
    wxBoxSizer* outer = new wxBoxSizer(wxVERTICAL);
    outer->Add(new TitleRow(window, window->GetTitle(), FrameOf(window)), 0, wxEXPAND);
    outer->Add(contents, 1, wxEXPAND);
    window->SetSizer(outer);
}

wxSizer* RowWithCorner(wxTopLevelWindow* window, wxSizer* buttons, int border, bool centre)
{
    wxBoxSizer* row = new wxBoxSizer(wxHORIZONTAL);
    if ( centre ) row->AddStretchSpacer(1);
    row->Add(buttons, centre ? 0 : 1, wxALL, border);
    if ( centre ) row->AddStretchSpacer(1);
    row->Add(NewResizeGrip(window, FrameOf(window)), 0, wxALIGN_BOTTOM);
    return row;
}

// Labels take the finger: let them scroll the page as well
static void DragLabels(ScrolledPage* page, wxWindow* window)
{
    for ( wxWindow* child : window->GetChildren() )
        if ( wxDynamicCast(child, wxStaticText) ) page->DragToScroll(child);
}

void FitWithHeader(wxTopLevelWindow* window, ScrolledPage* page, int highest)
{
    const wxRect screen = UsableScreen();
    if ( page )
    {
        DragLabels(page, page->Contents());
        wxSize all = page->Contents()->GetSizer()->CalcMin();
        if ( highest > 0 && all.y > highest )
            all = wxSize(all.x + ScrollBarWidth(), highest);
        page->SetMinSize(all);
    }
    wxSize size = window->ClientToWindowSize(window->GetSizer()->CalcMin());
    if ( page )
    {
        page->SetMinSize(wxSize(1, 1));
        if ( size.y > screen.height ) size.x += ScrollBarWidth();
    }
    size.DecTo(screen.GetSize());
    window->SetMinSize(wxDefaultSize);
    PlaceOnScreen(window, wxRect(screen.x + (screen.width - size.x) / 2,
                                 screen.y + (screen.height - size.y) / 2, size.x, size.y));
    window->Layout();
    if ( page ) page->FitContents();
}

void UpdateHeader(wxTopLevelWindow* window)
{
    if ( TitleRow* row = HeaderOf(window) )
    {
        row->SetCaption(window->GetTitle());
        row->SetColours();
    }
}

#endif
