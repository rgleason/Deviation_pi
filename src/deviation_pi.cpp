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
#include <cmath>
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
#include "report.h"
#include "icons.h"
#include "DpiCompat.h"

using namespace std;

deviation_pi* Dev_PI;
extern BearingDlg* B_Dlg;
CompasDev1Dialog* m_CompasDevListDlg;
#if DEVIATION_CAN_PRINT
// Global print data, to remember settings during the session
extern wxPrintData *g_printData;
extern wxPageSetupDialogData* g_pageSetupData;
#endif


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

//---------------------------------------------------------------------------------------------------------
//
//        PlugIn initialization and de-init
//
//---------------------------------------------------------------------------------------------------------

deviation_pi::deviation_pi(void *ppimgr)
    : opencpn_plugin_118(ppimgr)
{
    // Keep the constructor light: OpenCPN makes every plugin when it starts,
    // the disabled ones too, and on Android a failure here takes OpenCPN
    // down. The icons are made when they are first needed.
    aCompass = NULL;
    m_parent_window = NULL;
    m_pconfig = NULL;
    i_ShowLiveIcon = 0;
    b_ShowIcon = true;
    i_leftclick_dev_tool_id = -1;
    g_var = NAN; // unknown until the first position fix that has it
    mHdm = NAN;
    mPriHeadingM = 99;
    mPriDateTime = 99;
    m_liveSize = 0;
}

int deviation_pi::Init(void)
{
    AddLocaleCatalog( PLUGIN_CATALOG_NAME );
    initialize_images();

    Dev_PI = this;
    B_Dlg = NULL; 
    m_CompasDevListDlg = NULL;
    // The parent of the plugin's windows
    m_parent_window = GetOCPNCanvasWindow();
    m_pconfig = GetOCPNConfigObject();
    LoadConfig();   // also reads the ship and compass in use

    m_LastValue = wxEmptyString;
    mPriDateTime = 99;
    mPriHeadingM = 99;
    mHdm = NAN;
    i_ShowLiveIcon = 0;
    b_ShowIcon = true;
    m_liveSize = 0;
    m_liveIcon = wxNullBitmap;

    // Only what is used: the cursor position, for one, is not.
    int ret_flag =  (
    WANTS_TOOLBAR_CALLBACK  |
    WANTS_NMEA_SENTENCES    |
    WANTS_NMEA_EVENTS       |
    WANTS_PREFERENCES       |
    WANTS_CONFIG          |
    WANTS_PLUGIN_MESSAGING 
    );

    // No window is made here: the list of bearings is made on the first
    // click of the toolbar button.
    i_leftclick_dev_tool_id = -1;
    UpdateToolbarTool();
    if ( i_leftclick_dev_tool_id != -1 )
        ret_flag |= INSTALLS_TOOLBAR_TOOL;

    return ret_flag;
}

bool deviation_pi::DeInit(void)
{
    SaveConfig();
    // Delete the windows now, not later with Destroy(): they use the compass
    // data, which is deleted below, and their pending events go with them.
    // The table window is a child, and is deleted with the list.
    if ( m_CompasDevListDlg != NULL )
    {
        CompasDev1Dialog* dlg = m_CompasDevListDlg;
        m_CompasDevListDlg = NULL;
        dlg->Hide();
        delete dlg;
    }
    B_Dlg = NULL;
    if ( i_leftclick_dev_tool_id != -1 )
        RemovePlugInTool(i_leftclick_dev_tool_id);
    i_leftclick_dev_tool_id = -1;
    i_ShowLiveIcon = 0;
    m_liveIcon = wxNullBitmap;
    delete aCompass;
    aCompass = NULL;
#if DEVIATION_CAN_PRINT
    PrintOnExit();
#endif
#ifdef OWN_TITLE_ROW
    android_dialog::ReleaseTouch();
#endif
    return true;
}

int deviation_pi::GetAPIVersionMajor() { return  OCPN_API_VERSION_MAJOR; }
int deviation_pi::GetAPIVersionMinor() { return OCPN_API_VERSION_MINOR; }
int deviation_pi::GetPlugInVersionMajor() { return PLUGIN_VERSION_MAJOR; }
int deviation_pi::GetPlugInVersionMinor() { return PLUGIN_VERSION_MINOR; }
int deviation_pi::GetPlugInVersionPatch() { return PLUGIN_VERSION_PATCH; }
int deviation_pi::GetPlugInVersionPost() { return PLUGIN_VERSION_TWEAK; }

wxBitmap *deviation_pi::GetPlugInBitmap()
{
    // OpenCPN shows this in its plugin list, also before Init() and for a
    // disabled plugin, scaled to the text: about 40 pixels on a desktop, more
    // than 100 on a phone. Draw the SVG big enough to only be scaled down.
    // Never return NULL or an invalid bitmap: wxQt (Android) crashes on it.
    if ( !m_panelBitmap.IsOk() )
    {
        const wxString svg = IconFile();
        if ( wxFileExists(svg) )
            m_panelBitmap = GetBitmapFromSVGFile(svg, 128, 128);
        if ( !m_panelBitmap.IsOk() )
        {
            initialize_images();
            m_panelBitmap = *_img_deviation_pi;
        }
    }
    return &m_panelBitmap;
}

