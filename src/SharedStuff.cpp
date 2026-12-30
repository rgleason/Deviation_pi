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

#include <cmath>
#include "SharedStuff.h"
#include <math.h>
#include <utility>
#include <map>
#include "readwritexml.h"
#include "icons.h"

bool IsDirection(double degrees)
{
    return degrees >= 0.0 && degrees <= 360.0;
}

bool IsVariation(double degrees)
{
    return degrees >= -180.0 && degrees <= 180.0;
}

// Not by adding 360 until it fits: with a very large number that never ends
double LimitTo180(double degrees)
{
    if ( !std::isfinite(degrees) ) return 0.0;
    if ( IsVariation(degrees) ) return degrees;
    return std::remainder(degrees, 360.0);
}

Meassurement::Meassurement ()
{
    compasscourse=0.0;
    compassbearing=0.0;
    truebearing=0.0;
    variation=0.0;
    deviation = 0.0;
    datetime=wxDateTime::Now();
    lat=91.0;
    lon=181.0;
    methode=0;
    enabled=true;
    MeassurementRemarks=wxEmptyString;
}

Meassurement::~Meassurement ()
{    
}

compass_data::compass_data(wxString sname, wxString cname)
{
    shipsname = sname;
    compassname = cname;
    needsaving = false;
    Clear();
}

void compass_data::Clear()
{
    for (size_t i = 0; i < vec.size(); i++)
        delete vec[i];
    vec.clear();
    SendNMEA = false;
    ShowToolbarBtn = true;
    A=0.0;
    B=0.0;
    C=0.0;
    D=0.0;
    E=0.0;
}

compass_data::~compass_data()
{
    Clear();
}

double compass_data::getDeviation( double heading)
{
    double RadCC, dRadCC , Dev;
    RadCC =  heading / 57.2957795131;
    dRadCC = 2*RadCC;
    Dev = A + B*sin(RadCC) + C*cos(RadCC) + D*sin(dRadCC) +  E*cos(dRadCC);
    return Dev;
}

ship_data::ship_data(wxString shipsname)
{}

ship_data::~ship_data()
{}

#include <stdio.h>
#include "spa.h"  //include the SPA header file

double SolarAzimuth( wxDateTime dt, double latitude, double longitude)
{
    //dt.MakeUTC();
    spa_data spa;  //declare the SPA structure
    int result;
    //float min, sec;

    //enter required input values into SPA structure

    spa.year          = dt.GetYear();
    spa.month         = dt.GetMonth(0)+1; //GetMonth returns 0-11
    spa.day           = dt.GetDay(0);
    spa.hour          = dt.GetHour(0);
    spa.minute        = dt.GetMinute(0);
    spa.second        = dt.GetSecond(0);
    spa.timezone      = 0;
    spa.delta_ut1     = 0;
    spa.delta_t       = 67;
    spa.longitude     = longitude;
    spa.latitude      = latitude;
    spa.elevation     = 2.0;
    spa.pressure      = 1000;
    spa.temperature   = 20;
    spa.slope         = 30;
    spa.azm_rotation  = -10;
    spa.atmos_refract = 0.5667;
    spa.function      = SPA_ZA;  //calculate zenith and azimuth

    //call the SPA calculate function and pass the SPA structure
    result = spa_calculate(&spa);

    if (result == 0)  //check for SPA errors
    {
        return spa.azimuth;
        //display the results inside the SPA structure  
    } else printf("SPA Error Code: %d\n", result);

    return 0;
}

void DevLog(const wxString& text)
{
    wxLogMessage(_T("deviation_pi: %s"), text);
    wxLog::FlushActive();
}

