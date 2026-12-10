#include "berthingpi_pi.h"

#include <wx/dc.h>
#include <wx/fileconf.h>
#include <wx/image.h>
#include <wx/msgdlg.h>
#include <wx/utils.h>
#include <wx/window.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <ctime>
#include <string>
#include <utility>
#include <vector>

namespace {

constexpr double kMetersPerNauticalMile = 1852.0;
constexpr double kSecondsPerHour = 3600.0;
constexpr double kPi = 3.14159265358979323846;
constexpr int kDataTimeoutSeconds = 5;
constexpr double kMinimumBerthLengthM = 1.0;
constexpr double kMinimumClosingSpeedMps = 0.01;

double Normalize360(double degrees) {
  double result = std::fmod(degrees, 360.0);
  if (result < 0.0) {
    result += 360.0;
  }
  return result;
}

double Normalize180(double degrees) { return Normalize360(degrees + 180.0) - 180.0; }

double ToRadians(double degrees) { return degrees * kPi / 180.0; }

bool IsValidPosition(double latitude, double longitude) {
  return std::isfinite(latitude) && std::isfinite(longitude) &&
         latitude >= -90.0 && latitude <= 90.0 && longitude >= -180.0 &&
         longitude <= 180.0;
}

bool IsFresh(const std::chrono::steady_clock::time_point& timestamp) {
  if (timestamp == std::chrono::steady_clock::time_point{}) {
    return false;
  }
  const auto age = std::chrono::steady_clock::now() - timestamp;
  return age <= std::chrono::seconds(kDataTimeoutSeconds);
}

DisplayValue MakeValue(const wxString& text, int severity = 0) {
  DisplayValue value;
  value.text = text;
  value.severity = severity;
  return value;
}

int HexValue(char value) {
  if (value >= '0' && value <= '9') {
    return value - '0';
  }
  if (value >= 'A' && value <= 'F') {
    return value - 'A' + 10;
  }
  if (value >= 'a' && value <= 'f') {
    return value - 'a' + 10;
  }
  return -1;
}

bool HasValidChecksum(const std::string& sentence) {
  const size_t star = sentence.find('*');
  if (star == std::string::npos) {
    return true;
  }
  if (star < 2 || star + 2 >= sentence.size()) {
    return false;
  }

  const int expected_high = HexValue(sentence[star + 1]);
  const int expected_low = HexValue(sentence[star + 2]);
  if (expected_high < 0 || expected_low < 0) {
    return false;
  }

  unsigned int checksum = 0;
  for (size_t i = 1; i < star; ++i) {
    checksum ^= static_cast<unsigned char>(sentence[i]);
  }
  return checksum == static_cast<unsigned int>(expected_high * 16 + expected_low);
}

std::vector<std::string> SplitNmeaFields(const std::string& sentence) {
  const size_t star = sentence.find('*');
  const size_t end = star == std::string::npos ? sentence.size() : star;
  const std::string body = sentence.substr(1, end - 1);

  std::vector<std::string> fields;
  size_t begin = 0;
  while (true) {
    const size_t comma = body.find(',', begin);
    if (comma == std::string::npos) {
      fields.push_back(body.substr(begin));
      break;
    }
    fields.push_back(body.substr(begin, comma - begin));
    begin = comma + 1;
  }
  return fields;
}

bool ParseField(const std::string& field, double& value) {
  if (field.empty()) {
    return false;
  }
  return wxString::FromUTF8(field.c_str()).ToDouble(&value) &&
         std::isfinite(value);
}

double ApplyEastWestCorrection(double value, const std::string& direction) {
  if (!direction.empty() && (direction[0] == 'W' || direction[0] == 'w')) {
    return -value;
  }
  return value;
}

wxString FormatLatitude(double latitude) {
  return wxString(latitude >= 0.0 ? "N" : "S") +
         wxString::Format(" %.6f deg", std::abs(latitude));
}

wxString FormatLongitude(double longitude) {
  return wxString(longitude >= 0.0 ? "E" : "W") +
         wxString::Format(" %.6f deg", std::abs(longitude));
}

constexpr int kToolbarIconSize = 32;
struct IconColour {
  unsigned char red;
  unsigned char green;
  unsigned char blue;
};

wxImage MakeTransparentIcon() {
  wxImage image(kToolbarIconSize, kToolbarIconSize, false);
  image.SetAlpha();
  for (int y = 0; y < kToolbarIconSize; ++y) {
    for (int x = 0; x < kToolbarIconSize; ++x) {
      image.SetRGB(x, y, 0, 0, 0);
      image.SetAlpha(x, y, 0);
    }
  }
  return image;
}

void PaintIconPixel(wxImage& image, int x, int y, const IconColour& colour) {
  image.SetRGB(x, y, colour.red, colour.green, colour.blue);
  image.SetAlpha(x, y, 255);
}

void DrawIconLine(wxImage& image, double x0, double y0, double x1, double y1,
                  double thickness, const IconColour& colour) {
  const int min_x = std::max(
      0, static_cast<int>(std::floor(std::min(x0, x1) - thickness)));
  const int max_x = std::min(
      kToolbarIconSize - 1,
      static_cast<int>(std::ceil(std::max(x0, x1) + thickness)));
  const int min_y = std::max(
      0, static_cast<int>(std::floor(std::min(y0, y1) - thickness)));
  const int max_y = std::min(
      kToolbarIconSize - 1,
      static_cast<int>(std::ceil(std::max(y0, y1) + thickness)));
  const double dx = x1 - x0;
  const double dy = y1 - y0;
  const double length_squared = dx * dx + dy * dy;

  for (int y = min_y; y <= max_y; ++y) {
    for (int x = min_x; x <= max_x; ++x) {
      const double px = x + 0.5;
      const double py = y + 0.5;
      const double projection =
          length_squared > 0.0
              ? ((px - x0) * dx + (py - y0) * dy) / length_squared
              : 0.0;
      const double t = std::max(0.0, std::min(1.0, projection));
      if (std::hypot(px - (x0 + t * dx), py - (y0 + t * dy)) * 2.0 <=
          thickness) {
        PaintIconPixel(image, x, y, colour);
      }
    }
  }
}

void DrawIconDisc(wxImage& image, double centre_x, double centre_y,
                  double radius, const IconColour& colour) {
  const int min_x = std::max(0, static_cast<int>(std::floor(centre_x - radius)));
  const int max_x = std::min(kToolbarIconSize - 1,
                             static_cast<int>(std::ceil(centre_x + radius)));
  const int min_y = std::max(0, static_cast<int>(std::floor(centre_y - radius)));
  const int max_y = std::min(kToolbarIconSize - 1,
                             static_cast<int>(std::ceil(centre_y + radius)));
  for (int y = min_y; y <= max_y; ++y) {
    for (int x = min_x; x <= max_x; ++x) {
      if (std::hypot(x + 0.5 - centre_x, y + 0.5 - centre_y) <= radius) {
        PaintIconPixel(image, x, y, colour);
      }
    }
  }
}

}  // namespace