wxString deviation_pi::IconFile()
{
    // Installed together with the plugin
    wxFileName icon( GetPluginDataDir("deviation_pi"), _T("deviation.svg") );
    icon.AppendDir( _T("data") );
    return icon.GetFullPath();
}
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
    if ( m_CompasDevListDlg->DT_Dlg != NULL )
        DimeWindow(m_CompasDevListDlg->DT_Dlg);
#ifdef OWN_TITLE_ROW
    UpdateHeader(m_CompasDevListDlg);
    if ( m_CompasDevListDlg->DT_Dlg != NULL )
        UpdateHeader(m_CompasDevListDlg->DT_Dlg);
#endif
}

// The toolbar button is an option. It is drawn from the SVG, which OpenCPN
// sizes for the display itself; the embedded bitmap is used only if the SVG is
// not installed.
void deviation_pi::UpdateToolbarTool()
{
    const bool wanted = aCompass != NULL && aCompass->data->ShowToolbarBtn;
    if ( wanted && i_leftclick_dev_tool_id == -1 )
    {
        initialize_images();
        if ( wxFileExists(m_iconFile) )
            i_leftclick_dev_tool_id = InsertPlugInToolSVG(_("Deviation"),
                m_iconFile, m_iconFile, m_iconFile, wxITEM_NORMAL,
                _("Deviation"), wxEmptyString, NULL, Deviation_TOOL_POSITION, 0, this);
        else
            i_leftclick_dev_tool_id = InsertPlugInTool(wxEmptyString, _img_deviation,
                _img_deviation, wxITEM_NORMAL,
                _("Deviation"), wxEmptyString, NULL, Deviation_TOOL_POSITION, 0, this);
        i_ShowLiveIcon = 0;     // the live icon is drawn again with the next heading
        m_LastValue.Empty();
    }
    else if ( !wanted && i_leftclick_dev_tool_id != -1 )
    {
        RemovePlugInTool(i_leftclick_dev_tool_id);
        i_leftclick_dev_tool_id = -1;
        i_ShowLiveIcon = 0;
    }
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
        initialize_images();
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
    if ( aCompass == NULL ) return; // not initialized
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
        m_CompasDevListDlg->Close();    // OnClose() removes it
    else
        m_CompasDevListDlg->Show();
}


