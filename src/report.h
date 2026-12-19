/*
 * Deviation report: the deviation table and the list of bearings, on A4
 * landscape pages. Printed, previewed and saved as PDF or PNG.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#ifndef REPORT_H
#define REPORT_H

#include "wx/wxprec.h"
#ifndef WX_PRECOMP
  #include "wx/wx.h"
#endif

#include "SharedStuff.h"

// Every page is drawn in a logical space of this size, which has the
// proportions of A4 landscape. The caller sets scale and origin of the dc.
const int REPORT_WIDTH = 848;
const int REPORT_HEIGHT = 600;

// Page 1 is the deviation table, the bearings follow on the next pages.
int ReportPageCount(const compass_data* data);

// Draws page 1..ReportPageCount() in the logical space above.
void DrawReportPage(wxDC& dc, compass_data* data, int page);

// Asks for a file name and saves the report as PDF, or as PNG images.
void SaveReport(wxWindow* parent, compass_data* data);

#endif // REPORT_H
