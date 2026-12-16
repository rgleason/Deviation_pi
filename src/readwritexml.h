#include <wx/string.h>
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

#ifndef READWRITEXML_H
#define READWRITEXML_H

// For compilers that support precompilation, includes "wx.h".
#include "wx/wxprec.h"

#ifndef  WX_PRECOMP
  #include "wx/wx.h"
#endif //precompiled headers

#include "tinyxml.h"
#include "SharedStuff.h"
#include <vector> 

//using namespace tinyxml2;
using namespace std;

class ReadWriteXML : public wxObject
{
public:
    ReadWriteXML(compass_data* Data);
    ~ReadWriteXML();
    bool WriteBearings(const std::vector<Meassurement*> &Ms);
    void ReadBearings(std::vector<Meassurement*> &Ms);

    wxArrayString GetShipsList();
    wxArrayString GetCompassList();

    // These change the file at once. An empty compass name means the whole ship.
    bool Rename(const wxString& ship, const wxString& compass, const wxString& newname);
    bool Delete(const wxString& ship, const wxString& compass);

private:
    void WriteBearing(const Meassurement* M);
    void ReadBearing(Meassurement* M, const TiXmlElement* pNode);
    bool Save();
    TiXmlElement* FindStored(const wxString& ship, const wxString& compass);
    static TiXmlElement* Find(TiXmlElement* parent, const char* element,
                              const char* attribute, const wxString& name);
    TiXmlElement* FindOrAdd(TiXmlElement* parent, const char* element,
                            const char* attribute, const wxString& name);

    TiXmlDocument doc;
    TiXmlElement* p_rootnode;
    TiXmlElement* p_shipnode;
    TiXmlElement* p_compassnode;
    compass_data* data;
    bool m_canSave;
};

void ReadObjectsFromXML(compass_data* Data);
void WriteObjectsToXML(compass_data* Data );
// Save the current compass and continue with another one.
// Returns false, and changes nothing, if the current one could not be saved.
bool SelectCompass(compass_data* Data, const wxString& shipsname, const wxString& compassname);
#endif // READWRITEXML_H