extern "C" DECL_EXP opencpn_plugin* create_pi(void* plugin_manager) {
  return new berthingpi_pi(plugin_manager);
}

extern "C" DECL_EXP void destroy_pi(opencpn_plugin* plugin) { delete plugin; }

berthingpi_pi::berthingpi_pi(void* plugin_manager)
    : opencpn_plugin_122(plugin_manager) {
  CreateToolbarIcons();
}

berthingpi_pi::~berthingpi_pi() = default;

int berthingpi_pi::Init() {
  LoadConfig();

  m_aui_manager = GetFrameAuiManager();
  wxWindow* canvas = GetOCPNCanvasWindow();
  // AUI 面板必须隶属于被管理主窗口，否则双画布布局会覆盖面板。
  wxWindow* managed_window =
      m_aui_manager ? m_aui_manager->GetManagedWindow() : nullptr;
  wxWindow* panel_parent = managed_window ? managed_window : canvas;
  if (m_aui_manager && panel_parent) {
    m_panel = new BerthingPanel(panel_parent, this);
    m_aui_manager->AddPane(
        m_panel,
        wxAuiPaneInfo()
            .Name("BerthingPi")
            .Caption("BerthingPi")
            .CaptionVisible(true)
            .Right()
            .Layer(1)
            .Position(1)
            .CloseButton(false)
            .MinSize(290, -1)
            .FloatingSize(320, 520)
            .Show(m_berthing_mode));
    m_aui_manager->Update();
  }

  m_mode_tool_id = InsertPlugInTool(
      "BerthingPi Mode", &m_mode_icon, &m_mode_icon, wxITEM_CHECK,
      "Enable berthing mode", "Enable berth editing, display and prediction",
      nullptr, -1, 0, this);
  m_clear_tool_id = InsertPlugInTool(
      "Clear BerthingPi Berth", &m_clear_icon, &m_clear_icon, wxITEM_NORMAL,
      "Clear berth line", "Remove the saved berth reference line", nullptr, -1,
      0, this);
  m_settings_tool_id = InsertPlugInTool(
      "BerthingPi Settings", &m_settings_icon, &m_settings_icon, wxITEM_NORMAL,
      "Open BerthingPi settings", "Configure vessel dimensions and prediction",
      nullptr, -1, 0, this);

  UpdatePanel();
  return WANTS_OVERLAY_CALLBACK | WANTS_TOOLBAR_CALLBACK |
         INSTALLS_TOOLBAR_TOOL | WANTS_CONFIG | WANTS_NMEA_EVENTS |
         WANTS_NMEA_SENTENCES | USES_AUI_MANAGER | WANTS_MOUSE_EVENTS;
}

bool berthingpi_pi::DeInit() {
  SaveConfig();
  if (m_panel) {
    m_panel->StopTimer();
  }

  if (m_mode_tool_id >= 0) {
    RemovePlugInTool(m_mode_tool_id);
    m_mode_tool_id = -1;
  }
  if (m_clear_tool_id >= 0) {
    RemovePlugInTool(m_clear_tool_id);
    m_clear_tool_id = -1;
  }
  if (m_settings_tool_id >= 0) {
    RemovePlugInTool(m_settings_tool_id);
    m_settings_tool_id = -1;
  }

  if (m_aui_manager && m_panel) {
    m_aui_manager->DetachPane(m_panel);
    m_aui_manager->Update();
  }
  if (m_panel) {
    m_panel->Destroy();
    m_panel = nullptr;
  }
  m_aui_manager = nullptr;
  return true;
}

int berthingpi_pi::GetAPIVersionMajor() { return API_VERSION_MAJOR; }
int berthingpi_pi::GetAPIVersionMinor() { return API_VERSION_MINOR; }
int berthingpi_pi::GetPlugInVersionMajor() { return 1; }
int berthingpi_pi::GetPlugInVersionMinor() { return 0; }
wxBitmap* berthingpi_pi::GetPlugInBitmap() { return &m_mode_icon; }
wxString berthingpi_pi::GetCommonName() { return "BerthingPi"; }
wxString berthingpi_pi::GetShortDescription() {
  return "Berthing aid and short-term motion trend estimation";
}
wxString berthingpi_pi::GetLongDescription() {
  // 中文免责原文：本插件仅为靠泊辅助估算工具，不可替代瞭望、引航、ECDIS，
  // 精度受 GNSS/PPU、风流、拖轮影响；界面按约束显示英文版本。
  return "Berthing aid estimate only. Not a substitute for lookout, pilotage or "
         "ECDIS. Accuracy depends on GNSS/PPU, wind, current and tugs.";
}
int berthingpi_pi::GetToolbarToolCount() { return 3; }

