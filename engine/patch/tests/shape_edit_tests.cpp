// The shape edits of patch/shape_edit.h: a CurveNode's knots and a
// SegmentSource's rows as pairs, a Shaper's whole shape, an Envelope's
// preset, and the rows a new node of each type starts with.
#include "patch/tests/edit_fixture.h"
#include "mforce/core/component.h"
#include "mforce/core/source_registry.h"
#include "mforce/patch/build_graph.h"
#include "mforce/patch/envelope_preset.h"
#include "mforce/patch/patch_json.h"
#include "mforce/patch/shape_edit.h"
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <limits>
#include <map>
#include <memory>
#include <string>
#include <vector>

using namespace mforce;
using namespace edit_fixture;

namespace {

// The measured patches, each .json under patches/library and patches/baselines, in order.
std::vector<std::string> measured() {
  std::vector<std::string> paths;
  for (const char* dir : {"patches/library", "patches/baselines"})
    for (const auto& e : std::filesystem::recursive_directory_iterator(dir))
      if (e.is_regular_file() && e.path().extension() == ".json") paths.push_back(e.path().generic_string());
  std::sort(paths.begin(), paths.end());
  return paths;
}

Patch with_node(Node n) {
  Patch p = instrument();
  p.graph.nodes.push_back(std::move(n));
  return p;
}

Node segment(std::vector<float> values, float timeMode) {
  Node n = node("seg", "SegmentSource");
  n.arrays["values"] = std::move(values);
  n.settings["timeMode"] = timeMode;
  return n;
}

// The patch built as an instrument with a note of constants: what the
// engine's own validate() makes of every node. Empty when it builds.
std::string build_refusal(const Patch& p) {
  NoteSignals note;
  for (auto* s : {&note.frequency, &note.velocity, &note.wheel, &note.pressure, &note.duration, &note.onset})
    *s = std::make_shared<ConstantSource>(1.0f);
  try {
    (void)build_graph(p.graph, &note, p.instrument ? &*p.instrument : nullptr);
  } catch (const std::exception& e) {
    return e.what();
  }
  return {};
}

}  // namespace

void run_points_tests() {
  std::printf("shape edits: knots in order of x, a Segment's time mode pinned, the refusals\n");
  Node curve = node("c", "CurveNode");
  Patch p = with_node(curve);
  CHECK(set_points(p, "c", "knots", {{1, 10}, {0, 20}, {1, 30}}) == Change::Structure);
  CHECK(at(p, "c").arrays["x"] == (std::vector<float>{0, 1, 1}));
  CHECK(at(p, "c").arrays["y"] == (std::vector<float>{20, 10, 30}));
  CHECK(points_of(p, "c", "knots").size() == 3);

  Patch secs = with_node(segment({0.5f, 1.0f}, 0.0f));
  (void)set_points(secs, "seg", "values", {{40, 1}});
  CHECK(at(secs, "seg").settings["timeMode"] == 2.0f);
  CHECK(at(secs, "seg").arrays["values"] == (std::vector<float>{40, 1}));
  Patch samples = with_node(segment({40.0f, 1.0f}, 0.0f));
  (void)set_points(samples, "seg", "values", {{0.5f, 1}});
  CHECK(at(samples, "seg").settings["timeMode"] == 1.0f);
  Patch kept = with_node(segment({40.0f, 1.0f}, 2.0f));
  (void)set_points(kept, "seg", "values", {{0.5f, 1}});
  CHECK(at(kept, "seg").settings["timeMode"] == 2.0f);

  const float nan = std::numeric_limits<float>::quiet_NaN();
  expect_refused("no node", p, [](Patch& q) { (void)set_points(q, "nope", "knots", {}); },
                 "'nope' names no node: it has no 'knots'");
  expect_refused("a Shaper", with_node(node("sh", "Shaper")), [](Patch& q) { (void)set_points(q, "sh", "values", {}); },
                 "node 'sh' (Shaper): 'values' is not set by set_points: a Shaper's curves and bends are set whole, "
                 "by set_shaper_shape");
  expect_refused("no such shape", p, [](Patch& q) { (void)set_points(q, "c", "values", {}); },
                 "node 'c' (CurveNode): 'values' is not a shape of CurveNode (a CurveNode's is 'knots', a "
                 "SegmentSource's 'values')");
  expect_refused("not finite", p, [&](Patch& q) { (void)set_points(q, "c", "knots", {{0, 0}, {nan, 1}}); },
                 "node 'c' (CurveNode): 'knots' point 1 is (nan, 1): a point is two finite numbers");
  expect_refused("a negative width", secs, [](Patch& q) { (void)set_points(q, "seg", "values", {{1, 0}, {-2, 1}}); },
                 "node 'seg' (SegmentSource): 'values' row 1 has width -2: a width is 0 or more");
  CHECK(points_of(p, "nope", "knots").empty());
  CHECK(points_of(p, "c", "values").empty());
}

