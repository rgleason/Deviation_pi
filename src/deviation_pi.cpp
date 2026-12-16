/******************************************************************************
 * $Id: deviation_pi.cpp,v 1.0 2011/02/26 01:54:37 nohal Exp $
 *
 * Project:  OpenCPN
 * Purpose:  Deviation Plugin
 * Author:   Pavel Kalian
 *
 ***************************************************************************
 *   Copyright (C) 2011 by Pavel Kalian   *
 *   $EMAIL$   *
 *                                                 *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                         *
 *                                                 *
 *   This program is distributed in the hope that it will be useful,     *
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of      *
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the       *
 *   GNU General Public License for more details.                  *
 *                                                 *
 *   You should have received a copy of the GNU General Public License     *
 *   along with this program; if not, write to the                 *
 *   Free Software Foundation, Inc.,                           *
 *   51 Franklin Street, Fifth Floor, Boston, MA 02110-1301,  USA.         *
 ***************************************************************************
 */


#include "wx/wxprec.h"

#ifndef  WX_PRECOMP
  #include "wx/wx.h"
#endif //precompiled headers

#include <wx/stdpaths.h>

#include <wx/filename.h>
#include <wx/intl.h>
#include <wx/imaglist.h>
#include <wx/renderer.h>
#include <wx/sstream.h>
#include <math.h> 
#include <stdio.h>      /* printf */
#include <string.h>
#include <wx/math.h>
#include <vector>

#include "deviation_pi.h"
#include "bearingdlg.h"
#include "readwritexml.h"
#include "SharedStuff.h"
#include "spa.h"
#include "printing.h"
#include "icons.h"
#include "DpiCompat.h"

using namespace std;

deviation_pi* Dev_PI;
extern BearingDlg* B_Dlg;
CompasDev1Dialog* m_CompasDevListDlg;
// Global print data, to remember settings during the session
extern wxPrintData *g_printData;
extern wxPageSetupDialogData* g_pageSetupData;


//helper functions
enum wxbuildinfoformat {
    short_f, long_f };

wxString wxbuildinfo(wxbuildinfoformat format)
{
    wxString wxbuild(wxVERSION_STRING);

    if (format == long_f )
    {
#if defined(__WXMSW__)
        wxbuild << _T("-Windows");
#elif defined(__UNIX__)
        wxbuild << _T("-Linux");
#endif

#if wxUSE_UNICODE
        wxbuild << _T("-Unicode build");
#else
        wxbuild << _T("-ANSI build");
#endif // wxUSE_UNICODE
    }

    return wxbuild;
}

void DeviationLogMessage1(wxString s) { wxLogMessage(_T("Deviation_pi: ") + s); }
extern "C" void DeviationLogMessage(const char *s) { DeviationLogMessage1(wxString::FromAscii(s)); }



// the class factories, used to create and destroy instances of the PlugIn

extern "C" DECL_EXP opencpn_plugin* create_pi(void *ppimgr)
{
    return new deviation_pi(ppimgr);
}

extern "C" DECL_EXP void destroy_pi(opencpn_plugin* p)
{
    delete p;
}

//---------------------------------------------------------------------------------------------------------
//
//    Deviation PlugIn Implementation
//
//---------------------------------------------------------------------------------------------------------

#include "icons.h"

//---------------------------------------------------------------------------------------------------------
//
//        PlugIn initialization and de-init
//
//---------------------------------------------------------------------------------------------------------

deviation_pi::deviation_pi(void *ppimgr)
    : opencpn_plugin_118(ppimgr)
{
    // Create the PlugIn icons
    initialize_images();

    aCompass = NULL;
    m_parent_window = NULL;
    m_pconfig = NULL;
    i_ShowLiveIcon = 0;
    i_leftclick_dev_tool_id = -1;
    g_var = NAN; // unknown until the first position fix that has it
    mHdm = NAN;
    m_scale = 0;
}

int deviation_pi::Init(void)
{
    AddLocaleCatalog( PLUGIN_CATALOG_NAME );

    Dev_PI = this;
    B_Dlg = NULL; 
    m_CompasDevListDlg = NULL;
    //    Get a pointer to the opencpn display canvas, to use as a parent for the POI Manager dialog
    m_parent_window = GetOCPNCanvasWindow();
    
//     //    Get a pointer to the opencpn configuration object
     m_pconfig = GetOCPNConfigObject();
// 
//     //    And load the configuration items
     LoadConfig();

     m_LastValue = wxEmptyString;
     mPriDateTime = 99;
     mPriHeadingM = 99;
 

    int ret_flag =  (
    WANTS_CURSOR_LATLON     |
    WANTS_TOOLBAR_CALLBACK  |
    WANTS_NMEA_SENTENCES    |
    WANTS_NMEA_EVENTS       |
    WANTS_PREFERENCES       |
    WANTS_CONFIG          |
    WANTS_PLUGIN_MESSAGING 
    );
    b_ShowIcon = true;
    if( aCompass->data->ShowToolbarBtn ){
    //    This PlugIn needs a toolbar icon, so request its insertion
        i_leftclick_dev_tool_id  = InsertPlugInTool(_T(""), _img_deviation,
            _img_deviation, wxITEM_NORMAL,
            _("Deviation"), _T(""), NULL, Deviation_TOOL_POSITION, 0, this);
        
        SetIconType();          // SVGs allowed if not showing live icon
        ret_flag |= INSTALLS_TOOLBAR_TOOL;
    }

    return ret_flag;
}

bool deviation_pi::DeInit(void)
{
    SaveConfig();
    delete m_CompasDevListDlg; // its destructor clears the pointer
    if ( i_leftclick_dev_tool_id != -1 )
        RemovePlugInTool(i_leftclick_dev_tool_id);
    i_leftclick_dev_tool_id = -1;
    delete aCompass;
    aCompass = NULL;
    return true;
}

int deviation_pi::GetAPIVersionMajor() { return  OCPN_API_VERSION_MAJOR; }
int deviation_pi::GetAPIVersionMinor() { return OCPN_API_VERSION_MINOR; }
int deviation_pi::GetPlugInVersionMajor() { return PLUGIN_VERSION_MAJOR; }
int deviation_pi::GetPlugInVersionMinor() { return PLUGIN_VERSION_MINOR; }
int deviation_pi::GetPlugInVersionPatch() { return PLUGIN_VERSION_PATCH; }
int deviation_pi::GetPlugInVersionPost() { return PLUGIN_VERSION_TWEAK; }

