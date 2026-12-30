/******************************************************************************
 * $Id: deviation_pi.h,v 1.0 2011/02/26 01:54:37 nohal Exp $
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

#ifndef _DeviationPI_H_
#define _DeviationPI_H_

#include "wx/wxprec.h"

#ifndef  WX_PRECOMP
  #include "wx/wx.h"
#endif //precompiled headers

#include <wx/fileconf.h>

#include "version.h"

#include "ocpn_plugin.h"


#include "wx/jsonreader.h"
#include "wx/jsonwriter.h"
#include "preferencedlg.h"
#include "compass.h"

#include "nmea0183.h"
#include <wx/datetime.h>
#include <wx/listctrl.h>
#include <wx/datectrl.h>
#include <wx/dateevt.h>
#include <wx/timectrl.h>
#include <wx/valnum.h>

#include "readwritexml.h"
#include "SharedStuff.h"
#include "bearingdlg.h"
#include "spa.h"
#include "printing.h"
#include "preferencedlg.h"
#include "window_header.h"

//----------------------------------------------------------------------------------------------------------
//    The PlugIn Class Definition
//----------------------------------------------------------------------------------------------------------

#define Deviation_TOOL_POSITION    -1        // Request default positioning of toolbar tool

class deviation_pi;
class PreferenceDlg;
class Compass;
class Meassurement;
class DevDialog;
class DevTableDialog;
class BasicDrawPane;
class CompasDev1Dialog;

class deviation_pi : public opencpn_plugin_118
{
public:
    deviation_pi(void *ppimgr);

//    The required PlugIn Methods
    int Init(void);
    bool DeInit(void);

    int GetAPIVersionMajor();
    int GetAPIVersionMinor();
    int GetPlugInVersionMajor();
    int GetPlugInVersionMinor();
    int GetPlugInVersionPatch();
    int GetPlugInVersionPost();

    wxBitmap *GetPlugInBitmap();
    wxString GetCommonName();
    wxString GetShortDescription();
    wxString GetLongDescription();
	  //from Shipdriver for definition of panel icon
//	  wxBitmap m_panelBitmap;
//    The required override PlugIn Methods
    void SetCursorLatLon(double lat, double lon);
    void SetPositionFixEx(PlugIn_Position_Fix_Ex &pfix);
    int GetToolbarToolCount(void);
    bool SaveConfig(void);
    bool LoadConfig(void);
    void ShowPreferencesDialog( wxWindow* parent );
    void RearrangeWindow();
    void OnToolbarToolCallback(int id);
    void SetIconType();
    void UpdateToolbarTool();   // add or remove the toolbar button, as chosen

//    Optional plugin overrides
    void SetColorScheme(PI_ColorScheme cs);
    void SetPluginMessage(wxString &message_id, wxString &message_body); 
    void DoRouteLegRequest();
    void SetNMEASentence(wxString &sentence);
    void SendNMEASentence(wxString sentence);
    void SendTrueHeading( double heading );
    
//    Deviation Declarations
    void DrawToolbarBtnNumber( float dev ); 
    void RequestPluginMessage(wxString MessageID, wxJSONValue message);
    wxString ComputeChecksum( wxString sentence );
    void SendTrueCourse(double CompasCourse);
    void SendDeviation();
    void SendDeviationAt(double CompasCourse);
    
    wxString filename;
    Compass* aCompass;
    wxWindow       *m_parent_window;

private:
    static wxString IconFile();  // the installed SVG icon
    wxFileConfig     *m_pconfig;
    wxString      m_shareLocation;
    wxString      ShipsName;
    wxString        CompassName;
    int          i_ShowLiveIcon;
    bool          b_ShowIcon;
    wxString        m_LastValue;
    double        g_var;
    int           i_leftclick_dev_tool_id;
    NMEA0183      m_NMEA0183;                 // Used to parse NMEA Sentences
    short         mPriHeadingM, mPriDateTime;
    wxDateTime    mUTCDateTime;
    double        mHdm;
    int           m_liveSize;   // pixel size that m_liveIcon was made for
    wxString      m_iconFile;   // the installed toolbar icon
    wxBitmap      m_liveIcon;   // the icon, without a number in it
    wxBitmap      m_panelBitmap; // the icon in OpenCPN's plugin list
};

class CompasDev1Dialog: public wxFrame
{
	public:
		CompasDev1Dialog(wxWindow *parent,
            const wxString &title,
            compass_data* Data=NULL );
		virtual ~CompasDev1Dialog();

		//(*Declarations(CompasDev1Dialog)
        wxFlexGridSizer* FlexGridSizer; 
		wxListCtrl* DevListCtrl;
        wxBoxSizer* BoxSizerButons;
        wxButton* AddBtn;
        wxButton* DeleteBtn;
        wxButton* EditBtn;
        wxButton* ShowBtn;
        wxButton* CancelBtn;
        wxButton* CloseBtn;
        
        void OnClose(wxCloseEvent &event);
        void OnAddBtnClick(wxCommandEvent& event);
        void OnDeleteBtnClick(wxCommandEvent& event);
        void OnEditBtnClick(wxCommandEvent& event);
        void OnShowBtnClick(wxCommandEvent& event);
        void OnCancelBtnClick(wxCommandEvent& event);
        void OnOKBtnClick(wxCommandEvent& event);
        void OnNameBtnClick(wxCommandEvent& event);
        void OnShipChoice(wxCommandEvent& event);
        void OnCompassChoice(wxCommandEvent& event);
        void ShipChosen();
        void CompassChosen();
        void UseCompass(const wxString& ship, const wxString& compass);
        void OnDevListCtrlItemSelect(wxListEvent& event);
        void OnDevListCtrlItemDeselect(wxListEvent& event);
		void OnDevListCtrlItemActivated(wxListEvent& event);
        void OnConnectionToggleEnableMouse(wxMouseEvent& event);
        void OnRightDown(wxMouseEvent& event);
        void EnableItem(const long index);
        //bool Show();
        void FillSourceList(void) ;
        void UpdateWindows(void);
        void ShowCompass();
        void AskForName();
        compass_data* data;
        DevTableDialog* DT_Dlg;
        //BearingDlg* B_Dlg;

	private:
        
       // wxPreviewFrameModalityKind m_previewModality;
        
		//(*Handlers(CompasDev1Dialog)
		//*)
        bool EditBearing(Meassurement* mess, bool isNew);
        void BearingsChanged();
        long GetSelectedBearing();
        bool SelectShipAndCompass();
        void ShowName();
        wxChoice* ShipChoice;
        wxChoice* CompassChoice;
        bool ClosingByButton;   // OK or Cancel, which decide about saving
#ifdef OWN_TITLE_ROW
        bool Sized;             // the window has got its first size
#endif
};






class BasicDrawPane : public wxPanel
{
public:
    BasicDrawPane(DevTableDialog *parent,
                wxWindowID winid = wxID_ANY,
                const wxPoint& pos = wxDefaultPosition,
                const wxSize& size = wxDefaultSize,
                long style = wxTAB_TRAVERSAL | wxNO_BORDER,
                const wxString& name = wxPanelNameStr,
                compass_data* Data=NULL);
    ~BasicDrawPane();
    void paintEvent(wxPaintEvent & evt);
    void paintNow();
    DevTableDialog *parentdlg;
    compass_data* data;
};

class DevTableDialog: public wxFrame
{
public:

    DevTableDialog(wxWindow* parent,wxWindowID id = wxID_ANY, compass_data* Data=NULL);
    virtual ~DevTableDialog();
    compass_data* data;
private:

    //(*Handlers(DevTableDialog)
    void OnClose(wxCloseEvent &event);
    void OnPrintBtnClick(wxCommandEvent& event);
    void OnCloseBtnClick(wxCommandEvent& event);
    void OnPrintPreviewBtnClick(wxCommandEvent& event);
    void OnSaveBtnClick(wxCommandEvent& event);
    //*)

    //(*Declarations(DevTableDialog)
    BasicDrawPane* Panel1;
    wxButton* PrintBtn;
    wxButton* PrintPrevBtn;
    wxButton* SaveBtn;
    wxButton* CloseBtn;
    CompasDev1Dialog *parentdlg;
    //*)
};


#endif
