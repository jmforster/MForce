// Audition's two boxes under the headless editor's mouse and keys: Save...,
// a name typed, Save, the refusal for a name that exists, Overwrite, Cancel;
// Delete on a selected saved patch then Enter, Esc, Move or the keypad's
// Enter; Delete with the canvas holding the keys deletes a node and opens no
// box.
#include <cstdio>
#include "audition_bench.h"
#include "mforce/ui_control/selecting.h"

using namespace audition_bench;

namespace {

// The window open on the test's Source and Target, its WAVs drawn.
void open_both(Bench& b) {
  REQUIRE(b.open_window());
  REQUIRE(b.e.click_on("audition:Browse source"));
  REQUIRE(b.e.click_on("audition:Browse target"));
  b.e.frames(2);
}

// The Save box's name field emptied and `name` typed into it.
void type_name(Bench& b, const std::string& name) {
  REQUIRE(b.e.click_on("audition:name"));
  b.e.press_key("A", false, true);
  b.e.type_text(name);
}

}  // namespace

void run_audition_save_box_tests() {
  std::printf("audition: Save... stops the variant; a name typed and Save; a name that exists; Overwrite; Cancel\n");
  Bench b;
  open_both(b);
  REQUIRE(b.e.click_on("audition:wav:v1.wav") && b.s.audition.playing);
  auto files = files_under(b.f.root);
  b.e.frames(2);
  REQUIRE(b.e.click_on("audition:Save..."));
  CHECK(b.s.audition.save.open && b.s.audition.save.name == "v1" && !b.s.audition.playing);
  b.e.frames(2);
  type_name(b, "keep");
  REQUIRE(b.e.click_on("audition:box:Save"));
  const fs::path kept = fs::path(b.f.target) / "keep.json";
  CHECK(!b.s.audition.save.open && fs::exists(kept) && read_text(kept) == "{\"v\": 1}");
  CHECK(b.s.status == "Saved to " + kept.string());
  CHECK(b.s.audition.playing && b.s.audition.at == 0);                // it plays again from its start
  files["target/keep.json"] = "{\"v\": 1}";
  CHECK(files_under(b.f.root) == files);
  b.holds();
  b.e.frames(2);
  REQUIRE(b.e.click_on("audition:wav:v2.wav") && b.e.click_on("audition:Save..."));
  b.e.frames(2);
  type_name(b, "keep");
  REQUIRE(b.e.click_on("audition:box:Save"));
  CHECK(b.s.audition.save.open && b.s.audition.save.words ==
                                      "A patch with that name already exists. Tick 'Overwrite' to replace it.");
  CHECK(files_under(b.f.root) == files);                              // refused: nothing written
  b.e.frames(2);
  REQUIRE(b.e.click_on("audition:Overwrite if exists"));
  REQUIRE(b.e.click_on("audition:box:Save"));
  CHECK(!b.s.audition.save.open && read_text(kept) == "{\"v\": 2}");
  files["target/keep.json"] = "{\"v\": 2}";
  CHECK(files_under(b.f.root) == files);                              // only the copy Overwrite allowed changed
  b.e.frames(2);
  REQUIRE(b.e.click_on("audition:Save..."));
  b.e.frames(2);
  type_name(b, "never");
  REQUIRE(b.e.click_on("audition:box:Cancel"));
  CHECK(!b.s.audition.save.open && b.s.audition.playing && files_under(b.f.root) == files);
  b.holds();
}

void run_audition_retire_box_tests() {
  std::printf("audition: Delete then Enter, Esc, Move or the keypad's Enter on a saved patch; the canvas's Delete\n");
  Bench b;
  open_both(b);
  auto files = files_under(b.f.root);
  const auto retire = [&](const std::string& file, const std::string& answer) {
    REQUIRE(b.e.click_on("audition:saved:" + file) && b.s.audition.selected == file);
    b.e.press_key("Delete");
    CHECK(b.s.audition.retiring == file);
    b.e.frames(2);
    CHECK(b.e.area("audition:box:Move").has_value());
    if (answer == "Move") REQUIRE(b.e.click_on("audition:box:Move"));
    else b.e.press_key(answer);
    CHECK(b.s.audition.retiring.empty());
    b.e.frames(2);
  };
  retire("a.json", "Enter");
  CHECK(fs::exists(fs::path(b.f.old) / "a.json") && !fs::exists(fs::path(b.f.target) / "a.json"));
  CHECK(b.s.status == "Moved a.json to " + (fs::path(b.f.old) / "a.json").string());
  files["old/a.json"] = files["target/a.json"];
  files.erase("target/a.json");
  CHECK(files_under(b.f.root) == files);                              // moved, and nothing else changed
  retire("b.json", "Escape");
  CHECK(files_under(b.f.root) == files);
  retire("b.json", "Move");
  retire("c.json", "KeypadEnter");
  for (const char* f : {"b.json", "c.json"}) {
    files[std::string("old/") + f] = files[std::string("target/") + f];
    files.erase(std::string("target/") + f);
  }
  CHECK(files_under(b.f.root) == files);
  REQUIRE(b.e.click_on("audition:saved:d.json"));
  b.e.click_canvas_corner();                                           // the canvas takes the keys
  const std::string node = b.s.open.patch.graph.nodes.front().id;
  select_nodes(b.s, {node});
  b.e.press_delete();
  CHECK(b.s.audition.retiring.empty() && !b.e.area("audition:box:Move").has_value());
  bool gone = true;
  for (const auto& n : b.s.open.patch.graph.nodes) gone = gone && n.id != node;
  CHECK(gone);
  CHECK(files_under(b.f.root) == files);
  b.holds();
}
