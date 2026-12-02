#pragma once
#include <string>
#include <utility>
#include <vector>
#include "mforce/patch/shape_edit.h"
#include "mforce/ui_control/session.h"
#include "mforce/ui_views/places.h"

namespace mforce::ui {

// The shape editor: a window of its own, open while session.shape names a
// node (a Curve's knots, a Segment's rows, a Shaper's curves). Its toolbar,
// a Segment's pulse-train generator, the canvas (the grid, the curve the
// engine makes over the grey skeleton, the points, a Shaper's bends, the
// ghosts), the gestures of the mouse on it, and its three confirm boxes.
// Every change is a call of ui_control/shapes.h; what is drawn beside the
// points is asked of the engine through it.
class ShapeWindow {
public:
  void draw(Session& s);
  // Where each thing was drawn last frame: "shape:canvas", "shape:close",
  // "shape:point:<i>", "shape:dot:<i>" (a bend's dot), "shape:segment:<i>"
  // (the middle of a segment's straight line), each toolbar thing by its
  // words ("shape:log x", "shape:Fit", "shape:Add Morph", "shape:A",
  // "shape:B", "shape:Remove Morph", "shape:Clear", "shape:Preset",
  // "shape:Clear overrides"), while the preset box is open
  // "shape:item:<preset>", a confirm box's buttons ("shape:box:<words>"),
  // the generator's header "shape:Generate", its fields
  // ("shape:pulse:<field>") and buttons ("shape:Generate (new seed)",
  // "shape:Reuse seed", "shape:Show variance").
  const Places& places() const { return places_; }
  // The generator's header opened on the next frame (for a picture).
  void open_generator() { openGenerator_ = true; }

  // The canvas on screen as a frame draws it, and what it shows.
  struct Frame {
    Vec2 lo, size;                  // the canvas
    float x0, x1, y0, y1;           // what it shows
    bool logX;
    Vec2 pixel(Point p) const;      // where a point of the shape is on screen
    Point at(Vec2 pixel) const;     // the shape's point at a place on screen
  };

private:
  // What a press of a button on the canvas began, decided at the press.
  enum class Press { None, Point, Bend };

  void toolbar(Session& s);
  void shaper_tools(Session& s);
  void presets(Session& s);
  void boxes(Session& s);
  void box(Session& s, const char* title, const char* words, const char* yes);
  void generator(Session& s);
  bool generator_fields(PulseTrain& g);
  void canvas(Session& s);
  void grid(const Frame& f) const;
  const SegmentTraces& traces(const Session& s, int points);   // kept_, made again when it is out of date
  void segment_drawn(const Session& s, const Frame& f);
  void engine_curve(const Session& s, const Frame& f, const std::vector<Point>& pts);
  void skeleton(const Session& s, const Frame& f, const std::vector<Point>& pts) const;
  void morph_curves(const Session& s, const Frame& f);
  void bends(const Session& s, const Frame& f, const std::vector<Point>& pts);
  int  points_drawn(const Session& s, const Frame& f, const std::vector<Point>& pts, bool hovered);
  void readout(const Frame& f, const std::vector<Point>& pts, int hot) const;
  void gestures(Session& s, const Frame& f, const std::vector<Point>& pts, int hot, bool hovered);
  void left_press(Session& s, const Frame& f, const std::vector<Point>& pts, int hot);
  void right_press(Session& s, const Frame& f, const std::vector<Point>& pts, int hot);
  void follow(Session& s, const Frame& f);
  void sweep_from(Session& s, int segment, int button);
  int  dot_under(Vec2 mouse) const;
  void note_words(const std::string& why);

  Places places_;
  std::string why_;                 // what the canvas does not draw this frame, and why
  std::vector<std::pair<int, Vec2>> dots_;   // each bent segment's dot on screen, this frame
  Press press_{Press::None};
  int button_{0};                   // the button the press began with
  Vec2 pressedAt_{};                // where the mouse was at the press
  Vec2 grab_{};                     // from the mouse to the point it holds, at the press
  float sweepFrom_{0}, swept_{0};   // a bend's curvature at the press, and last written
  bool moved_{false};               // the mouse has moved since the press
  bool openGenerator_{false};
  static constexpr int kLeastSamples = 64;   // the fewest samples a curve is drawn with
  // A Segment's passes, kept while the record, the node and the look are the same.
  struct KeptTraces {
    std::string node;
    int changes{-1}, points{0};
    bool variance{false};
    SegmentTraces traces;
  } kept_;
};

}  // namespace mforce::ui
