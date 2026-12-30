/*
 * Help for the bearing form: what to enter, the formulas, and when to use a
 * righthand bearing.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#ifndef HELPDLG_H
#define HELPDLG_H

#include "wx/wxprec.h"
#ifndef WX_PRECOMP
  #include "wx/wx.h"
#endif

class BearingHelpDlg : public wxDialog
{
public:
    BearingHelpDlg(wxWindow* parent);

private:
    void AddHeading(const wxString& text);
    void AddText(const wxString& text);
    void AddFormula(const wxString& text);

    wxWindow* Page;     // what the text is in
    wxBoxSizer* TextSizer;
    int WrapWidth;
};

#endif // HELPDLG_H