void berthingpi_pi::CreateToolbarIcons() {
  // 自绘透明图标，避免 OpenCPN 的主题 ArtProvider 将部分 wxART 图标显示为黑块。
  const IconColour green{0, 153, 85};
  const IconColour red{204, 51, 51};
  const IconColour grey{80, 90, 105};
  const IconColour blue{45, 115, 175};

  wxImage mode = MakeTransparentIcon();
  DrawIconLine(mode, 7, 16, 13, 23, 3.2, green);
  DrawIconLine(mode, 13, 23, 26, 8, 3.2, green);
  m_mode_icon = wxBitmap(mode);

  wxImage clear = MakeTransparentIcon();
  DrawIconLine(clear, 8, 8, 24, 24, 3.0, red);
  DrawIconLine(clear, 24, 8, 8, 24, 3.0, red);
  m_clear_icon = wxBitmap(clear);

  wxImage settings = MakeTransparentIcon();
  DrawIconLine(settings, 6, 9, 26, 9, 2.0, grey);
  DrawIconLine(settings, 6, 16, 26, 16, 2.0, grey);
  DrawIconLine(settings, 6, 23, 26, 23, 2.0, grey);
  DrawIconDisc(settings, 12, 9, 3.2, blue);
  DrawIconDisc(settings, 21, 16, 3.2, blue);
  DrawIconDisc(settings, 15, 23, 3.2, blue);
  m_settings_icon = wxBitmap(settings);
}

void berthingpi_pi::LoadConfig() {
  wxFileConfig* config = GetOCPNConfigObject();
  if (!config) {
    return;
  }

  const wxString previous_path = config->GetPath();
  config->SetPath("/PlugIns/BerthingPi");
  config->Read("ShipLengthM", &m_settings.ship_length_m, 100.0);
  config->Read("ShipBeamM", &m_settings.ship_beam_m, 20.0);
  config->Read("AntennaOffsetM", &m_settings.antenna_offset_m, 0.0);
  config->Read("PivotRatioFromBow", &m_settings.pivot_ratio_from_bow, 0.33);
  config->Read("PredictionSeconds", &m_settings.prediction_seconds, 20);
  config->Read("DrawHull", &m_settings.draw_hull, true);
  config->Read("SimulationPositionValid", &m_settings.simulation_position_valid,
               false);
  config->Read("SimulationLatitude", &m_settings.simulation_latitude, 0.0);
  config->Read("SimulationLongitude", &m_settings.simulation_longitude, 0.0);
  config->Read("SimulationHeading", &m_settings.simulation_heading_deg, 0.0);
  config->Read("SimulationCOG", &m_settings.simulation_cog_deg, 0.0);
  config->Read("SimulationSOG", &m_settings.simulation_sog_kn, 0.0);
  config->Read("HasBerth", &m_has_berth, false);
  config->Read("BerthALatitude", &m_berth_a.latitude, 0.0);
  config->Read("BerthALongitude", &m_berth_a.longitude, 0.0);
  config->Read("BerthBLatitude", &m_berth_b.latitude, 0.0);
  config->Read("BerthBLongitude", &m_berth_b.longitude, 0.0);
  config->SetPath(previous_path);

  // 安全约束：模拟参数可以保留，但每次启动必须重新明确开启模拟模式。
  m_settings.simulation_mode = false;

  if (!std::isfinite(m_settings.ship_length_m) ||
      !std::isfinite(m_settings.ship_beam_m) ||
      !std::isfinite(m_settings.antenna_offset_m) ||
      !std::isfinite(m_settings.pivot_ratio_from_bow) ||
      m_settings.ship_length_m < 1.0 || m_settings.ship_length_m > 1000.0 ||
      m_settings.ship_beam_m < 0.5 || m_settings.ship_beam_m > 200.0 ||
      std::abs(m_settings.antenna_offset_m) > m_settings.ship_length_m / 2.0 ||
      m_settings.pivot_ratio_from_bow < 0.0 ||
      m_settings.pivot_ratio_from_bow > 1.0 ||
      (m_settings.prediction_seconds != 10 &&
       m_settings.prediction_seconds != 20 &&
       m_settings.prediction_seconds != 30)) {
    m_settings = BerthingSettings{};
  }

  if (!m_settings.simulation_position_valid ||
      !IsValidPosition(m_settings.simulation_latitude,
                       m_settings.simulation_longitude) ||
      !std::isfinite(m_settings.simulation_heading_deg) ||
      !std::isfinite(m_settings.simulation_cog_deg) ||
      !std::isfinite(m_settings.simulation_sog_kn) ||
      m_settings.simulation_heading_deg < 0.0 ||
      m_settings.simulation_heading_deg >= 360.0 ||
      m_settings.simulation_cog_deg < 0.0 ||
      m_settings.simulation_cog_deg >= 360.0 ||
      m_settings.simulation_sog_kn < 0.0 ||
      m_settings.simulation_sog_kn > 100.0) {
    m_settings.simulation_position_valid = false;
    m_settings.simulation_latitude = 0.0;
    m_settings.simulation_longitude = 0.0;
    m_settings.simulation_heading_deg = 0.0;
    m_settings.simulation_cog_deg = 0.0;
    m_settings.simulation_sog_kn = 0.0;
  }

  if (m_has_berth &&
      (!IsValidPosition(m_berth_a.latitude, m_berth_a.longitude) ||
       !IsValidPosition(m_berth_b.latitude, m_berth_b.longitude) ||
       (m_berth_a.latitude == m_berth_b.latitude &&
        m_berth_a.longitude == m_berth_b.longitude))) {
    m_has_berth = false;
  }
  if (m_has_berth) {
    double berth_length_m = 0.0;
    double berth_bearing = 0.0;
    if (!GetDistanceAndBearing(m_berth_a, m_berth_b, berth_length_m,
                               berth_bearing) ||
        berth_length_m < kMinimumBerthLengthM) {
      m_has_berth = false;
    }
  }
}

