/*
 * <one line to give the program's name and a brief idea of what it does.>
 * Copyright (C) 2017  Dirk Smits <email>
 * 
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 * 
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 * 
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 * 
 */

#include "bearingdlg.h"
#include <math.h>
#include <cmath>
#include <wx/math.h>
#include <wx/numformatter.h>
#include <wx/statline.h>
#include <wx/settings.h>
#include "DpiCompat.h"
#include "helpdlg.h"
#include "window_header.h"
#include "deviation_pi.h"

BearingDlg* B_Dlg;

// A decimal point and a decimal comma are both accepted, whatever the language
// is. Not with wxNumberFormatter: in English that reads 0,5 as 5.
static bool ToNumber(const wxTextCtrl* ctrl, double* value)
{
    wxString text = ctrl->GetValue().Strip(wxString::both);
    text.Replace(_T(","), _T("."));
    // No exponent, "nan" or "inf"
    if ( text.IsEmpty() || text.find_first_not_of(_T("+-.0123456789")) != wxString::npos ) return false;
    return text.ToCDouble(value) && std::isfinite(*value);
}

static wxString FromNumber(double value)
{
    return wxNumberFormatter::ToString(value, 1, wxNumberFormatter::Style_None);
}

// Get a number from a message of OpenCPN or another plugin. The JSON reader only
// understands the decimal separator of the language, while the sender can have
// written a point or a comma.
static bool MessageNumber(const wxString& message, const wxString& name, double* value)
{
    const wxString key = _T("\"") + name + _T("\"");
    const int start = message.Find(key);
    if ( start == wxNOT_FOUND ) return false;
    wxString rest = message.Mid(start + key.Length()).Trim(false);
    if ( !rest.StartsWith(_T(":"), &rest) ) return false;
    rest.Trim(false);

    wxString number;
    for ( size_t i = 0; i < rest.Length(); i++ )
    {
        const wxChar c = rest[i];
        const wxChar next = i + 1 < rest.Length() ? (wxChar)rest[i + 1] : (wxChar)0;
        if ( wxStrchr(_T("+-.0123456789eE"), c) )
            number += c;
        else if ( c == ',' && next >= '0' && next <= '9' )
            number += '.';
        else
            break;
    }
    return number.ToCDouble(value);
}

// The number in a field. It stays as it was typed: wxFloatingPointValidator
// changes a number that is out of range into the nearest limit when the field
// is left, so 400 would become 360 and look like a bearing that was taken. That
// one also refuses a second decimal, and the decimal separator of another
// language, which can be the only one that an Android keyboard has.
class DegreesValidator : public wxValidator
{
public:
    DegreesValidator(float* value, bool variation) : m_value(value), m_variation(variation)
    {
        Bind(wxEVT_CHAR, &DegreesValidator::OnChar, this);
    }
    DegreesValidator(const DegreesValidator& other)
        : wxValidator(other), m_value(other.m_value), m_variation(other.m_variation)
    {
        Bind(wxEVT_CHAR, &DegreesValidator::OnChar, this);
    }
    virtual wxObject* Clone() const { return new DegreesValidator(*this); }
    virtual bool Validate(wxWindow* WXUNUSED(parent)) { return true; } // see TransferFromWindow

    virtual bool TransferToWindow()
    {
        wxTextCtrl* ctrl = wxDynamicCast(GetWindow(), wxTextCtrl);
        if ( ctrl == NULL ) return false;
        // The second decimal only if there is one
        const double value = *m_value;
        const bool one = fabs(value * 10.0 - floor(value * 10.0 + 0.5)) < 0.05;
        ctrl->ChangeValue( wxNumberFormatter::ToString(value, one ? 1 : 2, wxNumberFormatter::Style_None) );
        return true;
    }

    virtual bool TransferFromWindow()
    {
        double value;
        wxTextCtrl* ctrl = wxDynamicCast(GetWindow(), wxTextCtrl);
        if ( ctrl == NULL || !ToNumber(ctrl, &value) ) return false;
        if ( !(m_variation ? IsVariation(value) : IsDirection(value)) ) return false;
        *m_value = (float)value;
        return true;
    }

private:
    void OnChar(wxKeyEvent& event)
    {
        const int key = event.GetUnicodeKey();
        const bool text = key != WXK_NONE && key >= WXK_SPACE && key != WXK_DELETE
            && !(event.GetModifiers() & ~wxMOD_SHIFT);
        if ( text && (key > 127 || wxString(m_variation ? _T("0123456789.,-+") : _T("0123456789.,")).Find((wxChar)key) == wxNOT_FOUND) )
            return; // not a part of a number
        event.Skip();
    }

