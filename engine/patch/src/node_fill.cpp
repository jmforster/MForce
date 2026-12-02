#include "node_fill.h"
#include <stdexcept>
#include <string>
#include "mforce/patch/table_rule.h"
#include "sentence.h"

namespace mforce::node_fill {

namespace {

// A wire the node will not take: a pin it does not have, or a part of the
// wrong kind for a slot.
[[noreturn]] void reject_wire(const Component& node, const std::string& id, std::string_view pin,
                              const Component& part, bool isSignal) {
  std::string takes;
  for (const auto& d : node.input_descriptors())
    if (d.slot && d.hint && pin == d.name) takes = "; '" + std::string(pin) + "' takes " + d.hint;
  throw std::runtime_error(opening(id, node.type_name()) + "'" + std::string(pin) + "' does not accept a " +
                           part.type_name() + (isSignal ? "" : ", a part, not a signal") + takes);
}

}  // namespace

std::string opening(const std::string& id, std::string_view type) {
  return "node " + in_quotes(id) + " (" + std::string(type) + "): ";
}

void wire(Component& c, const std::string& id, const char* pin, const std::shared_ptr<Component>& part, bool add,
          bool isSignal) {
  if (!(add ? c.add_param(pin, part) : c.set_param(pin, part))) reject_wire(c, id, pin, *part, isSignal);
}

HeldNumber put_number(Component& c, const std::string& id, const char* pin, float v, bool isParam) {
  if (isParam)
    if (Param* p = c.param(pin)) {
      p->constant = v;
      return {p, nullptr};
    }
  auto constant = std::make_shared<ConstantSource>(v);
  wire(c, id, pin, constant, false, true);
  return {nullptr, std::move(constant)};
}

void fill_settings_and_arrays(Component& c, const Node& n) {
  for (const auto& d : c.setting_descriptors()) {
    if (d.type == SettingType::String) {
      if (auto s = n.strings.find(d.name); s != n.strings.end()) c.set_string(d.name, s->second);
      continue;
    }
    if (auto s = n.settings.find(d.name); s != n.settings.end()) c.set_setting(d.name, s->second);
  }
  for (const auto& d : c.array_descriptors())
    if (auto a = n.arrays.find(d.name); a != n.arrays.end()) c.set_array(d.name, a->second);
  const std::string ragged = ragged_table_refusal(c, [&](const char* column) {
    auto it = n.arrays.find(column);
    return it == n.arrays.end() ? -1 : int(it->second.size());
  });
  if (!ragged.empty()) throw std::runtime_error(opening(n.id, c.type_name()) + ragged);
}

}  // namespace mforce::node_fill