wxBitmap *deviation_pi::GetPlugInBitmap() {  return _img_deviation_pi; }
wxString deviation_pi::GetCommonName() { return _T(PLUGIN_COMMON_NAME); }
wxString deviation_pi::GetShortDescription() { return _T( PLUGIN_SHORT_DESCRIPTION); }
wxString deviation_pi::GetLongDescription() { return _T(PLUGIN_LONG_DESCRIPTION); }

void deviation_pi::SetCursorLatLon(double lat, double lon)
{

}

int deviation_pi::GetToolbarToolCount(void)
{
    return 1;
}

void deviation_pi::SetColorScheme(PI_ColorScheme cs)
{
    if (NULL == m_CompasDevListDlg)
        return;
    DimeWindow(m_CompasDevListDlg);
}

// OpenCPN prefers an SVG over a bitmap, so the SVG has to be removed while the
// live icon, which is a bitmap with the deviation in it, is shown.
void deviation_pi::SetIconType()
{
    if ( i_leftclick_dev_tool_id == -1 )
        return;
    m_LastValue.Empty();
    if( i_ShowLiveIcon ){
        SetToolbarToolBitmapsSVG(i_leftclick_dev_tool_id, _T(""), _T(""), _T(""));
    }
    else{
        SetToolbarToolBitmaps(i_leftclick_dev_tool_id, _img_deviation, _img_deviation);
        if ( wxFileExists(m_iconFile) )
            SetToolbarToolBitmapsSVG(i_leftclick_dev_tool_id, m_iconFile, m_iconFile, m_iconFile);
    }    
}


void deviation_pi::RearrangeWindow()
{
}

void deviation_pi::OnToolbarToolCallback(int id)
{
    if(NULL == m_CompasDevListDlg)
    {
        m_CompasDevListDlg = new CompasDev1Dialog(m_parent_window, 
            aCompass->data->shipsname + _T("  ") + aCompass->data->compassname,
            aCompass->data );
        m_CompasDevListDlg->Show();
        // After this click has been handled, the list is visible then
        if ( !aCompass->data->HasName() )
            m_CompasDevListDlg->CallAfter( &CompasDev1Dialog::AskForName );
    }
    else if ( m_CompasDevListDlg->IsShown() )
    {
        m_CompasDevListDlg->Show(false);
        m_CompasDevListDlg->Destroy();
        m_CompasDevListDlg = NULL;
    }     
}


void deviation_pi::SetPositionFixEx(PlugIn_Position_Fix_Ex &pfix)
{
    if ( !wxIsNaN(pfix.Var) )
        g_var = pfix.Var;
    if ( B_Dlg != NULL )
        B_Dlg->SetPositionFix(pfix);
    if ( i_ShowLiveIcon && --i_ShowLiveIcon == 0 )
        SetIconType(); // no heading received for a while
}

//Demo implementation of response mechanism
void deviation_pi::SetPluginMessage(wxString &message_id, wxString &message_body)
{
    if ( aCompass == NULL ) return;
    wxJSONReader r;
    wxJSONValue v;
    r.Parse(message_body, &v);
    if(message_id == _T("TRUEHEADING_REQUEST"))
    {
        
        double CompasCourse = v[_T("HdgC")].AsDouble();
        SendTrueCourse(CompasCourse);
    }
    else if(message_id == _T("CURRENT_DEVIATION_REQUEST"))
    {
        SendDeviation();
    }
    else if(message_id == _T("DEVIATION_AT_CC_REQUEST"))
    {
        SendDeviationAt(0.0);
    }
    else if(message_id == _T("WMM_VARIATION"))
    {
        //Forward to BearingDlg
        if( B_Dlg != NULL )
            B_Dlg->SetMessageVariation( message_id, message_body );
    }
    else if(message_id == _T("OCPN_ACTIVE_ROUTELEG_RESPONSE"))
    {
        //Forward to BearingDlg
        if( B_Dlg != NULL )
            B_Dlg->SetMessageRouteActiveLeg( message_id, message_body );


    }
    
}

void deviation_pi::DoRouteLegRequest()
{
    wxJSONValue v;
    v[_T("Test")] = _T("test");
        RequestPluginMessage( _T("OCPN_ACTIVE_ROUTELEG_REQUEST"), v);  
}

void deviation_pi::SendTrueCourse(double CompasCourse)
{
    wxJSONValue v;
    v[_T("Decl")] = aCompass->data->getDeviation(CompasCourse);
    //v[_T("Decldot")] = x - abs(x);    
//     v[_T("Decl")] = m_boatVariation.Decl;
//     v[_T("Decldot")] = m_boatVariation.Decldot;
//     v[_T("F")] = m_boatVariation.F;
//     v[_T("Fdot")] = m_boatVariation.Fdot;
//     v[_T("GV")] = m_boatVariation.GV;
//     v[_T("GVdot")] = m_boatVariation.GVdot;
//     v[_T("H")] = m_boatVariation.H;
//     v[_T("Hdot")] = m_boatVariation.Hdot;
//     v[_T("Incl")] = m_boatVariation.Incl;
//     v[_T("Incldot")] = m_boatVariation.Incldot;
//     v[_T("X")] = m_boatVariation.X;
//     v[_T("Xdot")] = m_boatVariation.Xdot;
//     v[_T("Y")] = m_boatVariation.Y;
//     v[_T("Ydot")] = m_boatVariation.Ydot;
//     v[_T("Z")] = m_boatVariation.Z;
//     v[_T("Zdot")] = m_boatVariation.Zdot;
    wxJSONWriter w;
    wxString out;
    w.Write(v, out);
    SendPluginMessage(wxString(_T("WMM_VARIATION_BOAT")), out);

}
void deviation_pi::RequestPluginMessage(wxString MessageID, wxJSONValue message)
{
    wxJSONWriter w;
    wxString out;
    w.Write(message, out);
    SendPluginMessage(wxString(MessageID), out);    
}
void deviation_pi::SendDeviation()
{}
void deviation_pi::SendDeviationAt(double CompasCourse)
{}