    float* m_value;
    bool m_variation;
};

// Compass directions are written with three digits
static wxString FromDirection(double value)
{
    if ( !std::isfinite(value) ) return wxEmptyString;
    if ( !IsDirection(value) ) value = limit_degrees(value);
    wxString text = FromNumber(value);
    while ( value >= 0 && text.Length() < 5 ) text = _T("0") + text;
    return text;
}
extern deviation_pi* Dev_PI;


BearingDlg::BearingDlg(wxWindow* parent, Meassurement* Mess, wxWindowID id,const wxPoint& pos,const wxSize& size, bool liveUpdates )
{
    //(*Initialize(BearingDlg)
    localMesData = Mess;
    LiveUpdates = liveUpdates;
    UpdateFlag = false;
    VariationEdited = TrueBearingEdited = CompassBearingEdited = SettingTime = false;
    UpdatesStarted = false;
    DEV_value = Mess->deviation;
    Remarks_value = wxEmptyString;
	// A form in sections: what was done, what was read, what the chart says,
	// and the result. Labels right-aligned in one column, units after the
	// fields. Plain bold headings instead of static boxes, which wxQt (Android)
	// does not lay out reliably. No wxGridBagSizer: Android OpenCPN does not
	// export wxDefaultSpan, and the plugin would not load.
	Create(parent, id, _("Bearing"), wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE, _T("id"));
	wxWindow* in = this;
#ifdef OWN_TITLE_ROW
	// Android: everything above the buttons scrolls when there is less room
	android_dialog::ScrolledPage* Page = new android_dialog::ScrolledPage(this);
	in = Page->Contents();
	for ( wxWindow* w = in; w != NULL; w = w == this ? NULL : w->GetParent() )
		w->SetExtraStyle(w->GetExtraStyle() | wxWS_EX_VALIDATE_RECURSIVELY); // the fields are in it
#endif
	const int gap = DeviationFromDIP(this, 5);
	const int fieldWidth = DeviationFromDIP(this, 110);
	const int labelFlags = wxALIGN_RIGHT|wxALIGN_CENTER_VERTICAL|wxALL;

	wxBoxSizer* MainSizer = new wxBoxSizer(wxVERTICAL);
	wxFlexGridSizer* Form = new wxFlexGridSizer(0, 3, 0, 0);
	Form->AddGrowableCol(1);

	// Bold heading at the start of a section, over the whole row
	wxFont headingFont = GetFont().Bold();
	auto AddHeading = [&](const wxString& text) {
		wxStaticText* heading = new wxStaticText(in, wxID_ANY, text);
		heading->SetFont(headingFont);
		Form->Add(heading, 0, wxLEFT|wxRIGHT|wxTOP|wxALIGN_LEFT, gap);
		Form->AddSpacer(0);
		Form->AddSpacer(0);
	};
	auto AddLabel = [&](const wxString& text) -> wxStaticText* {
		wxStaticText* label = new wxStaticText(in, wxID_ANY, text);
		Form->Add(label, 0, labelFlags, gap);
		return label;
	};
	auto AddUnit = [&](const wxString& text) -> wxStaticText* {
		wxStaticText* unit = new wxStaticText(in, wxID_ANY, text);
		Form->Add(unit, 0, wxALIGN_LEFT|wxALIGN_CENTER_VERTICAL|wxTOP|wxBOTTOM|wxRIGHT, gap);
		return unit;
	};
	const wxString degree = _T("\u00B0");

	// Method, with what to do under it
	AddLabel(_("Method"));
	wxArrayString aS;
	aS.Insert(_("Bearing"), devBEARING);
	aS.Insert(_("Sun bearing"), devSUN_BEARING);
	aS.Insert(_("Sun bearing shadowline"), devSUN_SHADOW);
	//aS.Insert(_("Bearing from Route"), devBEARING_FROM_ROUTE);
	Choice = new wxChoice(in, wxID_ANY, wxDefaultPosition, wxDefaultSize, aS, 0, wxDefaultValidator);
	Choice->SetSelection( devBEARING );
	Form->Add(Choice, 0, wxALL|wxEXPAND, gap);
	Form->AddSpacer(0);

	// The hint under the method, in the field column
	Form->AddSpacer(0);
	HintText = new wxStaticText(in, wxID_ANY, wxEmptyString);
	HintText->SetForegroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_GRAYTEXT));
	// Make room for the longest text, so the window keeps its size
	int hintHeight = 0;
	for ( int i = devBEARING; i <= devBEARING_FROM_ROUTE; i++ )
	{
		HintText->SetLabel( HintFor(i) );
		HintText->Wrap( DeviationFromDIP(this, 280) );
		hintHeight = wxMax( hintHeight, HintText->GetBestSize().y );
	}
	HintText->SetMinSize( wxSize(DeviationFromDIP(this, 280), hintHeight) );
	Form->Add(HintText, 0, wxLEFT|wxRIGHT|wxBOTTOM|wxEXPAND, gap);
	Form->AddSpacer(0);

	// Observation: when, the ship's course, and the bearing that was read
	AddHeading(_("Observation"));
	StaticText1 = AddLabel(_("Date/Time"));
	wxBoxSizer* WhenSizer = new wxBoxSizer(wxHORIZONTAL);
	DPickerCtrl = new wxDatePickerCtrl(in, wxID_ANY, wxDefaultDateTime, wxDefaultPosition, wxDefaultSize, wxDP_DEFAULT|wxDP_SHOWCENTURY, wxDefaultValidator);
	TPickerCtrl = new wxTimePickerCtrl(in, wxID_ANY, wxDefaultDateTime, wxDefaultPosition, wxDefaultSize, wxTP_DEFAULT, wxDefaultValidator);
	WhenSizer->Add(DPickerCtrl, 1, wxRIGHT|wxEXPAND, gap);
	WhenSizer->Add(TPickerCtrl, 1, wxEXPAND);
	Form->Add(WhenSizer, 0, wxALL|wxEXPAND, gap);
	Form->AddSpacer(0);

	// Numbers from 0 to 360, variation from -180 to 180
	// digits only and handle empty string as 0 by default.
	DegreesValidator  val_TB(&TB_value, false);
	DegreesValidator  val_CC(&CC_value, false);
	DegreesValidator  val_CB(&CB_value, false);
	DegreesValidator  val_VAR(&VAR_value, true);

	StaticText2 = AddLabel(_("Compass Course"));
	CompassCourseCtrl = new wxTextCtrl(in, wxID_ANY, _T("0"), wxDefaultPosition, wxDefaultSize, 0, val_CC);
	CompassCourseCtrl->SetMinSize( wxSize(fieldWidth, -1) );
	Form->Add(CompassCourseCtrl, 0, wxALL|wxEXPAND, gap);
	StaticText3 = AddUnit(degree);

	AddLabel(_("Measured as"));
	wxArrayString aSb;
	aSb.Insert(_("Compass bearing"), devCOMPASBEARING);
	aSb.Insert(_("Righthand bearing"), devRIGHTHANDBEARING);
	BearingChoice = new wxChoice (in, wxID_ANY, wxDefaultPosition, wxDefaultSize, aSb, 0, wxDefaultValidator);
	BearingChoice->SetSelection( 0);
	BearingChoice->SetToolTip(_("A righthand bearing is measured clockwise from the bow"));
	Form->Add(BearingChoice, 0, wxALL|wxEXPAND, gap);
	Form->AddSpacer(0);

	AddLabel(_("Bearing"));
	CompassBearingCtrl = new wxTextCtrl(in, wxID_ANY, _T("0"), wxDefaultPosition, wxDefaultSize, 0, val_CB);
	Form->Add(CompassBearingCtrl, 0, wxALL|wxEXPAND, gap);
	StaticText5 = AddUnit(degree);

	// Chart: the true direction of the same mark, and the variation
	AddHeading(_("Chart"));
	StaticText6 = AddLabel(_("True Bearing"));
	TrueBearingCtrl = new wxTextCtrl(in, wxID_ANY, _T("0"), wxDefaultPosition, wxDefaultSize, 0, val_TB);
	Form->Add(TrueBearingCtrl, 0, wxALL|wxEXPAND, gap);
	StaticText7 = AddUnit(degree);

	AddLabel(_("Variation"));
	VariationCtrl = new wxTextCtrl(in, wxID_ANY, _T("0"), wxDefaultPosition, wxDefaultSize, 0, val_VAR);
	VariationCtrl->SetToolTip(_("Negative if it is west"));
	Form->Add(VariationCtrl, 0, wxALL|wxEXPAND, gap);
	StaticText9 = AddUnit(degree);

	MainSizer->Add(Form, 0, wxALL|wxEXPAND, gap);

	// The result, set apart and large
	MainSizer->Add(new wxStaticLine(in), 0, wxLEFT|wxRIGHT|wxEXPAND, 2 * gap);
	wxBoxSizer* ResultSizer = new wxBoxSizer(wxHORIZONTAL);
	StaticText10= new wxStaticText(in, wxID_ANY, _("Deviation"));
	StaticText10->SetFont(headingFont);
	ResultSizer->Add(StaticText10, 0, wxALL|wxALIGN_CENTER_VERTICAL, gap);
	StaticText11= new wxStaticText(in, wxID_ANY, _T("0.0"));
	// The result stands out: larger than the dialog's own text, whatever its size
	StaticText11->SetFont(StaticText11->GetFont().Scaled(1.6f).Bold());
	ResultSizer->Add(StaticText11, 0, wxALL|wxALIGN_CENTER_VERTICAL, gap);
	ResultSizer->Add(new wxStaticText(in, wxID_ANY, degree), 0, wxTOP|wxBOTTOM|wxRIGHT|wxALIGN_CENTER_VERTICAL, gap);
	MainSizer->Add(ResultSizer, 0, wxALL|wxALIGN_CENTER_HORIZONTAL, gap);
	MainSizer->Add(new wxStaticLine(in), 0, wxLEFT|wxRIGHT|wxEXPAND, 2 * gap);

	// Remarks, over the whole width
	StaticText12 = new wxStaticText(in, wxID_ANY, _("Remarks"));
	StaticText12->SetFont(headingFont);
	MainSizer->Add(StaticText12, 0, wxLEFT|wxRIGHT|wxTOP, 2 * gap);
	RemarksCtr = new wxTextCtrl(in, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize, wxTE_MULTILINE, wxTextValidator(wxFILTER_NONE, &Remarks_value));
	RemarksCtr->SetMinSize( wxSize(-1, 3 * GetCharHeight() + 2 * gap) );
	MainSizer->Add(RemarksCtr, 1, wxALL|wxEXPAND, 2 * gap);

	wxStdDialogButtonSizer* StdDialogButtonSizer1 = new wxStdDialogButtonSizer();
	StdDialogButtonSizer1->AddButton(new wxButton(this, wxID_OK, wxEmptyString));
	StdDialogButtonSizer1->AddButton(new wxButton(this, wxID_CANCEL, wxEmptyString));
	wxButton* HelpBtn = new wxButton(this, wxID_HELP, wxEmptyString);
	HelpBtn->SetToolTip(_("What to enter, the formulas, and when to use a righthand bearing"));
	StdDialogButtonSizer1->AddButton(HelpBtn);
	StdDialogButtonSizer1->Realize();
	// Help at the left, OK and Cancel at the right
