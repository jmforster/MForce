#pragma once
#include <vector>
#include "mforce/ui_control/mapping.h"
#include "mforce/ui_control/session.h"
#include "mforce/ui_views/places.h"

namespace mforce::ui {

// Edit > Parameter mapping...: a window of its own while session.mappingOpen,
// read-only: the table of what the note drives (ui_control/mapping.h),
// "Target | Kind | Driven by | Shape", a dynamic pin's kind in gold; the
// words for none, and for a plain sound. Its close box closes it.
class MappingWindow {
public:
  void draw(Session& s);
  // Where each thing was drawn last frame: "mapping:close", each row's target
  // "mapping:row:<target>", and the words for none or for a plain sound,
  // "mapping:words".
  const Places& places() const { return places_; }

private:
  void table(const std::vector<MappingRow>& rows);

  std::vector<MappingRow> rows_;     // the rows for the patch as it was at changes_
  int changes_{-1};
  Places places_;
};

}  // namespace mforce::ui