void deviation_pi::SetNMEASentence(wxString &sentence)
{
    if ( aCompass == NULL ) return; // not initialized, or already closed
    m_NMEA0183 << sentence;
    if( m_NMEA0183.PreParse() ) 
    {
        if( m_NMEA0183.LastSentenceIDReceived == _T("GGA") ) {
            if( m_NMEA0183.Parse() ) {
                if( m_NMEA0183.Gga.GPSQuality > 0 ) {
                    if( mPriDateTime >= 4 ) {
                        mPriDateTime = 4;                        
                        if ( B_Dlg != NULL ){
                            mUTCDateTime = wxDateTime();
                            mUTCDateTime.ParseFormat( m_NMEA0183.Gga.UTCTime.c_str(), _T("%H%M%S") );
                            if ( mUTCDateTime.IsValid() )
                                B_Dlg->SetNMEATimeFix( mUTCDateTime );
                        }
                    }
                }
            }
        }
        else if( m_NMEA0183.LastSentenceIDReceived == _T("GLL") ) {
            if( m_NMEA0183.Parse() ) {
                if( m_NMEA0183.Gll.IsDataValid == NTrue ) {
                    if( mPriDateTime >= 5 ) {
                        mPriDateTime = 5;
                        if ( B_Dlg != NULL ){
                            mUTCDateTime = wxDateTime();
                            mUTCDateTime.ParseFormat( m_NMEA0183.Gll.UTCTime.c_str(), _T("%H%M%S") );
                            if ( mUTCDateTime.IsValid() )
                                B_Dlg->SetNMEATimeFix( mUTCDateTime );
                        }
                    }
                }
            }
        }
        else if( m_NMEA0183.LastSentenceIDReceived == _T("HDG") ) {
            if( m_NMEA0183.Parse() ) {
                
                if( mPriHeadingM >= 1 ) {
                    mPriHeadingM = 1;
                    mHdm = m_NMEA0183.Hdg.MagneticSensorHeadingDegrees;
                    if ( wxIsNaN(mHdm) )
                        return;
                    const bool wasLive = i_ShowLiveIcon > 0;
                    i_ShowLiveIcon = 10;
                    if ( !wasLive )
                        SetIconType();
                    DrawToolbarBtnNumber(mHdm);
                    if( sentence.Left(6) != _T("$XXHDG")){
                        if ( aCompass->data->SendNMEA && !wxIsNaN(g_var) )
                            SendTrueHeading( mHdm + g_var + aCompass->data->getDeviation( mHdm ) );
                        if ( B_Dlg != NULL ){
                            B_Dlg->SetNMEAHeading(mHdm);
                        }
                    }                    
                }
            }
        }
    }    
}

bool deviation_pi::LoadConfig(void)
{
    m_shareLocation =  *GetpPrivateApplicationDataLocation();
    // above function is not always give a path seperator on the end. So we have to check for this.
    if ( m_shareLocation.Right(1) != wxFileName::GetPathSeparator())
        m_shareLocation = m_shareLocation + wxFileName::GetPathSeparator();
     m_shareLocation = m_shareLocation + wxT("plugins") + wxFileName::GetPathSeparator() + 
            wxT("deviation_pi");
    // Check if directory exsist, and if not make it
    if ( !wxFileName::DirExists(m_shareLocation) )
        wxFileName::Mkdir( m_shareLocation, wxS_DIR_DEFAULT, wxPATH_MKDIR_FULL);
    
    filename = m_shareLocation + wxFileName::GetPathSeparator() + _T("deviation_data.xml");

    // Files that are installed together with the plugin
    wxFileName icon( GetPluginDataDir("deviation_pi"), _T("deviation.svg") );
    icon.AppendDir( _T("data") );
    m_iconFile = icon.GetFullPath();

    
    wxFileConfig *pConf = (wxFileConfig *)m_pconfig;
    if(pConf)
    {       
         pConf->SetPath ( _T( "/Settings/Deviation" ) );
         pConf->Read ( _T("ShipsName"),  &ShipsName, wxEmptyString );
         pConf->Read ( _T("CompassName"),  &CompassName, wxEmptyString );
    }
    aCompass = new Compass(filename, ShipsName, CompassName);
    return pConf != NULL;
}


bool deviation_pi::SaveConfig(void)
{
    wxFileConfig *pConf = (wxFileConfig *)m_pconfig;

    if(pConf && aCompass)
    {
        pConf->SetPath ( _T( "/Settings/Deviation" ) );
        pConf->Write ( _T("ShipsName"), aCompass->data-> shipsname );
        pConf->Write ( _T("CompassName"), aCompass->data->compassname );

        return true;
    }
    else
        return false;
}

void deviation_pi::ShowPreferencesDialog( wxWindow* parent )
{
    PreferenceDlg PrefDlg(parent, wxID_ANY, aCompass->data);
    PrefDlg.ShowModal();
    // Also after Cancel: a ship or compass can have been renamed or deleted
    SaveConfig();
    m_LastValue.Empty();
    if ( m_CompasDevListDlg != NULL )
        m_CompasDevListDlg->ShowCompass();
}

void deviation_pi::DrawToolbarBtnNumber( float dev )
{
    if ( i_leftclick_dev_tool_id == -1 )
        return;
    wxString NewVal = wxString::Format(_T("%.1f"), aCompass->data->getDeviation( dev ));
    // OpenCPN scales the icon to the toolbar. Never draw it smaller than
    // 64 pixels, so the number stays sharp on a high resolution display.
    double scale = wxMax(2.0, wxRound(GetOCPNGUIToolScaleFactor_PlugIn() * 4.0) / 4.0);

    if( !b_ShowIcon || (m_LastValue == NewVal && scale == m_scale) )
        return;

    if ( scale != m_scale || !m_liveIcon.IsOk() )
    {
        const int size = wxRound(32 * scale);
        m_liveIcon = wxBitmap();
        if ( wxFileExists(m_iconFile) )
            m_liveIcon = GetBitmapFromSVGFile(m_iconFile, size, size);
        if ( !m_liveIcon.IsOk() )
            m_liveIcon = wxBitmap( _img_deviation_live->ConvertToImage().Scale(size, size, wxIMAGE_QUALITY_HIGH) );
    }
    m_scale = scale;
    m_LastValue = NewVal;

    const int w = m_liveIcon.GetWidth();
    const int h = m_liveIcon.GetHeight();
    wxBitmap icon(w, h);
    wxMemoryDC dc(icon);
    dc.SetBackground( *wxWHITE_BRUSH );
    dc.Clear();
    dc.DrawBitmap(m_liveIcon, 0, 0, true);

    // Use the largest text that fits in the icon.
    wxFont font( 40, wxFONTFAMILY_DEFAULT, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_BOLD );
    dc.SetFont(font);
    wxSize text = dc.GetTextExtent(NewVal);
    while( (text.x > w * 9 / 10 || text.y > h * 7 / 10) && font.GetPointSize() > 1 ){
        font.SetPointSize(font.GetPointSize() - 1);
        dc.SetFont(font);
        text = dc.GetTextExtent(NewVal);
    }
    dc.SetTextForeground( *wxBLACK ); // the icon itself does not change with the colour scheme
    dc.DrawText(NewVal, (w - text.x) / 2, (h - text.y) / 2);
    dc.SelectObject(wxNullBitmap);

    //  By using a DC to modify the bitmap, we have lost the original bitmap's alpha channel
    //  Recover it by copying from the original to the target
    wxImage original = m_liveIcon.ConvertToImage();
    wxImage target = icon.ConvertToImage();
    if ( original.HasAlpha() ){
        if ( !target.HasAlpha() )
            target.InitAlpha();
        memcpy( target.GetAlpha(), original.GetAlpha(), w * h );
        icon = wxBitmap(target);
    }
    SetToolbarToolBitmaps(i_leftclick_dev_tool_id, &icon, &icon);
}

