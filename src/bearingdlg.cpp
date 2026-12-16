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
#include <wx/math.h>
#include <wx/numformatter.h>
#include "DpiCompat.h"
#include "deviation_pi.h"

BearingDlg* B_Dlg;

// The validators use the decimal separator of the language, which is not always
// the one that wxString::Format and ToDouble use. So use what they use.
static bool ToNumber(const wxTextCtrl* ctrl, double* value)
{
    const wxString text = ctrl->GetValue().Strip(wxString::both);
    return !text.IsEmpty() && (wxNumberFormatter::FromString(text, value) || text.ToCDouble(value));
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

// Compass directions are written with three digits
static wxString FromDirection(double value)
{
    wxString text = FromNumber(value);
    while ( value >= 0 && text.Length() < 5 ) text = _T("0") + text;
    return text;
}
extern deviation_pi* Dev_PI;

BEGIN_EVENT_TABLE(BearingDlg,wxDialog)
	//(*EventTable(BearingDlg)
	//*)
END_EVENT_TABLE()
//(*IdInit(BearingDlg)
const long BearingDlg::ID_CHOICE = wxNewId();
const long BearingDlg::ID_STATICTEXT1 = wxNewId();
const long BearingDlg::ID_DATEPICKERCTRL = wxNewId();
const long BearingDlg::ID_TIMEPICKERCTRL = wxNewId();
const long BearingDlg::ID_STATICTEXT2 = wxNewId();
const long BearingDlg::ID_TBCTRL = wxNewId();
const long BearingDlg::ID_CBCTRL = wxNewId();
const long BearingDlg::ID_CCCTRL = wxNewId();
const long BearingDlg::ID_STATICTEXT7 = wxNewId();
const long BearingDlg::ID_STATICTEXT5 = wxNewId();
const long BearingDlg::ID_STATICTEXT3 = wxNewId();
const long BearingDlg::ID_STATICTEXT6 = wxNewId();
const long BearingDlg::ID_STATICTEXT4 = wxNewId();
const long BearingDlg::ID_STATICTEXT8 = wxNewId();
const long BearingDlg::ID_STATICTEXT9 = wxNewId();
const long BearingDlg::ID_STATICTEXT10 = wxNewId();
const long BearingDlg::ID_STATICTEXT11 = wxNewId();
const long BearingDlg::ID_VARCTRL =  wxNewId();
const long BearingDlg::ID_REMARKSCTRL =  wxNewId();
//*)

BearingDlg::BearingDlg(wxWindow* parent, Meassurement* Mess, wxWindowID id,const wxPoint& pos,const wxSize& size, bool liveUpdates )
{
    //(*Initialize(BearingDlg)
    localMesData = Mess;
    LiveUpdates = liveUpdates;
    UpdateFlag = false;
    VariationEdited = TrueBearingEdited = CompassBearingEdited = SettingTime = false;
    DEV_value = Mess->deviation;
    Remarks_value = wxEmptyString;
	wxFlexGridSizer* FlexGridSizer1;
	wxGridBagSizer* GridBagSizer1;
	wxStdDialogButtonSizer* StdDialogButtonSizer1;
	wxStaticBoxSizer* StaticBoxSizer1;

	Create(parent, id, _("Bearing"), wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE, _T("id"));
	FlexGridSizer1 = new wxFlexGridSizer(0, 1, 0, 0);
	StaticBoxSizer1 = new wxStaticBoxSizer(wxHORIZONTAL, this, _("Methode"));
    wxArrayString aS;
    aS.Insert(_("Bearing"), devBEARING);
    aS.Insert(_("Sun bearing"), devSUN_BEARING);
    aS.Insert(_("Sun bearing shadowline"), devSUN_SHADOW);
    //aS.Insert(_("Bearing from Route"), devBEARING_FROM_ROUTE);
    
    Choice = new wxChoice (this, ID_CHOICE, wxDefaultPosition, wxDefaultSize, aS, 0, wxDefaultValidator, _T("ID_CHOICE"));
 	Choice->SetSelection( devBEARING );
	StaticBoxSizer1->Add(Choice, 1, wxALL|wxEXPAND, 5);
	FlexGridSizer1->Add(StaticBoxSizer1, 1, wxALL|wxEXPAND, 5);
    HintText = new wxStaticText(this, wxID_ANY, wxEmptyString);
    // Make room for the longest text, so the window keeps its size
    int hintHeight = 0;
    for ( int i = devBEARING; i <= devBEARING_FROM_ROUTE; i++ )
    {
        HintText->SetLabel( HintFor(i) );
        HintText->Wrap( DeviationFromDIP(this, 320) );
        hintHeight = wxMax( hintHeight, HintText->GetBestSize().y );
    }
    HintText->SetMinSize( wxSize(DeviationFromDIP(this, 320), hintHeight) );
    FlexGridSizer1->Add(HintText, 0, wxLEFT|wxRIGHT|wxEXPAND, 10);
	GridBagSizer1 = new wxGridBagSizer(0, 0);
	GridBagSizer1->AddGrowableCol(0);
	GridBagSizer1->AddGrowableRow(5);
	StaticText1 = new wxStaticText(this, ID_STATICTEXT1, _("Date/Time"), wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT1"));
	GridBagSizer1->Add(StaticText1, wxGBPosition(0, 0), wxDefaultSpan, wxALL|wxALIGN_CENTER_VERTICAL, 5);
	DPickerCtrl = new wxDatePickerCtrl(this, ID_DATEPICKERCTRL, wxDefaultDateTime, wxDefaultPosition, wxDefaultSize, wxDP_DEFAULT|wxDP_SHOWCENTURY, wxDefaultValidator, _T("ID_DATEPICKERCTRL"));
	GridBagSizer1->Add(DPickerCtrl, wxGBPosition(0, 1), wxDefaultSpan, wxALL|wxALIGN_CENTER_VERTICAL, 5);
	TPickerCtrl = new wxTimePickerCtrl(this, ID_TIMEPICKERCTRL, wxDefaultDateTime, wxDefaultPosition, wxDefaultSize, wxTP_DEFAULT, wxDefaultValidator, _T("ID_TIMEPICKERCTRL"));
	GridBagSizer1->Add(TPickerCtrl, wxGBPosition(0, 2), wxDefaultSpan, wxALL|wxALIGN_CENTER_VERTICAL, 5);
	wxArrayString aSb;
    aSb.Insert(_("Compass bearing"), devCOMPASBEARING);
    aSb.Insert(_("Righthand bearing"), devRIGHTHANDBEARING);
    BearingChoice = new wxChoice (this, wxID_ANY, wxDefaultPosition, wxDefaultSize, aSb, 0, wxDefaultValidator, _T("ID_BEARINGCHOICE"));
    BearingChoice->SetSelection( 0);    
	GridBagSizer1->Add(BearingChoice, wxGBPosition(2, 0), wxDefaultSpan, wxALL|wxEXPAND, 5);
    
    StaticText2 = new wxStaticText(this, ID_STATICTEXT2, _("Compass Course"), wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT2"));
	GridBagSizer1->Add(StaticText2, wxGBPosition(1, 0), wxDefaultSpan, wxALL|wxALIGN_CENTER_VERTICAL, 5);
        // Allow floating point numbers from 0 to 360 with 1 decimal
        // digits only and handle empty string as 0 by default.
    wxFloatingPointValidator<float>  val_TB(1, &TB_value );
        val_TB.SetRange(0, 360);
    wxFloatingPointValidator<float>  val_CC(1, &CC_value );
        val_CC.SetRange(0, 360);
    CompassCourseCtrl = new wxTextCtrl(this, ID_CCCTRL, _T("0"), wxDefaultPosition, wxDefaultSize, 0, val_CC, _T("ID_CCCTRL"));
    GridBagSizer1->Add(CompassCourseCtrl, wxGBPosition(1, 1), wxDefaultSpan, wxALL|wxEXPAND, 5);
	TrueBearingCtrl = new wxTextCtrl(this, ID_TBCTRL, _T("0"), wxDefaultPosition, wxDefaultSize, 0, val_TB, _T("ID_TBCTRL"));
	GridBagSizer1->Add(TrueBearingCtrl, wxGBPosition(3, 1), wxDefaultSpan, wxALL|wxEXPAND, 5);
    wxFloatingPointValidator<float>  val_CB(1, &CB_value );
        val_CB.SetRange(0, 360);
	CompassBearingCtrl = new wxTextCtrl(this, ID_CBCTRL, _T("0"), wxDefaultPosition, wxDefaultSize, 0, val_CB, _T("ID_CBCTRL"));
	GridBagSizer1->Add(CompassBearingCtrl, wxGBPosition(2, 1), wxDefaultSpan, wxALL|wxEXPAND, 5);
    
	
    
    StaticText9 = new wxStaticText(this, ID_STATICTEXT9, _("Variation"), wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT9"));
	GridBagSizer1->Add(StaticText9, wxGBPosition(4, 0), wxDefaultSpan, wxALL|wxALIGN_CENTER_VERTICAL, 5);
    wxFloatingPointValidator<float>  val_VAR(1, &VAR_value );
        val_VAR.SetRange(-180, 180);
	VariationCtrl = new wxTextCtrl(this, ID_VARCTRL, _T("0"), wxDefaultPosition, wxDefaultSize, 0, val_VAR, _T("ID_VARCTRL"));
    GridBagSizer1->Add(VariationCtrl, wxGBPosition(4, 1), wxDefaultSpan, wxALL|wxEXPAND, 5);
    StaticText9 = new wxStaticText(this, ID_STATICTEXT8, _T("\u00B0"), wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT8"));
	GridBagSizer1->Add(StaticText9, wxGBPosition(4, 2), wxDefaultSpan, wxALL|wxALIGN_CENTER_VERTICAL, 5);
    StaticText10= new wxStaticText(this, ID_STATICTEXT10, _("Deviation"), wxDefaultPosition,wxDefaultSize, 0, _T("ID_STATICTEXT10"));
	GridBagSizer1->Add(StaticText10, wxGBPosition(5, 0), wxDefaultSpan, wxALL|wxALIGN_CENTER_VERTICAL, 5);
	StaticText11= new wxStaticText(this, ID_STATICTEXT11, _T("0.0"), wxDefaultPosition,wxDefaultSize, 0, _T("ID_STATICTEXT11"));
	GridBagSizer1->Add(StaticText11, wxGBPosition(5, 1), wxGBSpan(1, 2), wxALL|wxALIGN_CENTER_VERTICAL, 5);
    
    wxFont StaticText11Font = wxSystemSettings::GetFont(wxSYS_DEFAULT_GUI_FONT);
    StaticText11Font.SetPointSize(15);
    StaticText11Font.SetWeight(wxFONTWEIGHT_BOLD );
    StaticText11->SetFont(StaticText11Font);
    
	StaticText7 = new wxStaticText(this, ID_STATICTEXT7, _T("\u00B0"), wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT7"));
	GridBagSizer1->Add(StaticText7, wxGBPosition(3, 2), wxDefaultSpan, wxALL|wxALIGN_CENTER_VERTICAL, 5);
	StaticText5 = new wxStaticText(this, ID_STATICTEXT5, _T("\u00B0"), wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT5"));
	GridBagSizer1->Add(StaticText5, wxGBPosition(2, 2), wxDefaultSpan, wxALL|wxALIGN_CENTER_VERTICAL, 5);
	StaticText3 = new wxStaticText(this, ID_STATICTEXT3, _T("\u00B0"), wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT3"));
	GridBagSizer1->Add(StaticText3, wxGBPosition(1, 2), wxDefaultSpan, wxALL|wxALIGN_CENTER_VERTICAL, 5);
	StaticText6 = new wxStaticText(this, ID_STATICTEXT6, _("True Bearing"), wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT6"));
	GridBagSizer1->Add(StaticText6, wxGBPosition(3, 0), wxDefaultSpan, wxALL|wxALIGN_CENTER_VERTICAL, 5);
    
    StaticText12 = new wxStaticText(this, ID_STATICTEXT6, _("Remarks"), wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT6"));
	GridBagSizer1->Add(StaticText12, wxGBPosition(6, 0), wxDefaultSpan, wxALL|wxALIGN_CENTER_VERTICAL, 5);
    
    RemarksCtr = new wxTextCtrl(this, ID_REMARKSCTRL, wxEmptyString, wxDefaultPosition, wxDefaultSize, wxTE_MULTILINE, wxTextValidator(wxFILTER_NONE, &Remarks_value), _T("ID_REMARKSCTRL"));
    GridBagSizer1->Add(RemarksCtr, wxGBPosition(6, 1),  wxGBSpan(1, 2), wxALL|wxEXPAND, 5);
    
	StdDialogButtonSizer1 = new wxStdDialogButtonSizer();
	StdDialogButtonSizer1->AddButton(new wxButton(this, wxID_OK, wxEmptyString));
	StdDialogButtonSizer1->AddButton(new wxButton(this, wxID_CANCEL, wxEmptyString));
	StdDialogButtonSizer1->Realize();
    
        GridBagSizer1->Add(StdDialogButtonSizer1, wxGBPosition(7, 1), wxGBSpan(1, 2), wxALL|wxEXPAND, 5);
    
	FlexGridSizer1->Add(GridBagSizer1, 1, wxALL|wxEXPAND, 5);
	SetSizer(FlexGridSizer1);
    FlexGridSizer1->Fit(this);
    FlexGridSizer1->SetSizeHints(this);
	Layout();
    CopyMessObjToDlg();
    ShowHint();
    GPS_UpdateTime = 0;

    Connect(ID_CHOICE,wxEVT_COMMAND_CHOICE_SELECTED,(wxObjectEventFunction)&BearingDlg::OnChoiseSelect);
    Connect(BearingChoice->GetId(),wxEVT_COMMAND_CHOICE_SELECTED,(wxObjectEventFunction)&BearingDlg::OnTextCtrlEnter);
    //Connect(wxID_ANY,wxEVT_CLOSE_WINDOW,(wxObjectEventFunction)&BearingDlg::OnClose);
    Connect(ID_CCCTRL,wxEVT_COMMAND_TEXT_UPDATED,(wxObjectEventFunction)&BearingDlg::OnNumberEdited);
    Connect(ID_CBCTRL,wxEVT_COMMAND_TEXT_UPDATED,(wxObjectEventFunction)&BearingDlg::OnNumberEdited);
    Connect(ID_TBCTRL,wxEVT_COMMAND_TEXT_UPDATED,(wxObjectEventFunction)&BearingDlg::OnNumberEdited);
    Connect(ID_VARCTRL,wxEVT_COMMAND_TEXT_UPDATED,(wxObjectEventFunction)&BearingDlg::OnNumberEdited);
    Connect(wxID_OK,wxEVT_COMMAND_BUTTON_CLICKED,(wxObjectEventFunction)&BearingDlg::OnOKBtnClick);
    Connect(ID_TIMEPICKERCTRL,wxEVT_TIME_CHANGED,(wxObjectEventFunction)&BearingDlg::OnTimeSelect);
    Connect(ID_DATEPICKERCTRL,wxEVT_DATE_CHANGED,(wxObjectEventFunction)&BearingDlg::OnTimeSelect);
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
    UpdateDeviation();
    // A stored bearing must not be overwritten with the present course and time.
    UpdateFlag = show && LiveUpdates; //Set updateflag after Textctr's are updated
    if ( UpdateFlag ) Dev_PI->DoRouteLegRequest();
    return temp;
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
    HintText->Wrap( DeviationFromDIP(this, 320) );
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
void BearingDlg::OnTimeSelect(wxCommandEvent& event)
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
    const int id = event.GetId();
    if ( id == ID_VARCTRL ) VariationEdited = true;
    if ( id == ID_TBCTRL ) TrueBearingEdited = true;
    if ( id == ID_CBCTRL ) CompassBearingEdited = true;
    if ( id == ID_CCCTRL ) FillCompassBearing();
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
        && ToNumber(VariationCtrl, &vvalue) && ToNumber(CompassCourseCtrl, &cvalue) )
    {
        DEV_value = DeviationFrom( tvalue, CompassBearingFrom(bvalue, cvalue), vvalue );
        StaticText11->SetLabel( FromNumber(DEV_value) );
    }
    else
        StaticText11->SetLabel( _T("---") );
}

double BearingDlg::DeviationFrom(double truebearing, double compassbearing, double variation)
{
    double dev = truebearing - compassbearing - variation;
    while ( dev < -180 ) dev += 360;
    while ( dev > 180 ) dev -= 360;
    return dev;
}
void BearingDlg::OnClose(wxCloseEvent& event)
{
    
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

// Nothing may be left empty
bool BearingDlg::CheckInput()
{
    wxTextCtrl* fields[] = { CompassCourseCtrl, CompassBearingCtrl, TrueBearingCtrl, VariationCtrl };
    const wxString names[] = { _("Compass Course"), BearingChoice->GetStringSelection(), _("True Bearing"), _("Variation") };
    wxString missing;
    wxTextCtrl* first = NULL;
    double value;
    for ( int i = 0; i < 4; i++ )
    {
        if ( ToNumber(fields[i], &value) ) continue;
        if ( first == NULL ) first = fields[i];
        missing += _T("\n- ") + names[i];
    }
    if ( first == NULL ) return true;
    wxMessageBox(_("Please fill in:") + missing, GetTitle(), wxOK|wxICON_INFORMATION, this);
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
    if ( VariationCtrl->GetValue().IsEmpty() && !wxIsNaN(pfix.Var) && pfix.Var != 0.0 )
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
    if ( !LiveUpdates || VariationEdited || fabs(variation) > 180.0 ) return;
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

