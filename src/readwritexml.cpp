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
#include "readwritexml.h"
#include <wx/ffile.h>
#include <wx/file.h>
#include <wx/filename.h>
#include <wx/log.h>
#include "SharedStuff.h"

// All names in the file are UTF-8. Numbers always use a decimal point, but
// older versions wrote a comma in some languages, so both are accepted.

static wxString GetText(const TiXmlElement* node, const char* name)
{
    const char* value = node->Attribute(name);
    return value ? wxString::FromUTF8(value) : wxString();
}

static void SetText(TiXmlElement* node, const char* name, const wxString& value)
{
    node->SetAttribute(name, static_cast<const char*>(value.utf8_str()));
}

// False if it is there, but not a number
static bool GetNumber(const TiXmlElement* node, const char* name, double* value)
{
    wxString text = GetText(node, name);
    text.Replace(_T(","), _T("."));
    double number;
    if (text.IsEmpty()) return true;
    if (!text.ToCDouble(&number) || !std::isfinite(number)) return false;
    *value = number;
    return true;
}

static void SetNumber(TiXmlElement* node, const char* name, double value)
{
    SetText(node, name, wxString::FromCDouble(value, 6));
}

static bool LoadDocument(TiXmlDocument& doc, const wxString& filename)
{
    if (!wxFileExists(filename)) return false; // normal the first time, not an error
    wxFFile file(filename, _T("rb"));
    if (!file.IsOpened()) return false;
    const size_t length = file.Length();
    std::string raw(length, '\0');
    if (length == 0 || file.Read(&raw[0], length) != length) return false;

    doc.Parse(raw.c_str(), 0, TIXML_ENCODING_UTF8);
    if (!doc.Error() && doc.FirstChildElement()) return true;

    // Versions before 0.1.70 wrote accented names in the Windows code page,
    // which made the file unreadable. Convert such a file and try again.
    wxCSConv windows(_T("windows-1252"));
    const wxString text(raw.c_str(), windows, raw.length());
    doc.Clear();
    doc.ClearError();
    doc.Parse(text.utf8_str(), 0, TIXML_ENCODING_UTF8);
    return !doc.Error() && doc.FirstChildElement();
}

// Returns false if the file is still in place
static bool KeepBrokenFile(const wxString& filename)
{
    wxString backup = filename + _T(".bck");
    for (int i = 1; wxFileExists(backup); i++)
        backup = wxString::Format(_T("%s.bck%d"), filename, i);
    if (!wxRenameFile(filename, backup, false)) return false;
    wxLogMessage(_T("Deviation: could not read %s, it was renamed to %s"), filename, backup);
    return true;
}

ReadWriteXML::ReadWriteXML(compass_data* Data)
{
    // Read the XML file. If it is missing, or broken, start with an empty one.
    data = Data;
    p_shipnode = NULL;
    p_compassnode = NULL;
    m_canSave = true;

    if (!LoadDocument(doc, data->filename))
    {
        if (wxFileExists(data->filename))
            m_canSave = KeepBrokenFile(data->filename); // else it may be locked: do not overwrite it
        doc.Clear();
        doc.ClearError();
        doc.LinkEndChild( new TiXmlDeclaration( "1.0", "UTF-8", "" ) );
    }

    p_rootnode = doc.FirstChildElement();
    if (p_rootnode == NULL)
    {
        p_rootnode = new TiXmlElement( "root" );
        doc.LinkEndChild( p_rootnode );
        TiXmlComment* comment = new TiXmlComment();
        comment->SetValue(" Settings for the OpenCPN Compass Deviation Plugin " );
        p_rootnode->LinkEndChild( comment );
    }

    if (data->shipsname.IsEmpty()) return;
    p_shipnode = FindOrAdd(p_rootnode, "aship", "shipsname", data->shipsname);

    if (data->compassname.IsEmpty()) return;
    p_compassnode = FindOrAdd(p_shipnode, "acompass", "compassname", data->compassname);
}

ReadWriteXML::~ReadWriteXML()
{
}

TiXmlElement* ReadWriteXML::Find(TiXmlElement* parent, const char* element,
                                 const char* attribute, const wxString& name)
{
    TiXmlElement* node = parent->FirstChildElement(element);
    while (node && GetText(node, attribute) != name)
        node = node->NextSiblingElement(element);
    return node;
}

TiXmlElement* ReadWriteXML::FindStored(const wxString& ship, const wxString& compass)
{
    TiXmlElement* node = Find(p_rootnode, "aship", "shipsname", ship);
    if (node && !compass.IsEmpty())
        node = Find(node, "acompass", "compassname", compass);
    return node;
}