// wxQt (Android) measures text with a QFontMetrics of the bare font, which
// does not draw at the size it measures: on the Tab S9 FE the text came out
// about twice as large as measured, so it ran over the table. That is a
// fixed ratio, so it is measured once: draw a sample in a bitmap and compare
// the width of the ink with the width that wx reports. Elsewhere the
// measurement is right, and the factor is 1.
double TextFactor(const wxFont& font)
{
#ifdef __WXQT__
    wxUnusedVar(font);
    static double factor = 0.0;
    if ( factor > 0.0 ) return factor;
    factor = 1.0;
    DevLog(_T("measuring the text size"));

    wxFont sample_font = *wxNORMAL_FONT;
    sample_font.SetPointSize(16);
    const wxString sample = _T("MMMMMMMMMM");
    wxBitmap probe(8, 8, 24);
    wxMemoryDC dc;
    dc.SelectObject(probe);
    dc.SetFont(sample_font);
    const wxSize reported = dc.GetTextExtent(sample);
    dc.SelectObject(wxNullBitmap);
    int drawn = 0;
    if ( reported.x > 0 && reported.y > 0 )
    {
        // Room for text up to 3 times as large as reported, but bounded
        const int margin = 10;
        const int width = wxMin(reported.x * 3 + 2 * margin, 3000);
        const int height = wxMin(reported.y * 3 + 2 * margin, 600);
        wxBitmap bitmap(width, height, 24);
        dc.SelectObject(bitmap);
        dc.SetBackground(*wxWHITE_BRUSH);
        dc.Clear();
        dc.SetFont(sample_font);
        dc.SetTextForeground(*wxBLACK);
        DevLog(wxString::Format(_T("drawing a sample in %d x %d"), width, height));
        dc.DrawText(sample, margin, margin);
        dc.SelectObject(wxNullBitmap);
        DevLog(_T("reading the sample"));
        const wxImage image = bitmap.ConvertToImage();
        const unsigned char* rgb = image.GetData();
        int left = -1, right = -1;
        if ( rgb )
            for ( int y = 0; y < image.GetHeight(); y++ )
            {
                const unsigned char* row = rgb + (size_t)y * image.GetWidth() * 3;
                for ( int x = 0; x < image.GetWidth(); x++ )
                    if ( row[3 * x] < 128 )
                    {
                        if ( left < 0 || x < left ) left = x;
                        if ( x > right ) right = x;
                    }
            }
        if ( left >= 0 )
        {
            drawn = right - left + 1;
            const double measured = drawn / (double)reported.x;
            // Only a plausible ratio: anything else is a failed measurement
            if ( measured >= 0.4 && measured <= 3.0 ) factor = measured;
        }
    }
    DevLog(wxString::Format(_T("text is drawn %.2f times the size wx measures (reported %d, drawn %d px)"),
                            factor, reported.x, drawn));
    return factor;
#else
    wxUnusedVar(font);
    return 1.0;
#endif
}

// The size of text as it is drawn in this dc, in logical units
wxSize TextExtent(wxDC &dc, const wxString& text)
{
    const wxSize size = dc.GetMultiLineTextExtent(text);
    const double factor = TextFactor(dc.GetFont());
    return wxSize(wxRound(size.x * factor), wxRound(size.y * factor));
}

int CharHeight(wxDC &dc)
{
    return wxRound(dc.GetCharHeight() * TextFactor(dc.GetFont()));
}

void DrawTextCenterCenter(wxDC &dc, wxString text, wxPoint pos)
{
    wxSize sz = TextExtent(dc, text);
    dc.DrawText(text, pos.x- (int)sz.x/2, pos.y - (int)sz.y/2 );
}

double least(double a, double b)
{
    if ( a < b )
        return a;
    else 
        return b;
}

// The largest font no taller than maxHeight in this dc, in logical units.
// A fixed number of steps over whole point sizes 1 to 72, each font made with
// an explicit point size: the standard font of Android has its size in
// pixels, its point size is -1 there, and a loop that added 1 to that never
// ended (Show froze OpenCPN in 0.1.77 to 0.1.79).
wxFont FitFont(wxDC &dc, wxFont font, int maxHeight)
{
    int smallest = 1, largest = 72;
    while ( smallest < largest )
    {
        const int middle = (smallest + largest + 1) / 2;
        wxFont tried(font);
        tried.SetPointSize(middle);
        dc.SetFont(tried);
        if ( CharHeight(dc) <= maxHeight )
            smallest = middle;
        else
            largest = middle - 1;
    }
    font.SetPointSize(smallest);
    dc.SetFont(font);
    return font;
}

