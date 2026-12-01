#include "wave_strip.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace mforce::ui::wave_strip {

namespace {

constexpr ImU32 kBackground = IM_COL32(20, 20, 25, 255);
constexpr ImU32 kCentreLine = IM_COL32(60, 60, 60, 255);
constexpr ImU32 kLabel = IM_COL32(150, 150, 150, 255);
constexpr ImU32 kRange = IM_COL32(100, 100, 100, 255);
constexpr ImU32 kBorder = IM_COL32(80, 80, 80, 255);
constexpr float kReach = 0.45f;          // the plot's top and bottom values are drawn this share of the height from the middle

// `value` as the margin has room for it: three decimals under ten, one fewer
// for each digit more.
void value_text(ImDrawList* dl, ImVec2 at, float value) {
  const float size = std::fabs(value);
  const int decimals = size < 10.0f ? 3 : size < 100.0f ? 2 : size < 1000.0f ? 1 : 0;
  char text[24];
  std::snprintf(text, sizeof text, "%.*f", decimals, double(value));
  dl->AddText(at, kRange, text);
}

// The label at the top; under it the value at the plot's top, and on the
// last line the value at its bottom, moved down to clear the one above.
void margin(ImDrawList* dl, const Strip& strip, Area a, Extent range, bool samples) {
  const float h = a.hi.y - a.lo.y, line = ImGui::GetTextLineHeight();
  dl->AddText(ImVec2(a.lo.x + 2, a.lo.y + 2), kLabel, strip.label.c_str());
  if (!samples) return;
  const float upper = 2.0f + line, lower = std::max(h - line - 2.0f, upper + line);
  value_text(dl, ImVec2(a.lo.x + 2, a.lo.y + upper), range.hi);
  value_text(dl, ImVec2(a.lo.x + 2, a.lo.y + lower), range.lo);
}

}  // namespace

void draw(ImDrawList* dl, const Strip& strip, Area a, int take, const WaveView& v, ExtentCache& cache,
          std::vector<Extent>& columns) {
  const float x0 = a.lo.x + float(kStripMargin), h = a.hi.y - a.lo.y, mid = a.lo.y + h * 0.5f;
  const int plot = plot_width(a.hi.x - a.lo.x);
  dl->AddRectFilled(ImVec2(a.lo.x, a.lo.y), ImVec2(a.hi.x, a.hi.y), kBackground);
  const bool samples = !strip.samples.empty();
  const Extent range = plot_range(strip, take, cache);
  if (range.lo == -range.hi) dl->AddLine(ImVec2(x0, mid), ImVec2(x0 + float(plot), mid), kCentreLine);   // zero, where it is the middle
  margin(dl, strip, a, range, samples);
  if (samples && plot > 0) {
    const float bottom = mid + h * kReach, scale = 2.0f * h * kReach / (range.hi - range.lo);
    columns.resize(size_t(plot));
    const int n = extents(strip, take, v.zoom, v.scroll, columns, cache);
    const ImU32 colour = strip.envelope ? kEnvelope : kSignal;
    for (int px = 0; px < n; ++px) {
      float y0 = bottom - (columns[size_t(px)].hi - range.lo) * scale, y1 = bottom - (columns[size_t(px)].lo - range.lo) * scale;
      if (y1 - y0 < 1.0f) {
        y0 -= 0.5f;
        y1 += 0.5f;
      }
      dl->AddLine(ImVec2(x0 + float(px), y0), ImVec2(x0 + float(px), y1), colour);
    }
  }
  dl->AddRect(ImVec2(a.lo.x, a.lo.y), ImVec2(a.hi.x, a.hi.y), kBorder);
  dl->AddLine(ImVec2(x0, a.lo.y), ImVec2(x0, a.hi.y), kCentreLine);
}

void carry(WaveView& v, bool hovered, bool dragging, bool hasKeys, int total, int plotWidth) {
  const ImGuiIO& io = ImGui::GetIO();
  if (hovered && io.MouseWheel != 0.0f) wheel(v, io.MouseWheel, io.KeyCtrl, total, plotWidth);
  if (dragging && io.MouseDelta.x != 0.0f) drag(v, io.MouseDelta.x, total, plotWidth);
  if (!hasKeys || io.WantTextInput) return;
  const auto key = [&](ImGuiKey k, bool repeat, WaveKey what) {
    if (ImGui::IsKeyPressed(k, repeat)) wave_key(v, what, io.KeyShift, total, plotWidth);
  };
  key(ImGuiKey_LeftArrow, true, WaveKey::Left);
  key(ImGuiKey_RightArrow, true, WaveKey::Right);
  key(ImGuiKey_Home, false, WaveKey::Home);
  key(ImGuiKey_End, false, WaveKey::End);
  key(ImGuiKey_Equal, true, WaveKey::ZoomIn);
  key(ImGuiKey_KeypadAdd, true, WaveKey::ZoomIn);
  key(ImGuiKey_Minus, true, WaveKey::ZoomOut);
  key(ImGuiKey_KeypadSubtract, true, WaveKey::ZoomOut);
  key(ImGuiKey_0, false, WaveKey::Fit);
}

}  // namespace mforce::ui::wave_strip