bool ReadWriteXML::Rename(const wxString& ship, const wxString& compass, const wxString& newname)
{
    TiXmlElement* node = FindStored(ship, compass);
    if (node == NULL || newname.IsEmpty()) return false;
    SetText(node, compass.IsEmpty() ? "shipsname" : "compassname", newname);
    return Save();
}

bool ReadWriteXML::Delete(const wxString& ship, const wxString& compass)
{
    TiXmlElement* node = FindStored(ship, compass);
    if (node == NULL) return false;
    node->Parent()->RemoveChild(node);
    return Save();
}

TiXmlElement* ReadWriteXML::FindOrAdd(TiXmlElement* parent, const char* element,
                                      const char* attribute, const wxString& name)
{
    TiXmlElement* node = Find(parent, element, attribute, name);
    if (node == NULL)
    {
        node = new TiXmlElement(element);
        SetText(node, attribute, name);
        parent->LinkEndChild(node);
    }
    return node;
}

bool ReadWriteXML::WriteBearings(const std::vector<Meassurement*> &Ms)
{
    if ( p_compassnode == NULL ) return false;
    p_compassnode->Clear();

    TiXmlElement* envS = new TiXmlElement( "EnvSettings" );
    p_compassnode->LinkEndChild(envS);
    envS->SetAttribute("SendNMEA", data->SendNMEA ? 1 : 0);
    envS->SetAttribute("ShowTool", data->ShowToolbarBtn ? 1 : 0);

    TiXmlElement* abcde = new TiXmlElement( "ABCDEvalues" );
    p_compassnode->LinkEndChild(abcde);
    SetNumber(abcde, "factorA", data->A);
    SetNumber(abcde, "factorB", data->B);
    SetNumber(abcde, "factorC", data->C);
    SetNumber(abcde, "factorD", data->D);
    SetNumber(abcde, "factorE", data->E);

    for (size_t i = 0; i < Ms.size(); i++)
        WriteBearing( Ms[i] );

    return Save();
}

bool ReadWriteXML::Save()
{
    // Write to a temporary file first, so a failure can not damage the old one.
    TiXmlPrinter printer;
    doc.Accept( &printer );
    wxTempFile file;
    if (!m_canSave || !file.Open(data->filename) || !file.Write(printer.CStr(), printer.Size()) || !file.Commit())
    {
        wxLogError(_("The deviation data could not be saved."));
        return false;
    }
    return true;
}

void ReadWriteXML::WriteBearing(const Meassurement* M)
{
    TiXmlElement* pBearings = new TiXmlElement("aBearing");
    p_compassnode->LinkEndChild(pBearings);

    SetNumber(pBearings, "CompassBearing", M->compassbearing);
    SetNumber(pBearings, "CompassCourse", M->compasscourse);
    SetNumber(pBearings, "TrueBearing", M->truebearing);
    SetNumber(pBearings, "Variation", M->variation);
    SetNumber(pBearings, "Deviation", M->deviation);
    SetNumber(pBearings, "Latitude", M->lat);
    SetNumber(pBearings, "Longitude", M->lon);
    SetText(pBearings, "DateTime", M->datetime.FormatISOCombined());
    pBearings->SetAttribute("Methode", M->methode);
    pBearings->SetAttribute("Enabled", (int)M->enabled);
    SetText(pBearings, "Remarks", M->MeassurementRemarks);
}

void ReadWriteXML::ReadBearings(std::vector<Meassurement*> &Ms)
{
    if ( p_compassnode == NULL ) return;

    TiXmlElement* N = p_compassnode->FirstChildElement("EnvSettings");
    if ( N != NULL ){
        N->QueryBoolAttribute("SendNMEA", &data->SendNMEA);
        N->QueryBoolAttribute("ShowTool", &data->ShowToolbarBtn);
    }

    N = p_compassnode->FirstChildElement("ABCDEvalues");
    if ( N != NULL ){
        GetNumber(N, "factorA", &data->A);
        GetNumber(N, "factorB", &data->B);
        GetNumber(N, "factorC", &data->C);
        GetNumber(N, "factorD", &data->D);
        GetNumber(N, "factorE", &data->E);
    }

    for (size_t i = 0; i < Ms.size(); i++) //Empty the vector with bearings
        delete Ms[i];
    Ms.clear();

    N = p_compassnode->FirstChildElement("aBearing");
    while ( N != NULL)
    {
        Meassurement* me = new Meassurement();
        ReadBearing( me, N );
        Ms.push_back( me );
        N = N->NextSiblingElement("aBearing");
    }
}

