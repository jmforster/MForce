#pragma once
// The panel's gestures under the headless editor: a patch with a node of
// each table and shape type, the session drawn with one of them chosen, a
// cell brought into the panel's view by the wheel and typed into, and what
// must still hold after every gesture.
#include "mforce/testing/check.h"
#include "mforce/core/dsp_value_source.h"
#include "mforce/patch/build_graph.h"
#include "mforce/patch/edit.h"
#include "mforce/patch/shape_edit.h"
#include "mforce/patch/type_declarations.h"
#include "mforce/ui_control/building.h"
#include "mforce/ui_control/pane.h"
#include "mforce/ui_control/playing.h"
#include "mforce/ui_control/selecting.h"
#include "mforce/ui_control/session.h"
#include "mforce/ui_views/headless.h"
#include <cstdio>
#include <exception>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace panel_bench {

using namespace mforce;
using namespace mforce::ui;

// A note's frequency into osc (the output) and into the Curve c, env osc's
// amplitude; lfo standing by and feeding the Shaper sh; a SegmentSource seg
// with rows (0.5, 1), (0.25, 0) in auto mode (read as seconds); sh morphing,
// three points on each curve; an ExplicitPartials ep (sixteen partials); a
// FormantBands fb with two gains; a LayeredRedNoiseSource ln (three layers).
inline Patch panel_patch() {
  Patch p;
  (void)set_instrument(p, InstrumentBlock{});
  (void)add_face(p, "Note1", Vec2{-300, 0});
  const std::string pitch = face_field(p, "Note1", "frequency");
  (void)add_node(p, "Envelope", "env", 1, Vec2{-300, 200});
  (void)add_node(p, "SineSource", "osc", 2, Vec2{0, 0});
  (void)add_node(p, "SineSource", "lfo", 3, Vec2{-600, 0});
  (void)connect(p, "osc", "frequency", pitch, false);
  (void)connect(p, "osc", "amplitude", "env", false);
  (void)set_output(p, "osc");
  (void)add_node(p, "CurveNode", "c", 4, Vec2{200, 200});
  (void)connect(p, "c", "source", pitch, false);
  (void)add_node(p, "SegmentSource", "seg", 5, Vec2{});
  (void)set_points(p, "seg", "values", {{0.5f, 1.0f}, {0.25f, 0.0f}});
  p.graph.nodes.back().settings["timeMode"] = 0.0f;
  (void)add_node(p, "Shaper", "sh", 6, Vec2{});
  (void)connect(p, "sh", "source", "lfo", false);
  (void)set_shaper_shape(p, "sh", ShaperShape{{{-1, -1}, {0, 0}, {1, 1}}, {{-1, -0.5f}, {0, 0}, {1, 0.5f}}, {}, {}});
  (void)add_node(p, "ExplicitPartials", "ep", 7, Vec2{});
  (void)add_node(p, "FormantBands", "fb", 8, Vec2{});
  (void)set_arrays(p, "fb", {{"gains", {0.5f, 0.25f}}});
  (void)add_node(p, "LayeredRedNoiseSource", "ln", 9, Vec2{});
  return p;
}

// Empty when the engine builds the patch as an instrument of a constant note.
inline std::string build_refusal(const Patch& p) {
  NoteSignals note;
  for (auto* f : {&note.frequency, &note.velocity, &note.wheel, &note.pressure, &note.duration, &note.onset})
    *f = std::make_shared<ConstantSource>(1.0f);
  try {
    (void)build_graph(p.graph, &note, p.instrument ? &*p.instrument : nullptr);
  } catch (const std::exception& e) {
    return e.what();
  }
  return {};
}

inline const Node* node_of(const Session& s, const std::string& id) {
  for (const auto& n : s.open.patch.graph.nodes)
    if (n.id == id) return &n;
  return nullptr;
}

inline std::vector<float> column(const Session& s, const std::string& node, const std::string& name) {
  const Node* n = node_of(s, node);
  if (!n) return {};
  const auto at = n->arrays.find(name);
  return at != n->arrays.end() ? at->second : std::vector<float>();
}

inline std::size_t steps(const Session& s) { return s.open.history.past.size(); }

// What every gesture leaves: check() and the build quiet; each table's
// columns at one count; every Curve's knots in order of x; a Shaper of two
// points or more with B none or as long as A; no drag left open.
inline bool holds(const Session& s) {
  bool ok = s.open.patch.check().empty() && build_refusal(s.open.patch).empty() && s.gesture.empty() && !s.soundBehind;
  for (const auto& n : s.open.patch.graph.nodes) {
    const TypeDeclarations* d = type_declarations(n.type);
    std::map<std::string, std::size_t> counts;
    for (const auto& a : d ? d->arrays : std::vector<TypeDeclarations::Array>{}) {
      const auto at = n.arrays.find(a.name);
      if (a.group.empty() || at == n.arrays.end()) continue;
      if (const auto c = counts.find(a.group); c != counts.end()) ok = ok && c->second == at->second.size();
      else counts[a.group] = at->second.size();
    }
    if (n.type == "CurveNode") {
      const auto k = points_of(s.open.patch, n.id, "knots");
      for (std::size_t i = 1; i < k.size(); ++i) ok = ok && k[i - 1].x <= k[i].x;
    }
    if (n.type == "Shaper") {
      const ShaperShape sh = shaper_shape(s.open.patch, n.id);
      ok = ok && sh.a.size() >= 2 && (sh.b.empty() || sh.b.size() == sh.a.size());
    }
  }
  if (!ok) std::printf("  holds: no (%s)\n", build_refusal(s.open.patch).c_str());
  return ok;
}

// The session on the patch, its pane collapsed so the panel is tall, `node`
// chosen, drawn until it is settled.
struct Bench {
  Session s;
  HeadlessEditor e;
  explicit Bench(const std::string& node, Patch p = panel_patch()) : e(start(s, std::move(p))) {
    collapse_pane(s, true);
    s.edges.panel = 640.0f;                                  // a panel widened by the hand: the widest tables fit
    select_node(s, node);
    e.frames(3);
  }
  static Session& start(Session& s, Patch p) {
    s.open = OpenPatch{std::move(p), {}, History{}};
    sound_follows(s);
    return s;
  }
  // The thing of this name brought inside the panel by the wheel over it;
  // false when it never comes into view.
  bool shown(const std::string& place) {
    for (int k = 0; k < 60; ++k) {
      const auto panel = e.area("part:panel");
      if (!panel) return false;
      const auto a = e.area(place);
      if (a && a->lo.y >= panel->lo.y + 4.0f && a->hi.y <= panel->hi.y - 4.0f) return true;
      const bool above = a && a->lo.y < panel->lo.y + 4.0f;
      e.wheel_at(panel->centre(), above ? 1.0f : -1.0f);
    }
    return false;
  }
  bool click(const std::string& place) { return shown(place) && e.click_on(place); }
  // A number typed into a cell, all its text replaced, then `commit` pressed.
  bool type(const std::string& place, const std::string& text, const std::string& commit = "Enter") {
    if (!click(place)) return false;
    e.press_key("A", false, true);
    e.type_text(text);
    if (!commit.empty()) e.press_key(commit);
    return true;
  }
  // A combo opened and one of its items chosen.
  bool choose(const std::string& combo, const std::string& item) {
    if (!click(combo)) return false;
    e.frames(2);
    return e.click_on("item:" + item);
  }
};

}  // namespace panel_bench