void deviation_pi::SendTrueHeading( double heading )
{
    // Round first: 359.96 has to become 0.0, not 360.0
    int tenths = wxRound(heading * 10.0) % 3600;
    if ( tenths < 0 ) tenths += 3600;
    // NMEA needs a decimal point in every language
    SendNMEASentence( _T("$XXHDT,") + wxString::FromCDouble(tenths / 10.0, 1) + _T(",T") );
}

void deviation_pi::SendNMEASentence(wxString sentence)
{
    wxString Checksum = ComputeChecksum(sentence);
    sentence = sentence.Append(wxT("*"));
    sentence = sentence.Append(Checksum);
    sentence = sentence.Append(wxT("\r\n"));
    PushNMEABuffer(sentence);
}

wxString deviation_pi::ComputeChecksum( wxString sentence )
{
    unsigned char calculated_checksum = 0;
    for(wxString::const_iterator i = sentence.begin()+1; i != sentence.end() && *i != '*'; ++i)
        calculated_checksum ^= static_cast<unsigned char> (*i);

   return( wxString::Format(_T("%02X"), calculated_checksum) );
}


////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////


//(*IdInit(CompasDev1Dialog)
const long CompasDev1Dialog::ID_LISTCTRLDEV = wxNewId();
const long CompasDev1Dialog::ID_ADDBUTTON = wxNewId();
const long CompasDev1Dialog::ID_DELBUTTON = wxNewId();
const long CompasDev1Dialog::ID_EDITBUTTON = wxNewId();
const long CompasDev1Dialog::ID_BUTTONSHOW = wxNewId();
const long CompasDev1Dialog::ID_BUTTONCANCEL = wxNewId();
const long CompasDev1Dialog::ID_BUTTONCLOSE = wxNewId();
//*)

BEGIN_EVENT_TABLE(CompasDev1Dialog,wxFrame)
    //(*EventTable(CompasDev1Dialog)
    EVT_CLOSE(CompasDev1Dialog::OnCloseWindow)
    //*)
END_EVENT_TABLE()

