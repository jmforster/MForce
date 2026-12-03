#include "part_strip.h"
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <vector>

namespace mforce::ui::part_strip {

namespace {

constexpr ImU32 kBackground = IM_COL32(20, 20, 25, 255);
constexpr ImU32 kLabel = IM_COL32(150, 150, 150, 255);
constexpr ImU32 kQuiet = IM_COL32(140, 140, 140, 255);    // "(empty)"
constexpr ImU32 kBorder = IM_COL32(80, 80, 80, 255);       // the border and the baseline
constexpr ImU32 kTick = IM_COL32(100, 100, 100, 255);      // the partials' ticks and the scale's figure
constexpr ImU32 kTickText = IM_COL32(120, 120, 120, 255);
constexpr ImU32 kScrub = IM_COL32(255, 180, 60, 230);      // the bars at the scrub, and its words
constexpr ImU32 kDecade = IM_COL32(70, 70, 80, 255);
constexpr ImU32 kGrid = IM_COL32(50, 50, 55, 255);
constexpr ImU32 kHoverLine = IM_COL32(180, 180, 180, 140);
constexpr ImU32 kReadoutBox = IM_COL32(0, 0, 0, 200);
constexpr ImU32 kReadout = IM_COL32(255, 255, 200, 255);
constexpr float kLowHz = 20.0f, kHighHz = 20000.0f;

// The plot inside a strip: right of the margin, in from the right edge, clear
// of the label above and the axis's figures below.
struct Plot {
  float x0, x1, y0, y1;
  bool holds(ImVec2 m) const { return m.x >= x0 && m.x <= x1 && m.y >= y0 && m.y <= y1; }
};

Plot plot_of(Area a) { return Plot{a.lo.x + float(kStripMargin), a.hi.x - 4.0f, a.lo.y + 14.0f, a.hi.y - 14.0f}; }

ImU32 faded(ImU32 c) {
  const unsigned r = (c >> IM_COL32_R_SHIFT) & 0xFF, g = (c >> IM_COL32_G_SHIFT) & 0xFF, b = (c >> IM_COL32_B_SHIFT) & 0xFF;
  return IM_COL32(r * 6 / 10, g * 6 / 10, b * 6 / 10, 255);
}

// The scale's top, its figure on the line under the label, as a signal
// strip's top value is: a scale under 0.0001 is 1.
float scale_top(ImDrawList* dl, Area a, float most) {
  if (most < 1e-4f) most = 1.0f;
  char text[16];
  std::snprintf(text, sizeof text, "%.2f", double(most));
  dl->AddText(ImVec2(a.lo.x + 2, a.lo.y + 2 + ImGui::GetTextLineHeight()), kTick, text);
  return most;
}

// The words under the mouse on a black box, kept inside the plot.
void readout(ImDrawList* dl, const Plot& p, ImVec2 m, const std::string& words) {
  const ImVec2 size = ImGui::CalcTextSize(words.c_str());
  const float x = std::min(m.x + 8.0f, p.x1 - size.x - 4.0f), y = std::max(m.y - 16.0f, p.y0 + 2.0f);
  dl->AddRectFilled(ImVec2(x - 3, y - 1), ImVec2(x + size.x + 3, y + size.y + 1), kReadoutBox);
  dl->AddText(ImVec2(x, y), kReadout, words.c_str());
}

// Partial `i` (from 1) across the plot: the first at its left edge, the last at its right.
float index_x(const Plot& p, std::size_t n, float i) {
  const float t = n <= 1 ? 0.5f : (i - 1.0f) / float(n - 1);
  return p.x0 + t * (p.x1 - p.x0);
}

// The amber bar over each partial at the scrub, or the words why there is none.
void scrubbed(ImDrawList* dl, const Plot& p, const PartStrip& strip, const PartStrip& at, float top, float barW,
              Places& places) {
  if (!at.why.empty()) {
    dl->AddText(ImVec2(p.x0 + 4, p.y0 + 4), kScrub, at.why.c_str());
    places.note("scrub why:" + strip.node, Area{Vec2{p.x0, p.y0}, Vec2{p.x1, p.y1}});
    return;
  }
  if (at.levels.size() != strip.levels.size()) return;
  const float w = std::max(1.0f, barW * 0.4f);
  for (std::size_t i = 0; i < at.levels.size(); ++i) {
    const float x = index_x(p, at.levels.size(), float(i + 1));
    const float y = p.y1 - std::clamp(at.levels[i].level / top, 0.0f, 1.0f) * (p.y1 - p.y0);
    dl->AddRectFilled(ImVec2(x - w * 0.5f, y), ImVec2(x + w * 0.5f, p.y1), kScrub);
  }
  places.note("scrub:" + strip.node, Area{Vec2{p.x0, p.y0}, Vec2{p.x1, p.y1}});
}

// The numbers under the bars: every one up to 16 partials, every 4th up to
// 40, every 10th up to 100, else every 20th.
void ticks(ImDrawList* dl, const Plot& p, std::size_t n) {
  const std::size_t step = n <= 16 ? 1 : n <= 40 ? 4 : n <= 100 ? 10 : 20;
  for (std::size_t i = 1; i <= n; i += step) {
    const float x = index_x(p, n, float(i));
    dl->AddLine(ImVec2(x, p.y1), ImVec2(x, p.y1 + 3), kTick);
    char text[12];
    std::snprintf(text, sizeof text, "%zu", i);
    dl->AddText(ImVec2(x - 3, p.y1 + 4), kTickText, text);
  }
}

std::string partials_words(const PartStrip& strip, const Plot& p, ImVec2 m, bool evolves) {
  const std::size_t n = strip.levels.size();
  const float t = (m.x - p.x0) / (p.x1 - p.x0);
  const int i = std::clamp(int(std::round(t * float(n - 1))) + 1, 1, int(n));
  const PartialLevel& a = strip.levels[std::size_t(i - 1)];
  char text[112];
  if (evolves) {
    const PartialLevel& b = strip.evolved[std::size_t(i - 1)];
    std::snprintf(text, sizeof text, "p%d  m1=%.2f level1=%.3f  m2=%.2f level2=%.3f", i, double(a.multiplier),
                  double(a.level), double(b.multiplier), double(b.level));
  } else {
    std::snprintf(text, sizeof text, "p%d  mult=%.2f  level=%.3f", i, double(a.multiplier), double(a.level));
  }
  return text;
}

std::string partials(ImDrawList* dl, const PartStrip& strip, const PartStrip* at, Area a, bool hovered,
                     Places& places) {
  const Plot p = plot_of(a);
  const std::size_t n = strip.levels.size();
  if (n == 0) {
    dl->AddText(ImVec2(p.x0 + 4, p.y0 + 4), kQuiet, "(empty)");
    return {};
  }
  const bool evolves = strip.evolved.size() == n;
  float most = 0.0f;
  for (const auto& l : strip.levels) most = std::max(most, std::fabs(l.level));
  if (evolves)
    for (const auto& l : strip.evolved) most = std::max(most, std::fabs(l.level));
  const float top = scale_top(dl, a, most);
  const auto y_of = [&](float level) { return p.y1 - std::clamp(level / top, 0.0f, 1.0f) * (p.y1 - p.y0); };
  dl->AddLine(ImVec2(p.x0, p.y1), ImVec2(p.x1, p.y1), kBorder);
  const float pitch = n <= 1 ? (p.x1 - p.x0) * 0.5f : (p.x1 - p.x0) / float(n);
  const float full = std::max(2.0f, pitch * 0.7f), barW = evolves ? full * 0.5f : full;
  for (std::size_t i = 0; i < n; ++i) {
    const float x = index_x(p, n, float(i + 1));
    if (!evolves) {
      dl->AddRectFilled(ImVec2(x - barW * 0.5f, y_of(strip.levels[i].level)), ImVec2(x + barW * 0.5f, p.y1), kTeal);
      continue;
    }
    dl->AddRectFilled(ImVec2(x - barW, y_of(strip.levels[i].level)), ImVec2(x, p.y1), kTeal);
    dl->AddRectFilled(ImVec2(x, y_of(strip.evolved[i].level)), ImVec2(x + barW, p.y1), faded(kTeal));
  }
  if (at && evolves) scrubbed(dl, p, strip, *at, top, barW, places);
  ticks(dl, p, n);
  const ImVec2 m = ImGui::GetMousePos();
  if (!hovered || !p.holds(m)) return {};
  std::string words = partials_words(strip, p, m, evolves);
  readout(dl, p, m, words);
  return words;
}

// The frequency grid: a line at 1, 2 and 5 of each decade inside the range,
// the decades brighter and labelled ("100", "1k", "10k").
void formant_grid(ImDrawList* dl, const Plot& p) {
  const float lo = std::log10(kLowHz), hi = std::log10(kHighHz);
  for (int decade = 1; decade <= 5; ++decade) {
    for (const float times : {1.0f, 2.0f, 5.0f}) {
      const float hz = std::pow(10.0f, float(decade)) * times;
      if (hz < kLowHz || hz > kHighHz) continue;
      const float x = p.x0 + (std::log10(hz) - lo) / (hi - lo) * (p.x1 - p.x0);
      dl->AddLine(ImVec2(x, p.y0), ImVec2(x, p.y1), times == 1.0f ? kDecade : kGrid);
      if (times != 1.0f) continue;
      char text[16];
      if (hz >= 1000.0f) std::snprintf(text, sizeof text, "%gk", double(hz / 1000.0f));
      else std::snprintf(text, sizeof text, "%g", double(hz));
      dl->AddText(ImVec2(x + 2, p.y1 + 2), kTickText, text);
    }
  }
  dl->AddLine(ImVec2(p.x0, p.y1), ImVec2(p.x1, p.y1), kBorder);
}

std::string formant(ImDrawList* dl, const PartStrip& strip, Area a, bool hovered) {
  const Plot p = plot_of(a);
  const std::size_t n = strip.gains.size();
  if (n < 2 || strip.hz.size() != n) return {};
  float most = 0.0f;
  for (const float g : strip.gains) most = std::max(most, g);
  formant_grid(dl, p);
  const float top = scale_top(dl, a, most);
  const auto x_of = [&](std::size_t i) { return p.x0 + float(i) / float(n - 1) * (p.x1 - p.x0); };
  const auto y_of = [&](float g) { return p.y1 - std::clamp(g / top, 0.0f, 1.0f) * (p.y1 - p.y0); };
  const ImU32 fill = (kTeal & ~IM_COL32_A_MASK) | (40u << IM_COL32_A_SHIFT);
  for (std::size_t i = 1; i < n; ++i) {
    const ImVec2 a0(x_of(i - 1), y_of(strip.gains[i - 1])), a1(x_of(i), y_of(strip.gains[i]));
    dl->AddQuadFilled(a0, a1, ImVec2(a1.x, p.y1), ImVec2(a0.x, p.y1), fill);
    dl->AddLine(a0, a1, kTeal, 1.5f);
  }
  const ImVec2 m = ImGui::GetMousePos();
  if (!hovered || !p.holds(m)) return {};
  const float t = (m.x - p.x0) / (p.x1 - p.x0);
  const float hz = std::pow(10.0f, std::log10(kLowHz) + t * (std::log10(kHighHz) - std::log10(kLowHz)));
  const float gain = strip.gains[std::size_t(std::clamp(int(t * float(n - 1)), 0, int(n) - 1))];
  char text[64];
  if (hz >= 1000.0f) std::snprintf(text, sizeof text, "%.2f kHz   gain %.3f", double(hz / 1000.0f), double(gain));
  else std::snprintf(text, sizeof text, "%.1f Hz   gain %.3f", double(hz), double(gain));
  dl->AddLine(ImVec2(m.x, p.y0), ImVec2(m.x, p.y1), kHoverLine);
  readout(dl, p, m, text);
  return text;
}

}  // namespace

std::string draw(ImDrawList* dl, const PartStrip& strip, const PartStrip* scrub, Area a, bool hovered,
                 Places& places) {
  dl->AddRectFilled(ImVec2(a.lo.x, a.lo.y), ImVec2(a.hi.x, a.hi.y), kBackground);
  dl->AddText(ImVec2(a.lo.x + 2, a.lo.y + 2), kLabel, strip.label.c_str());
  std::string words = strip.kind == PartStrip::Kind::Partials ? partials(dl, strip, scrub, a, hovered, places)
                                                              : formant(dl, strip, a, hovered);
  dl->AddRect(ImVec2(a.lo.x, a.lo.y), ImVec2(a.hi.x, a.hi.y), kBorder);
  return words;
}

}  // namespace mforce::ui::part_strip
