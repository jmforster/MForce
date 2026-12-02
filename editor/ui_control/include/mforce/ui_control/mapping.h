#pragma once
#include <string>
#include <string_view>
#include <vector>
#include "mforce/patch/patch.h"

namespace mforce::ui {

struct Session;

// The parameter mapping: what the note drives, read from the patch's wires.
// It edits nothing: a binding is made by wiring a note's field in the graph,
// a curve by placing a CurveNode between.

// One row: "Target | Kind | Driven by | Shape".
struct MappingRow {
  std::string target;     // "<node>.<pin>" or "<node>.<setting>"
  std::string kind;       // "fixed pin" (a pin, pulled every sample) or "dynamic pin" (a setting, set once a note)
  std::string drivenBy;   // "<face>.<field>", as "Note1.frequency"
  std::string shape;      // "curve" when a CurveNode lies between, else "direct"
};

// A row for each pin, and each setting driven once a note, whose feed is a
// field of the note with nothing between them or CurveNodes alone between
// them (a tap is not followed). A CurveNode's own input is not a row: the row
// of the pin the Curve feeds names the field. Rows in the patch's node
// order, a node's pins in their declared order, its driven settings after
// them. A plain sound has none.
std::vector<MappingRow> mapping(const Patch& patch);

// The window's words.
constexpr std::string_view kFixedPinTip = "An ordinary pin. Pulled every sample.";
constexpr std::string_view kDynamicPinTip = "A setting. Evaluated once at note-on and\nfrozen for the life of the note.";
constexpr std::string_view kNothingDriven = "Nothing in this patch is driven by the note.";
constexpr std::string_view kInstrumentsOnly = "Mappings apply to instrument patches only.";

// Edit > Parameter mapping... opens the window; its close box closes it.
void show_mapping(Session& s, bool open);

}  // namespace mforce::ui