#ifndef OWN_TITLE_ROW
	MainSizer->Add(StdDialogButtonSizer1, 0, wxALL|wxEXPAND, 2 * gap);
#endif

	// wxQt (Android) gives the date and time pickers almost no height: they
	// showed as a thin line. Make them as high as the other fields.
	const int fieldHeight = wxMax(CompassCourseCtrl->GetBestSize().y, GetCharHeight() + DeviationFromDIP(this, 8));
	DPickerCtrl->SetMinSize(wxSize(wxMax(DPickerCtrl->GetBestSize().x, fieldWidth), wxMax(DPickerCtrl->GetBestSize().y, fieldHeight)));
	TPickerCtrl->SetMinSize(wxSize(wxMax(TPickerCtrl->GetBestSize().x, fieldWidth), wxMax(TPickerCtrl->GetBestSize().y, fieldHeight)));

#ifdef OWN_TITLE_ROW
	in->SetSizer(MainSizer);
	wxBoxSizer* Outer = new wxBoxSizer(wxVERTICAL);
	Outer->Add(Page, 1, wxEXPAND);
	Outer->Add(RowWithCorner(this, StdDialogButtonSizer1, 2 * gap, false), 0, wxEXPAND);
	SetSizerWithHeader(this, Outer);
	FitWithHeader(this, Page);
