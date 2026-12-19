/*
 * Deviation report: the deviation table and the list of bearings, on A4
 * landscape pages. Printed, previewed and saved as PDF or PNG.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "report.h"

#include <cstdarg>
#include <cstdio>
#include <string>
#include <vector>
#include <wx/file.h>
#include <wx/filename.h>
#include <wx/image.h>

#include "ocpn_plugin.h"

// ---------------------------------------------------------------------------
// The bearings pages
// ---------------------------------------------------------------------------

static const int MARGIN = 10;                       // left and right
static const int HEADER_TOP = 72;                   // column headings
static const int HEADER_HEIGHT = 34;                // two lines
static const int ROWS_TOP = HEADER_TOP + HEADER_HEIGHT;
static const int ROW_HEIGHT = 17;
static const int FOOTER_TOP = 578;
static const int ROWS_PER_PAGE = (FOOTER_TOP - 6 - ROWS_TOP) / ROW_HEIGHT;

int ReportPageCount(const compass_data* data)
{
    const int bearings = (int)data->vec.size();
    return 1 + (bearings + ROWS_PER_PAGE - 1) / ROWS_PER_PAGE;
}

static wxString MethodName(int methode)
{
    switch ( methode )
    {
        case 1: return _("Sun bearing");
        case 2: return _("Sun bearing shadowline");
        case 3: return _("Bearing from Route");
        default: return _("Bearing");
    }
}

// Shortens the text with "..." until it fits the width
static wxString FitText(wxDC& dc, wxString text, int width)
{
    text.Replace(_T("\r"), wxEmptyString);
    text.Replace(_T("\n"), _T(" "));
    if ( dc.GetTextExtent(text).x <= width ) return text;
    const wxString dots = _T("...");
    while ( !text.IsEmpty() && dc.GetTextExtent(text + dots).x > width )
        text.RemoveLast();
    return text + dots;
}

struct Column
{
    wxString heading;
    int left;
    int width;
    bool centered;
};

static void DrawCell(wxDC& dc, const Column& column, int top, int height, const wxString& text)
{
    const int padding = 3;
    const wxString shown = FitText(dc, text, column.width - 2 * padding);
    const wxSize size = dc.GetTextExtent(shown);
    int x = column.left + padding;
    if ( column.centered ) x = column.left + (column.width - size.x) / 2;
    dc.DrawText(shown, x, top + (height - size.y) / 2);
}

static void DrawBearingsPage(wxDC& dc, compass_data* data, int page)
{
    const int right = REPORT_WIDTH - MARGIN;
    const Column columns[] = {
        { _("Used"),                MARGIN, 34,  true },
        { _("Date/Time"),           44,     112, false },
        { _("Method"),              156,    132, false },
        { _("Compass\nCourse"),     288,    58,  true },
        { _("Compass\nBearing"),    346,    58,  true },
        { _("True\nBearing"),       404,    58,  true },
        { _("Variation"),           462,    58,  true },
        { _("Deviation"),           520,    58,  true },
        { _("Remarks"),             578,    right - 578, false },
    };
    const int count = sizeof(columns) / sizeof(columns[0]);

    // Title: ship and compass, the same as on the deviation table
    wxFont textFont = FitFont(dc, *wxNORMAL_FONT, ROW_HEIGHT - 4);
    wxFont shipFont = FitFont(dc, *wxNORMAL_FONT, 2 * (ROW_HEIGHT - 4)).Bold();
    dc.SetFont(shipFont);
    dc.DrawText(data->shipsname, MARGIN, 8);
    const int titleBottom = 8 + dc.GetCharHeight();
    dc.SetFont(textFont);
    dc.DrawText(_("Compass") + _T(": ") + data->compassname, MARGIN, titleBottom + 2);

    wxFont headingFont = textFont;
    headingFont.MakeBold();
    dc.SetFont(headingFont);
    const wxString title = _("Bearings");
    dc.DrawText(title, right - dc.GetTextExtent(title).x, titleBottom + 2);

    // Column headings
    dc.SetPen(*wxBLACK_PEN);
    for ( int c = 0; c < count; c++ )
    {
        const wxSize size = dc.GetMultiLineTextExtent(columns[c].heading);
        int x = columns[c].left + 3;
        if ( columns[c].centered ) x = columns[c].left + (columns[c].width - size.x) / 2;
        dc.DrawText(columns[c].heading, x, HEADER_TOP + HEADER_HEIGHT - 3 - size.y);
    }
    dc.DrawLine(MARGIN, ROWS_TOP, right, ROWS_TOP);

    // The bearings of this page
    dc.SetFont(textFont);
    const wxPen rowPen(wxColour(190, 190, 190), 1);
    const size_t first = (size_t)(page - 2) * ROWS_PER_PAGE;
    int y = ROWS_TOP;
    for ( size_t i = first; i < data->vec.size() && i < first + ROWS_PER_PAGE; i++ )
    {
        const Meassurement* m = data->vec[i];
        const wxString cells[] = {
            m->enabled ? _("Yes") : _("No"),
            m->datetime.Format(_T("%x %H:%M")),
            MethodName(m->methode),
            wxString::Format(_T("%05.1f\u00B0"), m->compasscourse),
            wxString::Format(_T("%05.1f\u00B0"), m->compassbearing),
            wxString::Format(_T("%05.1f\u00B0"), m->truebearing),
            wxString::Format(_T("%0.1f\u00B0"), m->variation),
            wxString::Format(_T("%0.1f\u00B0"), m->deviation),
            m->MeassurementRemarks,
        };
        // A bearing that is not used is grey: it is not in the table
        dc.SetTextForeground(m->enabled ? *wxBLACK : wxColour(128, 128, 128));
        for ( int c = 0; c < count; c++ )
            DrawCell(dc, columns[c], y, ROW_HEIGHT, cells[c]);
        y += ROW_HEIGHT;
        dc.SetPen(rowPen);
        dc.DrawLine(MARGIN, y, right, y);
    }
    dc.SetTextForeground(*wxBLACK);
    dc.SetPen(*wxBLACK_PEN);

    // Footer
    const wxString printed = _("Date:") + wxDateTime::Now().Format(_T(" %d-%m-%Y"));
    dc.DrawText(printed, MARGIN, FOOTER_TOP);
    const wxString pageText = wxString::Format(_("Page %d of %d"), page, ReportPageCount(data));
    dc.DrawText(pageText, right - dc.GetTextExtent(pageText).x, FOOTER_TOP);
}

void DrawReportPage(wxDC& dc, compass_data* data, int page)
{
    // Black on white, also when OpenCPN shows a dark colour scheme
    dc.SetTextForeground(*wxBLACK);
    dc.SetPen(*wxBLACK_PEN);
    dc.SetBrush(*wxWHITE_BRUSH);
    dc.SetBackgroundMode(wxTRANSPARENT);
    if ( page <= 1 )
        DrawDeviationTable(dc, data);
    else
        DrawBearingsPage(dc, data, page);
}

// ---------------------------------------------------------------------------
// Saving
// ---------------------------------------------------------------------------

// A4 landscape, 200 dots per inch, 10 mm margins
static const double PAGE_WIDTH_MM = 297.0;
static const double PAGE_HEIGHT_MM = 210.0;
static const int DPI = 200;

static wxImage RenderPage(compass_data* data, int page)
{
    const int w = wxRound(PAGE_WIDTH_MM / 25.4 * DPI);
    const int h = wxRound(PAGE_HEIGHT_MM / 25.4 * DPI);
    const int margin = wxRound(10.0 / 25.4 * DPI);
    wxBitmap bitmap(w, h, 24);
    wxMemoryDC dc;
    dc.SelectObject(bitmap);
    dc.SetBackground(*wxWHITE_BRUSH);
    dc.Clear();
    const double scale = wxMin((w - 2.0 * margin) / REPORT_WIDTH, (h - 2.0 * margin) / REPORT_HEIGHT);
    dc.SetUserScale(scale, scale);
    dc.SetDeviceOrigin(wxRound((w - REPORT_WIDTH * scale) / 2), wxRound((h - REPORT_HEIGHT * scale) / 2));
    DrawReportPage(dc, data, page);
    dc.SelectObject(wxNullBitmap);
    return bitmap.ConvertToImage();
}

// PDF RunLengthDecode: small for pages that are mostly white
static void RunLength(const unsigned char* p, size_t n, std::string& out)
{
    size_t i = 0;
    while ( i < n )
    {
        size_t run = 1;
        while ( i + run < n && run < 128 && p[i + run] == p[i] ) run++;
        if ( run >= 2 )
        {
            out += (char)(257 - run);
            out += (char)p[i];
            i += run;
            continue;
        }
        const size_t start = i;
        size_t length = 0;
        while ( i < n && length < 128 )
        {
            if ( i + 1 < n && p[i] == p[i + 1] ) break;
            i++;
            length++;
        }
        out += (char)(length - 1);
        out.append((const char*)p + start, length);
    }
    out += (char)128; // end of data
}

static std::string PdfFormat(const char* format, ...)
{
    char buffer[512];
    va_list args;
    va_start(args, format);
    vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);
    return std::string(buffer);
}

// One picture per page. Objects: 1 catalog, 2 page list, then for every
// page its page, contents and image.
static bool SavePdf(const wxString& path, compass_data* data)
{
    const int pages = ReportPageCount(data);
    const int objects = 2 + 3 * pages;
    std::vector<size_t> offsets(objects + 1, 0);
    std::string pdf = "%PDF-1.4\n%\xE2\xE3\xCF\xD3\n";

    offsets[1] = pdf.size();
    pdf += "1 0 obj\n<< /Type /Catalog /Pages 2 0 R >>\nendobj\n";
    offsets[2] = pdf.size();
    pdf += "2 0 obj\n<< /Type /Pages /Kids [";
    for ( int p = 0; p < pages; p++ )
        pdf += PdfFormat(" %d 0 R", 3 + 3 * p);
    pdf += PdfFormat(" ] /Count %d >>\nendobj\n", pages);

    // A4 landscape in points. Whole numbers: %f writes a decimal comma in
    // some languages, which PDF does not understand.
    const int width = wxRound(PAGE_WIDTH_MM / 25.4 * 72);
    const int height = wxRound(PAGE_HEIGHT_MM / 25.4 * 72);
    for ( int p = 0; p < pages; p++ )
    {
        const int pageObject = 3 + 3 * p;
        const int contents = pageObject + 1;
        const int picture = pageObject + 2;

        offsets[pageObject] = pdf.size();
        pdf += PdfFormat("%d 0 obj\n<< /Type /Page /Parent 2 0 R /MediaBox [0 0 %d %d] "
                      "/Resources << /XObject << /Im0 %d 0 R >> >> /Contents %d 0 R >>\nendobj\n",
                      pageObject, width, height, picture, contents);

        const std::string draw = PdfFormat("q %d 0 0 %d 0 0 cm /Im0 Do Q\n", width, height);
        offsets[contents] = pdf.size();
        pdf += PdfFormat("%d 0 obj\n<< /Length %d >>\nstream\n", contents, (int)draw.size());
        pdf += draw;
        pdf += "endstream\nendobj\n";

        const wxImage image = RenderPage(data, p + 1);
        if ( !image.IsOk() ) return false;
        std::string pixels;
        RunLength(image.GetData(), (size_t)image.GetWidth() * image.GetHeight() * 3, pixels);
        offsets[picture] = pdf.size();
        pdf += PdfFormat("%d 0 obj\n<< /Type /XObject /Subtype /Image /Width %d /Height %d "
                      "/ColorSpace /DeviceRGB /BitsPerComponent 8 /Filter /RunLengthDecode "
                      "/Length %d >>\nstream\n",
                      picture, image.GetWidth(), image.GetHeight(), (int)pixels.size());
        pdf += pixels;
        pdf += "\nendstream\nendobj\n";
    }

    const size_t xref = pdf.size();
    pdf += PdfFormat("xref\n0 %d\n0000000000 65535 f \n", objects + 1);
    for ( int i = 1; i <= objects; i++ )
        pdf += PdfFormat("%010lu 00000 n \n", (unsigned long)offsets[i]);
    pdf += PdfFormat("trailer\n<< /Size %d /Root 1 0 R >>\nstartxref\n%lu\n%%EOF\n",
                  objects + 1, (unsigned long)xref);

    wxFile file;
    if ( !file.Create(path, true) ) return false;
    return file.Write(pdf.data(), pdf.size()) == pdf.size() && file.Close();
}

// One image per page: name.png, name-2.png, name-3.png ...
static bool SavePng(const wxString& path, compass_data* data)
{
    if ( wxImage::FindHandler(wxBITMAP_TYPE_PNG) == NULL ) return false;
    const int pages = ReportPageCount(data);
    for ( int p = 1; p <= pages; p++ )
    {
        wxFileName name(path);
        if ( p > 1 ) name.SetName(name.GetName() + wxString::Format(_T("-%d"), p));
        if ( !RenderPage(data, p).SaveFile(name.GetFullPath(), wxBITMAP_TYPE_PNG) )
            return false;
    }
    return true;
}

void SaveReport(wxWindow* parent, compass_data* data)
{
    // A file name from the ship and compass, without characters that are not
    // allowed in file names
    wxString suggested = data->shipsname + _T(" ") + data->compassname + _T(" ") + _("deviation");
    const wxString forbidden = _T("\\/:*?\"<>|");
    for ( size_t i = 0; i < forbidden.Length(); i++ )
        suggested.Replace(wxString(forbidden[i]), _T("_"));
    suggested.Trim().Trim(false);
    suggested += _T(".pdf");

#ifdef __OCPN__ANDROID__
    const wxString wildcard = _T("*.pdf");
#else
    const wxString wildcard = _("PDF files (*.pdf)|*.pdf|PNG images (*.png)|*.png");
#endif
    wxString path;
    if ( PlatformFileSelectorDialog(parent, &path, _("Save deviation table and bearings"),
                                    GetWritableDocumentsDir(), suggested, wildcard) != wxID_OK
         || path.IsEmpty() )
        return;

    wxFileName name(path);
    const bool png = name.GetExt().Lower() == _T("png");
    if ( !png && name.GetExt().Lower() != _T("pdf") )
        name.SetExt(_T("pdf"));
#if defined(__WXMSW__) || defined(__WXGTK__)
    if ( name.FileExists() &&
         wxMessageBox(_("Overwrite existing file?"), _("Save"), wxYES_NO|wxICON_QUESTION, parent) != wxYES )
        return;
#endif

    wxBusyCursor busy;
    const bool ok = png ? SavePng(name.GetFullPath(), data) : SavePdf(name.GetFullPath(), data);
    if ( !ok )
        wxMessageBox(_("The file could not be saved:") + _T("\n") + name.GetFullPath(),
                     _("Save"), wxOK|wxICON_ERROR, parent);
}