void berthingpi_pi::SaveConfig() const {
  wxFileConfig* config = GetOCPNConfigObject();
  if (!config) {
    return;
  }

  const wxString previous_path = config->GetPath();
  config->SetPath("/PlugIns/BerthingPi");
  config->Write("ShipLengthM", m_settings.ship_length_m);
  config->Write("ShipBeamM", m_settings.ship_beam_m);
  config->Write("AntennaOffsetM", m_settings.antenna_offset_m);
  config->Write("PivotRatioFromBow", m_settings.pivot_ratio_from_bow);
  config->Write("PredictionSeconds", m_settings.prediction_seconds);
  config->Write("DrawHull", m_settings.draw_hull);
  config->Write("SimulationPositionValid", m_settings.simulation_position_valid);
  config->Write("SimulationLatitude", m_settings.simulation_latitude);
  config->Write("SimulationLongitude", m_settings.simulation_longitude);
  config->Write("SimulationHeading", m_settings.simulation_heading_deg);
  config->Write("SimulationCOG", m_settings.simulation_cog_deg);
  config->Write("SimulationSOG", m_settings.simulation_sog_kn);
  config->Write("HasBerth", m_has_berth);
  config->Write("BerthALatitude", m_berth_a.latitude);
  config->Write("BerthALongitude", m_berth_a.longitude);
  config->Write("BerthBLatitude", m_berth_b.latitude);
  config->Write("BerthBLongitude", m_berth_b.longitude);
  config->SetPath(previous_path);
}

void berthingpi_pi::SetPositionFix(PlugIn_Position_Fix& fix) {
  // SetPositionFix 约以 1 Hz 调用，不能仅凭回调到达判断 GNSS 仍然有效。
  const std::time_t now = std::time(nullptr);
  const bool fix_time_valid =
      fix.FixTime > 0 && now != static_cast<std::time_t>(-1) &&
      std::abs(std::difftime(now, fix.FixTime)) <= kDataTimeoutSeconds;
  m_vessel.position_valid =
      IsValidPosition(fix.Lat, fix.Lon) && fix.nSats > 0 && fix_time_valid;
  m_vessel.position_time = std::chrono::steady_clock::now();
  if (m_vessel.position_valid) {
    m_vessel.position = {fix.Lat, fix.Lon};
  }

  m_vessel.cog_deg = std::isfinite(fix.Cog) ? Normalize360(fix.Cog)
                                             : std::numeric_limits<double>::quiet_NaN();
  m_vessel.sog_kn = std::isfinite(fix.Sog) && fix.Sog >= 0.0
                        ? fix.Sog
                        : std::numeric_limits<double>::quiet_NaN();
  if (std::isfinite(fix.Var)) {
    m_vessel.variation_deg = fix.Var;
  }

  UpdateDerivedData();
  UpdatePanel();
  if (m_berthing_mode) {
    RequestChartRefresh();
  }
}

void berthingpi_pi::SetNMEASentence(wxString& sentence) {
  wxString trimmed(sentence);
  trimmed.Trim();
  const std::string input = trimmed.ToStdString();
  if (input.size() < 6 || input[0] != '$' || !HasValidChecksum(input)) {
    return;
  }

  const std::vector<std::string> fields = SplitNmeaFields(input);
  if (fields.empty() || fields[0].size() < 3) {
    return;
  }
  const std::string type = fields[0].substr(fields[0].size() - 3);
  bool recognized = false;

  if (type == "HDT" && fields.size() > 1) {
    recognized = true;
    double heading = 0.0;
    if (ParseField(fields[1], heading)) {
      m_vessel.heading_deg = Normalize360(heading);
      m_vessel.heading_valid = true;
      m_vessel.heading_time = std::chrono::steady_clock::now();
    }
  } else if ((type == "HDG" || type == "HDM") && fields.size() > 1) {
    recognized = true;
    double magnetic_heading = 0.0;
    if (ParseField(fields[1], magnetic_heading)) {
      double correction = 0.0;
      if (type == "HDG" && fields.size() > 3 && !fields[2].empty()) {
        double deviation = 0.0;
        if (ParseField(fields[2], deviation)) {
          correction += ApplyEastWestCorrection(deviation, fields[3]);
        }
      }

      double variation = m_vessel.variation_deg;
      if (type == "HDG" && fields.size() > 5 && !fields[4].empty()) {
        double sentence_variation = 0.0;
        if (ParseField(fields[4], sentence_variation)) {
          variation = ApplyEastWestCorrection(sentence_variation, fields[5]);
          m_vessel.variation_deg = variation;
        }
      }

      if (std::isfinite(variation)) {
        m_vessel.heading_deg = Normalize360(magnetic_heading + correction + variation);
        m_vessel.heading_valid = true;
        m_vessel.heading_time = std::chrono::steady_clock::now();
      }
    }
  } else if (type == "ROT" && fields.size() > 1) {
    recognized = true;
    m_vessel.rot_time = std::chrono::steady_clock::now();
    m_vessel.rot_valid = false;
    const bool sentence_valid =
        fields.size() == 2 || fields[2].empty() || fields[2][0] == 'A';
    double rot = 0.0;
    if (sentence_valid && ParseField(fields[1], rot)) {
      m_vessel.rot_deg_min = rot;
      m_vessel.rot_valid = true;
    }
  }

  if (recognized) {
    UpdateDerivedData();
    UpdatePanel();
    if (m_berthing_mode) {
      RequestChartRefresh();
    }
  }
}

