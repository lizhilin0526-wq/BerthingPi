#include "berthingpi.h"

#include "berthingpi_pi.h"

#include <wx/msgdlg.h>
#include <wx/settings.h>
#include <wx/sizer.h>

#include <cmath>

namespace {

wxTextCtrl* AddTextSetting(wxWindow* parent, wxFlexGridSizer* grid,
                           const wxString& label, const wxString& value,
                           const wxString& unit) {
  grid->Add(new wxStaticText(parent, wxID_ANY, label),
            wxSizerFlags().Align(wxALIGN_CENTER_VERTICAL));
  wxBoxSizer* value_sizer = new wxBoxSizer(wxHORIZONTAL);
  wxTextCtrl* control = new wxTextCtrl(parent, wxID_ANY, value);
  value_sizer->Add(control, wxSizerFlags(1));
  value_sizer->Add(new wxStaticText(parent, wxID_ANY, unit),
                   wxSizerFlags().Align(wxALIGN_CENTER_VERTICAL).Border(wxLEFT, 6));
  grid->Add(value_sizer, wxSizerFlags().Expand());
  return control;
}

}  // namespace

BerthingPanel::BerthingPanel(wxWindow* parent, berthingpi_pi* owner)
    : wxPanel(parent, wxID_ANY),
      m_owner(owner),
      m_timer(this),
      m_status_label(nullptr),
      m_normal_colour(wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOWTEXT)) {
  wxBoxSizer* main_sizer = new wxBoxSizer(wxVERTICAL);

  wxStaticText* title = new wxStaticText(this, wxID_ANY, "Berthing Assistant");
  wxFont title_font = title->GetFont();
  title_font.MakeBold();
  title_font.SetPointSize(title_font.GetPointSize() + 1);
  title->SetFont(title_font);
  main_sizer->Add(title, wxSizerFlags().Border(wxBOTTOM, 8));

  m_status_label = new wxStaticText(this, wxID_ANY, "NO POSITION");
  m_status_label->SetForegroundColour(wxColour(200, 0, 0));
  main_sizer->Add(m_status_label, wxSizerFlags().Border(wxBOTTOM, 8));

  const std::array<const char*, ValueCount> labels = {
      "Latitude",          "Longitude",         "HDG (true)",
      "COG",               "SOG",               "ROT",
      "Bow to berth",      "Stern to berth",    "Pivot to berth",
      "Lateral speed",     "Closing speed",     "Time to berth line"};

  wxFlexGridSizer* grid = new wxFlexGridSizer(2, 4, 10);
  grid->AddGrowableCol(1, 1);
  for (size_t i = 0; i < labels.size(); ++i) {
    grid->Add(new wxStaticText(this, wxID_ANY, labels[i]),
              wxSizerFlags().Align(wxALIGN_CENTER_VERTICAL));
    m_value_labels[i] = new wxStaticText(this, wxID_ANY, "--");
    grid->Add(m_value_labels[i], wxSizerFlags().Align(wxALIGN_RIGHT));
  }
  main_sizer->Add(grid, wxSizerFlags().Expand().Border(wxBOTTOM, 8));

  wxStaticText* instructions = new wxStaticText(
      this, wxID_ANY,
      "Enable berthing mode, then click two chart points to set the berth line. "
      "Right-click cancels the first point.");
  instructions->Wrap(260);
  main_sizer->Add(instructions, wxSizerFlags().Border(wxBOTTOM, 8));

  wxStaticText* disclaimer = new wxStaticText(
      this, wxID_ANY,
      "Berthing aid estimate only. Not a substitute for lookout, pilotage or "
      "ECDIS. Accuracy depends on GNSS/PPU, wind, current and tugs.");
  disclaimer->Wrap(260);
  wxFont disclaimer_font = disclaimer->GetFont();
  disclaimer_font.SetPointSize(disclaimer_font.GetPointSize() - 1);
  disclaimer->SetFont(disclaimer_font);
  main_sizer->Add(disclaimer, wxSizerFlags().Expand());

  SetSizer(main_sizer);
  main_sizer->Fit(this);

  Bind(wxEVT_TIMER, &BerthingPanel::OnTimer, this);
  m_timer.Start(1000);
}

BerthingPanel::~BerthingPanel() { StopTimer(); }

void BerthingPanel::StopTimer() { m_timer.Stop(); }

void BerthingPanel::OnTimer(wxTimerEvent& event) {
  (void)event;
  if (m_owner) {
    m_owner->OnPanelTimer();
  }
}