#else
	SetSizer(MainSizer);
	MainSizer->Fit(this);
	MainSizer->SetSizeHints(this);
	Layout();
#endif
    CopyMessObjToDlg();
    ShowHint();
    GPS_UpdateTime = 0;

    Choice->Bind(wxEVT_CHOICE, &BearingDlg::OnChoiseSelect, this);
    BearingChoice->Bind(wxEVT_CHOICE, &BearingDlg::OnTextCtrlEnter, this);
    CompassCourseCtrl->Bind(wxEVT_TEXT, &BearingDlg::OnNumberEdited, this);
    CompassBearingCtrl->Bind(wxEVT_TEXT, &BearingDlg::OnNumberEdited, this);
    TrueBearingCtrl->Bind(wxEVT_TEXT, &BearingDlg::OnNumberEdited, this);
    VariationCtrl->Bind(wxEVT_TEXT, &BearingDlg::OnNumberEdited, this);
    Bind(wxEVT_BUTTON, &BearingDlg::OnOKBtnClick, this, wxID_OK);
    Bind(wxEVT_BUTTON, &BearingDlg::OnHelpBtnClick, this, wxID_HELP);
    TPickerCtrl->Bind(wxEVT_TIME_CHANGED, &BearingDlg::OnTimeSelect, this);
    DPickerCtrl->Bind(wxEVT_DATE_CHANGED, &BearingDlg::OnTimeSelect, this);
	//*)
}

