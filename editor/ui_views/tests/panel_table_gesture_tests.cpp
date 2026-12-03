// The panel's tables by the mouse and the keys: a typed cell of a column and
// of a table, committed with Enter and with a click away, held to its range,
// left alone by Esc; " x " and " + Add row "; an ExplicitPartials with
// evolve off; the Envelope's dragged cell, Curve combo, " x ", " + Add Stage "
// and preset. After each, what must still hold, and no cell past the last row.
#include <cstdio>
#include <string>
#include <vector>
#include "mforce/ui_views/create_menu.h"
#include "panel_bench.h"

using namespace panel_bench;

void run_panel_column_tests() {
  std::printf("panel: a column's cell typed (Enter, a click away, Esc), its x and + Add row\n");
  Bench b("fb");
  REQUIRE(b.shown("cell:gains.1"));
  CHECK(!b.e.area("cell:gains.2"));                           // no cell past the last row
  std::size_t before = steps(b.s);
  REQUIRE(b.type("cell:gains.0", "3"));                       // the declared range is 0 to 1
  CHECK(column(b.s, "fb", "gains") == (std::vector<float>{1.0f, 0.25f}) && steps(b.s) == before + 1 && holds(b.s));
  before = steps(b.s);
  REQUIRE(b.type("cell:gains.1", "0.75", ""));                // typed, not yet committed: nothing yet
  CHECK(column(b.s, "fb", "gains")[1] == 0.25f && steps(b.s) == before);
  REQUIRE(b.click("cell:gains.0"));                           // a click away commits it
  b.e.press_key("Escape");
  CHECK(column(b.s, "fb", "gains") == (std::vector<float>{1.0f, 0.75f}) && steps(b.s) == before + 1 && holds(b.s));
  before = steps(b.s);
  REQUIRE(b.type("cell:gains.1", "0.1", "Escape"));           // Esc: as it was, no step
  CHECK(column(b.s, "fb", "gains")[1] == 0.75f && steps(b.s) == before);
  REQUIRE(b.click("add:gains"));
  CHECK(column(b.s, "fb", "gains").size() == 3 && steps(b.s) == before + 1 && holds(b.s));
  b.e.frames(2);
  REQUIRE(b.click("delete:gains.0"));
  CHECK(column(b.s, "fb", "gains") == (std::vector<float>{0.75f, 0.0f}) && steps(b.s) == before + 2 && holds(b.s));
  b.e.frames(2);
  CHECK(!b.e.area("cell:gains.2"));
}

void run_panel_table_tests() {
  std::printf("panel: a table's cell typed (held to its column's range), its x and + Add row\n");
  Bench b("ln");
  REQUIRE(b.shown("cell:amplitude.2"));
  CHECK(!b.e.area("cell:amplitude.3") && !b.e.area("cell:frequency.3"));
  std::size_t before = steps(b.s);
  REQUIRE(b.type("cell:amplitude.1", "50"));                  // amplitude: 0 to 10
  CHECK(column(b.s, "ln", "amplitude")[1] == 10.0f && steps(b.s) == before + 1 && holds(b.s));
  REQUIRE(b.type("cell:frequency.0", "2.5", ""));
  REQUIRE(b.click("cell:amplitude.0"));                        // a click away
  CHECK(column(b.s, "ln", "frequency")[0] == 2.5f && steps(b.s) == before + 2 && holds(b.s));
  b.e.press_key("Escape");
  REQUIRE(b.click("delete:layers.0"));
  CHECK(column(b.s, "ln", "frequency").size() == 2 && column(b.s, "ln", "amplitude").size() == 2 && holds(b.s));
  b.e.frames(2);
  CHECK(!b.e.area("cell:amplitude.2"));
  REQUIRE(b.click("add:layers"));
  CHECK(column(b.s, "ln", "frequency").size() == 3 && column(b.s, "ln", "amplitude").size() == 3 &&
        steps(b.s) == before + 4 && holds(b.s));
}