void BerthingPanel::SetValue(ValueIndex index, const DisplayValue& value) {
  wxStaticText* label = m_value_labels[index];
  label->SetLabel(value.text);
  if (value.severity == 2) {
    label->SetForegroundColour(wxColour(200, 0, 0));
  } else if (value.severity == 1) {
    label->SetForegroundColour(wxColour(220, 125, 0));
  } else {
    label->SetForegroundColour(m_normal_colour);
  }
}

void BerthingPanel::UpdateDisplay(const BerthingDisplayData& data) {
  const std::array<DisplayValue, ValueCount> values = {
      data.latitude,       data.longitude,      data.heading,
      data.cog,            data.sog,            data.rot,
      data.bow_distance,   data.stern_distance, data.pivot_distance,
      data.lateral_speed,  data.closing_speed,  data.time_to_berth};
  for (size_t i = 0; i < values.size(); ++i) {
    SetValue(static_cast<ValueIndex>(i), values[i]);
  }

  m_status_label->SetLabel(data.status.text);
  if (data.status.severity == 2) {
    m_status_label->SetForegroundColour(wxColour(200, 0, 0));
  } else if (data.status.severity == 1) {
    m_status_label->SetForegroundColour(wxColour(220, 125, 0));
  } else {
    m_status_label->SetForegroundColour(m_normal_colour);
  }
  Layout();
  Refresh();
}

