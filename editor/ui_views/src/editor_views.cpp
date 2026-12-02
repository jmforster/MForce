#include "mforce/ui_views/editor_views.h"
#include <imgui.h>
#include "mforce/ui_control/waveforms.h"
#include "mforce/ui_control/window_parts.h"

namespace mforce::ui {

namespace {

constexpr ImGuiWindowFlags kMainFlags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                                        ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse |
                                        ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_MenuBar |
                                        ImGuiWindowFlags_NoSavedSettings;
constexpr ImGuiWindowFlags kPaneFlags = ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse;

ImVec2 point(Vec2 v) { return ImVec2(v.x, v.y); }

// A part's child window begun in its place; the caller draws in it and ends it.
void begin_part(const char* name, const Area& a, ImGuiChildFlags child = ImGuiChildFlags_Borders,
                ImGuiWindowFlags window = ImGuiWindowFlags_None) {
  ImGui::SetCursorScreenPos(point(a.lo));
  ImGui::BeginChild(name, ImVec2(a.width(), a.height()), child, window);
}

// An edge between two parts: a button nobody sees over the gap, lit while the
// mouse is on it or holds it, the mouse wearing the arrows of the way it
// goes. True while it is held.
bool edge_held(const char* name, const Area& a, ImGuiMouseCursor arrows) {
  ImGui::SetCursorScreenPos(point(a.lo));
  ImGui::InvisibleButton(name, ImVec2(a.width(), a.height()));
  const bool held = ImGui::IsItemActive();
  if (!held && !ImGui::IsItemHovered()) return false;
  ImGui::SetMouseCursor(arrows);
  ImGui::GetWindowDrawList()->AddRectFilled(
      point(a.lo), point(a.hi), ImGui::GetColorU32(held ? ImGuiCol_SeparatorActive : ImGuiCol_SeparatorHovered));
  return held;
}

}  // namespace

EditorViews::EditorViews(FileDialogs& dialogs, Clipboard& clipboard)
    : menu_(dialogs, clipboard), transport_(dialogs), canvas_(clipboard), audition_(dialogs), prompt_(dialogs) {}

EditorViews::~EditorViews() = default;

std::optional<Area> EditorViews::area(const std::string& name) const {
  if (auto c = transport_.centre_of(name)) return Area{*c, *c};
  if (auto a = menu_.places().area(name)) return a;
  if (auto a = canvas_.places().area(name)) return a;
  if (auto a = breadcrumb_.places().area(name)) return a;
  if (auto a = properties_.places().area(name)) return a;
  if (auto a = banner_.places().area(name)) return a;
  if (auto a = parts_.area(name)) return a;
  if (auto a = shape_.places().area(name)) return a;
  if (auto a = mapping_.places().area(name)) return a;
  if (auto a = audition_.places().area(name)) return a;
  return pane_.area(name);
}

// The three edges, each following the mouse while it is held. The pane's is
// no edge while the pane is collapsed.
void EditorViews::edges(Session& session, const WindowParts& parts, const Room& room) {
  const ImVec2 mouse = ImGui::GetIO().MousePos;
  const struct { const char* name; Edge edge; const Area& area; ImGuiMouseCursor arrows; } all[] = {
      {"edge:transport", Edge::Transport, parts.transportEdge, ImGuiMouseCursor_ResizeNS},
      {"edge:panel", Edge::Panel, parts.panelEdge, ImGuiMouseCursor_ResizeEW},
      {"edge:pane", Edge::Pane, parts.paneEdge, ImGuiMouseCursor_ResizeNS}};
  for (const auto& e : all) {
    if (e.edge == Edge::Pane && room.paneCollapsed) continue;
    if (edge_held(e.name, e.area, e.arrows)) move_edge(session.edges, e.edge, Vec2{mouse.x, mouse.y}, room);
    parts_.note(e.name, e.area);
  }
}

// Under the menu bar every part goes where window_parts puts it in the room
// that is left.
void EditorViews::draw(Session& session) {
  const ImGuiViewport* view = ImGui::GetMainViewport();
  ImGui::SetNextWindowPos(view->WorkPos);
  ImGui::SetNextWindowSize(view->WorkSize);
  ImGui::Begin("MForce", nullptr, kMainFlags);
  pane_.begin_frame();
  menu_.draw(session);
  const ImVec2 lo = ImGui::GetCursorScreenPos(), size = ImGui::GetContentRegionAvail();
  const Room room{Area{Vec2{lo.x, lo.y}, Vec2{lo.x + size.x, lo.y + size.y}}, session.pane.collapsed,
                  BottomPane::bar_height()};
  const WindowParts parts = window_parts(session.edges, room);
  parts_.clear();
  parts_.note("part:transport", parts.transport);
  parts_.note("part:canvas", parts.canvas);
  parts_.note("part:panel", parts.panel);
  parts_.note("part:pane", parts.pane);
  begin_part("transport", parts.transport);
  transport_.draw(session);
  ImGui::EndChild();
  begin_part("canvas", parts.canvas);
  if (Breadcrumb::shown(session)) breadcrumb_.draw(session);
  canvas_.draw(session);
  ImGui::EndChild();
  begin_part("properties", parts.panel);
  properties_.draw(session);
  ImGui::EndChild();
  begin_part("pane", parts.pane, ImGuiChildFlags_Borders, kPaneFlags);
  pane_.draw(session);
  ImGui::EndChild();
  begin_part("status", parts.status, ImGuiChildFlags_None);
  status_.draw(session, canvas_.size());
  ImGui::EndChild();
  edges(session, parts, room);
  ImGui::End();
  pane_.draw_pop_outs(session);
  set_over_strips(session, pane_.over_strips());
  shape_.draw(session);
  mapping_.draw(session);
  audition_.draw(session);
  banner_.draw(session);
  prompt_.draw(session);
}

}  // namespace mforce::ui
