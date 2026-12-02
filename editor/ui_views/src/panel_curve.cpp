// A CurveNode's own editor in the properties panel: what it feeds, its mode
// and interp, its knots or its expression rows, and its plot, asked of the
// engine (curve_values). A double-click on the knots' plot opens the shape
// editor.
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <string>
#include <vector>
#include <imgui.h>
#include "mforce/patch/preview.h"
#include "mforce/patch/shape_edit.h"
#include "mforce/ui_control/building.h"
#include "mforce/ui_control/edits.h"
#include "mforce/ui_control/shapes.h"
#include "mforce/ui_control/tables.h"
#include "mforce/ui_views/properties_panel.h"
#include "panel_parts.h"

namespace mforce::ui {

namespace {

constexpr ImVec4 kSource(0.5f, 0.8f, 0.5f, 1.0f);
constexpr float kComboWidth = 120.0f, kKnotWidth = 90.0f, kExprXWidth = 80.0f, kFormWidth = 70.0f, kCoefWidth = 90.0f;
constexpr float kPlotHeight = 70.0f;
constexpr int kPlotPoints = 128;
constexpr int kExpressions = 1;
constexpr const char* kModes[] = {"points", "expressions"};
constexpr const char* kInterps[] = {"linear", "logx", "loglog"};
constexpr const char* kForms[] = {"a*x+b", "a*x^p"};
constexpr const char* kModeTip =
    "points: knot values are literals (clamped past the end knots).\n"
    "expressions: each knot's value is a formula of x \xE2\x80\x94 a*x+b or\n"
    "a*x^p \xE2\x80\x94 evaluated at the CURRENT x and blended between knots.\n"
    "Past the end knots the edge formula keeps evaluating, so one\n"
    "Linear knot (a=8, b=0) is global keytrack: no 16000 knot needed.";
constexpr const char* kInterpTip =
    "logx: value linear in log(x) \xE2\x80\x94 this is exactly\n"
    "linear in semitones, which is why pitch curves use it.\n"
    "loglog: a 2-point segment is exactly y = k*x^n.\n"
    "In expressions mode this weights the blend between knots.";

float setting(const Node& n, const char* name) {
  const auto at = n.settings.find(name);
  return at == n.settings.end() ? 0.0f : at->second;
}

std::vector<float> column_of(const Node& n, const std::string& name) {
  const auto at = n.arrays.find(name);
  return at == n.arrays.end() ? std::vector<float>() : at->second;
}

// What the curve shapes: the first setting it drives once a note, else the
// first pin it feeds, walking the nodes in order.
std::string destination(const Patch& p, const std::string& curve) {
  for (const auto& n : p.graph.nodes) {
    for (const auto& [setting, source] : n.dynamicPins)
      if (source == curve) return n.id + "." + setting + "  (per note)";
    for (const auto& [pin, feeds] : n.wires)
      for (const auto& w : feeds)
        if (w.source == curve) return n.id + "." + pin;
  }
  return "(not connected)";
}

// `count` xs from lo to hi, evenly on a log axis or a linear one.
std::vector<float> spaced(float lo, float hi, int count, bool log) {
  std::vector<float> xs(static_cast<std::size_t>(count));
  for (int i = 0; i < count; ++i) {
    const float t = float(i) / float(count - 1);
    xs[std::size_t(i)] = log ? lo * std::pow(hi / lo, t) : lo + (hi - lo) * t;
  }
  return xs;
}

std::string range_words(float lo, float hi, const char* after) {
  char text[96];
  std::snprintf(text, sizeof text, "%.4g .. %.4g%s", double(lo), double(hi), after);
  return text;
}

// A combo of `labels` showing `index`, noted as "combo:<name>" and its items
// as "item:<label>"; the index chosen, or -1.
int combo(const char* label, const std::string& name, const char* const* labels, int count, int index, float width,
          Places& places) {
  ImGui::SetNextItemWidth(width);
  const bool open = ImGui::BeginCombo(label, index >= 0 && index < count ? labels[index] : "?");
  places.note_item("combo:" + name);
  int chosen = -1;
  if (!open) return chosen;
  for (int k = 0; k < count; ++k) {
    if (ImGui::Selectable(labels[k], k == index)) chosen = k;
    places.note_item(std::string("item:") + labels[k]);
  }
  ImGui::EndCombo();
  return chosen;
}

}  // namespace

void PropertiesPanel::curve(Session& s, const Node& n) {
  const auto source = n.wires.find("source");
  ImGui::TextColored(kSource, "in: %s",
                     source == n.wires.end() || source->second.empty() ? "(not connected)"
                                                                         : source->second.front().source.c_str());
  const std::string header = n.id + " -> " + destination(s.open.patch, n.id) + "##curveheader";
  if (!ImGui::CollapsingHeader(header.c_str(), ImGuiTreeNodeFlags_DefaultOpen)) return;
  curve_combos(s, n);
  if (int(setting(n, "mode")) == kExpressions) expressions(s, n);
  else knots(s, n);
  ImGui::Spacing();
}

void PropertiesPanel::curve_combos(Session& s, const Node& n) {
  const int mode = combo("mode", "mode", kModes, 2, int(setting(n, "mode")), kComboWidth, places_);
  if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", kModeTip);
  if (mode >= 0) set_curve_mode(s, n.id, mode);
  ImGui::SameLine();
  const int interp = combo("interp", "interp", kInterps, 3, int(setting(n, "interp")), kComboWidth, places_);
  if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", kInterpTip);
  if (interp >= 0) edit_setting(s, n.id, "interp", float(interp));
}

// The knots: x and y typed (applied, and put in order, when committed),
// "x" while there are more than two, "+ point"; then the plot.
void PropertiesPanel::knots(Session& s, const Node& n) {
  const std::vector<Point> points = points_of(s.open.patch, n.id, "knots");
  if (ImGui::BeginTable("knots", 3, ImGuiTableFlags_SizingFixedFit)) {
    for (std::size_t r = 0; r < points.size(); ++r) {
      const std::string at = "." + std::to_string(r);
      ImGui::TableNextRow();
      ImGui::TableNextColumn();
      float typed = 0.0f;
      std::vector<Point> edited = points;
      bool changed = typed_cell("cell:x" + at, points[r].x, "%.6g", kKnotWidth, typed);
      if (changed) edited[r].x = typed;
      ImGui::TableNextColumn();
      if (typed_cell("cell:y" + at, points[r].y, "%.6g", kKnotWidth, typed)) {
        edited[r].y = typed;
        changed = true;
      }
      ImGui::TableNextColumn();
      if (points.size() > 2 && panel_parts::small_button("x", "delete:knots" + at, places_))
        remove_row(s, n.id, "knots", r);
      if (changed) {
        edit_points(s, n.id, "knots", edited);
        end_gesture(s);
      }
    }
    ImGui::EndTable();
  }
  if (panel_parts::small_button("+ point", "add:knots", places_)) add_row(s, n.id, "knots");
  knots_plot(s, n);
}

// 128 samples from the first knot's x to the last's along the curve's own
// axis, drawn whatever the first x.
void PropertiesPanel::knots_plot(Session& s, const Node& n) {
  const std::vector<Point> points = points_of(s.open.patch, n.id, "knots");
  if (points.size() < 2) return;
  const float lo = points.front().x, hi = points.back().x;
  if (!(hi > lo)) return;
  const bool log = int(setting(n, "interp")) != 0 && lo > 0.0f;
  const std::vector<float> ys = curve_values(s.open.patch, n.id, spaced(lo, hi, kPlotPoints, log));
  if (panel_parts::plot("plot:curve", ys, FLT_MAX, FLT_MAX, kPlotHeight, range_words(lo, hi, log ? " (log x)" : ""),
                        true, places_))
    open_shape(s, n.id);
}

// The expression rows: x typed (put in order when committed), the form, a
// and b; "x" while there is more than one; "+ point"; then the plot.
void PropertiesPanel::expressions(Session& s, const Node& n) {
  const std::vector<float> xs = column_of(n, "exprX"), forms = column_of(n, "exprForm"), as = column_of(n, "exprA"),
                           bs = column_of(n, "exprB");
  const std::size_t rows = std::min({xs.size(), forms.size(), as.size(), bs.size()});
  // Its columns keep their widths: a panel narrower than the table scrolls it sideways.
  if (ImGui::BeginTable("exprknots", 5, ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_ScrollX,
                        ImVec2(0.0f, panel_parts::scrolled_table_height(rows, false)))) {
    for (std::size_t r = 0; r < rows; ++r) {
      const std::string at = "." + std::to_string(r);
      auto cell = [&](const char* column, float now, const char* format, float width) {
        ImGui::TableNextColumn();
        float typed = 0.0f;
        if (!typed_cell(std::string("cell:") + column + at, now, format, width, typed)) return;
        edit_cell(s, n.id, column, r, typed);
        end_gesture(s);
      };
      ImGui::TableNextRow();
      cell("exprX", xs[r], "%.6g", kExprXWidth);
      ImGui::TableNextColumn();
      const int form = combo(("##combo:exprForm" + at).c_str(), "exprForm" + at, kForms, 2, int(forms[r]), kFormWidth,
                             places_);
      if (form >= 0) {
        edit_cell(s, n.id, "exprForm", r, float(form));
        end_gesture(s);
      }
      cell("exprA", as[r], "%.8g", kCoefWidth);
      cell("exprB", bs[r], "%.8g", kCoefWidth);
      if (ImGui::IsItemHovered())
        ImGui::SetTooltip(int(forms[r]) == 1 ? "p \xE2\x80\x94 the exponent in a*x^p" : "b \xE2\x80\x94 the offset in a*x+b");
      ImGui::TableNextColumn();
      if (rows > 1 && panel_parts::small_button("x", "delete:exprKnots" + at, places_)) remove_row(s, n.id, "exprKnots", r);
    }
    ImGui::EndTable();
  }
  if (panel_parts::small_button("+ point", "add:exprKnots", places_)) add_row(s, n.id, "exprKnots");
  expressions_plot(s, n);
}

// An octave past the end rows, so the formulas carried past them show.
void PropertiesPanel::expressions_plot(const Session& s, const Node& n) {
  std::vector<float> xs = column_of(n, "exprX");
  if (xs.empty()) return;
  std::sort(xs.begin(), xs.end());
  const float lo = std::max(0.0001f, xs.front() * 0.5f);
  const float hi = std::max(lo * 4.0f, xs.back() * 2.0f);
  const std::vector<float> ys = curve_values(s.open.patch, n.id, spaced(lo, hi, kPlotPoints, true));
  (void)panel_parts::plot("plot:curve", ys, FLT_MAX, FLT_MAX, kPlotHeight, range_words(lo, hi, " (log x, extrapolated)"),
                          false, places_);
}

}  // namespace mforce::ui