BerthingSettingsDialog::BerthingSettingsDialog(
    wxWindow* parent, const BerthingSettings& settings)
    : wxDialog(parent, wxID_ANY, "BerthingPi Settings", wxDefaultPosition,
               wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
      m_settings(settings) {
  wxBoxSizer* main_sizer = new wxBoxSizer(wxVERTICAL);
  wxFlexGridSizer* grid = new wxFlexGridSizer(2, 6, 10);
  grid->AddGrowableCol(1, 1);

  m_length = AddTextSetting(this, grid, "Ship length",
                            wxString::Format("%.2f", settings.ship_length_m), "m");
  m_beam = AddTextSetting(this, grid, "Ship beam",
                          wxString::Format("%.2f", settings.ship_beam_m), "m");
  m_antenna_offset = AddTextSetting(
      this, grid, "GNSS antenna offset (+ toward bow)",
      wxString::Format("%.2f", settings.antenna_offset_m), "m");
  m_pivot_ratio = AddTextSetting(
      this, grid, "Pivot ratio from bow (0-1)",
      wxString::Format("%.3f", settings.pivot_ratio_from_bow), "LOA");

  grid->Add(new wxStaticText(this, wxID_ANY, "Prediction horizon"),
            wxSizerFlags().Align(wxALIGN_CENTER_VERTICAL));
  m_prediction_seconds = new wxChoice(this, wxID_ANY);
  const std::array<int, 3> horizons = {10, 20, 30};
  int selected_horizon = 1;
  for (size_t i = 0; i < horizons.size(); ++i) {
    m_prediction_seconds->Append(wxString::Format("%d s", horizons[i]));
    if (settings.prediction_seconds == horizons[i]) {
      selected_horizon = static_cast<int>(i);
    }
  }
  m_prediction_seconds->SetSelection(selected_horizon);
  grid->Add(m_prediction_seconds, wxSizerFlags().Expand());

  m_simulation_latitude = AddTextSetting(
      this, grid, "SIM latitude (+N / -S)",
      wxString::Format("%.6f", settings.simulation_latitude), "deg");
  m_simulation_longitude = AddTextSetting(
      this, grid, "SIM longitude (+E / -W)",
      wxString::Format("%.6f", settings.simulation_longitude), "deg");
  m_simulation_heading = AddTextSetting(
      this, grid, "SIM true heading",
      wxString::Format("%.1f", settings.simulation_heading_deg), "deg");
  m_simulation_cog = AddTextSetting(
      this, grid, "SIM COG",
      wxString::Format("%.1f", settings.simulation_cog_deg), "deg");
  m_simulation_sog = AddTextSetting(
      this, grid, "SIM SOG",
      wxString::Format("%.2f", settings.simulation_sog_kn), "kn");

  main_sizer->Add(grid, wxSizerFlags().Expand().Border(wxALL, 12));
  m_draw_hull = new wxCheckBox(this, wxID_ANY,
                               "Draw vessel outline at true scale");
  m_draw_hull->SetValue(settings.draw_hull);
  main_sizer->Add(m_draw_hull, wxSizerFlags().Border(wxLEFT | wxRIGHT | wxBOTTOM, 12));

  m_simulation_mode = new wxCheckBox(
      this, wxID_ANY, "SIMULATION MODE - NOT FOR NAVIGATION");
  m_simulation_mode->SetValue(settings.simulation_mode);
  m_simulation_mode->SetForegroundColour(wxColour(200, 0, 0));
  main_sizer->Add(m_simulation_mode,
                  wxSizerFlags().Border(wxLEFT | wxRIGHT | wxBOTTOM, 12));

  main_sizer->Add(CreateStdDialogButtonSizer(wxOK | wxCANCEL),
                  wxSizerFlags().Expand().Border(wxALL, 8));
  SetSizerAndFit(main_sizer);

  Bind(wxEVT_BUTTON, &BerthingSettingsDialog::OnOk, this, wxID_OK);
}

bool BerthingSettingsDialog::ReadDouble(wxTextCtrl* control,
                                        double& value) const {
  return control->GetValue().ToDouble(&value) && std::isfinite(value);
}

void BerthingSettingsDialog::OnOk(wxCommandEvent& event) {
  (void)event;
  BerthingSettings candidate = m_settings;
  if (!ReadDouble(m_length, candidate.ship_length_m) ||
      !ReadDouble(m_beam, candidate.ship_beam_m) ||
      !ReadDouble(m_antenna_offset, candidate.antenna_offset_m) ||
      !ReadDouble(m_pivot_ratio, candidate.pivot_ratio_from_bow) ||
      !ReadDouble(m_simulation_latitude, candidate.simulation_latitude) ||
      !ReadDouble(m_simulation_longitude, candidate.simulation_longitude) ||
      !ReadDouble(m_simulation_heading, candidate.simulation_heading_deg) ||
      !ReadDouble(m_simulation_cog, candidate.simulation_cog_deg) ||
      !ReadDouble(m_simulation_sog, candidate.simulation_sog_kn)) {
    wxMessageBox("All numeric fields must contain valid numbers.", "Invalid settings",
                 wxOK | wxICON_WARNING, this);
    return;
  }

  if (candidate.ship_length_m < 1.0 || candidate.ship_length_m > 1000.0 ||
      candidate.ship_beam_m < 0.5 || candidate.ship_beam_m > 200.0) {
    wxMessageBox("Ship length must be 1-1000 m and beam must be 0.5-200 m.",
                 "Invalid settings", wxOK | wxICON_WARNING, this);
    return;
  }
  if (std::abs(candidate.antenna_offset_m) > candidate.ship_length_m / 2.0) {
    wxMessageBox("The GNSS antenna offset must lie within the vessel length.",
                 "Invalid settings", wxOK | wxICON_WARNING, this);
    return;
  }
  if (candidate.pivot_ratio_from_bow < 0.0 ||
      candidate.pivot_ratio_from_bow > 1.0) {
    wxMessageBox("The pivot ratio must be between 0 and 1.", "Invalid settings",
                 wxOK | wxICON_WARNING, this);
    return;
  }
  if (candidate.simulation_latitude < -90.0 ||
      candidate.simulation_latitude > 90.0 ||
      candidate.simulation_longitude < -180.0 ||
      candidate.simulation_longitude > 180.0) {
    wxMessageBox("Simulation latitude or longitude is outside its valid range.",
                 "Invalid settings", wxOK | wxICON_WARNING, this);
    return;
  }
  if (candidate.simulation_heading_deg < 0.0 ||
      candidate.simulation_heading_deg >= 360.0 ||
      candidate.simulation_cog_deg < 0.0 ||
      candidate.simulation_cog_deg >= 360.0 ||
      candidate.simulation_sog_kn < 0.0 ||
      candidate.simulation_sog_kn > 100.0) {
    wxMessageBox("SIM heading/COG must be 0-359.9 deg and SOG must be 0-100 kn.",
                 "Invalid settings", wxOK | wxICON_WARNING, this);
    return;
  }

  const std::array<int, 3> horizons = {10, 20, 30};
  const int selection = m_prediction_seconds->GetSelection();
  candidate.prediction_seconds =
      horizons[selection == wxNOT_FOUND ? 1 : selection];
  candidate.draw_hull = m_draw_hull->GetValue();
  candidate.simulation_mode = m_simulation_mode->GetValue();
  candidate.simulation_position_valid = true;
  m_settings = candidate;
  EndModal(wxID_OK);
}
