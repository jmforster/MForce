#pragma once
#include <vector>
#include "mforce/ui_views/create_menu.h"
#include "mforce/ui_views/places.h"

// What the canvas's two menu files share: the menus' names and the families'
// submenus. Included only by .cpp files of ui_views.
namespace mforce::ui::canvas_popups {

constexpr const char* kCreate = "create";
constexpr const char* kThing = "node";
constexpr const char* kGroup = "group";

// Each family's items as a submenu; the item chosen, or none. Each family is
// noted in `places` as "menu:<family>" and, while its submenu is open, each
// item as "menu:<label>".
const CreateItem* families_menu(const std::vector<CreateFamily>& families, Places& places);

}  // namespace mforce::ui::canvas_popups