void deviation_pi::SetPositionFixEx(PlugIn_Position_Fix_Ex &pfix)
{
    if ( !std::isnan(pfix.Var) )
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
                    if ( !IsDirection(mHdm) ) // empty, or not a heading
                        return;
                    const bool wasLive = i_ShowLiveIcon > 0;
                    i_ShowLiveIcon = 10;
                    if ( !wasLive )
                        SetIconType();
                    DrawToolbarBtnNumber(mHdm);
                    if( sentence.Left(6) != _T("$XXHDG")){
                        if ( aCompass->data->SendNMEA && IsVariation(g_var) )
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

    m_iconFile = IconFile();

    
    wxFileConfig *pConf = (wxFileConfig *)m_pconfig;
    if(pConf)
    {       
         pConf->SetPath ( _T( "/Settings/Deviation" ) );
         pConf->Read ( _T("ShipsName"),  &ShipsName, wxEmptyString );
         pConf->Read ( _T("CompassName"),  &CompassName, wxEmptyString );
    }
    delete aCompass; // when enabled again without DeInit()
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
    if ( aCompass == NULL ) return; // not initialized
    PreferenceDlg PrefDlg(parent, wxID_ANY, aCompass->data);
    PrefDlg.ShowModal();
    // Also after Cancel: a ship or compass can have been renamed or deleted
    SaveConfig();
    m_LastValue.Empty();
    UpdateToolbarTool();
    if ( m_CompasDevListDlg != NULL )
        m_CompasDevListDlg->ShowCompass();
}

void deviation_pi::DrawToolbarBtnNumber( float dev )
{
    if ( i_leftclick_dev_tool_id == -1 || !b_ShowIcon || aCompass == NULL )
        return;
    const wxString NewVal = wxString::Format(_T("%.1f"), aCompass->data->getDeviation( dev ));

    // OpenCPN scales a tool bitmap to the size of its tools: 32 design pixels
    // times its toolbar scale, and on Windows the DPI of the display. Draw
    // the icon at that size, and never smaller than 64 pixels, so it is only
    // scaled down and the number stays sharp.
    int size = wxRound(32 * GetOCPNGUIToolScaleFactor_PlugIn());
#ifndef __OCPN__ANDROID__
    if ( m_parent_window != NULL )
        size = DeviationFromDIP(m_parent_window, size);
#endif
    size = wxMax(64, wxMin(size, 512));

    if( m_LastValue == NewVal && size == m_liveSize )
        return;

    if ( size != m_liveSize || !m_liveIcon.IsOk() )
    {
        m_liveIcon = wxNullBitmap;
        if ( wxFileExists(m_iconFile) )
            m_liveIcon = GetBitmapFromSVGFile(m_iconFile, size, size);
        if ( !m_liveIcon.IsOk() )
        {
            initialize_images();
            m_liveIcon = wxBitmap( _img_deviation_live->ConvertToImage().Scale(size, size, wxIMAGE_QUALITY_HIGH) );
        }
        if ( !m_liveIcon.IsOk() )
            return;
    }
    m_liveSize = size;
    m_LastValue = NewVal;

    const int w = m_liveIcon.GetWidth();
    const int h = m_liveIcon.GetHeight();
    wxBitmap icon(w, h);
    {
        wxMemoryDC dc(icon);
        dc.SetBackground( *wxWHITE_BRUSH );
        dc.Clear();
        dc.DrawBitmap(m_liveIcon, 0, 0, true);

        // Use the largest text that fits in the icon. The font is sized in
        // pixels: the icon is, and point sizes differ between platforms.
        int px = wxMax(1, h / 2);
        wxFont font(wxFontInfo(wxSize(0, px)).Family(wxFONTFAMILY_SWISS).Bold());
        dc.SetFont(font);
        wxSize text = dc.GetTextExtent(NewVal);
        if ( text.x > w * 9 / 10 && text.x > 0 ){
            px = wxMax(1, px * (w * 9 / 10) / text.x);
            font.SetPixelSize(wxSize(0, px));
            dc.SetFont(font);
            text = dc.GetTextExtent(NewVal);
        }
        while( (text.x > w * 9 / 10 || text.y > h * 7 / 10) && px > 1 ){
            font.SetPixelSize(wxSize(0, --px));
            dc.SetFont(font);
            text = dc.GetTextExtent(NewVal);
        }
        dc.SetTextForeground( *wxBLACK ); // the icon itself does not change with the colour scheme
        dc.DrawText(NewVal, (w - text.x) / 2, (h - text.y) / 2);
        dc.SelectObject(wxNullBitmap);
    }

    //  By using a DC to modify the bitmap, we have lost the original bitmap's alpha channel
    //  Recover it by copying from the original to the target
    wxImage original = m_liveIcon.ConvertToImage();
    wxImage target = icon.ConvertToImage();
    if ( original.HasAlpha() && target.IsOk()
         && target.GetWidth() == original.GetWidth() && target.GetHeight() == original.GetHeight() ){
        if ( !target.HasAlpha() )
            target.InitAlpha();
        memcpy( target.GetAlpha(), original.GetAlpha(), (size_t)w * h );
        icon = wxBitmap(target);
    }
    if ( icon.IsOk() )
        SetToolbarToolBitmaps(i_leftclick_dev_tool_id, &icon, &icon);
}

void deviation_pi::SendTrueHeading( double heading )
{
    // Round first: 359.96 has to become 0.0, not 360.0
    if ( !std::isfinite(heading) ) return;
    int tenths = wxRound(fmod(heading, 360.0) * 10.0) % 3600;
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


#ifndef OWN_TITLE_ROW
// Keep a window, made at its natural size, within the screen. On a phone the
// natural size can be larger than the screen; the list then scrolls.
static void FitOnScreen(wxTopLevelWindow* win)
{
    const wxRect screen = wxGetClientDisplayRect();
    wxSize size = win->GetSize();
    size.x = wxMin(size.x, screen.width);
    size.y = wxMin(size.y, screen.height);
    wxSize min = win->GetMinSize();
    win->SetMinSize(wxSize(wxMin(min.x, size.x), wxMin(min.y, size.y)));
    win->SetSize(size);
    wxPoint pos = win->GetPosition();
    pos.x = wxMax(screen.x, wxMin(pos.x, screen.GetRight() - size.x + 1));
    pos.y = wxMax(screen.y, wxMin(pos.y, screen.GetBottom() - size.y + 1));
    win->Move(pos);
}
#endif

CompasDev1Dialog::CompasDev1Dialog( wxWindow *parent,
            const wxString &title,
            compass_data* Data )
{
    data = Data;
    DT_Dlg = NULL;
    ClosingByButton = false;
    //(*Initialize(CompasDev1Dialog)
    // With a close box: before, the window could be moved but not closed
    Create(parent, wxID_ANY, title, wxDefaultPosition, wxDefaultSize, wxSTAY_ON_TOP|wxCAPTION|wxCLOSE_BOX|wxSYSTEM_MENU|wxRESIZE_BORDER|wxFRAME_TOOL_WINDOW, _T("id"));
    
    FlexGridSizer = new wxFlexGridSizer(0, 1, 0, 0);
    FlexGridSizer->AddGrowableCol(0);
    FlexGridSizer->AddGrowableRow(1);
    ShipChoice = new wxChoice(this, wxID_ANY);
    CompassChoice = new wxChoice(this, wxID_ANY);
    ShipChoice->SetMinSize( wxSize(DeviationFromDIP(this, 130), -1) );
    CompassChoice->SetMinSize( wxSize(DeviationFromDIP(this, 130), -1) );
    ShowName();
    ShipChoice->Bind(wxEVT_CHOICE, &CompasDev1Dialog::OnShipChoice, this);
    CompassChoice->Bind(wxEVT_CHOICE, &CompasDev1Dialog::OnCompassChoice, this);
    wxButton* NameBtn = new wxButton(this, wxID_ANY, _("Ship/Compass..."));
    NameBtn->Bind(wxEVT_BUTTON, &CompasDev1Dialog::OnNameBtnClick, this);
    wxBoxSizer* NameSizer = new wxBoxSizer(wxHORIZONTAL);
    NameSizer->Add(new wxStaticText(this, wxID_ANY, _("Ship name")), 0, wxALL|wxALIGN_CENTER_VERTICAL, 5);
    NameSizer->Add(ShipChoice, 1, wxALL|wxALIGN_CENTER_VERTICAL, 5);
    NameSizer->Add(new wxStaticText(this, wxID_ANY, _("Compass name")), 0, wxALL|wxALIGN_CENTER_VERTICAL, 5);
    NameSizer->Add(CompassChoice, 1, wxALL|wxALIGN_CENTER_VERTICAL, 5);
    NameSizer->Add(NameBtn, 0, wxALL|wxALIGN_CENTER_VERTICAL, 5);
    FlexGridSizer->Add(NameSizer, 0, wxEXPAND);
    DevListCtrl = new wxListCtrl(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxLC_REPORT|wxLC_SINGLE_SEL);
    //DevListCtrl->SetMinSize(wxSize(0,150));
    FlexGridSizer->Add(DevListCtrl, 1, wxALL|wxEXPAND, 5);
    BoxSizerButons = new wxBoxSizer(wxHORIZONTAL);
    AddBtn = new wxButton(this, wxID_ANY, _("Add"));
    BoxSizerButons->Add(AddBtn, 1, wxALL|wxALIGN_CENTER_VERTICAL, 5);
    DeleteBtn = new wxButton(this, wxID_ANY, _("Delete"));
    DeleteBtn->Disable();
    BoxSizerButons->Add(DeleteBtn, 1, wxALL|wxALIGN_CENTER_VERTICAL, 5);
    EditBtn = new wxButton(this, wxID_ANY, _("Edit"));
    EditBtn->Disable();
    BoxSizerButons->Add(EditBtn, 1, wxALL|wxALIGN_CENTER_VERTICAL, 5);
    ShowBtn = new wxButton(this, wxID_ANY, _("Show"));
    BoxSizerButons->Add(ShowBtn, 1, wxALL|wxALIGN_CENTER_VERTICAL, 5);
    
    CancelBtn = new wxButton(this, wxID_ANY, _("Cancel"));
    BoxSizerButons->Add(CancelBtn, 1, wxALL|wxALIGN_CENTER_VERTICAL, 5);
    
    CloseBtn = new wxButton(this, wxID_ANY, _("OK"));
    BoxSizerButons->Add(CloseBtn, 1, wxALL|wxALIGN_CENTER_VERTICAL, 5);
#ifdef OWN_TITLE_ROW
    Sized = false;
    FlexGridSizer->Add(RowWithCorner(this, BoxSizerButons, 5, true), 0, wxEXPAND);
    SetSizerWithHeader(this, FlexGridSizer);
#else
    FlexGridSizer->Add(BoxSizerButons, 1, wxALL|wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 5);
    SetSizer(FlexGridSizer);
#endif
    
    DevListCtrl->Bind(wxEVT_LEFT_DOWN, &CompasDev1Dialog::OnConnectionToggleEnableMouse, this);
    DevListCtrl->Bind(wxEVT_RIGHT_UP, &CompasDev1Dialog::OnRightDown, this);
    DevListCtrl->Bind(wxEVT_LIST_ITEM_SELECTED, &CompasDev1Dialog::OnDevListCtrlItemSelect, this);
    DevListCtrl->Bind(wxEVT_LIST_ITEM_DESELECTED, &CompasDev1Dialog::OnDevListCtrlItemDeselect, this);
    DevListCtrl->Bind(wxEVT_LIST_ITEM_ACTIVATED, &CompasDev1Dialog::OnDevListCtrlItemActivated, this);
    AddBtn->Bind(wxEVT_BUTTON, &CompasDev1Dialog::OnAddBtnClick, this);
    DeleteBtn->Bind(wxEVT_BUTTON, &CompasDev1Dialog::OnDeleteBtnClick, this);
    EditBtn->Bind(wxEVT_BUTTON, &CompasDev1Dialog::OnEditBtnClick, this);
    ShowBtn->Bind(wxEVT_BUTTON, &CompasDev1Dialog::OnShowBtnClick, this);
    CancelBtn->Bind(wxEVT_BUTTON, &CompasDev1Dialog::OnCancelBtnClick, this);
    CloseBtn->Bind(wxEVT_BUTTON, &CompasDev1Dialog::OnOKBtnClick, this);
    Bind(wxEVT_RIGHT_DOWN, &CompasDev1Dialog::OnRightDown, this);
    Bind(wxEVT_CLOSE_WINDOW, &CompasDev1Dialog::OnClose, this);
    
     wxString columns[] = {_("Do\nuse"),   _("Date/Time"), _("Compass\nCourse"),   _("Compass\nBearing"), _("True\nBearing"), _("Var."), _("Dev.")};
    for (int i = 0; i < 7; ++i) {
        columns[i].Replace(_T("\n"), _T(" ")); // a header has only one line
        wxListItem col;
        col.SetId(i);
        col.SetText(columns[i]);
        DevListCtrl->InsertColumn(i, col);
    }

    //  Build the image list: check boxes of the size the platform draws them,
    //  but at least 16 design pixels, also where it knows no DPI (Android).
    wxSize box = wxRendererNative::Get().GetCheckBoxSize(this);
    const int least = DeviationFromDIP(this, 16);
    box.x = wxMax(box.x, least);
    box.y = wxMax(box.y, least);
    wxImageList* imglist = new wxImageList(box.x, box.y, true, 1);
    wxBitmap unchecked_bmp(box.x, box.y), checked_bmp(box.x, box.y);
    wxMemoryDC renderer_dc;
    const wxBrush background(DevListCtrl->GetBackgroundColour());

    // Unchecked
    renderer_dc.SelectObject(unchecked_bmp);
    renderer_dc.SetBackground(background);
    renderer_dc.Clear();
    wxRendererNative::Get().DrawCheckBox(this, renderer_dc, wxRect(box), 0);

    // Checked
    renderer_dc.SelectObject(checked_bmp);
    renderer_dc.SetBackground(background);
    renderer_dc.Clear();
    wxRendererNative::Get().DrawCheckBox(this, renderer_dc, wxRect(box), wxCONTROL_CHECKED);

    // Deselect the renderer Object
    renderer_dc.SelectObject(wxNullBitmap);

    imglist->Add(unchecked_bmp);
    imglist->Add(checked_bmp);
    DevListCtrl->AssignImageList(imglist, wxIMAGE_LIST_SMALL);

    DevListCtrl->Refresh();
    
    FillSourceList();
#ifndef OWN_TITLE_ROW
    FitOnScreen(this);
#endif
}

CompasDev1Dialog::~CompasDev1Dialog()
{
    if ( m_CompasDevListDlg == this ) m_CompasDevListDlg = NULL;
}

void CompasDev1Dialog::OnClose(wxCloseEvent &event)
{
    // The close box or the toolbar button: keep the bearings, as OK does.
    // Only Cancel forgets them.
    if ( !ClosingByButton && data->needsaving )
    {
        if ( !data->HasName() && !data->vec.empty() && event.CanVeto() && !SelectShipAndCompass() )
        {
            event.Veto();   // no name, so not saved: stay open
            return;
        }
        if ( data->HasName() )
            WriteObjectsToXML(data);
    }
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
#ifdef OWN_TITLE_ROW
    UpdateHeader(this);
#endif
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

// Puts win next to the rectangle beside, so that it does not cover it: right,
// left, below or above, the first where it fits. Where it fits nowhere, it is
// made smaller, down to its minimum size, in the side with the most room.
static void PlaceBeside(wxTopLevelWindow* win, const wxRect& beside, int gap)
{
    const wxRect screen = wxGetClientDisplayRect();
    const wxSize min = win->GetMinSize();
    wxSize size = win->GetSize();

    // The room on every side, as rectangles
    const wxRect sides[] = {
        wxRect(wxPoint(beside.GetRight() + 1 + gap, screen.y), wxPoint(screen.GetRight(), screen.GetBottom())),
        wxRect(wxPoint(screen.x, screen.y), wxPoint(beside.x - 1 - gap, screen.GetBottom())),
        wxRect(wxPoint(screen.x, beside.GetBottom() + 1 + gap), wxPoint(screen.GetRight(), screen.GetBottom())),
        wxRect(wxPoint(screen.x, screen.y), wxPoint(screen.GetRight(), beside.y - 1 - gap)),
    };
    int best = -1;
    for ( int i = 0; i < 4 && best < 0; i++ )
        if ( sides[i].width >= size.x && sides[i].height >= size.y ) best = i;
    if ( best < 0 )
    {
        // Nowhere at full size: the side where the most of it can be shown
        long most = -1;
        for ( int i = 0; i < 4; i++ )
        {
            const long w = wxMin(sides[i].width, size.x), h = wxMin(sides[i].height, size.y);
            const long area = (w > 0 && h > 0) ? w * h : 0;
            if ( area > most ) { most = area; best = i; }
        }
        size.x = wxMax(min.x, wxMin(size.x, sides[best].width));
        size.y = wxMax(min.y, wxMin(size.y, sides[best].height));
        win->SetSize(size);
    }

    const wxRect side = sides[best];
    wxPoint pos;
    if ( best <= 1 )    // right or left: at the height of the list
    {
        pos.x = best == 0 ? side.x : side.GetRight() + 1 - size.x;
        pos.y = beside.y;
    }
    else                // below or above: at the left of the list
    {
        pos.x = beside.x;
        pos.y = best == 2 ? side.y : side.GetBottom() + 1 - size.y;
    }
    // Keep it on the screen
    pos.x = wxMax(screen.x, wxMin(pos.x, screen.GetRight() + 1 - size.x));
    pos.y = wxMax(screen.y, wxMin(pos.y, screen.GetBottom() + 1 - size.y));
    win->Move(pos);
}

void CompasDev1Dialog::OnShowBtnClick(wxCommandEvent& event)
{
    if ( DT_Dlg == NULL ){
        // Logged step by step: Show froze OpenCPN on Android in 0.1.77
        DevLog(_T("Show: creating the table window"));
        DT_Dlg = new DevTableDialog(this, wxID_ANY, data ) ;
#ifdef __OCPN__ANDROID__
        // A tablet or phone has no room for both: the table takes the place
        // of the list, over the chart, and its Back button brings the list
        // back. The chart area, not the screen: on Android that includes the
        // task bar, and the buttons of the table were out of reach there.
        wxRect area = wxGetClientDisplayRect();
        if ( GetParent() )
            area.Intersect(GetParent()->GetScreenRect());
        DT_Dlg->SetSize(area);
        Hide();
#else
        // Beside the list, so that its buttons stay free
        PlaceBeside(DT_Dlg, GetScreenRect(), DeviationFromDIP(this, 4));
#endif
        DevLog(wxString::Format(_T("Show: placed at %d,%d size %d x %d"),
               DT_Dlg->GetPosition().x, DT_Dlg->GetPosition().y, DT_Dlg->GetSize().x, DT_Dlg->GetSize().y));
        DT_Dlg->Show(true);
        DevLog(_T("Show: shown"));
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
    ClosingByButton = true;
    Close();
}

void CompasDev1Dialog::OnOKBtnClick(wxCommandEvent& event)
{
    // Bearings can only be saved for a named ship and compass
    if ( !data->HasName() && !data->vec.empty() && !SelectShipAndCompass() )
        return;
    data->needsaving = true;
    WriteObjectsToXML(data);
    ClosingByButton = true;
    Close();
}

bool CompasDev1Dialog::SelectShipAndCompass()
{
    PreferenceDlg pref(this, wxID_ANY, data);
    const bool ok = pref.ShowModal() == wxID_OK;
    // Also after Cancel: a ship or compass can have been renamed or deleted
    Dev_PI->SaveConfig();
    Dev_PI->UpdateToolbarTool();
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

    // Make every column wide enough for its header and for its contents.
    // Measured as well: wxQt (Android) sizes columns without their headers,
    // which were cut off there.
    int total = 0;
    const int padding = DeviationFromDIP(this, 16);
    for (int i = 0; i < DevListCtrl->GetColumnCount(); i++) {
        DevListCtrl->SetColumnWidth(i, wxLIST_AUTOSIZE_USEHEADER);
        int width = DevListCtrl->GetColumnWidth(i);
        DevListCtrl->SetColumnWidth(i, wxLIST_AUTOSIZE);
        width = wxMax(width, DevListCtrl->GetColumnWidth(i));
        wxListItem col;
        col.SetMask(wxLIST_MASK_TEXT);
        DevListCtrl->GetColumn(i, col);
        int measured = DevListCtrl->GetTextExtent(col.GetText()).x;
        for (int row = 0; row < DevListCtrl->GetItemCount(); row++)
            measured = wxMax(measured, DevListCtrl->GetTextExtent(DevListCtrl->GetItemText(row, i)).x);
        if (i == 0) {   // the check box
            int w = 0, h = 0;
            if (DevListCtrl->GetImageList(wxIMAGE_LIST_SMALL))
                DevListCtrl->GetImageList(wxIMAGE_LIST_SMALL)->GetSize(0, w, h);
            measured = wxMax(measured, w);
        }
        width = wxMax(width, measured + padding);
        DevListCtrl->SetColumnWidth(i, width);
        total += width;
    }
    // Room for all columns, but no more than fits on the screen: on a phone
    // the list scrolls instead.
    const wxRect screen = wxGetClientDisplayRect();
    DevListCtrl->SetMinSize(wxSize(wxMin(total + DeviationFromDIP(this, 24), screen.width * 8 / 10),
                                   wxMin(DeviationFromDIP(this, 200), screen.height * 4 / 10)));
#ifdef OWN_TITLE_ROW
    // Only at first: later it has the size and place that the user gave it
    if ( !Sized )
    {
        Sized = true;
        FitWithHeader(this);
    }
    // The least that the resize corner leaves of the list, which scrolls then
    DevListCtrl->SetMinSize(wxSize(1, 5 * GetCharHeight()));
#else
    const wxSize present = GetClientSize();
    FlexGridSizer->SetSizeHints(this);
    const wxSize needed = FlexGridSizer->GetMinSize();
    SetClientSize(wxMax(present.x, needed.x), wxMax(present.y, needed.y));
#endif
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


BasicDrawPane::BasicDrawPane(DevTableDialog* parent, wxWindowID winid, const wxPoint& pos, const wxSize& size,
                long style, const wxString& name, compass_data* Data) : wxPanel(parent, winid, pos, size, style|wxFULL_REPAINT_ON_RESIZE, name)
{
    parentdlg = parent;
    
    data = Data;
    Bind(wxEVT_PAINT, &BasicDrawPane::paintEvent, this);
}
BasicDrawPane::~BasicDrawPane()
{
}
  
// On wxQt, draw in a bitmap first: text is measured in a bitmap there (see
// TextFactor), and a window can draw text at another size than a bitmap.
static void RenderTo(wxDC& dc, wxWindow* win, compass_data* data)
{
#ifdef __WXQT__
    const wxSize size = win->GetClientSize();
    if ( size.x <= 0 || size.y <= 0 ) return;
    static int logged = 0;
    const bool log = logged++ < 2;   // the first paints only
    if ( log ) DevLog(wxString::Format(_T("table: bitmap %d x %d"), size.x, size.y));
    wxBitmap bitmap(size.x, size.y, 24);
    wxMemoryDC memory;
    memory.SelectObject(bitmap);
    memory.SetBackground(wxBrush(win->GetBackgroundColour()));
    memory.Clear();
    memory.SetTextForeground(*wxBLACK);
    memory.SetPen(*wxBLACK_PEN);
    if ( log ) DevLog(_T("table: drawing in the bitmap"));
    DoRender(memory, data);
    memory.SelectObject(wxNullBitmap);
    if ( log ) DevLog(_T("table: copying the bitmap to the window"));
    dc.DrawBitmap(bitmap, 0, 0);
#else
    wxUnusedVar(win);
    DoRender(dc, data);
#endif
}

void BasicDrawPane::paintEvent(wxPaintEvent & evt)
{
    wxPaintDC dc(this);
    // Never draw while drawing: a paint that starts another would not end
    static bool painting = false;
    if ( painting ) return;
    painting = true;
    static int logged = 0;
    const bool log = logged < 2;     // the first paints only
    if ( log ) DevLog(wxString::Format(_T("table: paint %d x %d"), GetClientSize().x, GetClientSize().y));
    RenderTo(dc, this, data);
    if ( log ) DevLog(_T("table: painted"));
    logged++;
    painting = false;
}
 
void BasicDrawPane::paintNow()
{
    wxClientDC dc(this);
    RenderTo(dc, this, data);
}

//////////////////////////////////////////////////////////////////////////////////////////////////////

DevTableDialog::DevTableDialog(wxWindow* parent,wxWindowID id, compass_data* Data)
{
    data = Data;
    parentdlg = (CompasDev1Dialog*)parent;
    //(*Initialize(DevTableDialog)
    wxFlexGridSizer* FlexGridSizer1;
    
    wxBoxSizer* BoxSizerButons;
    Create(parent, wxID_ANY, _("Deviation Table"), wxDefaultPosition, wxDefaultSize, wxSTAY_ON_TOP|wxCAPTION|wxCLOSE_BOX|wxSYSTEM_MENU|wxRESIZE_BORDER|wxFRAME_TOOL_WINDOW, _T("wxID_ANY"));
  
    FlexGridSizer1 = new wxFlexGridSizer(2, 1, 0, 0);
    FlexGridSizer1->AddGrowableCol(0);
    FlexGridSizer1->AddGrowableRow(0);
    Panel1 = new BasicDrawPane(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxTAB_TRAVERSAL, wxPanelNameStr, data);
    
    // The drawing is 848 x 600 and scales with the window. Start at that size,
    // corrected for DPI, or smaller if it does not fit on the display.
    wxSize full = DeviationFromDIP(this, wxSize(848, 600));
    const wxSize screen = wxGetClientDisplayRect().GetSize();
    const double fit = wxMin(1.0, wxMin(0.9 * screen.x / full.x, 0.75 * screen.y / full.y));
    full = wxSize(wxRound(full.x * fit), wxRound(full.y * fit));
    Panel1->SetMinSize(full);
    FlexGridSizer1->Add(Panel1, 1, wxALL|wxEXPAND, 5);

    BoxSizerButons = new wxBoxSizer(wxHORIZONTAL);
#ifdef __OCPN__ANDROID__
    CloseBtn = new wxButton(this, wxID_ANY, _("Back"));     // to the list, which is hidden
#else
    CloseBtn = new wxButton(this, wxID_ANY, _("Close"));
#endif
    PrintBtn = NULL;
    PrintPrevBtn = NULL;
#if DEVIATION_CAN_PRINT
    PrintBtn = new wxButton(this, wxID_ANY, _("Print"));
    PrintPrevBtn = new wxButton(this, wxID_ANY, _("Print Preview"));
    BoxSizerButons->Add(PrintPrevBtn, 1, wxALL|wxALIGN_CENTER_VERTICAL, 5);
    BoxSizerButons->Add(PrintBtn, 1, wxALL|wxALIGN_CENTER_VERTICAL, 5);    
    PrintPrevBtn->Bind(wxEVT_BUTTON, &DevTableDialog::OnPrintPreviewBtnClick, this);
    PrintBtn->Bind(wxEVT_BUTTON, &DevTableDialog::OnPrintBtnClick, this);
#endif
    // Also where there is no printing (Android): a PDF can be shared or printed elsewhere
    SaveBtn = new wxButton(this, wxID_ANY, _("Save..."));
    SaveBtn->SetToolTip(_("Save the deviation table and the bearings as PDF or PNG"));
    BoxSizerButons->Add(SaveBtn, 1, wxALL|wxALIGN_CENTER_VERTICAL, 5);
    SaveBtn->Bind(wxEVT_BUTTON, &DevTableDialog::OnSaveBtnClick, this);
    BoxSizerButons->Add(CloseBtn, 1, wxALL|wxALIGN_CENTER_VERTICAL, 5);
    
#ifdef OWN_TITLE_ROW
    FlexGridSizer1->Add(RowWithCorner(this, BoxSizerButons, 5, true), 0, wxEXPAND);
    SetSizerWithHeader(this, FlexGridSizer1);
    FitWithHeader(this);
    // The resize corner can make it a quarter as large
    Panel1->SetMinSize(wxSize(full.x / 4, full.y / 4));
#else
    FlexGridSizer1->Add(BoxSizerButons, 1, wxALL|wxALIGN_RIGHT|wxALIGN_CENTER_VERTICAL, 5);
    SetSizer(FlexGridSizer1);
    FlexGridSizer1->Fit(this);
    const wxSize start = GetSize();
    // It can be made half as large. SetSizeHints also resizes the window to
    // that minimum, so set the size again afterwards.
    Panel1->SetMinSize(wxSize(full.x / 2, full.y / 2));
    FlexGridSizer1->SetSizeHints(this);
    SetSize(start);
    FitOnScreen(this);
    CentreOnScreen();
#endif
    CloseBtn->Bind(wxEVT_BUTTON, &DevTableDialog::OnCloseBtnClick, this);
    Bind(wxEVT_CLOSE_WINDOW, &DevTableDialog::OnClose, this);
}

DevTableDialog::~DevTableDialog()
{
    //(*Destroy(DevTableDialog)
    //*)
}

void DevTableDialog::OnPrintBtnClick(wxCommandEvent& event)
{
#if DEVIATION_CAN_PRINT
    PrintOnInit();
    
     wxPrintDialogData printDialogData(* g_printData);

    wxPrinter printer(&printDialogData);
    MyPrintout printout(data);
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
#endif
}
void DevTableDialog::OnSaveBtnClick(wxCommandEvent& event)
{
    SaveReport(this, data);
}

void DevTableDialog::OnCloseBtnClick(wxCommandEvent& event)
{
    Close();    
}

void DevTableDialog::OnPrintPreviewBtnClick(wxCommandEvent& event)
{
#if DEVIATION_CAN_PRINT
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
    // Landscape pages: a wide frame, as large as fits on the screen
    const wxRect screen = wxGetClientDisplayRect();
    const wxSize wanted = DeviationFromDIP(this, wxSize(1000, 760));
    wxPreviewFrame *frame =
        new wxPreviewFrame(preview, this, _("Compass Deviation Table Print Preview"), wxDefaultPosition,
                           wxSize(wxMin(wanted.x, screen.width * 9 / 10), wxMin(wanted.y, screen.height * 9 / 10)));
    frame->Centre(wxBOTH);
    frame->Initialize();
    frame->Show();
#endif
}
void DevTableDialog::OnClose(wxCloseEvent &event)
{
    parentdlg->DT_Dlg = NULL;
#ifdef __OCPN__ANDROID__
    // The list was hidden while the table was shown
    if ( !parentdlg->IsShown() )
    {
        parentdlg->Show();
        parentdlg->Raise();
    }
#endif
    Destroy();
}


