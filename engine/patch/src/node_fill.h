#pragma once
#include <memory>
#include <string>
#include <string_view>
#include "mforce/core/dsp_value_source.h"
#include "mforce/patch/node.h"

// How one node is made from its record, shared by the graph's build
// (build_graph.cpp) and the previews (preview.cpp), so a preview's node is
// filled exactly as the build fills it.
namespace mforce::node_fill {

// The words a sentence about a node of the build opens with: "node 'id' (Type): ".
std::string opening(const std::string& id, std::string_view type);

// `part` on pin `pin` of `c` (set_param, or add_param on a list); a pin the
// node does not have, or a part of the wrong kind for a slot, is refused
// naming the node. `isSignal` says whether `part` is a signal, for the words.
void wire(Component& c, const std::string& id, const char* pin, const std::shared_ptr<Component>& part, bool add,
          bool isSignal);

// Where a pin's number is held once the node has it: the Param's own number,
// or a ConstantSource wired to the pin. Exactly one is set.
struct HeldNumber {
  Param* param{nullptr};
  std::shared_ptr<ConstantSource> source;
};
// The number `v` on pin `pin` of `c`, as the build puts it: on a Param pin
// (`isParam`) whose node keeps a Param object, its own number; otherwise a
// ConstantSource wired to the pin.
HeldNumber put_number(Component& c, const std::string& id, const char* pin, float v, bool isParam);

// The node's settings in declaration order (a string through set_string),
// then its arrays in declaration order, then the table rule over the arrays
// the record gives it; a ragged table is refused naming the node.
void fill_settings_and_arrays(Component& c, const Node& n);

}  // namespace mforce::node_fill
