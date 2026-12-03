#pragma once
#include "mforce/ui_views/places.h"
#include <cstddef>
#include <string>
#include <vector>
#include "mforce/patch/node.h"
#include "mforce/patch/shape_edit.h"
#include "mforce/patch/type_declarations.h"
#include "mforce/ui_control/session.h"

namespace mforce::ui {

// The panel down the right side. At its top a chooser of each node no face
// names, each face and each group; choosing one inside a group goes to its
// level. Then, with several selected, "N selected"; for a group: its name
// in lavender, a name field applied on Enter with a refusal under it in
// red, and its members; for a node: its name
// field, its type in its family's colour, its pins with their hints, its
// settings, each setting that can be driven once a note with a mark that
// offers its pin on the node. For a face: its name field and its six
// fields, with which are read. With nothing selected: the instrument's
// polyphony, sustaining, onset names and glide time to edit, its volume
// shown; for a plain sound, its facts.
//
// A pin's number follows the drag on every change (edit_value), and the
// drag is one undo step, ended when the field is let go. A float or int
// setting rebuilds the player, so its drag shows the number being dragged
// and applies once, when the drag ends or a typed number is entered; a
// checkbox and a choice apply at once; a text field, a name among them,
// applies on Enter or when it loses the keyboard.
//
// A node's tables: each column or table of its arrays, a cell typed and
// applied when committed (one step), a row's " x ", " + Add row ". An
// Envelope's preset and Apply, its stage table (a dragged cell is one step,
// the sound following at the release) and the plot of its run; a
// CurveNode's own editor in place of its settings and arrays (mode, interp,
// its knots or its expression rows, its plot); a Segment's and a Shaper's
// preview and point rows. A double-click on the preview of a Curve, a
// Segment or a Shaper opens the shape editor. Every rule is ui_control's.
class PropertiesPanel {
public:
  void draw(Session& s);
  // Where things were drawn last frame: its name fields, "field:name" (a
  // node's or a face's) and "field:group name"; the node list, "list:node",
  // and while it is open each of its items, "list:<name>"; a group's
  // members, "member:<name>"; a table's cells, "cell:<column>.<row>" (a
  // Shaper's "cell:Ax.<row>", "cell:Ay.<row>", "cell:Bx.<row>",
  // "cell:By.<row>"; a Segment's "cell:width.<row>", "cell:value.<row>"),
  // a row's delete "delete:<table>.<row>", a table's add "add:<table>",
  // a combo "combo:<name>" (a row's "combo:<column>.<row>") and while it is
  // open each of its items "item:<words>", "button:Apply", and the plots
  // "plot:envelope", "plot:curve", "plot:segment", "plot:shaper", and
  // under the last two, while a pin they stand at its default is wired, the
  // words "words:segment", "words:shaper"; a setting's field "setting:<name>".
  const Places& places() const { return places_; }

private:
  // properties_panel.cpp: the chooser, the name field, a face.
  void choose_node(Session& s);
  void name_field(Session& s, const std::string& name);
  void face_panel(Session& s, const NoteFace& face);
  void group_panel(Session& s, const Group& group);
  // A text field holding `now`, keyed by `key`: true, with the text in `out`,
  // on the frame it applies.
  bool text_field(const char* label, const std::string& key, const std::string& now, std::string& out);
  // A number field dragged or typed, keyed by `key`: true, with the number in
  // `out`, on the frame it applies; `isInt` drags whole numbers.
  bool number_field(const char* label, const std::string& key, float now, float lo, float hi, bool isInt, float& out);
  // panel_node.cpp: a node.
  void node_panel(Session& s, const Node& n);
  void pins(Session& s, const Node& n, const TypeDeclarations& d);
  void pin_row(Session& s, const Node& n, const std::string& name, const std::string& hint, float lo, float hi,
               bool isParam);
  void settings(Session& s, const Node& n, const TypeDeclarations& d);
  void number_setting(Session& s, const Node& n, const TypeDeclarations::Setting& st, float v);
  void string_setting(Session& s, const Node& n, const TypeDeclarations::Setting& st);
  void offer_mark(Session& s, const Node& n, const TypeDeclarations::Setting& st);
  // panel_instrument.cpp: nothing selected.
  void patch_facts(const Session& s);
  void instrument_fields(Session& s, const InstrumentBlock& block);
  // panel_tables.cpp: a node's arrays, a column or a table of them, and the
  // typed cell every table uses: true, with the number in `out`, on the
  // frame a typed number is committed (Enter, Tab or a click away) and
  // differs from `now`; the cell is noted as `place`.
  void arrays(Session& s, const Node& n, const TypeDeclarations& d);
  void column(Session& s, const Node& n, const TypeDeclarations::Array& a);
  void table(Session& s, const Node& n, const std::vector<const TypeDeclarations::Array*>& columns);
  void table_row(Session& s, const Node& n, const std::vector<const TypeDeclarations::Array*>& columns,
                 std::size_t row, float columnWidth);
  bool typed_cell(const std::string& place, float now, const char* format, float width, float& out);
  // panel_envelope.cpp: the Envelope's preset, stages and plot.
  void envelope(Session& s, const Node& n);
  void stage_row(Session& s, const Node& n, std::size_t row, bool seconds);
  void envelope_plot(Session& s, const Node& n);
  // panel_curve.cpp: a CurveNode's own editor.
  void curve(Session& s, const Node& n);
  void curve_combos(Session& s, const Node& n);
  void knots(Session& s, const Node& n);
  void knots_plot(Session& s, const Node& n);
  void expressions(Session& s, const Node& n);
  void expressions_plot(const Session& s, const Node& n);
  // panel_shapes.cpp: the Segment's and the Shaper's previews and rows.
  void segment_preview(Session& s, const Node& n);
  void segment_rows(Session& s, const Node& n);
  void shaper_preview(Session& s, const Node& n);
  void shaper_rows(Session& s, const Node& n);
  void shaper_curve(Session& s, const Node& n, bool curveB, const std::vector<Point>& points);

  // Drawing state: the field being dragged or typed in and what it holds
  // until it applies. Not patch data.
  std::string draggedKey_;
  float dragged_{0.0f};
  std::string typedKey_;
  std::string typed_;
  int seenOpened_{-1};                             // session.opened when the state above was kept
  std::string groupTyped_;                         // a group's name field: the group it is for, and its text
  std::string groupText_;
  std::string groupRefused_;                       // why the last name entered there was refused
  std::string cellKey_;                            // the table cell being typed in, by its place, and its number
  float cellValue_{0.0f};
  int envelopePreset_{-1};                         // the preset box's choice, an index of envelope_presets(); -1: ADSR
  // A plot the engine was asked for, kept until the patch changes (session
  // changes), the note's length or the node differs.
  struct KeptPlot {
    std::string node;
    int changes{-1};
    float seconds{-1.0f};
    std::vector<float> values;
    float length{0.0f};
  };
  KeptPlot envelopeKept_, segmentKept_;
  Places places_;
};

}  // namespace mforce::ui