void berthingpi_pi::SetCurrentViewPort(PlugIn_ViewPort& viewport) {
  m_current_viewport = viewport;
  m_has_current_viewport = true;
}

bool berthingpi_pi::MouseEventHook(wxMouseEvent& event) {
  if (!m_berthing_mode) {
    return false;
  }

  if (event.RightDown()) {
    if (!m_has_pending_berth_a) {
      return false;
    }
    m_has_pending_berth_a = false;
    UpdatePanel();
    RequestChartRefresh();
    return true;
  }
  if (!event.LeftDown()) {
    return false;
  }

  if (!m_has_current_viewport) {
    return false;
  }
  double latitude = 0.0;
  double longitude = 0.0;
  GetCanvasLLPix(&m_current_viewport, wxPoint(event.GetX(), event.GetY()),
                 &latitude, &longitude);
  if (!IsValidPosition(latitude, longitude)) {
    return false;
  }

  if (!m_has_pending_berth_a) {
    m_pending_berth_a = {latitude, longitude};
    m_has_pending_berth_a = true;
  } else {
    double distance_m = 0.0;
    double bearing_deg = 0.0;
    const GeoPoint second_point = {latitude, longitude};
    if (!GetDistanceAndBearing(m_pending_berth_a, second_point, distance_m,
                               bearing_deg) ||
        distance_m < kMinimumBerthLengthM) {
      wxBell();
      return true;
    }
    m_berth_a = m_pending_berth_a;
    m_berth_b = second_point;
    m_has_berth = true;
    m_has_pending_berth_a = false;
    SaveConfig();
    UpdateDerivedData();
  }

  UpdatePanel();
  RequestChartRefresh();
  return true;
}

void berthingpi_pi::OnToolbarToolCallback(int id) {
  if (id == m_mode_tool_id) {
    SetBerthingMode(!m_berthing_mode);
  } else if (id == m_clear_tool_id) {
    ClearBerth();
  } else if (id == m_settings_tool_id) {
    ShowSettingsDialog();
  }
}

void berthingpi_pi::SetBerthingMode(bool enabled) {
  m_berthing_mode = enabled;
  if (!enabled) {
    m_has_pending_berth_a = false;
  }
  if (m_mode_tool_id >= 0) {
    SetToolbarItemState(m_mode_tool_id, enabled);
  }
  UpdateAuiStatus();
  UpdatePanel();
  RequestChartRefresh();
}

void berthingpi_pi::UpdateAuiStatus() {
  if (!m_aui_manager || !m_panel) {
    return;
  }
  wxAuiPaneInfo& pane = m_aui_manager->GetPane(m_panel);
  if (pane.IsOk()) {
    pane.Show(m_berthing_mode);
    m_aui_manager->Update();
  }
}

void berthingpi_pi::ClearBerth() {
  m_has_berth = false;
  m_has_pending_berth_a = false;
  m_metrics = BerthMetrics{};
  SaveConfig();
  UpdatePanel();
  RequestChartRefresh();
}

void berthingpi_pi::ShowSettingsDialog() {
  wxWindow* canvas = GetOCPNCanvasWindow();
  BerthingSettings dialog_settings = m_settings;
  if (!dialog_settings.simulation_position_valid && m_has_current_viewport &&
      IsValidPosition(m_current_viewport.clat, m_current_viewport.clon)) {
    dialog_settings.simulation_latitude = m_current_viewport.clat;
    dialog_settings.simulation_longitude = m_current_viewport.clon;
    dialog_settings.simulation_position_valid = true;
  }

  BerthingSettingsDialog dialog(canvas, dialog_settings);
  if (dialog.ShowModal() != wxID_OK) {
    return;
  }
  m_settings = dialog.GetSettings();
  SaveConfig();
  UpdateDerivedData();
  UpdatePanel();
  if (m_settings.simulation_mode && m_settings.simulation_position_valid &&
      canvas && m_has_current_viewport &&
      std::isfinite(m_current_viewport.view_scale_ppm) &&
      m_current_viewport.view_scale_ppm > 0.0) {
    // 视野过小时至少放大到 0.5 像素/米，避免输入参数后仍看不见船体。
    const double target_scale =
        std::max(m_current_viewport.view_scale_ppm, 0.5);
    CanvasJumpToPosition(canvas, m_settings.simulation_latitude,
                         m_settings.simulation_longitude, target_scale);
  }
  RequestChartRefresh();
}

void berthingpi_pi::OnPanelTimer() {
  if (!m_berthing_mode) {
    return;
  }
  UpdatePanel();
  RequestChartRefresh();
}

VesselState berthingpi_pi::GetEffectiveVessel() const {
  if (!m_settings.simulation_mode) {
    return m_vessel;
  }

  VesselState simulated;
  simulated.position = {m_settings.simulation_latitude,
                        m_settings.simulation_longitude};
  simulated.position_valid =
      m_settings.simulation_position_valid &&
      IsValidPosition(simulated.position.latitude, simulated.position.longitude);
  simulated.heading_deg = Normalize360(m_settings.simulation_heading_deg);
  simulated.heading_valid = std::isfinite(m_settings.simulation_heading_deg);
  simulated.cog_deg = Normalize360(m_settings.simulation_cog_deg);
  simulated.sog_kn = m_settings.simulation_sog_kn;
  simulated.rot_deg_min = 0.0;
  simulated.rot_valid = true;
  return simulated;
}

bool berthingpi_pi::HasFreshPosition() const {
  if (m_settings.simulation_mode) {
    return GetEffectiveVessel().position_valid;
  }
  return m_vessel.position_valid && IsFresh(m_vessel.position_time);
}

bool berthingpi_pi::HasFreshHeading() const {
  if (m_settings.simulation_mode) {
    return std::isfinite(m_settings.simulation_heading_deg);
  }
  return m_vessel.heading_valid && IsFresh(m_vessel.heading_time);
}