CompasDev1Dialog::CompasDev1Dialog( wxWindow *parent,
            const wxString &title,
            compass_data* Data )
{
    data = Data;
    DT_Dlg = NULL;
    //(*Initialize(CompasDev1Dialog)
    Create(parent, wxID_ANY, title, wxDefaultPosition, wxDefaultSize, wxSTAY_ON_TOP|wxCAPTION|wxRESIZE_BORDER|wxFRAME_TOOL_WINDOW, _T("id"));
    
    FlexGridSizer = new wxFlexGridSizer(0, 1, 0, 0);
    FlexGridSizer->AddGrowableCol(0);
    FlexGridSizer->AddGrowableRow(1);
    ShipChoice = new wxChoice(this, wxID_ANY);
    CompassChoice = new wxChoice(this, wxID_ANY);
    ShipChoice->SetMinSize( wxSize(DeviationFromDIP(this, 130), -1) );
    CompassChoice->SetMinSize( wxSize(DeviationFromDIP(this, 130), -1) );
    ShowName();
    Connect(ShipChoice->GetId(),wxEVT_COMMAND_CHOICE_SELECTED,(wxObjectEventFunction)&CompasDev1Dialog::OnShipChoice);
    Connect(CompassChoice->GetId(),wxEVT_COMMAND_CHOICE_SELECTED,(wxObjectEventFunction)&CompasDev1Dialog::OnCompassChoice);
    wxButton* NameBtn = new wxButton(this, wxID_ANY, _("Ship/Compass..."));
    Connect(NameBtn->GetId(),wxEVT_COMMAND_BUTTON_CLICKED,(wxObjectEventFunction)&CompasDev1Dialog::OnNameBtnClick);
    wxBoxSizer* NameSizer = new wxBoxSizer(wxHORIZONTAL);
    NameSizer->Add(new wxStaticText(this, wxID_ANY, _("Ship name")), 0, wxALL|wxALIGN_CENTER_VERTICAL, 5);
    NameSizer->Add(ShipChoice, 1, wxALL|wxALIGN_CENTER_VERTICAL, 5);
    NameSizer->Add(new wxStaticText(this, wxID_ANY, _("Compass name")), 0, wxALL|wxALIGN_CENTER_VERTICAL, 5);
    NameSizer->Add(CompassChoice, 1, wxALL|wxALIGN_CENTER_VERTICAL, 5);
    NameSizer->Add(NameBtn, 0, wxALL|wxALIGN_CENTER_VERTICAL, 5);
    FlexGridSizer->Add(NameSizer, 0, wxEXPAND);
    DevListCtrl = new wxListCtrl(this, ID_LISTCTRLDEV, wxDefaultPosition, wxDefaultSize, wxLC_REPORT|wxLC_SINGLE_SEL, wxDefaultValidator, _T("ID_LISTCTRLDEV"));
    //DevListCtrl->SetMinSize(wxSize(0,150));
    FlexGridSizer->Add(DevListCtrl, 1, wxALL|wxEXPAND, 5);
    BoxSizerButons = new wxBoxSizer(wxHORIZONTAL);
    AddBtn = new wxButton(this, ID_ADDBUTTON, _("Add"), wxDefaultPosition, wxDefaultSize, 0, wxDefaultValidator, _T("ID_ADDBUTTON"));
    BoxSizerButons->Add(AddBtn, 1, wxALL|wxALIGN_CENTER_VERTICAL, 5);
    DeleteBtn = new wxButton(this, ID_DELBUTTON, _("Delete"), wxDefaultPosition, wxDefaultSize, 0, wxDefaultValidator, _T("ID_DELBUTTON"));
    DeleteBtn->Disable();
    BoxSizerButons->Add(DeleteBtn, 1, wxALL|wxALIGN_CENTER_VERTICAL, 5);
    EditBtn = new wxButton(this, ID_EDITBUTTON, _("Edit"), wxDefaultPosition, wxDefaultSize, 0, wxDefaultValidator, _T("ID_EDITBUTTON"));
    EditBtn->Disable();
    BoxSizerButons->Add(EditBtn, 1, wxALL|wxALIGN_CENTER_VERTICAL, 5);
    ShowBtn = new wxButton(this, ID_BUTTONSHOW, _("Show"), wxDefaultPosition, wxDefaultSize, 0, wxDefaultValidator, _T("ID_BUTTONSHOW"));    
    BoxSizerButons->Add(ShowBtn, 1, wxALL|wxALIGN_CENTER_VERTICAL, 5);
    
    CancelBtn = new wxButton(this, ID_BUTTONCANCEL, _("Cancel"), wxDefaultPosition, wxDefaultSize, 0, wxDefaultValidator, _T("ID_BUTTONCANCEL"));
    BoxSizerButons->Add(CancelBtn, 1, wxALL|wxALIGN_CENTER_VERTICAL, 5);
    
    CloseBtn = new wxButton(this, ID_BUTTONCLOSE, _("OK"), wxDefaultPosition, wxDefaultSize, 0, wxDefaultValidator, _T("ID_BUTTONCLOSE"));
    BoxSizerButons->Add(CloseBtn, 1, wxALL|wxALIGN_CENTER_VERTICAL, 5);
    FlexGridSizer->Add(BoxSizerButons, 1, wxALL|wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 5);
    SetSizer(FlexGridSizer);
    
    DevListCtrl->Connect(wxEVT_LEFT_DOWN, wxMouseEventHandler(CompasDev1Dialog::OnConnectionToggleEnableMouse), NULL, this);
    DevListCtrl->Connect(ID_LISTCTRLDEV, wxEVT_RIGHT_UP, wxMouseEventHandler(CompasDev1Dialog::OnRightDown), NULL ,this );
    Connect(ID_LISTCTRLDEV,wxEVT_COMMAND_LIST_ITEM_SELECTED,(wxObjectEventFunction)&CompasDev1Dialog::OnDevListCtrlItemSelect);
    Connect(ID_LISTCTRLDEV,wxEVT_COMMAND_LIST_ITEM_DESELECTED,(wxObjectEventFunction)&CompasDev1Dialog::OnDevListCtrlItemDeselect);
    Connect(ID_LISTCTRLDEV,wxEVT_COMMAND_LIST_ITEM_ACTIVATED,(wxObjectEventFunction)&CompasDev1Dialog::OnDevListCtrlItemActivated);
    Connect(ID_ADDBUTTON,wxEVT_COMMAND_BUTTON_CLICKED,(wxObjectEventFunction)&CompasDev1Dialog::OnAddBtnClick);
    Connect(ID_DELBUTTON,wxEVT_COMMAND_BUTTON_CLICKED,(wxObjectEventFunction)&CompasDev1Dialog::OnDeleteBtnClick);
    Connect(ID_EDITBUTTON,wxEVT_COMMAND_BUTTON_CLICKED,(wxObjectEventFunction)&CompasDev1Dialog::OnEditBtnClick);
    Connect(ID_BUTTONSHOW,wxEVT_COMMAND_BUTTON_CLICKED,(wxObjectEventFunction)&CompasDev1Dialog::OnShowBtnClick);
    Connect(ID_BUTTONCANCEL,wxEVT_COMMAND_BUTTON_CLICKED,(wxObjectEventFunction)&CompasDev1Dialog::OnCancelBtnClick);
    Connect(ID_BUTTONCLOSE,wxEVT_COMMAND_BUTTON_CLICKED,(wxObjectEventFunction)&CompasDev1Dialog::OnOKBtnClick);
    Connect(wxEVT_RIGHT_DOWN,(wxObjectEventFunction)&CompasDev1Dialog::OnRightDown);
    Connect(wxEVT_SIZE,(wxObjectEventFunction)&CompasDev1Dialog::OnResize);
    Connect(wxID_ANY,wxEVT_CLOSE_WINDOW,(wxObjectEventFunction)&CompasDev1Dialog::OnClose);
    
     wxString columns[] = {_("Do\nuse"),   _("Date/Time"), _("Compass\nCourse"),   _("Compass\nBearing"), _("True\nBearing"), _("Var."), _("Dev.")};
    for (int i = 0; i < 7; ++i) {
        columns[i].Replace(_T("\n"), _T(" ")); // a header has only one line
        wxListItem col;
        col.SetId(i);
        col.SetText(columns[i]);
        DevListCtrl->InsertColumn(i, col);
    }

    //  Build the image list
    const int box = DeviationFromDIP(this, 16);
    wxImageList* imglist = new wxImageList(box, box, TRUE, 1);
    wxBitmap unchecked_bmp(box, box), checked_bmp(box, box);
    wxMemoryDC renderer_dc;

    // Unchecked
    renderer_dc.SelectObject(unchecked_bmp);
    renderer_dc.SetBackground(*wxTheBrushList->FindOrCreateBrush(
        DevListCtrl->GetBackgroundColour(), wxBRUSHSTYLE_SOLID));
    renderer_dc.Clear();
    wxRendererNative::Get().DrawCheckBox(this, renderer_dc, wxRect(0, 0, box, box), 0);

    // Checked
    renderer_dc.SelectObject(checked_bmp);
    renderer_dc.SetBackground(*wxTheBrushList->FindOrCreateBrush(
        DevListCtrl->GetBackgroundColour(), wxBRUSHSTYLE_SOLID));
    renderer_dc.Clear();
    wxRendererNative::Get().DrawCheckBox(this, renderer_dc, wxRect(0, 0, box, box), wxCONTROL_CHECKED);

    // Deselect the renderer Object
    renderer_dc.SelectObject(wxNullBitmap);

    imglist->Add(unchecked_bmp);
    imglist->Add(checked_bmp);
    DevListCtrl->AssignImageList(imglist, wxIMAGE_LIST_SMALL);

    DevListCtrl->Refresh();
    
    FillSourceList();
}

