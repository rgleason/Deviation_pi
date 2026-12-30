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
#include "window_header.h"

PreferenceDlg::PreferenceDlg(wxWindow* parent,wxWindowID id, compass_data* Data )
{
	
    data = Data;

    GetListOfAvailableShips();
    GetListOfAvailableCompasses(data->shipsname);
    //(*Initialize(PreferenceDlg)
	wxFlexGridSizer* GridBagSizer1;
	wxBoxSizer* MainSizer;
	wxStdDialogButtonSizer* StdDialogButtonSizer1;

	Create(parent, id, _("Deviation Preference Dialog"), wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE, _T("id"));
	In = this;
#ifdef OWN_TITLE_ROW
	// Android: everything above the buttons scrolls when there is less room
	android_dialog::ScrolledPage* Page = new android_dialog::ScrolledPage(this);
	In = Page->Contents();
#endif
	// No wxGridBagSizer: Android OpenCPN does not export wxDefaultSpan, so the
	// plugin would not load. A 4-column grid, filled row by row, then the rest.
	MainSizer = new wxBoxSizer(wxVERTICAL);
	GridBagSizer1 = new wxFlexGridSizer(0, 4, 0, 0);
	GridBagSizer1->AddGrowableCol(1);
	StaticText1 = new wxStaticText(In, wxID_ANY, _("Ship name"));
	ShipsnameBox = new wxComboBox(In, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize, ShipsArrayStr,  wxTE_PROCESS_ENTER);
        ShipsnameBox->SetValue( data->shipsname );
        ShipsnameBox->SetMinSize( wxSize(DeviationFromDIP(this, 180), -1) );
	StaticText2 = new wxStaticText(In, wxID_ANY, _("Compass name"));
	CompassnameBox = new wxComboBox(In, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize, CompasArrayStr, wxTE_PROCESS_ENTER);
        CompassnameBox->SetValue( data->compassname );
	StdDialogButtonSizer1 = new wxStdDialogButtonSizer();
	StdDialogButtonSizer1->AddButton(new wxButton(this, wxID_OK, wxEmptyString));
	StdDialogButtonSizer1->AddButton(new wxButton(this, wxID_CANCEL, wxEmptyString));
	StdDialogButtonSizer1->Realize();
	SendNmeaCB = new wxCheckBox(In, wxID_ANY, _("Use to send NMEA true north"));
	SendNmeaCB->SetValue(false);
	ShowToolbarCB = new wxCheckBox(In, wxID_ANY, _("Show in toolbar"));
	ShowToolbarCB->SetValue(true);
	const int lbl = wxALL|wxALIGN_CENTER_VERTICAL;
	GridBagSizer1->Add(StaticText1, 0, lbl, 5);
	GridBagSizer1->Add(ShipsnameBox, 0, wxALL|wxEXPAND, 5);
	RenameShipBtn = AddButton(GridBagSizer1, _("Rename..."), &PreferenceDlg::OnRenameShip);
	DeleteShipBtn = AddButton(GridBagSizer1, _("Delete..."), &PreferenceDlg::OnDeleteShip);
	GridBagSizer1->Add(StaticText2, 0, lbl, 5);
	GridBagSizer1->Add(CompassnameBox, 0, wxALL|wxEXPAND, 5);
	RenameCompassBtn = AddButton(GridBagSizer1, _("Rename..."), &PreferenceDlg::OnRenameCompass);
	DeleteCompassBtn = AddButton(GridBagSizer1, _("Delete..."), &PreferenceDlg::OnDeleteCompass);
	MainSizer->Add(GridBagSizer1, 0, wxEXPAND);
	MainSizer->Add(SendNmeaCB, 0, wxALL|wxEXPAND, 5);
	MainSizer->Add(ShowToolbarCB, 0, wxALL|wxEXPAND, 5);
#ifndef OWN_TITLE_ROW
	MainSizer->Add(StdDialogButtonSizer1, 0, wxALL|wxEXPAND, 5);
#endif
#ifdef OWN_TITLE_ROW
	In->SetSizer(MainSizer);
	wxBoxSizer* Outer = new wxBoxSizer(wxVERTICAL);
	Outer->Add(Page, 1, wxEXPAND);
	Outer->Add(RowWithCorner(this, StdDialogButtonSizer1, 5, false), 0, wxEXPAND);
	SetSizerWithHeader(this, Outer);
	FitWithHeader(this, Page);
#else
	SetSizer(MainSizer);
	MainSizer->Fit(this);
	MainSizer->SetSizeHints(this);
#endif
    
    ShowToolbarCB->SetValue(data->ShowToolbarBtn);
    SendNmeaCB->SetValue(data->SendNMEA);

	ShipsnameBox->Bind(wxEVT_COMBOBOX, &PreferenceDlg::OnShipsnameBoxTextUpdated, this);
	ShipsnameBox->Bind(wxEVT_TEXT, &PreferenceDlg::OnNameTyped, this);
	ShipsnameBox->Bind(wxEVT_TEXT_ENTER, &PreferenceDlg::OnShipsnameBoxTextUpdated, this);
	CompassnameBox->Bind(wxEVT_COMBOBOX, &PreferenceDlg::OnCompassnameBoxTextUpdated, this);
	CompassnameBox->Bind(wxEVT_TEXT, &PreferenceDlg::OnNameTyped, this);
	CompassnameBox->Bind(wxEVT_TEXT_ENTER, &PreferenceDlg::OnCompassnameBoxTextUpdated, this);
    Bind(wxEVT_BUTTON, &PreferenceDlg::OnOKBtnClick, this, wxID_OK);
    UpdateButtons();
    
	//*)
}

PreferenceDlg::~PreferenceDlg()
{
	//(*Destroy(PreferenceDlg)
	//*)
}


wxButton* PreferenceDlg::AddButton(wxSizer* sizer, const wxString& label,
                                   void (PreferenceDlg::*handler)(wxCommandEvent&))
{
    wxButton* button = new wxButton(In, wxID_ANY, label);
    sizer->Add(button, 0, wxALL|wxALIGN_CENTER_VERTICAL, 5);
    button->Bind(wxEVT_BUTTON, handler, this);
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
