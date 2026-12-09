#ifndef BERTHINGPI_H
#define BERTHINGPI_H

#include <wx/checkbox.h>
#include <wx/choice.h>
#include <wx/dialog.h>
#include <wx/panel.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>
#include <wx/timer.h>

#include <array>

class berthingpi_pi;

struct BerthingSettings {
  double ship_length_m = 100.0;
  double ship_beam_m = 20.0;
  double antenna_offset_m = 0.0;
  double pivot_ratio_from_bow = 0.33;
  int prediction_seconds = 20;
  bool draw_hull = true;
  bool simulation_mode = false;
  bool simulation_position_valid = false;
  double simulation_latitude = 0.0;
  double simulation_longitude = 0.0;
  double simulation_heading_deg = 0.0;
  double simulation_cog_deg = 0.0;
  double simulation_sog_kn = 0.0;
};

// severity：0 正常，1 警告，2 数据失效或输入无效。
struct DisplayValue {
  wxString text = "--";
  int severity = 0;
};

struct BerthingDisplayData {
  DisplayValue latitude;
  DisplayValue longitude;
  DisplayValue heading;
  DisplayValue cog;
  DisplayValue sog;
  DisplayValue rot;
  DisplayValue bow_distance;
  DisplayValue stern_distance;
  DisplayValue pivot_distance;
  DisplayValue lateral_speed;
  DisplayValue closing_speed;
  DisplayValue time_to_berth;
  DisplayValue status;
};

class BerthingPanel : public wxPanel {
public:
  BerthingPanel(wxWindow* parent, berthingpi_pi* owner);
  ~BerthingPanel() override;

  void UpdateDisplay(const BerthingDisplayData& data);
  void StopTimer();

private:
  enum ValueIndex {
    Latitude = 0,
    Longitude,
    Heading,
    Cog,
    Sog,
    Rot,
    BowDistance,
    SternDistance,
    PivotDistance,
    LateralSpeed,
    ClosingSpeed,
    TimeToBerth,
    ValueCount
  };

  void OnTimer(wxTimerEvent& event);
  void SetValue(ValueIndex index, const DisplayValue& value);

  berthingpi_pi* m_owner;
  wxTimer m_timer;
  std::array<wxStaticText*, ValueCount> m_value_labels{};
  wxStaticText* m_status_label;
  wxColour m_normal_colour;
};

class BerthingSettingsDialog : public wxDialog {
public:
  BerthingSettingsDialog(wxWindow* parent, const BerthingSettings& settings);

  const BerthingSettings& GetSettings() const { return m_settings; }

private:
  void OnOk(wxCommandEvent& event);
  bool ReadDouble(wxTextCtrl* control, double& value) const;

  BerthingSettings m_settings;
  wxTextCtrl* m_length;
  wxTextCtrl* m_beam;
  wxTextCtrl* m_antenna_offset;
  wxTextCtrl* m_pivot_ratio;
  wxChoice* m_prediction_seconds;
  wxCheckBox* m_draw_hull;
  wxCheckBox* m_simulation_mode;
  wxTextCtrl* m_simulation_latitude;
  wxTextCtrl* m_simulation_longitude;
  wxTextCtrl* m_simulation_heading;
  wxTextCtrl* m_simulation_cog;
  wxTextCtrl* m_simulation_sog;
};

#endif  // BERTHINGPI_H