bool berthingpi_pi::HasFreshRot() const {
  if (m_settings.simulation_mode) {
    return true;
  }
  return m_vessel.rot_valid && IsFresh(m_vessel.rot_time);
}

bool berthingpi_pi::HasValidCourseAndSpeed() const {
  if (m_settings.simulation_mode) {
    return HasFreshPosition() && std::isfinite(m_settings.simulation_cog_deg) &&
           std::isfinite(m_settings.simulation_sog_kn) &&
           m_settings.simulation_sog_kn >= 0.0;
  }
  return HasFreshPosition() && std::isfinite(m_vessel.cog_deg) &&
         std::isfinite(m_vessel.sog_kn);
}

GeoPoint berthingpi_pi::MovePoint(const GeoPoint& origin, double bearing_deg,
                                  double distance_m) const {
  double adjusted_bearing = Normalize360(bearing_deg);
  double adjusted_distance = distance_m;
  if (adjusted_distance < 0.0) {
    adjusted_bearing = Normalize360(adjusted_bearing + 180.0);
    adjusted_distance = -adjusted_distance;
  }

  GeoPoint result = origin;
  PositionBearingDistanceMercator_Plugin(
      origin.latitude, origin.longitude, adjusted_bearing,
      adjusted_distance / kMetersPerNauticalMile, &result.latitude,
      &result.longitude);
  return result;
}

bool berthingpi_pi::GetDistanceAndBearing(const GeoPoint& from,
                                          const GeoPoint& to,
                                          double& distance_m,
                                          double& bearing_deg) const {
  double distance_nm = 0.0;
  DistanceBearingMercator_Plugin(from.latitude, from.longitude, to.latitude,
                                 to.longitude, &bearing_deg, &distance_nm);
  distance_m = distance_nm * kMetersPerNauticalMile;
  if (!std::isfinite(distance_m) || distance_m < 0.0) {
    return false;
  }
  if (distance_m < 0.000001) {
    bearing_deg = 0.0;
    return true;
  }
  return std::isfinite(bearing_deg);
}

ShipGeometry berthingpi_pi::CalculateShipGeometry() const {
  ShipGeometry geometry;
  if (!HasFreshPosition() || !HasFreshHeading()) {
    return geometry;
  }

  const VesselState vessel = GetEffectiveVessel();
  const double heading = vessel.heading_deg;
  const double half_length = m_settings.ship_length_m / 2.0;
  geometry.centre = MovePoint(vessel.position, heading + 180.0,
                              m_settings.antenna_offset_m);
  geometry.bow = MovePoint(geometry.centre, heading, half_length);
  geometry.stern = MovePoint(geometry.centre, heading + 180.0, half_length);
  geometry.pivot = MovePoint(
      geometry.bow, heading + 180.0,
      m_settings.ship_length_m * m_settings.pivot_ratio_from_bow);

  // 局部坐标使用“向船首、向右舷”的米制偏移，保持轮廓真实尺度。
  const std::vector<std::pair<double, double>> hull_offsets = {
      {half_length, 0.0},
      {m_settings.ship_length_m * 0.35, m_settings.ship_beam_m / 2.0},
      {-half_length, m_settings.ship_beam_m / 2.0},
      {-half_length, -m_settings.ship_beam_m / 2.0},
      {m_settings.ship_length_m * 0.35, -m_settings.ship_beam_m / 2.0}};
  for (const auto& offset : hull_offsets) {
    const double distance = std::hypot(offset.first, offset.second);
    const double relative_bearing =
        std::atan2(offset.second, offset.first) * 180.0 / kPi;
    geometry.hull.push_back(
        MovePoint(geometry.centre, heading + relative_bearing, distance));
  }

  geometry.valid = true;
  return geometry;
}

PerpendicularPoint berthingpi_pi::CalculatePerpendicular(
    const GeoPoint& point) const {
  PerpendicularPoint result;
  if (!m_has_berth) {
    return result;
  }

  double line_length_m = 0.0;
  double line_bearing = 0.0;
  double point_distance_m = 0.0;
  double point_bearing = 0.0;
  if (!GetDistanceAndBearing(m_berth_a, m_berth_b, line_length_m,
                             line_bearing) ||
      line_length_m < kMinimumBerthLengthM ||
      !GetDistanceAndBearing(m_berth_a, point, point_distance_m,
                             point_bearing)) {
    return result;
  }

  const double relative_angle = ToRadians(point_bearing - line_bearing);
  const double along_line_m = point_distance_m * std::cos(relative_angle);
  result.signed_distance_m = point_distance_m * std::sin(relative_angle);
  result.foot = MovePoint(m_berth_a, line_bearing, along_line_m);
  result.valid = std::isfinite(result.signed_distance_m) &&
                 IsValidPosition(result.foot.latitude, result.foot.longitude);
  return result;
}

BerthMetrics berthingpi_pi::CalculateBerthMetrics(
    const ShipGeometry& geometry) const {
  BerthMetrics metrics;
  if (!m_has_berth || !geometry.valid) {
    return metrics;
  }

  metrics.bow = CalculatePerpendicular(geometry.bow);
  metrics.stern = CalculatePerpendicular(geometry.stern);
  metrics.pivot = CalculatePerpendicular(geometry.pivot);
  if (!metrics.bow.valid || !metrics.stern.valid || !metrics.pivot.valid) {
    return metrics;
  }
  metrics.valid = true;

  if (HasValidCourseAndSpeed()) {
    const VesselState vessel = GetEffectiveVessel();
    double line_length_m = 0.0;
    double line_bearing = 0.0;
    if (GetDistanceAndBearing(m_berth_a, m_berth_b, line_length_m,
                              line_bearing)) {
      const double speed_mps =
          vessel.sog_kn * kMetersPerNauticalMile / kSecondsPerHour;
      const double relative_course =
          ToRadians(Normalize180(vessel.cog_deg - line_bearing));

      // 横移正方向为泊位线 A->B 的右舷侧，接近速度向线为正。
      metrics.lateral_speed_mps = speed_mps * std::sin(relative_course);
      const double pivot_distance = metrics.pivot.signed_distance_m;
      if (std::abs(pivot_distance) > 0.001) {
        metrics.closing_speed_mps =
            -std::copysign(1.0, pivot_distance) * metrics.lateral_speed_mps;
        if (metrics.closing_speed_mps > kMinimumClosingSpeedMps) {
          metrics.time_to_berth_s =
              std::abs(pivot_distance) / metrics.closing_speed_mps;
        }
      }
    }
  }
  return metrics;
}

