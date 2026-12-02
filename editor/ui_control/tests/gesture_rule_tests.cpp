// The gesture rule: a cell dragged changes the record every frame, is one
// step of the history and rebuilds the keys' player once, at its end; every
// other road that ends or replaces the gesture makes the sound follow; the
// count of changes moves on every road a patch changes by.
#include "mforce/testing/check.h"
#include "mforce/ui_control/building.h"
#include "mforce/ui_control/edits.h"
#include "mforce/ui_control/files.h"
#include "mforce/ui_control/generating.h"
#include "mforce/ui_control/tables.h"
#include "control_fixture.h"
#include <string>
#include <vector>

using namespace mforce;
using namespace mforce::ui;
using namespace control_fixture;

namespace {

// What a key plays for a while on the player there is: the mixed output.
std::vector<float> played(Session& s) {
  std::vector<float> all, out(512);
  key_down(s, 1, 60);
  for (int k = 0; k < 40; ++k) {
    s.audio.fill(out.data(), 256);
    all.insert(all.end(), out.begin(), out.end());
  }
  key_up(s, 1);
  return all;
}

float cell(const Session& s, const char* node, const char* column, std::size_t row) {
  return node_of(s, node)->arrays.at(column)[row];
}

}  // namespace

void run_cell_gesture_tests() {
  Session s;
  start(s, control_patch());
  const std::vector<float> before = played(s);
  LivePlayer* player = s.live.player();
  const std::size_t steps0 = steps(s);
  const int changes0 = s.changes;
  for (int f = 1; f <= 5; ++f) edit_cell(s, "env", "endVal", 0, 1.0f - 0.16f * float(f));
  CHECK(steps(s) == steps0 + 1);
  CHECK(s.changes == changes0 + 5);
  CHECK(s.live.player() == player);                // the player waits for the release
  CHECK(s.soundBehind);
  CHECK_NEAR(cell(s, "env", "endVal", 0), 0.2f, 1e-6f);
  end_gesture(s);
  CHECK(!s.soundBehind);
  CHECK(s.live.player() != nullptr && s.live.player() != player);
  CHECK(played(s) != before);                      // the new table is what a key plays
  CHECK(steps(s) == steps0 + 1);
}

// A drag left open and another edit: the sound follows first, once.
void run_gesture_left_open_tests() {
  Session s;
  start(s, control_patch());
  LivePlayer* player = s.live.player();
  edit_cell(s, "env", "endVal", 0, 0.5f);
  edit_cell(s, "env", "endVal", 0, 0.4f);
  CHECK(s.live.player() == player && s.soundBehind);
  edit_value(s, "lfo", "frequency", 3.0f);         // another gesture: no rebuild of its own
  CHECK(!s.soundBehind);
  CHECK(s.live.player() != player);
  CHECK_NEAR(cell(s, "env", "endVal", 0), 0.4f, 1e-6f);

  LivePlayer* now = s.live.player();
  edit_cell(s, "env", "percent", 0, 0.3f);
  generate(s);                                     // Generate ends what the drag held back
  CHECK(!s.soundBehind && s.live.player() != now);
}

void run_undo_in_drag_tests() {
  Session s;
  start(s, control_patch());
  const Patch first = s.open.patch;
  LivePlayer* player = s.live.player();
  edit_cell(s, "env", "endVal", 0, 0.5f);
  edit_cell(s, "env", "endVal", 0, 0.3f);
  const int changes = s.changes;
  undo(s);
  CHECK(s.open.patch == first);
  CHECK(s.gesture.empty() && !s.soundBehind);
  CHECK(s.live.player() != player);
  CHECK(s.changes == changes + 1);
  redo(s);
  CHECK(s.changes == changes + 2);
  CHECK_NEAR(cell(s, "env", "endVal", 0), 0.3f, 1e-6f);
}

void run_change_count_tests() {
  Session s;
  start(s, control_patch());
  int c = s.changes;
  edit_cell(s, "nope", "endVal", 0, 1.0f);
  CHECK(s.changes == c);
  CHECK(s.status == "'nope' names no node: it has no 'endVal'");
  edit_cell(s, "env", "endVal", 9, 1.0f);
  CHECK(s.changes == c);
  CHECK(s.status == "node 'env' (Envelope): 'endVal' has no row 9 (it has 4)");
  add_row(s, "env", "stages");
  CHECK(s.changes == c + 1);
  c = s.changes;
  new_file(s);
  CHECK(s.changes == c + 1);
}
