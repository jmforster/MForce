// The panel's shared pieces: a grey heading, a named small button, a plot.
#include "panel_parts.h"
#include <algorithm>
#include <string>
#include <vector>
#include <imgui.h>

namespace mforce::ui::panel_parts {

namespace {

constexpr ImVec4 kGrey(0.7f, 0.7f, 0.7f, 1.0f);
constexpr float kNarrowPanel = 80.0f, kNarrowPlot = 200.0f;

}  // namespace

void grey(const std::string& text) { ImGui::TextColored(kGrey, "%s", text.c_str()); }

void heading_rule() {
  ImGui::Spacing();
  ImGui::Separator();
  ImGui::Spacing();
}

float scrolled_table_height(std::size_t rows, bool header) {
  const ImGuiStyle& style = ImGui::GetStyle();
  const float lines = float(rows) + (header ? 1.0f : 0.0f);
  return (header ? ImGui::GetTextLineHeight() : 0.0f) + float(rows) * ImGui::GetFrameHeight() +
         lines * 2.0f * style.CellPadding.y + style.ScrollbarSize + 2.0f;
}

bool small_button(const std::string& words, const std::string& place, Places& places) {
  const bool clicked = ImGui::SmallButton((words + "##" + place).c_str());
  places.note_item(place);
  return clicked;
}

void padded_range(const std::vector<float>& ys, float& lo, float& hi) {
  lo = 0.0f;
  hi = 1.0f;
  if (ys.empty()) return;
  const auto [least, most] = std::minmax_element(ys.begin(), ys.end());
  lo = *least;
  hi = *most;
  if (hi - lo < 0.001f) hi += 1.0f;
  const float pad = (hi - lo) * 0.05f;
  lo -= pad;
  hi += pad;
}

bool plot(const std::string& place, const std::vector<float>& ys, float lo, float hi, float height,
          const std::string& overlay, bool opens, Places& places) {
  const float avail = ImGui::GetContentRegionAvail().x;
  const float width = avail < kNarrowPanel ? kNarrowPlot : avail;
  ImGui::PlotLines(("##" + place).c_str(), ys.data(), int(ys.size()), 0, overlay.empty() ? nullptr : overlay.c_str(),
                   lo, hi, ImVec2(width, height));
  places.note_item(place);
  if (!opens || !ImGui::IsItemHovered()) return false;
  ImGui::SetTooltip("Double-click to open the shape editor");
  return ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left);
}

Area close_button() {
  const ImVec2 pos = ImGui::GetWindowPos(), size = ImGui::GetWindowSize();
  const ImGuiStyle& style = ImGui::GetStyle();
  const float side = ImGui::GetFontSize();
  const Vec2 lo{pos.x + size.x - style.FramePadding.x - side, pos.y + style.FramePadding.y};
  return Area{lo, Vec2{lo.x + side, lo.y + side}};
}

}  // namespace mforce::ui::panel_parts