std::vector<PredictionPoint> berthingpi_pi::CalculatePrediction() const {
  std::vector<PredictionPoint> prediction;
  if (!HasValidCourseAndSpeed()) {
    return prediction;
  }

  // 简化模型：SOG 不变，ROT 直接作用于 COG，每秒进行一步外推。
  // 后续可在这里加入流速修正，但不应把结果解释为动力学仿真。
  const VesselState vessel = GetEffectiveVessel();
  const double rot = m_settings.simulation_mode
                         ? 0.0
                         : (HasFreshRot() ? vessel.rot_deg_min : 0.0);
  const double speed_mps =
      vessel.sog_kn * kMetersPerNauticalMile / kSecondsPerHour;
  GeoPoint position = vessel.position;
  prediction.reserve(m_settings.prediction_seconds);

  for (int second = 1; second <= m_settings.prediction_seconds; ++second) {
    const double course_begin =
        vessel.cog_deg + rot * static_cast<double>(second - 1) / 60.0;
    const double course_end =
        vessel.cog_deg + rot * static_cast<double>(second) / 60.0;
    const double course_step =
        course_begin + Normalize180(course_end - course_begin) / 2.0;
    position = MovePoint(position, course_step, speed_mps);
    prediction.push_back({position, second});
  }
  return prediction;
}

void berthingpi_pi::UpdateDerivedData() {
  m_geometry = CalculateShipGeometry();
  m_metrics = CalculateBerthMetrics(m_geometry);
  m_prediction = CalculatePrediction();
}

BerthingDisplayData berthingpi_pi::BuildDisplayData() const {
  BerthingDisplayData data;
  const VesselState vessel = GetEffectiveVessel();
  const bool has_position = HasFreshPosition();
  const bool has_heading = HasFreshHeading();
  const bool has_rot = HasFreshRot();

  if (has_position) {
    data.latitude = MakeValue(FormatLatitude(vessel.position.latitude));
    data.longitude = MakeValue(FormatLongitude(vessel.position.longitude));
    if (std::isfinite(vessel.cog_deg)) {
      data.cog = MakeValue(wxString::Format("%.1f deg", vessel.cog_deg));
    } else {
      data.cog.severity = 2;
    }
    if (std::isfinite(vessel.sog_kn)) {
      data.sog = MakeValue(wxString::Format("%.2f kn", vessel.sog_kn));
    } else {
      data.sog.severity = 2;
    }
  } else {
    data.latitude.severity = 2;
    data.longitude.severity = 2;
    data.cog.severity = 2;
    data.sog.severity = 2;
  }

  if (has_heading) {
    data.heading = MakeValue(wxString::Format("%.1f deg", vessel.heading_deg));
  } else {
    data.heading.severity = 2;
  }
  if (has_rot) {
    data.rot = MakeValue(wxString::Format("%.2f deg/min", vessel.rot_deg_min));
  } else {
    data.rot.severity = 2;
  }

  const bool show_metrics = m_has_berth && has_position && has_heading &&
                            m_metrics.valid;
  if (show_metrics) {
    data.bow_distance =
        MakeValue(wxString::Format("%.2f m", std::abs(m_metrics.bow.signed_distance_m)));
    data.stern_distance = MakeValue(
        wxString::Format("%.2f m", std::abs(m_metrics.stern.signed_distance_m)));
    data.pivot_distance = MakeValue(
        wxString::Format("%.2f m", std::abs(m_metrics.pivot.signed_distance_m)));
    if (std::isfinite(m_metrics.lateral_speed_mps)) {
      data.lateral_speed =
          MakeValue(wxString::Format("%+.2f m/s", m_metrics.lateral_speed_mps));
    }
    if (std::isfinite(m_metrics.closing_speed_mps)) {
      data.closing_speed =
          MakeValue(wxString::Format("%+.2f m/s", m_metrics.closing_speed_mps));
    }
    if (std::isfinite(m_metrics.time_to_berth_s)) {
      data.time_to_berth = MakeValue(
          wxString::Format("%.0f s", m_metrics.time_to_berth_s));
    }
  } else if (m_has_berth && (!has_position || !has_heading)) {
    data.bow_distance.severity = 2;
    data.stern_distance.severity = 2;
    data.pivot_distance.severity = 2;
  }

  if (m_settings.simulation_mode) {
    if (!has_position) {
      data.status = MakeValue("SIMULATION - INVALID POSITION", 2);
    } else if (!has_heading) {
      data.status = MakeValue("SIMULATION - INVALID HEADING", 2);
    } else if (m_has_pending_berth_a) {
      data.status = MakeValue("SIMULATION - CLICK SECOND BERTH POINT", 1);
    } else if (!m_has_berth) {
      data.status = MakeValue("SIMULATION - CLICK TWO BERTH POINTS", 1);
    } else {
      data.status = MakeValue("SIMULATION - NOT FOR NAVIGATION", 1);
    }
  } else if (!has_position) {
    data.status = MakeValue("NO POSITION", 2);
  } else if (!has_heading) {
    data.status = MakeValue("NO TRUE HEADING", 2);
  } else if (m_has_pending_berth_a) {
    data.status = MakeValue("CLICK SECOND BERTH POINT", 1);
  } else if (!m_has_berth) {
    data.status = MakeValue("NO BERTH", 1);
  } else if (!HasValidCourseAndSpeed()) {
    data.status = MakeValue("NO COG/SOG - PREDICTION OFF", 1);
  } else if (!has_rot) {
    data.status = MakeValue("ROT UNAVAILABLE - LINEAR PREDICTION", 1);
  } else {
    data.status = MakeValue("DATA OK");
  }
  return data;
}