CompasDev1Dialog::~CompasDev1Dialog()
{
    if ( m_CompasDevListDlg == this ) m_CompasDevListDlg = NULL;
}

void CompasDev1Dialog::OnClose(wxCloseEvent &event)
{
    Show(false);
    if ( DT_Dlg != NULL ){
        DT_Dlg->Show(false);
        DT_Dlg->Destroy();
        DT_Dlg = NULL;        
    }
    m_CompasDevListDlg = NULL;
    Destroy();
}

// Returns true if OK was pressed, mess has the new values then.
bool CompasDev1Dialog::EditBearing(Meassurement* mess, bool isNew)
{
    if ( B_Dlg != NULL ) return false;
    BearingDlg dlg(this, mess, wxID_ANY, wxDefaultPosition, wxDefaultSize, isNew);
    B_Dlg = &dlg; // receives NMEA and position data while it is open
    const bool ok = dlg.ShowModal() == wxID_OK;
    B_Dlg = NULL;
    return ok;
}

void CompasDev1Dialog::BearingsChanged()
{
    data->needsaving = true;
    FillSourceList();
    UpdateWindows();
}

// The plugin now uses the data of another ship or compass
void CompasDev1Dialog::ShowCompass()
{
    SetTitle( data->shipsname + _T("  ") + data->compassname );
    ShowName();
    FillSourceList();
    UpdateWindows();
}

void CompasDev1Dialog::ShowName()
{
    compass_data ship(data->shipsname, wxEmptyString);
    ship.filename = data->filename;
    ReadWriteXML xml(&ship);

    // The names in use are always in the lists, even if they are not stored yet
    wxArrayString names = xml.GetShipsList();
    if ( !data->shipsname.IsEmpty() && names.Index(data->shipsname) == wxNOT_FOUND )
        names.Add(data->shipsname);
    ShipChoice->Set(names);
    ShipChoice->SetSelection( names.Index(data->shipsname) );

    names = xml.GetCompassList();
    if ( !data->compassname.IsEmpty() && names.Index(data->compassname) == wxNOT_FOUND )
        names.Add(data->compassname);
    CompassChoice->Set(names);
    CompassChoice->SetSelection( names.Index(data->compassname) );
}

// The lists are filled again after a choice: do that when the click is finished
void CompasDev1Dialog::OnShipChoice(wxCommandEvent& event)
{
    CallAfter( &CompasDev1Dialog::ShipChosen );
}

void CompasDev1Dialog::OnCompassChoice(wxCommandEvent& event)
{
    CallAfter( &CompasDev1Dialog::CompassChosen );
}

void CompasDev1Dialog::ShipChosen()
{
    const wxString name = ShipChoice->GetStringSelection();
    if ( name.IsEmpty() || (name == data->shipsname && data->HasName()) ) return;
    // Continue with the first compass of this ship
    compass_data ship(name, wxEmptyString);
    ship.filename = data->filename;
    const wxArrayString compasses = ReadWriteXML(&ship).GetCompassList();
    if ( !compasses.IsEmpty() )
        UseCompass( name, compasses[0] );
    else
        ShowName();
}

void CompasDev1Dialog::CompassChosen()
{
    const wxString name = CompassChoice->GetStringSelection();
    if ( !name.IsEmpty() && name != data->compassname )
        UseCompass( data->shipsname, name );
}

void CompasDev1Dialog::UseCompass(const wxString& ship, const wxString& compass)
{
    if ( SelectCompass(data, ship, compass) )
        Dev_PI->SaveConfig();
    else
        wxMessageBox(_("The present bearings could not be saved, so the ship and compass were not changed."), GetTitle(), wxOK, this);
    ShowCompass();
}

void CompasDev1Dialog::OnNameBtnClick(wxCommandEvent& event)
{
    SelectShipAndCompass();
}

void CompasDev1Dialog::AskForName()
{
    if ( !data->HasName() )
        SelectShipAndCompass();
}

long CompasDev1Dialog::GetSelectedBearing()
{
    const long index = DevListCtrl->GetNextItem(-1, wxLIST_NEXT_ALL, wxLIST_STATE_SELECTED);
    return index < (long)data->vec.size() ? index : wxNOT_FOUND;
}

void CompasDev1Dialog::OnAddBtnClick(wxCommandEvent& event)
{
    Meassurement* NewMess = new Meassurement();
    if ( EditBearing(NewMess, true) )
    {
        data->vec.push_back( NewMess );
        BearingsChanged();
    }
    else
        delete NewMess;
}

void CompasDev1Dialog::OnDeleteBtnClick(wxCommandEvent& event)
{
    const long index = GetSelectedBearing();
    if ( index == wxNOT_FOUND ) return;
    delete data->vec[index]; //delete object
    data->vec.erase( data->vec.begin() + index ); // and remove pointer to object from vector list
    BearingsChanged();
}

void CompasDev1Dialog::OnEditBtnClick(wxCommandEvent& event)
{
    const long index = GetSelectedBearing();
    if ( index == wxNOT_FOUND ) return;
    if ( EditBearing(data->vec[index], false) )
        BearingsChanged();
}

void CompasDev1Dialog::OnShowBtnClick(wxCommandEvent& event)
{
    if ( DT_Dlg == NULL ){
        DT_Dlg = new DevTableDialog(this, wxNewId(), data ) ;
        DT_Dlg->Show(true);
    }
    else
    {
        DT_Dlg->Close();             
    }

}

void CompasDev1Dialog::OnCancelBtnClick(wxCommandEvent& event)
{
    // Forget the changes
    if ( data->HasName() )
        ReadObjectsFromXML(data);
    else
        data->Clear();
    Close();
}