// Every measured Curve's knots and Segment's rows written back as they are
// read: nothing changes but an auto time mode, which is pinned as it read.
void run_points_measured_tests() {
  std::printf("shape edits: every measured Curve and Segment round-trips\n");
  int curves = 0, segments = 0;
  for (const auto& path : measured()) {
    const Patch file = load_patch(path);
    for (const auto& n : file.graph.nodes) {
      const bool isCurve = n.type == "CurveNode" && n.arrays.count("x");
      if (!isCurve && n.type != "SegmentSource") continue;
      const char* which = isCurve ? "knots" : "values";
      Patch p = file, want = file;
      (void)set_points(p, n.id, which, points_of(file, n.id, which));
      if (!isCurve && n.settings.at("timeMode") == 0.0f) {
        const auto& v = n.arrays.at("values");
        at(want, n.id.c_str()).settings["timeMode"] = !v.empty() && v[0] < 1.0f ? 2.0f : 1.0f;
      }
      if (!(p == want)) std::printf("  %s %s changed\n", path.c_str(), n.id.c_str());
      CHECK(p == want);
      ++(isCurve ? curves : segments);
    }
  }
  std::printf("  %d curves, %d segments\n", curves, segments);
  CHECK(curves > 0 && segments > 0);
}

// Every measured Shaper's shape written back as it is read changes nothing;
// a point inserted on both curves, with its segment's bend on both halves,
// and a point deleted, leave the engine's validate() quiet.
void run_shaper_shape_tests() {
  std::printf("shape edits: a Shaper's shape round-trips, and an insert and a delete build\n");
  int shapers = 0, morphing = 0;
  for (const auto& path : measured()) {
    const Patch file = load_patch(path);
    for (const auto& n : file.graph.nodes) {
      if (n.type != "Shaper") continue;
      ++shapers;
      Patch p = file;
      ShaperShape s = shaper_shape(file, n.id);
      (void)set_shaper_shape(p, n.id, s);
      if (!(p == file)) std::printf("  %s %s changed\n", path.c_str(), n.id.c_str());
      CHECK(p == file);
      if (s.b.empty() || s.bendsA.empty()) continue;
      ++morphing;
      const auto mid = [](const Point& a, const Point& b) { return Point{(a.x + b.x) / 2, (a.y + b.y) / 2}; };
      s.a.insert(s.a.begin() + 1, mid(s.a[0], s.a[1]));
      s.b.insert(s.b.begin() + 1, mid(s.b[0], s.b[1]));
      s.bendsA.insert(s.bendsA.begin(), s.bendsA[0]);
      s.bendsB.insert(s.bendsB.begin(), s.bendsB[0]);
      (void)set_shaper_shape(p, n.id, s);
      CHECK(build_refusal(p).empty());
      s.a.erase(s.a.end() - 2);
      s.b.erase(s.b.end() - 2);
      s.bendsA.erase(s.bendsA.end() - 1);
      s.bendsB.erase(s.bendsB.end() - 1);
      (void)set_shaper_shape(p, n.id, s);
      CHECK(build_refusal(p).empty());
      CHECK(shaper_shape(p, n.id).a.size() == s.a.size());
    }
  }
  std::printf("  %d shapers, %d morphing with bends\n", shapers, morphing);
  CHECK(shapers > 0 && morphing > 0);
}

void run_shaper_refusal_tests() {
  std::printf("shape edits: a Shaper's refusals; bends written as the engine keeps them\n");
  Patch p = with_node(node("sh", "Shaper"));
  ShaperShape s;
  s.a = {{-1, -1}, {1, 1}};
  s.bendsA = {Bend{}};
  CHECK(set_shaper_shape(p, "sh", s) == Change::Structure);
  CHECK(at(p, "sh").arrays["values"] == (std::vector<float>{-1, -1, 1, 1}));
  CHECK(at(p, "sh").arrays.count("segs") == 0);   // none bent: none kept
  s.bendsA = {Bend{true, BendRamp::Expo, 3.0f}};
  (void)set_shaper_shape(p, "sh", s);
  CHECK(at(p, "sh").arrays["segs"] == (std::vector<float>{2, 3}));
  CHECK(shaper_shape(p, "sh").bendsA[0].ramp == BendRamp::Expo);
  CHECK(shaper_shape(with_node(node("c", "CurveNode")), "c").a.empty());

  const auto refused = [&](const char* name, ShaperShape bad, const std::string& part) {
    expect_refused(name, p, [=](Patch& q) { (void)set_shaper_shape(q, "sh", bad); }, part);
  };
  refused("A out of order", ShaperShape{{{1, 1}, {-1, -1}}, {}, {Bend{true, BendRamp::Expo, 3.0f}}, {}},
          "node 'sh' (Shaper): curve A point 1 is (-1, -1), left of point 0 (1, 1): a Shaper's curve is in order of x");
  refused("B out of order", ShaperShape{{{0, 0}, {0.5f, 0}, {1, 1}}, {{0, 0}, {1, 0}, {0.5f, 1}}, {}, {}},
          "node 'sh' (Shaper): curve B point 2 is (0.5, 1), left of point 1 (1, 0): a Shaper's curve is in order of x");
  refused("one point", ShaperShape{{{0, 0}}, {}, {}, {}},
          "node 'sh' (Shaper): curve A has 1 points: a Shaper's curve has at least two");
  refused("B short", ShaperShape{{{0, 0}, {1, 1}}, {{0, 0}}, {}, {}},
          "curve B has 1 points and curve A 2: a morph's two curves have as many points");
  refused("bends count", ShaperShape{{{0, 0}, {1, 1}, {2, 2}}, {}, {Bend{}}, {}},
          "curve A has 1 bends for 2 segments: a curve has one bend for each segment, or none");
  refused("bends of no B", ShaperShape{{{0, 0}, {1, 1}}, {}, {}, {Bend{}}},
          "curve B has no points and 1 bends: a curve B with no points has no bends");
  refused("bent unlike", ShaperShape{{{0, 0}, {1, 1}}, {{0, 0}, {1, 1}}, {Bend{true, BendRamp::Sine, 2}},
                                     {Bend{true, BendRamp::Hold, 2}}},
          "bend 0 is Sine on curve A and Hold on curve B: a morph's two curves bend alike, but for Expo against "
          "InverseExpo");
  ShaperShape crossing{{{0, 0}, {1, 1}}, {{0, 0}, {1, 1}}, {Bend{true, BendRamp::Expo, 2}},
                       {Bend{true, BendRamp::InverseExpo, 4}}};
  Patch q = p;
  CHECK(set_shaper_shape(q, "sh", crossing) == Change::Structure);
  expect_refused("not a Shaper", p, [](Patch& r) { (void)set_shaper_shape(r, "env", ShaperShape{}); },
                 "node 'env' (Envelope): set_shaper_shape sets the shape of a Shaper only");
}