BearingDlg::~BearingDlg()
{
    // Never leave the global pointer aimed at a deleted dialog: incoming
    // NMEA and position data is sent through it.
    if ( B_Dlg == this ) B_Dlg = NULL;
}

// Give the focus back to the control that had it. FindFocus() is NULL whenever
// another program is active, and then there is nothing to restore.
static void RestoreFocus(wxWindow* w)
{
    if ( w && wxWindow::FindFocus() != w )
        w->SetFocus();
}

bool BearingDlg::Show(bool show)
{
    bool temp = wxDialog::Show(show);
    if ( show )
        StartUpdates();
    else
    {
        UpdateDeviation();
        UpdateFlag = false;
    }
    return temp;
}

int BearingDlg::ShowModal()
{
#ifdef __WXQT__
    // wxQt (Android) shows a modal dialog without Show() and without
    // InitDialog(): fill in the fields here, or they all show 0.
    InitDialog();
#endif
    // Where Show() is not used, start once the dialog is on the screen.
    CallAfter(&BearingDlg::StartUpdates);
    return wxDialog::ShowModal();
}

// Once, when the dialog is shown
void BearingDlg::StartUpdates()
{
    if ( UpdatesStarted ) return;
    UpdatesStarted = true;
    UpdateDeviation();
    // A stored bearing must not be overwritten with the present course and time.
    UpdateFlag = LiveUpdates; //Set updateflag after Textctr's are updated
    if ( UpdateFlag ) Dev_PI->DoRouteLegRequest();
}

// Called by InitDialog, when the dialog is shown
bool BearingDlg::TransferDataToWindow()
{
    const bool ok = wxDialog::TransferDataToWindow();
    if ( LiveUpdates )
    {
        // A new bearing starts empty: a 0 that nobody entered looks like a
        // direction, and gives a deviation that makes no sense.
        CompassCourseCtrl->ChangeValue(wxEmptyString);
        CompassBearingCtrl->ChangeValue(wxEmptyString);
        TrueBearingCtrl->ChangeValue(wxEmptyString);
        VariationCtrl->ChangeValue(wxEmptyString);
    }
    // The validators filled the fields, not the user
    VariationEdited = TrueBearingEdited = CompassBearingEdited = false;
    return ok;
}

wxString BearingDlg::HintFor(int methode)
{
    switch ( methode )
    {
        case devSUN_BEARING:
            return _("Take a bearing of the sun with the compass. Its true bearing is calculated from your position and the time.");
        case devSUN_SHADOW:
            return _("Read the direction of the shadow of the compass pin. The true bearing of the shadow is calculated from your position and the time.");
        case devBEARING_FROM_ROUTE:
            return _("Point the bow straight at the waypoint, also in current or wind. The true bearing to it comes from the active route.");
        default:
            return _("Take a bearing of a mark with the compass, and enter the true bearing of that mark from the chart.");
    }
}

void BearingDlg::ShowHint()
{
    HintText->SetLabel( HintFor(Choice->GetSelection()) );
    HintText->Wrap( DeviationFromDIP(this, 280) );
}

bool BearingDlg::IsRouteMethode()
{
    return Choice->GetSelection() == devBEARING_FROM_ROUTE;
}

void BearingDlg::OnChoiseSelect(wxCommandEvent& event)
{
    ShowHint();
    if ( LiveUpdates )
    {
        // The true bearing of the previous methode is not valid for this one
        if ( !TrueBearingEdited || Choice->GetSelection() != devBEARING )
            TrueBearingCtrl->ChangeValue(wxEmptyString);
        TrueBearingEdited = TrueBearingEdited && Choice->GetSelection() == devBEARING;
        if ( !CompassBearingEdited ) CompassBearingCtrl->ChangeValue(wxEmptyString);
        FillCompassBearing();
        if ( IsRouteMethode() ) Dev_PI->DoRouteLegRequest();
    }
    SetSunBearing(GetDateTime());
}
void BearingDlg::OnTimeSelect(wxDateEvent& event)
{
    if ( SettingTime ) return; // not by the user
    UpdateFlag = false; // keep the time that was entered
    SetSunBearing(GetDateTime());
}
void BearingDlg::OnTextCtrlEnter(wxCommandEvent& event)
{
    FillCompassBearing();
    UpdateDeviation();
    UpdateFlag = false; //Stop auto updating values from nmea after first edit
}