void berthingpi_pi::UpdatePanel() {
  if (m_panel) {
    m_panel->UpdateDisplay(BuildDisplayData());
  }
}

void berthingpi_pi::RequestChartRefresh() {
  wxWindow* canvas = GetOCPNCanvasWindow();
  if (canvas) {
    canvas->Refresh(false);
  }
}

bool berthingpi_pi::GeoToPixel(const GeoPoint& point,
                               PlugIn_ViewPort* viewport,
                               wxPoint& pixel) const {
  if (!viewport) {
    return false;
  }
  GetCanvasPixLL(viewport, &pixel, point.latitude, point.longitude);
  return true;
}

bool berthingpi_pi::RenderOverlay(wxDC& dc, PlugIn_ViewPort* viewport) {
  if (viewport) {
    m_current_viewport = *viewport;
    m_has_current_viewport = true;
  }
  if (!m_berthing_mode || !viewport) {
    return false;
  }
  DrawOverlayDC(dc, viewport);
  return true;
}

void berthingpi_pi::DrawOverlayDC(wxDC& dc, PlugIn_ViewPort* viewport) {
  auto draw_geo_line = [&](const GeoPoint& from, const GeoPoint& to,
                           const wxPen& pen) {
    wxPoint from_pixel;
    wxPoint to_pixel;
    if (GeoToPixel(from, viewport, from_pixel) &&
        GeoToPixel(to, viewport, to_pixel)) {
      dc.SetPen(pen);
      dc.DrawLine(from_pixel, to_pixel);
    }
  };
  auto draw_marker = [&](const GeoPoint& point, const wxColour& colour,
                         const wxString& label) {
    wxPoint pixel;
    if (!GeoToPixel(point, viewport, pixel)) {
      return;
    }
    // OpenCPN 的 wxMemoryDC 回退使用黑色透明掩膜，轮廓和文字不能使用纯黑。
    dc.SetPen(wxPen(wxColour(20, 20, 20), 1));
    dc.SetBrush(wxBrush(colour));
    dc.DrawCircle(pixel, 5);
    dc.SetTextForeground(wxColour(20, 20, 20));
    dc.DrawText(label, pixel + wxPoint(7, -13));
  };

  if (m_settings.simulation_mode) {
    dc.SetTextForeground(wxColour(200, 0, 0));
    dc.DrawText("SIMULATION - NOT FOR NAVIGATION", wxPoint(10, 10));
  }

  if (m_has_berth) {
    draw_geo_line(m_berth_a, m_berth_b, wxPen(wxColour(0, 90, 220), 3));
  }
  if (m_has_pending_berth_a) {
    draw_marker(m_pending_berth_a, *wxYELLOW, "A");
  }

  const bool geometry_fresh = HasFreshPosition() && HasFreshHeading();
  if (geometry_fresh && m_geometry.valid) {
    if (m_settings.draw_hull && m_geometry.hull.size() > 2) {
      std::vector<wxPoint> hull_pixels;
      for (const GeoPoint& point : m_geometry.hull) {
        wxPoint pixel;
        if (GeoToPixel(point, viewport, pixel)) {
          hull_pixels.push_back(pixel);
        }
      }
      if (hull_pixels.size() == m_geometry.hull.size()) {
        hull_pixels.push_back(hull_pixels.front());
        dc.SetPen(wxPen(wxColour(20, 20, 20), 2));
        dc.SetBrush(wxBrush(wxColour(80, 170, 220), wxBRUSHSTYLE_SOLID));
        dc.DrawPolygon(static_cast<int>(hull_pixels.size()), hull_pixels.data());
      }
    }

    draw_marker(m_geometry.bow, wxColour(0, 190, 80), "B");
    draw_marker(m_geometry.stern, wxColour(255, 160, 0), "S");
    draw_marker(m_geometry.pivot, wxColour(230, 40, 40), "P");

    if (m_has_berth && m_metrics.valid) {
      const wxPen helper_pen(wxColour(110, 110, 110), 1, wxPENSTYLE_SHORT_DASH);
      draw_geo_line(m_geometry.bow, m_metrics.bow.foot, helper_pen);
      draw_geo_line(m_geometry.stern, m_metrics.stern.foot, helper_pen);
      draw_geo_line(m_geometry.pivot, m_metrics.pivot.foot, helper_pen);
    }
  }

  if (HasValidCourseAndSpeed() && !m_prediction.empty()) {
    const wxPen prediction_pen(wxColour(150, 210, 240), 2,
                               wxPENSTYLE_SHORT_DASH);
    GeoPoint previous = GetEffectiveVessel().position;
    for (const PredictionPoint& prediction : m_prediction) {
      draw_geo_line(previous, prediction.position, prediction_pen);
      previous = prediction.position;
      if (prediction.elapsed_seconds % 10 == 0) {
        wxPoint pixel;
        if (GeoToPixel(prediction.position, viewport, pixel)) {
          dc.SetTextForeground(wxColour(20, 80, 120));
          dc.DrawText(wxString::Format("%d s", prediction.elapsed_seconds),
                      pixel + wxPoint(5, 4));
        }
      }
    }
  }
}
