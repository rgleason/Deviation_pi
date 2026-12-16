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

#include "preferencedlg.h"
#include <wx/textdlg.h>
#include "DpiCompat.h"

//(*IdInit(PreferenceDlg)
const long PreferenceDlg::ID_STATICTEXT1 = wxNewId();
const long PreferenceDlg::ID_SHIPSNAMEB = wxNewId();
const long PreferenceDlg::ID_STATICTEXT2 = wxNewId();
const long PreferenceDlg::ID_COMPASSNAMEB = wxNewId();
const long PreferenceDlg::ID_SENDNMEACB = wxNewId();
const long PreferenceDlg::ID_TOOLBTNSHOWCB = wxNewId();
//*)

BEGIN_EVENT_TABLE(PreferenceDlg,wxDialog)
	//(*EventTable(PreferenceDlg)
	//*)
END_EVENT_TABLE()

PreferenceDlg::PreferenceDlg(wxWindow* parent,wxWindowID id, compass_data* Data )
{
	
    data = Data;

    GetListOfAvailableShips();
    GetListOfAvailableCompasses(data->shipsname);
    //(*Initialize(PreferenceDlg)
	wxGridBagSizer* GridBagSizer1;
	wxStdDialogButtonSizer* StdDialogButtonSizer1;

	Create(parent, id, _("Deviation Preference Dialog"), wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE, _T("id"));
	GridBagSizer1 = new wxGridBagSizer(0, 0);
	GridBagSizer1->AddGrowableCol(1);
	StaticText1 = new wxStaticText(this, ID_STATICTEXT1, _("Ship name"), wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT1"));
	GridBagSizer1->Add(StaticText1, wxGBPosition(0, 0), wxDefaultSpan, wxALL|wxALIGN_CENTER_VERTICAL, 5);
	ShipsnameBox = new wxComboBox(this, ID_SHIPSNAMEB, wxEmptyString, wxDefaultPosition, wxDefaultSize, ShipsArrayStr,  wxTE_PROCESS_ENTER, wxDefaultValidator, _T("ID_SHIPSNAMEB"));
        ShipsnameBox->SetValue( data->shipsname );
        ShipsnameBox->SetMinSize( wxSize(DeviationFromDIP(this, 180), -1) );
	GridBagSizer1->Add(ShipsnameBox, wxGBPosition(0, 1), wxDefaultSpan, wxALL|wxEXPAND, 5);
	StaticText2 = new wxStaticText(this, ID_STATICTEXT2, _("Compass name"), wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT2"));
	GridBagSizer1->Add(StaticText2, wxGBPosition(1, 0), wxDefaultSpan, wxALL|wxALIGN_CENTER_VERTICAL, 5);
	CompassnameBox = new wxComboBox(this, ID_COMPASSNAMEB, wxEmptyString, wxDefaultPosition, wxDefaultSize, CompasArrayStr, wxTE_PROCESS_ENTER, wxDefaultValidator, _T("ID_COMPASSNAMEB"));
        CompassnameBox->SetValue( data->compassname );
	GridBagSizer1->Add(CompassnameBox, wxGBPosition(1, 1), wxDefaultSpan, wxALL|wxEXPAND, 5);
	StdDialogButtonSizer1 = new wxStdDialogButtonSizer();
	StdDialogButtonSizer1->AddButton(new wxButton(this, wxID_OK, wxEmptyString));
	StdDialogButtonSizer1->AddButton(new wxButton(this, wxID_CANCEL, wxEmptyString));
	StdDialogButtonSizer1->Realize();
	GridBagSizer1->Add(StdDialogButtonSizer1, wxGBPosition(4, 0), wxGBSpan(1, 4), wxALL|wxEXPAND, 5);
	SendNmeaCB = new wxCheckBox(this, ID_SENDNMEACB, _("Use to send NMEA true north"), wxDefaultPosition, wxDefaultSize, 0, wxDefaultValidator, _T("ID_SENDNMEACB"));
	SendNmeaCB->SetValue(false);
	GridBagSizer1->Add(SendNmeaCB, wxGBPosition(2, 0), wxGBSpan(1, 4), wxALL|wxEXPAND, 5);
	ShowToolbarCB = new wxCheckBox(this, ID_TOOLBTNSHOWCB, _("Show in toolbar"), wxDefaultPosition, wxDefaultSize, 0, wxDefaultValidator, _T("ID_TOOLBTNSHOWCB"));
	ShowToolbarCB->SetValue(true);
	GridBagSizer1->Add(ShowToolbarCB, wxGBPosition(3, 0), wxGBSpan(1, 4), wxALL|wxEXPAND, 5);
	RenameShipBtn = AddButton(GridBagSizer1, 0, 2, _("Rename..."), (wxObjectEventFunction)&PreferenceDlg::OnRenameShip);
	DeleteShipBtn = AddButton(GridBagSizer1, 0, 3, _("Delete..."), (wxObjectEventFunction)&PreferenceDlg::OnDeleteShip);
	RenameCompassBtn = AddButton(GridBagSizer1, 1, 2, _("Rename..."), (wxObjectEventFunction)&PreferenceDlg::OnRenameCompass);
	DeleteCompassBtn = AddButton(GridBagSizer1, 1, 3, _("Delete..."), (wxObjectEventFunction)&PreferenceDlg::OnDeleteCompass);
	SetSizer(GridBagSizer1);
	GridBagSizer1->Fit(this);
	GridBagSizer1->SetSizeHints(this);
    
    ShowToolbarCB->SetValue(data->ShowToolbarBtn);
    SendNmeaCB->SetValue(data->SendNMEA);

	Connect(ID_SHIPSNAMEB,wxEVT_COMMAND_COMBOBOX_SELECTED,(wxObjectEventFunction)&PreferenceDlg::OnShipsnameBoxTextUpdated);
	Connect(ID_SHIPSNAMEB,wxEVT_COMMAND_TEXT_UPDATED,(wxObjectEventFunction)&PreferenceDlg::OnNameTyped);
	Connect(ID_SHIPSNAMEB,wxEVT_COMMAND_TEXT_ENTER,(wxObjectEventFunction)&PreferenceDlg::OnShipsnameBoxTextUpdated);
	Connect(ID_COMPASSNAMEB,wxEVT_COMMAND_COMBOBOX_SELECTED,(wxObjectEventFunction)&PreferenceDlg::OnCompassnameBoxTextUpdated);
	Connect(ID_COMPASSNAMEB,wxEVT_COMMAND_TEXT_UPDATED,(wxObjectEventFunction)&PreferenceDlg::OnNameTyped);
	Connect(ID_COMPASSNAMEB,wxEVT_COMMAND_TEXT_ENTER,(wxObjectEventFunction)&PreferenceDlg::OnCompassnameBoxTextUpdated);
    Connect(wxID_OK,wxEVT_COMMAND_BUTTON_CLICKED,(wxObjectEventFunction)&PreferenceDlg::OnOKBtnClick);
    UpdateButtons();
    
	//*)
}

PreferenceDlg::~PreferenceDlg()
{
	//(*Destroy(PreferenceDlg)
	//*)
}


wxButton* PreferenceDlg::AddButton(wxGridBagSizer* sizer, int row, int col, const wxString& label, wxObjectEventFunction handler)
{
    wxButton* button = new wxButton(this, wxID_ANY, label);
    sizer->Add(button, wxGBPosition(row, col), wxDefaultSpan, wxALL|wxALIGN_CENTER_VERTICAL, 5);
    Connect(button->GetId(), wxEVT_COMMAND_BUTTON_CLICKED, handler);
    return button;
}

// Selecting another ship or compass, and its options, takes effect with OK.
// Rename and Delete take effect at once, because they change stored data.

// Wait until the click has been handled completely. While this event is sent the
// box can still have the old text, and changing its list then makes it empty.
void PreferenceDlg::OnShipsnameBoxTextUpdated(wxCommandEvent& event)
{
    CallAfter(&PreferenceDlg::ShipChosen);
}
void PreferenceDlg::OnCompassnameBoxTextUpdated(wxCommandEvent& event)
{
    CallAfter(&PreferenceDlg::CompassChosen);
}
void PreferenceDlg::ShipChosen()
{
    ShowCompasses(ShipsnameBox->GetValue(), wxEmptyString);
}
void PreferenceDlg::CompassChosen()
{
    ShowStoredOptions();
    UpdateButtons();
}
void PreferenceDlg::OnNameTyped(wxCommandEvent& event)
{
    UpdateButtons();
}

// Fill in the names and their lists. Without a compass name, or with one that
// is not stored, the first compass of the ship is selected.
void PreferenceDlg::ShowNames(const wxString& shipsname, const wxString& compassname)
{
    const wxString ship = shipsname; // Clear() below can change the originals
    const wxString compass = compassname;
    GetListOfAvailableShips();
    ShipsnameBox->Clear();
    ShipsnameBox->Append(ShipsArrayStr);
    ShipsnameBox->SetValue(ship);
    ShowCompasses(ship, compass);
}

void PreferenceDlg::ShowCompasses(const wxString& ship, wxString compass)
{
    GetListOfAvailableCompasses(ship);
    if (CompasArrayStr.Index(compass) == wxNOT_FOUND)
        compass = CompasArrayStr.IsEmpty() ? wxString() : CompasArrayStr[0];
    CompassnameBox->Clear();
    CompassnameBox->Append(CompasArrayStr);
    CompassnameBox->SetValue(compass);
    ShowStoredOptions();
    UpdateButtons();
}

// Only a ship or compass that is stored can be renamed or deleted
void PreferenceDlg::UpdateButtons()
{
    const wxString ship = ShipsnameBox->GetValue();
    const bool shipStored = ShipsArrayStr.Index(ship) != wxNOT_FOUND;
    const bool compassStored = shipStored && ship == ListedShip
        && CompasArrayStr.Index(CompassnameBox->GetValue()) != wxNOT_FOUND;
    RenameShipBtn->Enable(shipStored);
    DeleteShipBtn->Enable(shipStored);
    RenameCompassBtn->Enable(compassStored);
    DeleteCompassBtn->Enable(compassStored);
}

void PreferenceDlg::OnRenameShip(wxCommandEvent& event)
{
    RenameStored(ShipsnameBox->GetValue(), wxEmptyString);
}
void PreferenceDlg::OnDeleteShip(wxCommandEvent& event)
{
    DeleteStored(ShipsnameBox->GetValue(), wxEmptyString);
}
void PreferenceDlg::OnRenameCompass(wxCommandEvent& event)
{
    RenameStored(ShipsnameBox->GetValue(), CompassnameBox->GetValue());
}
void PreferenceDlg::OnDeleteCompass(wxCommandEvent& event)
{
    DeleteStored(ShipsnameBox->GetValue(), CompassnameBox->GetValue());
}

void PreferenceDlg::RenameStored(const wxString& ship, const wxString& compass)
{
    const bool isShip = compass.IsEmpty();
    const wxString oldname = isShip ? ship : compass;
    wxTextEntryDialog ask(this, isShip ? _("New name for this ship:") : _("New name for this compass:"),
                          GetTitle(), oldname);
    if (ask.ShowModal() != wxID_OK) return;
    const wxString newname = ask.GetValue().Strip(wxString::both);
    if (newname.IsEmpty() || newname == oldname) return;
    if ((isShip ? ShipsArrayStr : CompasArrayStr).Index(newname) != wxNOT_FOUND)
    {
        wxMessageBox(_("This name is already in use."), GetTitle(), wxOK, this);
        return;
    }

    compass_data none(wxEmptyString, wxEmptyString);
    none.filename = data->filename;
    if (!ReadWriteXML(&none).Rename(ship, compass, newname)) return;

    // Is it the one that is in use?
    if (data->shipsname == ship)
    {
        if (isShip)
            data->shipsname = newname;
        else if (data->compassname == compass)
            data->compassname = newname;
    }
    if (isShip)
        ShowNames(newname, CompassnameBox->GetValue());
    else
        ShowNames(ship, newname);
}

void PreferenceDlg::DeleteStored(const wxString& ship, const wxString& compass)
{
    const bool isShip = compass.IsEmpty();
    wxString question;
    if (isShip)
        question = wxString::Format(_("Delete ship %s with all its compasses (%d) and their bearings?"),
                                    ship, (int)CompassCount(ship));
    else
    {
        size_t bearings = data->vec.size();
        if (data->shipsname != ship || data->compassname != compass)
        {
            compass_data stored(ship, compass);
            stored.filename = data->filename;
            ReadObjectsFromXML(&stored);
            bearings = stored.vec.size();
        }
        question = wxString::Format(_("Delete compass %s of ship %s with all its bearings (%d)?"),
                                    compass, ship, (int)bearings);
    }
    question += _T("\n") + wxString(_("This can not be undone."));
    if (wxMessageBox(question, GetTitle(), wxYES_NO|wxNO_DEFAULT|wxICON_QUESTION, this) != wxYES) return;

    compass_data none(wxEmptyString, wxEmptyString);
    none.filename = data->filename;
    if (!ReadWriteXML(&none).Delete(ship, compass)) return;

    if (data->shipsname == ship && (isShip || data->compassname == compass))
    {
        // It was in use. Without a name it can not be saved again by accident.
        data->Clear();
        data->compassname = wxEmptyString;
        if (isShip) data->shipsname = wxEmptyString;
        data->needsaving = false;
    }
    if (isShip)
    {
        GetListOfAvailableShips();
        ShowNames(ShipsArrayStr.IsEmpty() ? wxString() : ShipsArrayStr[0], wxEmptyString);
    }
    else
        ShowNames(ship, wxEmptyString);
}

size_t PreferenceDlg::CompassCount(const wxString& shipsname)
{
    compass_data ship(shipsname, wxEmptyString);
    ship.filename = data->filename;
    return ReadWriteXML(&ship).GetCompassList().GetCount();
}

void PreferenceDlg::ShowStoredOptions()
{
    compass_data stored(ShipsnameBox->GetValue(), CompassnameBox->GetValue());
    stored.filename = data->filename;
    ReadObjectsFromXML(&stored);
    ShowToolbarCB->SetValue(stored.ShowToolbarBtn);
    SendNmeaCB->SetValue(stored.SendNMEA);
}

void PreferenceDlg::GetListOfAvailableShips()
{
    compass_data none(wxEmptyString, wxEmptyString);
    none.filename = data->filename;
    ReadWriteXML xml(&none);
    ShipsArrayStr = xml.GetShipsList();
}
void PreferenceDlg::GetListOfAvailableCompasses(const wxString& shipsname)
{
    compass_data ship(shipsname, wxEmptyString);
    ship.filename = data->filename;
    ReadWriteXML xml(&ship);
    CompasArrayStr = xml.GetCompassList();
    ListedShip = shipsname;
}
void PreferenceDlg::OnOKBtnClick(wxCommandEvent& event)
{
    const wxString ship = ShipsnameBox->GetValue().Strip(wxString::both);
    const wxString compass = CompassnameBox->GetValue().Strip(wxString::both);
    if (ship.IsEmpty() || compass.IsEmpty())
    {
        wxMessageBox(_("Please enter a ship name and a compass name."), GetTitle(), wxOK, this);
        return;
    }
    if (!SelectCompass(data, ship, compass))
    {
        wxMessageBox(_("The present bearings could not be saved, so the ship and compass were not changed."), GetTitle(), wxOK, this);
        return;
    }
    data->ShowToolbarBtn = ShowToolbarCB->GetValue();
    data->SendNMEA = SendNmeaCB->GetValue();
    data->needsaving = true;
    WriteObjectsToXML(data);
    EndModal(wxID_OK);
}