void BearingDlg::OnNumberEdited(wxCommandEvent& event)
{
    const wxObject* source = event.GetEventObject();
    if ( source == VariationCtrl ) VariationEdited = true;
    if ( source == TrueBearingCtrl ) TrueBearingEdited = true;
    if ( source == CompassBearingCtrl ) CompassBearingEdited = true;
    if ( source == CompassCourseCtrl ) FillCompassBearing();
    UpdateDeviation();
    // The course and the time of this moment belong to the bearing. Variation
    // and true bearing can still be filled in if they were not entered.
    UpdateFlag = false;
}

// When steering along the route, the mark is straight ahead
void BearingDlg::FillCompassBearing()
{
    if ( !LiveUpdates || CompassBearingEdited || !IsRouteMethode() ) return;
    if ( BearingChoice->GetSelection() == devRIGHTHANDBEARING )
        CompassBearingCtrl->ChangeValue( FromDirection(0.0) );
    else
        CompassBearingCtrl->ChangeValue( CompassCourseCtrl->GetValue() );
}

double BearingDlg::CompassBearingFrom(double bearing, double course)
{
    // A righthand bearing is measured clockwise from the bow.
    if ( BearingChoice->GetSelection() == devRIGHTHANDBEARING )
        bearing = fmod( bearing + course, 360.0 );
    return bearing;
}

void BearingDlg::UpdateDeviation()
{
    double tvalue, bvalue, vvalue, cvalue;

    if( ToNumber(TrueBearingCtrl, &tvalue) && ToNumber(CompassBearingCtrl, &bvalue)
        && ToNumber(VariationCtrl, &vvalue) && ToNumber(CompassCourseCtrl, &cvalue)
        && IsDirection(tvalue) && IsDirection(bvalue) && IsDirection(cvalue) && IsVariation(vvalue) )
    {
        DEV_value = DeviationFrom( tvalue, CompassBearingFrom(bvalue, cvalue), vvalue );
        StaticText11->SetLabel( FromNumber(DEV_value) );
    }
    else
        StaticText11->SetLabel( _T("---") );
}

double BearingDlg::DeviationFrom(double truebearing, double compassbearing, double variation)
{
    return LimitTo180( truebearing - compassbearing - variation );
}

void BearingDlg::OnOKBtnClick(wxCommandEvent& event)
{
    if ( !CheckInput() ) return;
    if ( Validate() && TransferDataFromWindow() )
    {
        const double dev = DeviationFrom( TB_value, CompassBearingFrom(CB_value, CC_value), VAR_value );
        if ( fabs(dev) > 30.0 )
        {
            const wxString question = wxString::Format(_("A deviation of %s degrees is very large. Please check:"), FromNumber(dev))
                + _T("\n\n- ") + _("True Bearing: the real direction of the mark, from the chart or the sun")
                + _T("\n- ") + _("Compass bearing: the direction of the same mark, read from the compass")
                + _T("\n- ") + _("Variation: negative if it is west")
                + _T("\n\n") + _("Do you want to keep this bearing?");
            if ( wxMessageBox(question, GetTitle(), wxYES_NO|wxNO_DEFAULT|wxICON_WARNING, this) != wxYES )
                return;
        }
        CopyDlgToMessObj();
        if ( IsModal() )
            EndModal(wxID_OK);
    }
    else
        wxMessageBox(_("Error Values entered are not valid"));
}

void BearingDlg::OnHelpBtnClick(wxCommandEvent& event)
{
    BearingHelpDlg help(this);
    help.ShowModal();
}

// Nothing may be left empty or be out of range
bool BearingDlg::CheckInput()
{
    wxTextCtrl* fields[] = { CompassCourseCtrl, CompassBearingCtrl, TrueBearingCtrl, VariationCtrl };
    const wxString names[] = { _("Compass Course"), BearingChoice->GetStringSelection(), _("True Bearing"), _("Variation") };
    wxString missing, wrong;
    wxTextCtrl* first = NULL;
    double value;
    for ( int i = 0; i < 4; i++ )
    {
        const bool number = ToNumber(fields[i], &value);
        const bool variation = fields[i] == VariationCtrl;
        if ( number && (variation ? IsVariation(value) : IsDirection(value)) ) continue;
        if ( first == NULL ) first = fields[i];
        if ( number )
            wrong += _T("\n- ") + names[i] + (variation ? _T(": -180 ... 180") : _T(": 0 ... 360"));
        else
            missing += _T("\n- ") + names[i];
    }
    if ( first == NULL ) return true;
    wxString message;
    if ( !missing.IsEmpty() ) message = _("Please fill in:") + missing;
    if ( !missing.IsEmpty() && !wrong.IsEmpty() ) message += _T("\n\n");
    if ( !wrong.IsEmpty() ) message += _("Error Values entered are not valid") + wrong;
    wxMessageBox(message, GetTitle(), wxOK|wxICON_INFORMATION, this);
    first->SetFocus();
    return false;
}