void run_envelope_preset_tests() {
  std::printf("shape edits: an Envelope's preset lays out its stages and timeMode, nothing else\n");
  CHECK(envelope_presets() == (std::vector<std::string>{"ar", "as", "asr", "ads", "adr", "adsr"}));
  for (const auto& name : envelope_presets()) {
    Patch p = instrument();
    at(p, "env").settings["timeMode"] = 1.0f;
    at(p, "env").settings["timeScale"] = 2.0f;
    Node before = at(p, "env");
    CHECK(set_envelope_preset(p, "env", name) == Change::Structure);
    const auto laid = envelope_from_preset_json(envelope_form::json{{"preset", name}});
    Node& after = at(p, "env");
    for (const auto& a : type_declarations("Envelope")->arrays) {
      CHECK(after.arrays[a.name] == laid->get_array(a.name));
      before.arrays[a.name] = after.arrays[a.name];
    }
    CHECK(after.settings["timeMode"] == laid->get_setting("timeMode"));
    before.settings["timeMode"] = after.settings["timeMode"];
    CHECK(after == before);
  }
  expect_refused("not an Envelope", instrument(), [](Patch& q) { (void)set_envelope_preset(q, "osc", "ar"); },
                 "node 'osc' (SineSource): a preset lays out the stages of an Envelope only");
  expect_refused("no preset", instrument(), [](Patch& q) { (void)set_envelope_preset(q, "env", "adsrx"); },
                 "node 'env' (Envelope): 'adsrx' is no Envelope preset (ar, as, asr, ads, adr, adsr)");
  expect_refused("no node", instrument(), [](Patch& q) { (void)set_envelope_preset(q, "nope", "ar"); },
                 "'nope' names no node: it has no stages to lay out");
}

// Every registered type: a new node holds its starting shape (Envelope,
// CurveNode) or each array its engine object starts with rows in; it passes
// check(); and the object built from those rows reports them back.
void run_starting_rows_tests() {
  std::printf("shape edits: a new node of each type starts with its type's rows\n");
  int types = 0, withRows = 0;
  for (const auto& type : declared_types()) {
    const TypeDeclarations* d = type_declarations(type);
    Patch p = instrument();
    const std::string id = fresh_id(p, type);
    try {
      (void)add_node(p, type, id, 5u, Vec2{});
    } catch (const std::exception& e) {
      std::printf("  %s: %s\n", type.c_str(), e.what());
      CHECK(false);
      continue;
    }
    ++types;
    const Node& n = at(p, id.c_str());
    CHECK(p.check().empty());
    if (type == "Envelope" || type == "CurveNode") continue;
    std::map<std::string, std::vector<float>> want;
    for (const auto& a : d->arrays)
      if (auto rows = prototype(type)->get_array(a.name); !rows.empty()) want[a.name] = rows;
    CHECK(n.arrays == want);
    if (want.empty()) continue;
    ++withRows;
    auto built = SourceRegistry::instance().create(type, n.seed);
    for (const auto& [name, rows] : n.arrays) built->set_array(name, rows);
    for (const auto& [name, rows] : n.arrays) CHECK(built->get_array(name) == rows);
  }
  std::printf("  %d types, %d of them start with rows of their engine object\n", types, withRows);
  CHECK(withRows >= 4);
}
