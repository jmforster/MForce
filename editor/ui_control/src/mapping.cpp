// The parameter mapping: each pin and driven setting a note's field feeds,
// directly or through CurveNodes alone.
#include "mforce/ui_control/mapping.h"
#include <cstddef>
#include <string>
#include <vector>
#include "mforce/patch/type_declarations.h"
#include "mforce/ui_control/session.h"

namespace mforce::ui {

namespace {

const Node* node_named(const Patch& p, const std::string& id) {
  for (const auto& n : p.graph.nodes)
    if (n.id == id) return &n;
  return nullptr;
}

// Where a feed comes from: the note's field it is, and whether a Curve lay
// between; no field when the feed is not a field reached so.
struct Reach {
  const Node* field{nullptr};
  bool curve{false};
};

Reach reach_field(const Patch& p, const std::string& feed, std::size_t depth) {
  const Node* n = node_named(p, feed);
  if (!n || depth > p.graph.nodes.size()) return {};   // a loop of Curves ends here
  if (n->type == "PerformNode") return Reach{n, false};
  if (n->type != "CurveNode") return {};
  for (const auto& [pin, wires] : n->wires)
    for (const Wire& w : wires)
      if (!w.tap)
        if (const Reach r = reach_field(p, w.source, depth + 1); r.field) return Reach{r.field, true};
  return {};
}

// "<face>.<field>" for the face that names the node; a node no face names:
// "<node>.<field>".
std::string field_name(const Patch& p, const Node& field) {
  for (const auto& face : p.layout.faces)
    for (const auto& [name, id] : face.fields)
      if (id == field.id) return face.label + "." + name;
  std::string label = "frequency";
  const TypeDeclarations* d = type_declarations("PerformNode");
  const TypeDeclarations::Setting* s = d ? d->setting("field") : nullptr;
  if (const auto at = field.settings.find("field"); s && at != field.settings.end()) {
    const auto i = std::size_t(at->second);
    if (i < s->labels.size()) label = s->labels[i];
  }
  return field.id + "." + label;
}

// A row for a pin of `n` fed by `wires`, when one of them reaches a field.
void pin_row(const Patch& p, const Node& n, const std::string& pin, std::vector<MappingRow>& rows) {
  const auto at = n.wires.find(pin);
  if (at == n.wires.end()) return;
  for (const Wire& w : at->second) {
    if (w.tap) continue;
    if (const Reach r = reach_field(p, w.source, 0); r.field) {
      rows.push_back(MappingRow{n.id + "." + pin, "fixed pin", field_name(p, *r.field), r.curve ? "curve" : "direct"});
      return;
    }
  }
}

void setting_row(const Patch& p, const Node& n, const std::string& setting, std::vector<MappingRow>& rows) {
  const auto at = n.dynamicPins.find(setting);
  if (at == n.dynamicPins.end()) return;
  if (const Reach r = reach_field(p, at->second, 0); r.field)
    rows.push_back(MappingRow{n.id + "." + setting, "dynamic pin", field_name(p, *r.field), r.curve ? "curve" : "direct"});
}

}  // namespace

std::vector<MappingRow> mapping(const Patch& patch) {
  std::vector<MappingRow> rows;
  if (!patch.instrument) return rows;
  for (const auto& n : patch.graph.nodes) {
    const TypeDeclarations* d = type_declarations(n.type);
    if (!d) continue;
    if (n.type != "CurveNode") {                  // a Curve's own input: the pin it feeds names the field
      for (const auto& param : d->params) pin_row(patch, n, param.name, rows);
      for (const auto& input : d->inputs) pin_row(patch, n, input.name, rows);
    }
    for (const auto& setting : d->settings) setting_row(patch, n, setting.name, rows);
  }
  return rows;
}

void show_mapping(Session& s, bool open) { s.mappingOpen = open; }

}  // namespace mforce::ui