void run_panel_evolve_tests() {
  std::printf("panel: an ExplicitPartials with evolve off: mult1 into mult2, mult2 disabled, the box\n");
  Patch p = panel_patch();
  for (auto& n : p.graph.nodes)
    if (n.id == "ep") n.arrays["mult2"][0] = 9.0f;            // evolving: the second column its own
  Bench b("ep", p);
  REQUIRE(b.click("setting:evolve"));                          // the box turned off
  CHECK(column(b.s, "ep", "mult2") == column(b.s, "ep", "mult1") && holds(b.s));
  b.e.frames(2);
  const std::size_t before = steps(b.s);
  REQUIRE(b.type("cell:mult1.0", "3"));
  CHECK(column(b.s, "ep", "mult1")[0] == 3.0f && column(b.s, "ep", "mult2")[0] == 3.0f && steps(b.s) == before + 1);
  REQUIRE(b.type("cell:mult2.1", "7"));                         // disabled: nothing
  CHECK(column(b.s, "ep", "mult2")[1] == column(b.s, "ep", "mult1")[1] && steps(b.s) == before + 1 && holds(b.s));
  CHECK(!b.e.area("cell:mult1.16"));
}

void run_panel_envelope_tests() {
  std::printf("panel: the Envelope's dragged cell, Curve combo, x, + Add Stage, preset\n");
  Bench b("env");
  REQUIRE(b.shown("cell:percent.0"));
  CHECK(b.e.area("cell:percent.3") && !b.e.area("cell:percent.4"));
  const float was = column(b.s, "env", "percent")[0];
  std::size_t before = steps(b.s);
  const auto cell = *b.e.area("cell:percent.0");
  const auto* player = b.s.live.player();
  b.e.mouse_down_at(cell.centre());
  for (int k = 1; k <= 4; ++k) b.e.hover(Vec2{cell.centre().x + 10.0f * float(k), cell.centre().y});
  CHECK(column(b.s, "env", "percent")[0] > was && b.s.live.player() == player);   // the record follows, the player waits
  b.e.mouse_up();
  CHECK(steps(b.s) == before + 1 && b.s.live.player() != player && holds(b.s));
  before = steps(b.s);
  REQUIRE(b.choose("combo:type.1", "Expo"));
  CHECK(column(b.s, "env", "type")[1] == 1.0f && steps(b.s) == before + 1 && holds(b.s));
  REQUIRE(b.click("delete:stages.3"));
  CHECK(column(b.s, "env", "percent").size() == 3 && steps(b.s) == before + 2 && holds(b.s));
  b.e.frames(2);
  CHECK(!b.e.area("cell:percent.3"));
  REQUIRE(b.click("add:stages"));
  CHECK(column(b.s, "env", "percent").size() == 4 && column(b.s, "env", "startVal")[3] == column(b.s, "env", "endVal")[2] &&
        steps(b.s) == before + 3 && holds(b.s));
  b.e.frames(2);
  REQUIRE(b.choose("combo:preset", "AR"));
  CHECK(steps(b.s) == before + 3);                              // a choice is not an edit
  REQUIRE(b.click("button:Apply"));
  CHECK(column(b.s, "env", "percent").size() == 2 && steps(b.s) == before + 4 && holds(b.s));
  b.e.frames(2);
  CHECK(b.e.area("plot:envelope") && !b.e.area("cell:percent.2"));
}

void run_create_starting_rows_tests() {
  std::printf("panel: an ExplicitPartials made from the create menu shows its sixteen rows\n");
  Patch p;
  (void)set_instrument(p, InstrumentBlock{});
  (void)add_node(p, "SineSource", "osc", 2, Vec2{0, 0});
  (void)set_output(p, "osc");
  Bench b("osc", p);
  const CreateMenu menu = create_menu();
  std::string family, label;
  for (const auto& f : menu.main)
    for (const auto& item : f.items)
      if (item.type == "ExplicitPartials") {
        family = f.name;
        label = item.label;
      }
  REQUIRE(!family.empty());
  const Area canvas = *b.e.area("part:canvas");
  b.e.right_click_at(Vec2{canvas.lo.x + 30.0f, canvas.hi.y - 30.0f});   // empty canvas, clear of the mini-map
  REQUIRE(b.e.popup_open());
  b.e.frames(2);
  REQUIRE(b.e.click_on("menu:" + family));
  b.e.frames(2);
  const std::size_t before = steps(b.s);
  REQUIRE(b.e.click_on("menu:" + label));
  b.e.frames(2);
  REQUIRE(b.s.selections.size() == 1);
  const Node* made = node_of(b.s, b.s.selections.front());
  REQUIRE(made && made->type == "ExplicitPartials" && steps(b.s) == before + 1);
  CHECK(column(b.s, made->id, "mult1").size() == 16 && holds(b.s));
  REQUIRE(b.shown("cell:mult1.15"));
  CHECK(!b.e.area("cell:mult1.16").has_value());
}