void DoRender(wxDC &dc, compass_data* Data )
{
    wxCoord w, h;
    dc.GetSize(&w, &h);
    double scaleX = (double)(w-10) / (double)(848.0 );
    double scaleY = (double)(h-10) / (double)(600.0 );

    dc.SetUserScale(least(scaleX, scaleY), least(scaleX, scaleY));
    DrawDeviationTable(dc, Data);
}

// The table, the graph and the terms, in a space of 848 x 600
void DrawDeviationTable(wxDC &dc, compass_data* Data )
{
    compass_data* data = Data;
    int j = 0;
    int CenterY = (int) 848 / 2;
    int BorderLR = 10;
    int LeftLeftPage = BorderLR;
    int RightLeftPage = CenterY - BorderLR;
    int LeftPageWidth = RightLeftPage - LeftLeftPage;
    // Fit the text to the line spacing, whatever the DPI of this dc is.
    wxFont stdFont = FitFont(dc, *wxNORMAL_FONT, 17);
    
    wxFont stdFontSm = FitFont(dc, *wxNORMAL_FONT, 14);
    wxFont ShipFont = FitFont(dc, *wxNORMAL_FONT, 34);

    dc.SetFont(ShipFont); 
    DrawTextCenterCenter(dc, data->shipsname, wxPoint(300 ,30));
   
    dc.SetFont(stdFont);
    DrawTextCenterCenter(dc, data->compassname, wxPoint(300,55));
    DrawTextCenterCenter(dc, _("Compass\nCourse"), wxPoint(52,20));
    DrawTextCenterCenter(dc, _("Deviation"), wxPoint(137,20));
    dc.SetFont(stdFontSm);

//draw table
    dc.DrawLine(wxPoint(20,35), wxPoint(170,35));
    double DevMin = 0.0;
    double DevMax = 0.0;
    double Dev;
    for (int i=0; i<37; i++)
    {
        if ( i % 3 == 0)
            dc.SetFont(stdFontSm.Italic());
       
        DrawTextCenterCenter(dc,        
            wxString::Format(wxT("%03i\u00B0"),i*10), wxPoint(52, 40+15*i));
        Dev =  GetDeviation(i*10.0, data);
        DrawTextCenterCenter( dc, wxString::Format(wxT("%0.1f\u00B0"), Dev), wxPoint(137, 40+15*i) );
        dc.SetFont(stdFontSm);
        if ( Dev < DevMin ) DevMin = Dev; //Keep min/max value for graph scaling
        if ( Dev > DevMax ) DevMax = Dev;
        j = i;
    }

    dc.DrawLine(wxPoint(95,35), wxPoint(95,50+15*j));    
//draw graph

    int pixel_zero=0;
    double  pixel_Deg=0.0;
    double ScaleSteps[] = {0.02, 0.05, 0.1, 0.2, 0.5, 1.0, 2.0, 5.0, 10.0, 20.0, 50.0, 100, 200};
    double bestScaleStep;
    if ( DevMax - DevMin < 0.1 ) // no or (almost) no deviation, still draw a scale
        DevMax = DevMin + 1.0;
    {
        const int lastStep = sizeof(ScaleSteps)/sizeof(ScaleSteps[0]) - 1;
        int i=0;
        while (i < lastStep && ScaleSteps[i] < (DevMax - DevMin)/10) // for 10 scalesteps
            i++;
        bestScaleStep = ScaleSteps[i];
        // A few bearings close together can give a curve of thousands of degrees
        if ( bestScaleStep < (DevMax - DevMin)/10 )
            bestScaleStep = (DevMax - DevMin)/10;

        pixel_Deg = 200/(DevMax - DevMin);
        
        pixel_zero = 200 - (int)( DevMin*pixel_Deg );    
        dc.DrawLine(wxPoint(200,95), wxPoint(400,95)); //Topline
        dc.DrawLine(wxPoint(200,95+360), wxPoint(400,95+360)); //Bottomline
        dc.DrawLine(wxPoint(pixel_zero,95), wxPoint(pixel_zero,95+360)); //zero axis
        //draw messure points
        for (size_t m = 0; m < Data->vec.size(); m++)
        {
        if (Data->vec[m]->enabled)
                dc.DrawCircle( (wxCoord) (Data->vec[m]->deviation*pixel_Deg +pixel_zero), (wxCoord) (Data->vec[m]->compasscourse + 95 ), (wxCoord) 2);
    
        }

        int scale_min = (int) ceil(DevMin / bestScaleStep - 0.001);
        int scale_max = (int) floor(DevMax / bestScaleStep + 0.001);
        for(int c=scale_min;c<=scale_max; c++) //draw scale points
        {
            dc.DrawLine(wxPoint(c * bestScaleStep * pixel_Deg +pixel_zero,93), wxPoint(c * bestScaleStep * pixel_Deg +pixel_zero,95));
            if ( c % 2 == 0)
            {
                if ( bestScaleStep >= 1.0 )
                    DrawTextCenterCenter( dc, wxString::Format(wxT("%3.0f\u00B0"), c*bestScaleStep ), wxPoint(c * bestScaleStep * pixel_Deg +pixel_zero, 85) );
                else
                    DrawTextCenterCenter( dc, wxString::Format(wxT("%4.1f\u00B0"), c*bestScaleStep ), wxPoint(c * bestScaleStep * pixel_Deg +pixel_zero, 85) );
            }
            for ( int cc =30; cc < 360;cc=cc + 30 )
            {
                dc.DrawLine(wxPoint(c * bestScaleStep * pixel_Deg +pixel_zero, cc + 94), 
                            wxPoint(c * bestScaleStep * pixel_Deg +pixel_zero, cc + 96));
                dc.DrawLine(wxPoint(c * bestScaleStep * pixel_Deg +pixel_zero-1, cc+95), 
                            wxPoint(c * bestScaleStep * pixel_Deg +pixel_zero+1, cc+95));
                if (c == 0)
                    DrawTextCenterCenter( dc, wxString::Format(wxT("%03i\u00B0"), cc), wxPoint(pixel_zero+15, cc+95 ));
            }     
            
        }
    }

    wxPoint Prev, Curr;
    Prev = wxPoint((int) (GetDeviation(0.0, data)*pixel_Deg) + pixel_zero, 95);
    for (int ii=1; ii<361; ii++)
    {
        Curr = wxPoint( (int) (GetDeviation( ii*1.0, data )*pixel_Deg +pixel_zero), 95+ii );
        dc.DrawLine( Prev, Curr);
        Prev = Curr;
    }
    //draw signature
    initialize_images();
    if ( _img_logoOpenCPN->IsOk() )
        dc.DrawBitmap(*_img_logoOpenCPN, wxPoint(300, 490));
    dc.DrawText(_("Date:") + wxDateTime::Now().Format(_T(" %d-%m-%Y")), 200,500 );
    dc.DrawText(_("Signature:.............................."), 200,560 );
       
    //draw backside
    dc.DrawLine( 468, 20, 818, 20 );
    dc.DrawLine( 818, 20, 818, 580 );
    dc.DrawLine( 818, 580, 468, 580 );
    dc.DrawLine( 468, 580, 468, 20 );
    dc.DrawText(_("Deviation terms according formula:"), 480, 40 );
    dc.DrawText(wxT("Dev=A + B.sin(CC) + C.cos(CC) + D.sin(2.CC) + E.cos(2.CC)"), 480, 60 );
    dc.DrawText(_("where:"),480, 80 );
    dc.DrawText(_("CC = Compass Course"), 500, 100 );
    dc.DrawText(wxString::Format(_("A = %3f (fixed alignment error)"), Data->A), 500, 120);
    dc.DrawText(wxString::Format(_("B = %3f (abeam fixed magnetic error)"), Data->B),500, 140);
    dc.DrawText(wxString::Format(_("C = %3f (fore and aft fixed magnetic error)"), Data->C), 500, 160);
    dc.DrawText(wxString::Format(_("D = %3f (abeam induced magnetic error)"), Data->D), 500, 180);
    dc.DrawText(wxString::Format(_("E = %3f (fore and aft induced magnetic error)"), Data->E), 500, 200);
    
    dc.DrawText(wxT("\u00A9R.D.teE."), 470, 565);
    // draw some text

    int used = 0;
    for (size_t i = 0; i < Data->vec.size(); i++)
        if (Data->vec[i]->enabled) used++;
    if ( used < 6 )
    {
        wxFont WarningFont = FitFont(dc, *wxNORMAL_FONT, 50);
        dc.SetFont(WarningFont);
        DrawTextCenterCenter(dc, _("You don't have enough\n bearings entered \nConsider this output as \nNOT valid"), wxPoint(300, 300) );
        dc.SetFont(stdFont);
    }
   
}

