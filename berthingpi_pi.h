#ifndef BERTHINGPI_PI_H
#define BERTHINGPI_PI_H

#include "berthingpi.h"

#include <ocpn_plugin.h>
#include <wx/aui/aui.h>
#include <wx/bitmap.h>

#include <chrono>
#include <limits>
#include <vector>

struct GeoPoint {
  double latitude = 0.0;
  double longitude = 0.0;
};

struct VesselState {
  GeoPoint position;
  double cog_deg = std::numeric_limits<double>::quiet_NaN();
  double sog_kn = std::numeric_limits<double>::quiet_NaN();
  double heading_deg = std::numeric_limits<double>::quiet_NaN();
  double rot_deg_min = std::numeric_limits<double>::quiet_NaN();
  double variation_deg = std::numeric_limits<double>::quiet_NaN();
  bool position_valid = false;
  bool heading_valid = false;
  bool rot_valid = false;
  std::chrono::steady_clock::time_point position_time{};
  std::chrono::steady_clock::time_point heading_time{};
  std::chrono::steady_clock::time_point rot_time{};
};

struct ShipGeometry {
  bool valid = false;
  GeoPoint centre;
  GeoPoint bow;
  GeoPoint stern;
  GeoPoint pivot;
  std::vector<GeoPoint> hull;
};

struct PerpendicularPoint {
  bool valid = false;
  double signed_distance_m = std::numeric_limits<double>::quiet_NaN();
  GeoPoint foot;
};

struct BerthMetrics {
  bool valid = false;
  PerpendicularPoint bow;
  PerpendicularPoint stern;
  PerpendicularPoint pivot;
  double lateral_speed_mps = std::numeric_limits<double>::quiet_NaN();
  double closing_speed_mps = std::numeric_limits<double>::quiet_NaN();
  double time_to_berth_s = std::numeric_limits<double>::quiet_NaN();
};

struct PredictionPoint {
  GeoPoint position;
  int elapsed_seconds = 0;
};

class berthingpi_pi : public opencpn_plugin_122 {
public:
  explicit berthingpi_pi(void* plugin_manager);
  ~berthingpi_pi() override;

  int Init() override;
  bool DeInit() override;

  int GetAPIVersionMajor() override;
  int GetAPIVersionMinor() override;
  int GetPlugInVersionMajor() override;
  int GetPlugInVersionMinor() override;
  wxBitmap* GetPlugInBitmap() override;
  wxString GetCommonName() override;
  wxString GetShortDescription() override;
  wxString GetLongDescription() override;
  int GetToolbarToolCount() override;

  void SetPositionFix(PlugIn_Position_Fix& fix) override;
  void SetNMEASentence(wxString& sentence) override;
  void SetCurrentViewPort(PlugIn_ViewPort& viewport) override;
  bool MouseEventHook(wxMouseEvent& event) override;
  void OnToolbarToolCallback(int id) override;
  void UpdateAuiStatus() override;
  bool RenderOverlay(wxDC& dc, PlugIn_ViewPort* viewport) override;

  void OnPanelTimer();

private:
  void LoadConfig();
  void SaveConfig() const;
  void CreateToolbarIcons();
  void ShowSettingsDialog();
  void SetBerthingMode(bool enabled);
  void ClearBerth();
  void UpdateDerivedData();
  void UpdatePanel();
  void RequestChartRefresh();

  bool HasFreshPosition() const;
  bool HasFreshHeading() const;
  bool HasFreshRot() const;
  bool HasValidCourseAndSpeed() const;
  VesselState GetEffectiveVessel() const;

  ShipGeometry CalculateShipGeometry() const;
  PerpendicularPoint CalculatePerpendicular(const GeoPoint& point) const;
  BerthMetrics CalculateBerthMetrics(const ShipGeometry& geometry) const;
  std::vector<PredictionPoint> CalculatePrediction() const;
  BerthingDisplayData BuildDisplayData() const;

  GeoPoint MovePoint(const GeoPoint& origin, double bearing_deg,
                     double distance_m) const;
  bool GetDistanceAndBearing(const GeoPoint& from, const GeoPoint& to,
                             double& distance_m, double& bearing_deg) const;
  bool GeoToPixel(const GeoPoint& point, PlugIn_ViewPort* viewport,
                  wxPoint& pixel) const;

  void DrawOverlayDC(wxDC& dc, PlugIn_ViewPort* viewport);

  BerthingSettings m_settings;
  VesselState m_vessel;
  ShipGeometry m_geometry;
  BerthMetrics m_metrics;
  std::vector<PredictionPoint> m_prediction;

  // 后续扩展：可将这里的单泊位改为带名称的泊位集合及文件导入导出。
  GeoPoint m_berth_a;
  GeoPoint m_berth_b;
  GeoPoint m_pending_berth_a;
  bool m_has_berth = false;
  bool m_has_pending_berth_a = false;
  bool m_berthing_mode = false;
  PlugIn_ViewPort m_current_viewport{};
  bool m_has_current_viewport = false;

  wxAuiManager* m_aui_manager = nullptr;
  BerthingPanel* m_panel = nullptr;

  int m_mode_tool_id = -1;
  int m_clear_tool_id = -1;
  int m_settings_tool_id = -1;
  wxBitmap m_mode_icon;
  wxBitmap m_clear_icon;
  wxBitmap m_settings_icon;
};

#endif  // BERTHINGPI_PI_H