void BearingDlg::SetDateTime(wxDateTime dt)
{
    DT_value = dt;
    SettingTime = true;
    DPickerCtrl->SetValue(DT_value);
    TPickerCtrl->SetValue(DT_value);
    SettingTime = false;
    SetSunBearing( GetDateTime() );
}

wxDateTime BearingDlg::GetDateTime()
{
    wxDateTime returnval;
    returnval = DPickerCtrl->GetValue();
    returnval.SetHour( TPickerCtrl->GetValue().GetHour() );
    returnval.SetMinute( TPickerCtrl->GetValue().GetMinute() );
    returnval.SetSecond( TPickerCtrl->GetValue().GetSecond() );
    return returnval;
}
void BearingDlg::CopyDlgToMessObj () 
{
    localMesData->compasscourse = CC_value;
    localMesData->compassbearing = CompassBearingFrom(CB_value, CC_value);
    localMesData->truebearing = TB_value;
    localMesData->variation = VAR_value;
    // Not DEV_value: that one is only as recent as the last screen update.
    localMesData->deviation = DeviationFrom(TB_value, localMesData->compassbearing, VAR_value);
    localMesData->datetime = GetDateTime();
    localMesData->methode = wxMax(0, Choice->GetSelection());
    localMesData->MeassurementRemarks = Remarks_value;
}
void BearingDlg::CopyMessObjToDlg() 
{
    CC_value = localMesData->compasscourse ;
    CB_value = localMesData->compassbearing;
    TB_value = localMesData->truebearing;
    VAR_value =localMesData->variation;
    DEV_value =localMesData->deviation;
    if ( localMesData->methode == devBEARING_FROM_ROUTE )
        Choice->Append(_("Bearing from Route"));
    if ( localMesData->methode >= 0 && localMesData->methode < (int)Choice->GetCount() )
        Choice->SetSelection(localMesData->methode);
    // The pickers only: a stored sun bearing keeps its own true bearing.
    DPickerCtrl->SetValue( localMesData->datetime );
    TPickerCtrl->SetValue( localMesData->datetime );
    Remarks_value = localMesData->MeassurementRemarks;
}
void BearingDlg::SetPositionFix(PlugIn_Position_Fix_Ex &pfix)
{
    bool TempFlag = UpdateFlag;
    if (LiveUpdates && localMesData->lat > 90.0 && fabs(pfix.Lat) <= 90.0 && fabs(pfix.Lon) <= 180.0) // a new entry without position
    {
        localMesData->lat = pfix.Lat;
        localMesData->lon = pfix.Lon;
        if ( !TrueBearingEdited ) SetSunBearing(GetDateTime());
    }
    if ( LiveUpdates && !UpdateFlag && VariationCtrl->GetValue().IsEmpty() )
        GetMessageVariation(localMesData->lat, localMesData->lon);
    // Without the WMM plugin, use the variation that OpenCPN has
    if ( VariationCtrl->GetValue().IsEmpty() && IsVariation(pfix.Var) && pfix.Var != 0.0 )
        SetVariation(pfix.Var);
   
    if ( UpdateFlag)        
    {
        GetMessageVariation(localMesData->lat, localMesData->lon);
        Dev_PI->DoRouteLegRequest();
        
        if (GPS_UpdateTime <= 0) 
        {
            wxWindow *w = FindFocus(); // Remember wich control has focus
            
            SetDateTime(wxDateTime::Now());
            GPS_UpdateTime = 0;
            RestoreFocus(w);
        }
        else
            GPS_UpdateTime -= 1;
        
       
        UpdateFlag = TempFlag;    
    }    
}
void BearingDlg::SetNMEATimeFix(wxDateTime dt)
{
    bool TempFlag = UpdateFlag;
    if ( UpdateFlag){
        wxWindow *w = FindFocus(); // Remember wich control has focus
        wxTimeSpan timezone = dt - dt.ToUTC();
        SettingTime = true;
        TPickerCtrl->SetValue(dt.Add( timezone) );
        SettingTime = false;
        GPS_UpdateTime = 10;
        SetSunBearing(GetDateTime());
        RestoreFocus(w);
    }
    UpdateFlag = TempFlag;
    
}
void BearingDlg::SetSunBearing(wxDateTime t)
{
    bool TempFlag = UpdateFlag;
    wxWindow *w = FindFocus();
    const bool shadow = Choice->GetSelection() == devSUN_SHADOW;
    // Without a position the direction of the sun is not known
    if ( (shadow || Choice->GetSelection() == devSUN_BEARING) && fabs(localMesData->lat) <= 90.0 )
    {
        const double sun = SolarAzimuth( GetDateTime(), localMesData->lat, localMesData->lon );
        TrueBearingCtrl->ChangeValue( FromDirection(shadow ? limit_degrees(sun + 180) : sun) );
        TrueBearingEdited = false;
    }
    RestoreFocus(w);
    UpdateDeviation();
    UpdateFlag = TempFlag;
}