void CalcSqueredDev(compass_data* Data)
{
    // Least squares fit of  Dev = A + B.sin(CC) + C.cos(CC) + D.sin(2.CC) + E.cos(2.CC)
    // Solves the 5 normal equations with Gaussian elimination.
    const int N = 5;
    double m[N][N+1] = {{0}};
    int used = 0;
    for (size_t i = 0; i < Data->vec.size(); i++)
    {
        if (!Data->vec[i]->enabled) continue;
        used++;
        const double cc = Data->vec[i]->compasscourse / 57.2957795131;
        const double f[N] = {1.0, sin(cc), cos(cc), sin(2*cc), cos(2*cc)};
        for (int r = 0; r < N; r++)
        {
            for (int c = 0; c < N; c++) m[r][c] += f[r]*f[c];
            m[r][N] += f[r] * Data->vec[i]->deviation;
        }
    }

    double x[N] = {0};
    if (used > 0)
    {
        // With too few bearings there is no unique answer. This tiny bias then
        // selects the flattest curve; it is far below 0.1 degree otherwise.
        const double bias[N] = {1e-9, 1e-7, 1e-7, 1e-5, 1e-5};
        for (int r = 0; r < N; r++) m[r][r] += bias[r];

        for (int p = 0; p < N; p++)
        {
            int best = p;
            for (int r = p+1; r < N; r++)
                if (fabs(m[r][p]) > fabs(m[best][p])) best = r;
            for (int c = 0; c <= N; c++) std::swap(m[p][c], m[best][c]);
            for (int r = p+1; r < N; r++)
            {
                const double k = m[r][p] / m[p][p];
                for (int c = p; c <= N; c++) m[r][c] -= k*m[p][c];
            }
        }
        for (int r = N-1; r >= 0; r--)
        {
            x[r] = m[r][N];
            for (int c = r+1; c < N; c++) x[r] -= m[r][c]*x[c];
            x[r] /= m[r][r];
            if (fabs(x[r]) < 5e-7) x[r] = 0; // no "-0.000000" in the table
        }
    }
    Data->A=x[0];
    Data->B=x[1];
    Data->C=x[2];
    Data->D=x[3];
    Data->E=x[4];
}

double GetDeviation(double CompassCourse,compass_data* Data)
{
    double RadCC, dRadCC , Dev;
//     if ( Data->needsaving ){
//         CalcSqueredDev(Data);
//         WriteObjectsToXML(Data);
//     }
    RadCC =  CompassCourse / 57.2957795131;
    dRadCC = 2*RadCC;
    Dev = Data->A + Data->B*sin(RadCC) + Data->C*cos(RadCC) + Data->D*sin(dRadCC) +  Data->E*cos(dRadCC);
    return Dev;
}

