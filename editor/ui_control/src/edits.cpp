#include "mforce/ui_control/edits.h"
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include "mforce/patch/edit.h"
#include "mforce/ui_control/playing.h"
#include "mforce/ui_control/session.h"
#include "mforce/ui_model/placement.h"
#include "stepping.h"

namespace mforce::ui {

using namespace stepping;   // the shared helpers by their short names (C#: a `using` directive)

namespace {

// Every position edit is one gesture, so one drag of several things is one step.
const std::string kMove = "move";

// An ExplicitPartials' mult2 and ampl2 made its mult1 and ampl1, when it holds them.
void mirror_partials(Patch& p, std::string_view node) {
  for (const auto& n : p.graph.nodes) {
    if (n.id != node || n.type != "ExplicitPartials") continue;
    const auto m = n.arrays.find("mult1"), a = n.arrays.find("ampl1");
    if (m == n.arrays.end() || a == n.arrays.end()) return;
    const std::map<std::string, std::vector<float>> mirror{{"mult2", m->second}, {"ampl2", a->second}};
    (void)set_arrays(p, node, mirror);
    return;
  }
}

}  // namespace

void edit_value(Session& s, std::string_view node, std::string_view pin, float v) {
  const std::string gesture = "value:" + std::string(node) + "." + std::string(pin);
  if (!step(s, gesture, [&](Patch& p) { return set_value(p, node, pin, v); })) return;
  if (!s.open.patch.instrument) return;          // a plain sound running hears it at end_gesture
  LivePlayer* player = s.live.player();
  if (!player || !player->set_value(node, pin, v)) sound_follows(s);
}

// An ExplicitPartials' evolve turned off makes its _2 columns its _1 columns
// in the same step: the build does not mirror them, so the record does.
void edit_setting(Session& s, std::string_view node, std::string_view name, float v) {
  if (step(s, "", [&](Patch& p) {
        const Change kind = set_setting(p, node, name, v);
        if (name == "evolve" && v == 0.0f) mirror_partials(p, node);
        return kind;
      }))
    sound_follows(s);
}

void edit_string(Session& s, std::string_view node, std::string_view name, std::string v) {
  if (step(s, "", [&](Patch& p) { return set_string(p, node, name, v); })) sound_follows(s);
}

void edit_position(Session& s, std::string_view nodeOrFace, Vec2 pos) {
  (void)step(s, kMove, [&](Patch& p) {
    if (has_group(p, nodeOrFace)) return move_group(p, nodeOrFace, pos);
    return has_face(p, nodeOrFace) ? move_face(p, nodeOrFace, pos) : move_node(p, nodeOrFace, pos);
  });
}

void edit_output_position(Session& s, Vec2 pos) {
  (void)step(s, kMove, [&](Patch& p) { return move_output(p, pos); });
}

void pan_canvas(Session& s, Vec2 pos) {
  if (!s.groupPath.empty()) {
    s.levelPanning = pos;
    return;
  }
  try {
    (void)set_panning(s.open.patch, pos);
  } catch (const std::exception& e) {
    s.status = e.what();
  }
}

void arrange(Session& s) {
  (void)step(s, "", [](Patch& p) {
    (void)arrange_nodes(p);
    return Change::Layout;
  });
}

}  // namespace mforce::ui