void ReadWriteXML::ReadBearing(Meassurement* M, const TiXmlElement* pNode)
{
    bool readable = true;
    readable = GetNumber(pNode, "CompassBearing", &M->compassbearing) && readable;
    readable = GetNumber(pNode, "CompassCourse", &M->compasscourse) && readable;
    readable = GetNumber(pNode, "TrueBearing", &M->truebearing) && readable;
    readable = GetNumber(pNode, "Variation", &M->variation) && readable;
    readable = GetNumber(pNode, "Deviation", &M->deviation) && readable;
    M->deviation = LimitTo180(M->deviation);
    // A damaged or edited file: do not use this bearing, but do show it
    const bool valid = readable && IsDirection(M->compassbearing) && IsDirection(M->compasscourse)
        && IsDirection(M->truebearing) && IsVariation(M->variation);
    if (!valid)
    {
        if (!IsDirection(M->compassbearing)) M->compassbearing = 0.0;
        if (!IsDirection(M->compasscourse)) M->compasscourse = 0.0;
        if (!IsDirection(M->truebearing)) M->truebearing = 0.0;
        if (!IsVariation(M->variation)) M->variation = 0.0;
        wxLogMessage(_T("Deviation: a bearing in the file has a number that is out of range, it is not used"));
    }
    GetNumber(pNode, "Latitude", &M->lat);
    GetNumber(pNode, "Longitude", &M->lon);
    wxDateTime when;
    if (when.ParseISOCombined(GetText(pNode, "DateTime")) && when.IsValid())
        M->datetime = when;
    pNode->QueryIntAttribute("Methode", &M->methode);
    int enabled = 1;
    pNode->QueryIntAttribute("Enabled", &enabled);
    M->enabled = enabled != 0 && valid;
    M->MeassurementRemarks = GetText(pNode, "Remarks");
}

wxArrayString ReadWriteXML::GetShipsList()
{
    wxArrayString Ships;
    for (TiXmlElement* N = p_rootnode->FirstChildElement("aship"); N; N = N->NextSiblingElement("aship"))
    {
        const wxString name = GetText(N, "shipsname");
        if (!name.IsEmpty()) Ships.Add(name);
    }
    return Ships;
}

wxArrayString ReadWriteXML::GetCompassList()
{
    wxArrayString CompassL;
    if ( p_shipnode == NULL) return CompassL;
    for (TiXmlElement* N = p_shipnode->FirstChildElement("acompass"); N; N = N->NextSiblingElement("acompass"))
    {
        const wxString name = GetText(N, "compassname");
        if (!name.IsEmpty()) CompassL.Add(name);
    }
    return CompassL;
}

void ReadObjectsFromXML(compass_data* Data)
{
    if ( !Data->HasName() ) return;
    Data->Clear();
    ReadWriteXML xml(Data);
    xml.ReadBearings(Data->vec);
    // Do not rely on the stored result: before 0.1.70 it could be far off
    // when there were only a few bearings.
    CalcSqueredDev(Data);
    Data->needsaving = false;
}

void WriteObjectsToXML(compass_data* Data )
{
    if ( !Data->HasName() || !Data->needsaving ) return;
    ReadWriteXML xml(Data);
    if ( xml.WriteBearings(Data->vec) )
        Data->needsaving = false;
}

bool SelectCompass(compass_data* Data, const wxString& shipsname, const wxString& compassname)
{
    if ( Data->shipsname == shipsname && Data->compassname == compassname ) return true;

    if ( Data->HasName() )
    {
        // Keep the bearings of the compass we are leaving, then read the other one.
        WriteObjectsToXML(Data);
        if ( Data->needsaving ) return false;
        Data->shipsname = shipsname;
        Data->compassname = compassname;
        ReadObjectsFromXML(Data);
        return true;
    }

    // Bearings entered before any name was given belong to the new name. They
    // are added to the bearings that this compass may already have.
    compass_data stored(shipsname, compassname);
    stored.filename = Data->filename;
    ReadObjectsFromXML(&stored);
    Data->shipsname = shipsname;
    Data->compassname = compassname;
    Data->ShowToolbarBtn = stored.ShowToolbarBtn;
    Data->SendNMEA = stored.SendNMEA;
    Data->needsaving = !Data->vec.empty();
    Data->vec.insert( Data->vec.begin(), stored.vec.begin(), stored.vec.end() );
    stored.vec.clear(); // Data owns them now
    CalcSqueredDev(Data);
    return true;
}