void CompasDev1Dialog::OnOKBtnClick(wxCommandEvent& event)
{
    // Bearings can only be saved for a named ship and compass
    if ( !data->HasName() && !data->vec.empty() && !SelectShipAndCompass() )
        return;
    data->needsaving = true;
    WriteObjectsToXML(data);
    Close();
}

bool CompasDev1Dialog::SelectShipAndCompass()
{
    PreferenceDlg pref(this, wxID_ANY, data);
    const bool ok = pref.ShowModal() == wxID_OK;
    // Also after Cancel: a ship or compass can have been renamed or deleted
    Dev_PI->SaveConfig();
    ShowCompass();
    return ok;
}

void CompasDev1Dialog::OnDevListCtrlItemSelect(wxListEvent& event)
{
    EditBtn->Enable();
    DeleteBtn->Enable();
}
void CompasDev1Dialog::OnDevListCtrlItemDeselect(wxListEvent& event)
{
    EditBtn->Disable();
    DeleteBtn->Disable();
}

void CompasDev1Dialog::OnDevListCtrlItemActivated(wxListEvent& event)
{
}

void CompasDev1Dialog::OnConnectionToggleEnableMouse(wxMouseEvent& event) {
  int flags;
  long index = DevListCtrl->HitTest(event.GetPosition(), flags);
  if (index != wxNOT_FOUND && event.GetX() < DevListCtrl->GetColumnWidth(0))
    EnableItem(index);
  // Allow wx to process...
  event.Skip();
}

void CompasDev1Dialog::OnRightDown(wxMouseEvent& event)
{
    SelectShipAndCompass();
}
void CompasDev1Dialog::OnResize(wxSizeEvent& event)
{
    //Layout();
    //FlexGridSizer->SetSizeHints(this);
}


void CompasDev1Dialog::EnableItem(const long index) {
    if (index >= 0 && index < (long)data->vec.size()) {
        Meassurement* Mess = data->vec[index];
        if (!Mess) return;
        Mess->enabled = !Mess->enabled;

        data->needsaving = true;
        DevListCtrl->SetItemImage(index, Mess->enabled);
        UpdateWindows();
    }
}


void CompasDev1Dialog::FillSourceList(void) 
{
    DevListCtrl->DeleteAllItems();
    EditBtn->Disable(); // nothing is selected now
    DeleteBtn->Disable();

    for (size_t i = 0; i < data->vec.size(); i++) {
        wxListItem li;
        li.SetId(i);
        li.SetImage( data->vec[i]->enabled);
        li.SetData(i);
        li.SetText(wxEmptyString);
        long itemIndex = DevListCtrl->InsertItem(li);

        DevListCtrl->SetItem(itemIndex, 1,  data->vec[i]->datetime.Format(_T("%x %H:%M") ));//, wxDateTime::UTC).c_str());
        wxString tmp =  wxString::Format(_T( "%05.1f" ), data->vec[i]->compasscourse );
        DevListCtrl->SetItem(itemIndex, 2, tmp);
        tmp =  wxString::Format(_T( "%05.1f" ), data->vec[i]->compassbearing );
        DevListCtrl->SetItem(itemIndex, 3, tmp);
        tmp =  wxString::Format(_T( "%05.1f" ), data->vec[i]->truebearing );
        DevListCtrl->SetItem(itemIndex, 4, tmp);
        tmp =  wxString::Format(_T( "%0.1f" ), data->vec[i]->variation );
        DevListCtrl->SetItem(itemIndex, 5, tmp);
        tmp =  wxString::Format(_T( "%0.1f" ), data->vec[i]->deviation );
        DevListCtrl->SetItem(itemIndex, 6, tmp);
    }

    // Make every column wide enough for its header and for its contents
    int total = 0;
    for (int i = 0; i < DevListCtrl->GetColumnCount(); i++) {
        DevListCtrl->SetColumnWidth(i, wxLIST_AUTOSIZE_USEHEADER);
        int width = DevListCtrl->GetColumnWidth(i);
        DevListCtrl->SetColumnWidth(i, wxLIST_AUTOSIZE);
        width = wxMax(width, DevListCtrl->GetColumnWidth(i));
        DevListCtrl->SetColumnWidth(i, width);
        total += width;
    }
    DevListCtrl->SetMinSize(wxSize(total + DeviationFromDIP(this, 24), DeviationFromDIP(this, 200)));
    const wxSize present = GetClientSize();
    FlexGridSizer->SetSizeHints(this);
    const wxSize needed = FlexGridSizer->GetMinSize();
    SetClientSize(wxMax(present.x, needed.x), wxMax(present.y, needed.y));
    Layout();
}

void CompasDev1Dialog::UpdateWindows(void)
{
    CalcSqueredDev(data);
    if ( DT_Dlg != NULL )
        if ( DT_Dlg->IsShown() ){
            DT_Dlg->Refresh();
        }
        
}
/////////////////////////////////////////////////////////////////////////////////////////////////////////////



///////////////////////////////////////////////////////////////////////////////////////////////////////////////


//(*IdInit(DevTableDialog)
const long DevTableDialog::ID_PANEL1 = wxNewId();
//*)

BEGIN_EVENT_TABLE(BasicDrawPane, wxPanel)

EVT_PAINT(BasicDrawPane::paintEvent)
 
END_EVENT_TABLE()

BasicDrawPane::BasicDrawPane(DevTableDialog* parent, wxWindowID winid, const wxPoint& pos, const wxSize& size,
                long style, const wxString& name, compass_data* Data) : wxPanel(parent, winid, pos, size, style|wxFULL_REPAINT_ON_RESIZE, name)
{
    parentdlg = parent;
    
    data = Data;
}
BasicDrawPane::~BasicDrawPane()
{
}
  
void BasicDrawPane::paintEvent(wxPaintEvent & evt)
{
    wxPaintDC dc(this);
    DoRender(dc, data);
}
 
void BasicDrawPane::paintNow()
{
    wxClientDC dc(this);
    DoRender(dc, data);
}
void BasicDrawPane::DrawTextCenterCenter(wxDC&  dc, wxString text, wxPoint pos)
{
//     int width, height;
//     dc.GetTextExtent(text, &width, &height);
//     dc.DrawText(text, pos.x- (int) width/2, pos.y - (int) height/2 );
}


BEGIN_EVENT_TABLE(DevTableDialog,wxFrame)
    //(*EventTable(DevTableDialog)
    EVT_CLOSE(DevTableDialog::OnCloseWindow)
    //*)
