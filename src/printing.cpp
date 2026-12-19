/////////////////////////////////////////////////////////////////////////////
// Name:        samples/printing.cpp
// Purpose:     Printing demo for wxWidgets
// Author:      Julian Smart
// Modified by: Francesco Montorsi
// Created:     1995
// Copyright:   (c) Julian Smart
// Licence:     wxWindows licence
/////////////////////////////////////////////////////////////////////////////

// For compilers that support precompilation, includes "wx/wx.h".
// #include "wx/wxprec.h"
// 
// #ifdef __BORLANDC__
//     #pragma hdrstop
// #endif
// 
// #ifndef WX_PRECOMP
//     #include "wx/wx.h"
//     #include "wx/log.h"
// #endif
// 
// #if !wxUSE_PRINTING_ARCHITECTURE
//     #error "You must set wxUSE_PRINTING_ARCHITECTURE to 1 in setup.h, and recompile the library."
// #endif
// 
// #include <ctype.h>
// #include "wx/metafile.h"
// #include "wx/print.h"
// #include "wx/printdlg.h"
// #include "wx/image.h"
// #include "wx/accel.h"
// 
// #if wxUSE_POSTSCRIPT
//     #include "wx/generic/printps.h"
//     #include "wx/generic/prntdlgg.h"
// #endif
// 
// #if wxUSE_GRAPHICS_CONTEXT
//     #include "wx/graphics.h"
// #endif
// 
// #ifdef __WXMAC__
//     #include "wx/osx/printdlg.h"
// #endif

#include "printing.h"
#include "report.h"

#if DEVIATION_CAN_PRINT

// #ifndef wxHAS_IMAGES_IN_RESOURCES
//     #include "../sample.xpm"
// #endif

// Global print data, to remember settings during the session
wxPrintData *g_printData = NULL;

// Global page setup data
wxPageSetupDialogData* g_pageSetupData = NULL;



// ----------------------------------------------------------------------------
// MyApp
// ----------------------------------------------------------------------------

// wxIMPLEMENT_APP(MyApp);
// 
bool PrintOnInit(void)
{
//     if ( !wxApp::OnInit() )
//         return false;
// 
//     wxInitAllImageHandlers();
// 

    // init global objects, once: they keep the user's choices for the session
    // -------------------
    if ( g_printData && g_pageSetupData )
        return true;
    delete g_printData;
    delete g_pageSetupData;
    g_printData = new wxPrintData;

    // You could set an initial paper size here
#if 0
    g_printData->SetPaperId(wxPAPER_LETTER); // for Americans
    g_printData->SetPaperId(wxPAPER_A4);    // for everyone else
#endif
    // The table is wide: landscape A4
    g_printData->SetOrientation( wxLANDSCAPE );
    g_printData->SetPaperId(wxPAPER_A4);

    g_pageSetupData = new wxPageSetupDialogData;

    // copy over initial paper size and orientation from print record
    (*g_pageSetupData) = *g_printData;

    // Page margins in mm: most printers can not print up to the edge
    g_pageSetupData->SetMarginTopLeft(wxPoint(10, 10));
    g_pageSetupData->SetMarginBottomRight(wxPoint(10, 10));

    return true;
}

int PrintOnExit()
{
    delete g_printData;
    delete g_pageSetupData;
    g_printData = NULL;
    g_pageSetupData = NULL;

    return 0;//wxApp::OnExit();
}



bool MyPrintout::OnPrintPage(int page)
{
    wxDC *dc = GetDC();
    if ( !dc || !HasPage(page) )
        return false;

    // Fit the page into the margins, centred
    const wxSize size(REPORT_WIDTH, REPORT_HEIGHT);
    FitThisSizeToPageMargins(size, *g_pageSetupData);
    const wxRect fit = GetLogicalPageMarginsRect(*g_pageSetupData);
    OffsetLogicalOrigin((fit.width - size.x) / 2, (fit.height - size.y) / 2);

    DrawReportPage(*dc, data, page);
    return true;
}

void MyPrintout::GetPageInfo(int *minPage, int *maxPage, int *selPageFrom, int *selPageTo)
{
    *minPage = 1;
    *maxPage = ReportPageCount(data);
    *selPageFrom = 1;
    *selPageTo = *maxPage;
}

bool MyPrintout::HasPage(int pageNum)
{
    return pageNum >= 1 && pageNum <= ReportPageCount(data);
}

#endif // DEVIATION_CAN_PRINT
