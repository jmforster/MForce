// Edit > Parameter mapping... under the headless editor's mouse: the menu
// item opens the window, oboe1's three rows are in it, its close box closes
// it; for a plain sound the item does nothing and the window says the old
// words.
#include "mforce/testing/check.h"
#include "mforce/ui_control/files.h"
#include "mforce/ui_control/mapping.h"
#include "mforce/ui_control/session.h"
#include "mforce/ui_views/headless.h"
#include <cstdio>
#include <string>

using namespace mforce;
using namespace mforce::ui;

namespace {

const std::string kOboe = "patches/library/winds/oboe1.json";
const std::string kPlain = "patches/baselines/delay_test.json";   // a plain sound: no instrument block

}  // namespace

void run_mapping_window_tests() {
  std::printf("the mapping window: opened from Edit, oboe1's three rows, closed by its close box; a plain sound\n");
  {
    Session s;
    open_file(s, kOboe);
    HeadlessEditor e(s);
    e.frames(3);
    const int changes = s.changes;
    REQUIRE(e.click_on("menu:Edit"));
    REQUIRE(e.click_on("menu:Parameter mapping..."));
    CHECK(s.mappingOpen);
    e.frames(2);
    const auto rows = mapping(s.open.patch);
    CHECK(rows.size() == 3);
    for (const auto& row : rows) CHECK(e.area("mapping:row:" + row.target).has_value());
    CHECK(!e.area("mapping:words").has_value());
    REQUIRE(e.click_on("mapping:close"));
    CHECK(!s.mappingOpen);
    e.frames(1);
    CHECK(!e.area("mapping:row:" + rows.front().target).has_value());
    CHECK(s.changes == changes && s.open.history.past.empty());   // the window reads; it edits nothing
  }
  Session s;
  open_file(s, kPlain);
  REQUIRE(!s.open.patch.instrument.has_value());
  HeadlessEditor e(s);
  e.frames(3);
  REQUIRE(e.click_on("menu:Edit"));
  REQUIRE(e.click_on("menu:Parameter mapping..."));                 // drawn, not enabled
  CHECK(!s.mappingOpen);
  e.press_key("Escape");
  show_mapping(s, true);                                              // left open from an instrument before
  e.frames(2);
  CHECK(e.area("mapping:words").has_value());
  CHECK(s.open.history.past.empty());
}
