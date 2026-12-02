#pragma once
// The control fixture with a node of each shape type added through the
// engine's edits, and the checks every table and shape edit is held to: the
// record passes check(), the engine builds it (validate() among it), and
// one call made at most one step.
#include "mforce/core/dsp_value_source.h"
#include "mforce/patch/build_graph.h"
#include "mforce/patch/edit.h"
#include "mforce/patch/shape_edit.h"
#include "control_fixture.h"
#include <cstdio>
#include <exception>
#include <memory>
#include <string>

namespace shape_fixture {

using namespace mforce;
using namespace mforce::ui;
using namespace control_fixture;

// control_patch() and: a CurveNode c (two knots), a SegmentSource seg (rows
// (0.5, 1), (0.25, 0) in auto mode: read as seconds), a Shaper sh (the
// identity), an ExplicitPartials ep (sixteen partials), a FormantPeaks fp
// with two peaks.
inline Patch shapes_patch() {
  Patch p = control_patch();
  (void)add_node(p, "CurveNode", "c", 5, Vec2{});
  (void)add_node(p, "SegmentSource", "seg", 6, Vec2{});
  (void)set_points(p, "seg", "values", {{0.5f, 1.0f}, {0.25f, 0.0f}});
  p.graph.nodes.back().settings["timeMode"] = 0.0f;
  (void)add_node(p, "Shaper", "sh", 7, Vec2{});
  (void)connect(p, "sh", "source", "lfo", false);
  (void)add_node(p, "ExplicitPartials", "ep", 8, Vec2{});
  (void)add_node(p, "FormantPeaks", "fp", 9, Vec2{});
  (void)set_arrays(p, "fp", {{"frequency", {500, 1500}}, {"gain", {1, 0.5f}}, {"width", {400, 600}}, {"power", {2, 1}}});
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

// The record whole: check() quiet and the build quiet.
inline bool whole(const Session& s) {
  const auto lines = s.open.patch.check();
  const std::string built = build_refusal(s.open.patch);
  if (!lines.empty()) std::printf("  check(): %s\n", lines.front().c_str());
  if (!built.empty()) std::printf("  build: %s\n", built.c_str());
  return lines.empty() && built.empty();
}

}  // namespace shape_fixture
