/*
 * Help for the bearing form: what to enter, the formulas, and when to use a
 * righthand bearing.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "helpdlg.h"
#include "DpiCompat.h"
#include "window_header.h"

// Plain static texts in a scrolled window, not wxHtmlWindow: the html library
// is not linked, and may not be available to plugins on Android.
BearingHelpDlg::BearingHelpDlg(wxWindow* parent)
    : wxDialog(parent, wxID_ANY, _("Help: enter a bearing"), wxDefaultPosition, wxDefaultSize,
               wxDEFAULT_DIALOG_STYLE|wxRESIZE_BORDER)
{
    const wxRect screen = wxGetClientDisplayRect();
    const int width = wxMin(DeviationFromDIP(this, 520), screen.width * 9 / 10);
    const int height = wxMin(DeviationFromDIP(this, 560), screen.height * 7 / 10);
    const int gap = DeviationFromDIP(this, 5);
    WrapWidth = width - DeviationFromDIP(this, 40); // room for the scroll bar

#ifdef OWN_TITLE_ROW
    // Android: this one scrolls with a finger
    android_dialog::ScrolledPage* scrolled = new android_dialog::ScrolledPage(this);
    Page = scrolled->Contents();
#else
    wxScrolledWindow* scrolled = new wxScrolledWindow(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxVSCROLL);
    scrolled->SetScrollRate(0, DeviationFromDIP(this, 10));
    Page = scrolled;
#endif
    TextSizer = new wxBoxSizer(wxVERTICAL);

    const wxString bullet = _T("\u2022 ");

    AddHeading(_("Method"));
    AddText(bullet + _("Bearing: take a bearing of a mark with the compass, and enter the true bearing of that mark from the chart."));
    AddText(bullet + _("Sun bearing: take a bearing of the sun. Its true bearing is calculated from your position and the time."));
    AddText(bullet + _("Sun bearing shadowline: read the direction of the shadow of the compass pin. Its true bearing is that of the sun plus 180 degrees."));
    AddText(bullet + _("Bearing from Route, only while a route is active: point the bow straight at the waypoint, also in current or wind. The true bearing comes from the route."));

    AddHeading(_("Observation"));
    AddText(bullet + _("Date/Time: when the bearing was taken. It follows the clock or the GPS until you change it."));
    AddText(bullet + _("Compass Course: the heading of the boat on the steering compass at the moment of the bearing. An electronic compass that sends HDG fills it in."));
    AddText(bullet + _("Measured as: Compass bearing, or Righthand bearing. See below."));
    AddText(bullet + _("Bearing: the number that you read."));
    AddText(_("Course and time stop changing as soon as you type a number: they belong to the moment of the bearing."));

    AddHeading(_("Chart"));
    AddText(bullet + _("True Bearing: the true direction of the mark, from the chart. The sun methods and Bearing from Route fill it in."));
    AddText(bullet + _("Variation: from the WMM plugin, or from OpenCPN. You can type over it. East is positive, west is negative: 14 degrees west is -14."));

    AddHeading(_("Formulas"));
    AddText(_("A righthand bearing is turned into a compass bearing first:"));
    AddFormula(_("Compass Bearing = Righthand Bearing + Compass Course"));
    AddText(_("minus 360 if the result is more than 360."));
    AddText(_("The deviation of this bearing:"));
    AddFormula(_("Deviation = True Bearing - Variation - Compass Bearing"));
    AddText(_("between -180 and +180 degrees. East is positive, west is negative."));
    AddText(_("Example: compass course 90, righthand bearing 2, true bearing 96, variation 14 east:"));
    AddFormula(_T("2 + 90 = 92\n96 - 14 - 92 = -10"));
    AddText(_("The deviation is 10 degrees west. The deviation table is the curve through all ticked bearings:"));
    AddFormula(_T("Dev = A + B.sin(CC) + C.cos(CC)\n      + D.sin(2.CC) + E.cos(2.CC)"));
    AddText(_("CC is the compass course. With the electronic compass option on, the plugin sends: true heading = compass heading + variation + deviation."));

    AddHeading(_("Righthand bearing"));
    AddText(_("The angle to the mark clockwise from the bow, from 0 to 360 degrees: dead ahead is 0, abeam to starboard 90, astern 180, abeam to port 270. It is measured against the boat, with a pelorus or a bearing ring set to the heading, not with a compass."));
    AddText(_("Use it:"));
    AddText(bullet + _("to make the table of the steering compass with a pelorus. A hand bearing compass has a deviation of its own, which changes with where you stand: its bearings do not give the deviation of the steering compass."));
    AddText(bullet + _("when you steer straight at a mark or into a leading line: the righthand bearing is then 0."));
    AddText(bullet + _("when the mark is exactly abeam: 90 or 270."));
    AddText(_("Use Compass bearing when you read the bearing on the compass itself, for example with a sighting vane or the shadow of its pin."));

    AddHeading(_("Tips"));
    AddText(bullet + _("Take at least 8 bearings, one every 45 degrees of heading. With fewer than 6 the table is not valid."));
    AddText(bullet + _("Use marks that are far away, and hold the heading steady while you take the bearing."));
    AddText(bullet + _("Above 30 degrees of deviation the plugin asks you to check the bearing: mostly a typing error or the wrong sign of the variation."));
    AddText(bullet + _("Clear the tick of a bearing in the list to leave it out of the table."));

    Page->SetSizer(TextSizer);
    wxBoxSizer* MainSizer = new wxBoxSizer(wxVERTICAL);
#ifdef OWN_TITLE_ROW
    MainSizer->Add(scrolled, 1, wxALL|wxEXPAND, gap);
    MainSizer->Add(RowWithCorner(this, CreateStdDialogButtonSizer(wxOK), gap, false), 0, wxEXPAND);
    SetSizerWithHeader(this, MainSizer);
    FitWithHeader(this, scrolled, height);
#else
    Page->SetMinSize(wxSize(width, height));
    MainSizer->Add(Page, 1, wxALL|wxEXPAND, gap);
    MainSizer->Add(CreateStdDialogButtonSizer(wxOK), 0, wxALL|wxEXPAND, gap);
    SetSizer(MainSizer);
    MainSizer->Fit(this);
    MainSizer->SetSizeHints(this);
#endif
    CentreOnParent();
}

void BearingHelpDlg::AddHeading(const wxString& text)
{
    wxStaticText* heading = new wxStaticText(Page, wxID_ANY, text);
    heading->SetFont(heading->GetFont().Scaled(1.15f).Bold());
    TextSizer->Add(heading, 0, wxLEFT|wxRIGHT|wxTOP, DeviationFromDIP(this, 8));
}

void BearingHelpDlg::AddText(const wxString& text)
{
    wxStaticText* paragraph = new wxStaticText(Page, wxID_ANY, text);
    paragraph->Wrap(WrapWidth);
    TextSizer->Add(paragraph, 0, wxLEFT|wxRIGHT|wxTOP, DeviationFromDIP(this, 4));
}

void BearingHelpDlg::AddFormula(const wxString& text)
{
    wxStaticText* formula = new wxStaticText(Page, wxID_ANY, text);
    wxFont font(formula->GetFont());
    font.SetFamily(wxFONTFAMILY_TELETYPE);
    formula->SetFont(font.Bold());
    TextSizer->Add(formula, 0, wxLEFT|wxRIGHT|wxTOP, DeviationFromDIP(this, 12));
}