void BearingDlg::SetNMEAHeading(double hd)
{
    if ( !IsDirection(hd) ) return;
    bool TempFlag = UpdateFlag;
    
    if ( UpdateFlag){        
        wxWindow *w = FindFocus();
        CompassCourseCtrl->ChangeValue(FromDirection(hd));
        FillCompassBearing();
        RestoreFocus(w);
        UpdateDeviation();
    }
    UpdateFlag = TempFlag;
}

void BearingDlg::SetMessageVariation(wxString &message_id, wxString &message_body)
{
    //TODO check lat/lon to make sure it is our requested message and not  an otherone.
    double variation;
    if ( MessageNumber(message_body, _T("Decl"), &variation) )
        SetVariation( variation );
}

void BearingDlg::SetVariation(double variation)
{
    if ( !LiveUpdates || VariationEdited || !IsVariation(variation) ) return;
    VariationCtrl->ChangeValue( FromNumber(variation) );
    UpdateDeviation();
}
void BearingDlg::SetMessageRouteActiveLeg(wxString &message_id, wxString &message_body)
{
    // Also after an edit, if the true bearing of the route is still needed
    if ( UpdateFlag || (LiveUpdates && IsRouteMethode() && TrueBearingCtrl->GetValue().IsEmpty()) ){
        // Error, or no bearing, means no active route available. OpenCPN sends a
        // list with one item, older versions sent only the item: this reads both.
        double bearing = 0.0;
        wxString compact = message_body;
        compact.Replace(_T(" "), wxEmptyString);
        if ( compact.Contains(_T("\"error\":true")) || !MessageNumber(message_body, _T("bearing"), &bearing) )
        {
            if (Choice != NULL)          // then we remove the option from the choice control
                if(Choice->GetCount() > devBEARING_FROM_ROUTE )
                {
                    if ( Choice->GetSelection() == devBEARING_FROM_ROUTE )
                    {
                        Choice->SetSelection(devBEARING);
                        ShowHint();
                        if ( !TrueBearingEdited ) TrueBearingCtrl->ChangeValue(wxEmptyString);
                        UpdateDeviation();
                    }
                    Choice->Delete(devBEARING_FROM_ROUTE);
                }
        }
        else // no error so there is an active route
        {
            if (Choice != NULL)
            {
                //If there was no active route choice available make it and select it.
                if (Choice->GetCount() <= devBEARING_FROM_ROUTE )
                {
                    Choice->Insert(_("Bearing from Route"), devBEARING_FROM_ROUTE);
                    Choice->SetSelection(devBEARING_FROM_ROUTE);
                    ShowHint();
                    FillCompassBearing();
                }

                if ( IsRouteMethode() && !TrueBearingEdited )
                {
                    TrueBearingCtrl->ChangeValue( FromDirection(bearing) );
                    UpdateDeviation();
                }
            }   
        }
    }   
}
void BearingDlg::GetMessageVariation(double lat, double lon)
{
    if ( (fabs(lat) < 90.0) && (fabs(lon) <= 180.0)  ) //valid position
    {        
        // Not with wxJSONWriter: that writes a decimal comma in some languages,
        // and then the WMM plugin can not read the position.
        const wxDateTime now = GetDateTime();
        wxString message = _T("{\"Lat\":") + wxString::FromCDouble(lat, 6)
            + _T(",\"Lon\":") + wxString::FromCDouble(lon, 6)
            + wxString::Format(_T(",\"Year\":%d,\"Month\":%d,\"Day\":%d}"),
                now.GetYear(), (int)now.GetMonth() + 1, (int)now.GetDay()); // wx counts months from 0, WMM from 1
        SendPluginMessage( _T("WMM_VARIATION_REQUEST"), message );
    }
}