END_EVENT_TABLE()

//////////////////////////////////////////////////////////////////////////////////////////////////////

const long DevTableDialog::ID_PRINT = wxNewId();
const long DevTableDialog::ID_PRINTPREV = wxNewId();
const long DevTableDialog::ID_CLOSE = wxNewId();

DevTableDialog::DevTableDialog(wxWindow* parent,wxWindowID id, compass_data* Data)
{
    data = Data;
    parentdlg = (CompasDev1Dialog*)parent;
    //(*Initialize(DevTableDialog)
    wxFlexGridSizer* FlexGridSizer1;
    
    wxBoxSizer* BoxSizerButons;
    Create(parent, wxID_ANY, _("Deviation Table"), wxDefaultPosition, wxDefaultSize, wxSTAY_ON_TOP|wxCAPTION|wxRESIZE_BORDER|wxFRAME_TOOL_WINDOW, _T("wxID_ANY"));
  
    FlexGridSizer1 = new wxFlexGridSizer(2, 1, 0, 0);
    FlexGridSizer1->AddGrowableCol(0);
    FlexGridSizer1->AddGrowableRow(0);
    Panel1 = new BasicDrawPane(this, ID_PANEL1, wxDefaultPosition, wxDefaultSize, wxTAB_TRAVERSAL, _T("ID_PANEL1"), data);
    
    // The drawing is 848 x 600 and scales with the window. Start at that size,
    // corrected for DPI, or smaller if it does not fit on the display.
    wxSize full = DeviationFromDIP(this, wxSize(848, 600));
    const wxSize screen = wxGetClientDisplayRect().GetSize();
    const double fit = wxMin(1.0, wxMin(0.9 * screen.x / full.x, 0.75 * screen.y / full.y));
    full = wxSize(wxRound(full.x * fit), wxRound(full.y * fit));
    Panel1->SetMinSize(full);
    FlexGridSizer1->Add(Panel1, 1, wxALL|wxEXPAND, 5);

    BoxSizerButons = new wxBoxSizer(wxHORIZONTAL);
    CloseBtn = new wxButton(this, ID_CLOSE, _("Close"), wxDefaultPosition, wxDefaultSize, 0, wxDefaultValidator, _T("ID_CLOSE"));
    PrintBtn = new wxButton(this, ID_PRINT, _("Print"), wxDefaultPosition, wxDefaultSize, 0, wxDefaultValidator, _T("ID_PRINT"));
    PrintPrevBtn = new wxButton(this, ID_PRINTPREV, _("Print Preview"), wxDefaultPosition, wxDefaultSize, 0, wxDefaultValidator, _T("ID_PRINTPREV"));
    BoxSizerButons->Add(PrintPrevBtn, 1, wxALL|wxALIGN_CENTER_VERTICAL, 5);
    BoxSizerButons->Add(PrintBtn, 1, wxALL|wxALIGN_CENTER_VERTICAL, 5);    
    BoxSizerButons->Add(CloseBtn, 1, wxALL|wxALIGN_CENTER_VERTICAL, 5);
    
    FlexGridSizer1->Add(BoxSizerButons, 1, wxALL|wxALIGN_RIGHT|wxALIGN_CENTER_VERTICAL, 5);
    SetSizer(FlexGridSizer1);
    FlexGridSizer1->Fit(this);
    const wxSize start = GetSize();
    // It can be made half as large. SetSizeHints also resizes the window to
    // that minimum, so set the size again afterwards.
    Panel1->SetMinSize(wxSize(full.x / 2, full.y / 2));
    FlexGridSizer1->SetSizeHints(this);
    SetSize(start);
    CentreOnScreen();
    Connect(ID_PRINTPREV,wxEVT_COMMAND_BUTTON_CLICKED,(wxObjectEventFunction)&DevTableDialog::OnPrintPreviewBtnClick);
    Connect(ID_PRINT,wxEVT_COMMAND_BUTTON_CLICKED,(wxObjectEventFunction)&DevTableDialog::OnPrintBtnClick);
    Connect(ID_CLOSE,wxEVT_COMMAND_BUTTON_CLICKED,(wxObjectEventFunction)&DevTableDialog::OnCloseBtnClick); 
    Connect(wxID_ANY,wxEVT_CLOSE_WINDOW,(wxObjectEventFunction)&DevTableDialog::OnClose);
}

DevTableDialog::~DevTableDialog()
{
    //(*Destroy(DevTableDialog)
    //*)
}

void DevTableDialog::OnPrintBtnClick(wxCommandEvent& event)
{
    PrintOnInit();
    
     wxPrintDialogData printDialogData(* g_printData);

    wxPrinter printer(&printDialogData);
    MyPrintout printout(data);//this, _("My printout"));
    if (!printer.Print(this, &printout, true /*prompt*/))
    {
        if (wxPrinter::GetLastError() == wxPRINTER_ERROR)
        {
            wxLogError(_("There was a problem printing. Perhaps your current printer is not set correctly?"));
        }
        else
        {
            wxLogMessage(_("You canceled printing"));
        }
    }
    else
    {
        (*g_printData) = printer.GetPrintDialogData().GetPrintData();
    }    
}
void DevTableDialog::OnCloseBtnClick(wxCommandEvent& event)
{
    Close();    
}

void DevTableDialog::OnPrintPreviewBtnClick(wxCommandEvent& event)
{
    PrintOnInit();
        // Pass two printout objects: for preview, and possible printing.
    wxPrintDialogData printDialogData(* g_printData);
    wxPrintPreview *preview = new wxPrintPreview(new MyPrintout(data), new MyPrintout(data), &printDialogData);
    if ( !preview->IsOk() )
    {
        delete preview;
        wxMessageBox(_("There was a problem printing. Perhaps your current printer is not set correctly?"), GetTitle(), wxOK, this);
        return;
    }
    wxPreviewFrame *frame =
        new wxPreviewFrame(preview, this, _("Compass Deviation Table Print Preview"), wxPoint(100, 100), DeviationFromDIP(this, wxSize(600, 650)));
    frame->Centre(wxBOTH);
    frame->Initialize();
    frame->Show();
}
void DevTableDialog::OnClose(wxCloseEvent &event)
{
    parentdlg->DT_Dlg = NULL;
    Destroy();
}


