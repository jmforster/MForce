#pragma once
#include <cstdint>
#include <initializer_list>
#include <span>
#include <string>
#include <string_view>
#include <vector>
#include "mforce/patch/layout.h"
#include "mforce/patch/shape_edit.h"

namespace mforce::ui {

struct Session;

// The shape editor's state as plain data, and each gesture of it as a
// function. The window draws from the record through these and reports
// what the hand did; every amount is worked out here or asked of the
// engine's previews.

// The Segment's pulse train: what "Generate" emits, as the window's fields
// hold it, at the values they start at.
struct PulseTrain {
  int pulses{8};
  float width{40.0f};        // samples per pulse side
  float widthRamp{1.0f};     // the last pulse's width as a multiple of the first's
  float spacing{80.0f};      // samples between pulses
  float spacingRamp{1.0f};   // under 1 sparse to dense, over 1 dense to sparse
  float peakEnd{1.0f};       // the last peak as a share of the first
  float varPct{0.10f};       // the jitter on widths, spacings and peaks
  bool bipolar{false};       // every second pulse below zero
  std::uint32_t seed{1234};
};

// What a confirm box of the window waits on.
enum class ShapeConfirm { None, Clear, ClearBends, RemoveMorph };

// The window: which node, and how it is looked at. An empty node: closed.
struct ShapeView {
  std::string node;
  std::string which;            // "knots" (a Curve), "values" (a Segment), "shaper"
  float x0{0}, x1{1}, y0{-1}, y1{1};   // what the canvas shows
  bool logX{false};
  int held{-1};                 // the point being dragged; -1: none
  bool showB{false};            // a morphing Shaper: curve B shown and edited
  int heldBend{-1};             // the segment whose bend is being swept; -1: none
  ShapeConfirm confirm{ShapeConfirm::None};
  bool showVariance{true};      // a Segment's ghosts
  PulseTrain pulse;
};

// More points than this in a Segment or a Shaper: the window only looks.
constexpr std::size_t kMostEditablePoints = 512;

// The window opened on `node` (a CurveNode, a SegmentSource or a Shaper),
// reset and fitted; a log x for a Curve whose interp is logx or loglog.
// Another node's window is replaced. Any other node: nothing.
void open_shape (Session& s, std::string_view node);
void close_shape(Session& s);
// The window's title: "Shape — <node>".
std::string shape_title(const Session& s);
// The points of the curve shown, absolute: a Segment's rows at their running
// width from (0, 0). Empty while closed.
std::vector<Point> shape_points(const Session& s);
// True when the shape has more than kMostEditablePoints points; its words:
// "<n> points — too dense to edit; regenerate instead (read-only)".
bool shape_read_only(const Session& s);
std::string read_only_words(const Session& s);

// The point gestures. insert_point and move_point are steps of the gesture
// "shape:<node>" until end_gesture (an insert and the drag that follows it
// are one step): insert_point puts a point at `at` (held to the shape's
// limits) and holds it; move_point moves a point (held between its
// neighbours; with `slideTail` every later point moves by the same dx, each
// held to the same limits); moving it to where it is writes nothing.
// delete_point is a step of its own and takes one point, never below the
// type's least (a Segment one point, a Curve and a Shaper two). On a
// morphing Shaper an insert or a delete is made on both curves. Every
// function below that changes the record refuses a shape of more than
// kMostEditablePoints points with the read-only words in status.
void insert_point(Session& s, Point at);
void move_point  (Session& s, int point, Point to, bool slideTail);
void delete_point(Session& s, int point);

// The view: the wheel by `notches` about `about` (x, or y when `vertical`;
// a log x in log), a middle drag of `pixels` over a canvas of `canvas`
// pixels, Fit.
void zoom_shape(Session& s, float notches, bool vertical, Point about);
void pan_shape (Session& s, Vec2 pixels, Vec2 canvas);
void fit_shape (Session& s);
// The "log x" box: the axis in log or not, as it is, unfitted; a log axis
// never starts at or below 0 (then at 0.001).
void set_shape_log_x(Session& s, bool on);

// What the hand holds, with nothing written: a point pressed (held, as a
// drag of it begins), a segment's bend pressed (heldBend). A point or a
// segment the shape has not: nothing. let_go_shape lets go of both; the
// window calls end_gesture beside it when the button goes up.
void hold_point  (Session& s, int point);
void hold_bend   (Session& s, int segment);
void let_go_shape(Session& s);

// A Shaper's own. A segment's signed curvature: 0 straight or not bent,
// above 0 InverseExpo, below Expo, power 2^|c|. bend_segment sets it, held
// to -4.32..4.32, on both curves while it morphs, and holds the segment
// (heldBend); a step of "shape:<node>", so a sweep is one step; a segment
// never bent and swept to 0 is born straight, at Expo of power 1. The rest
// are steps of their own: reset_bend unbends a segment on both curves.
float segment_curvature(const Session& s, int segment);
void bend_segment(Session& s, int segment, float curvature);
void reset_bend  (Session& s, int segment);
void clear_bends (Session& s);                           // every segment of both curves
std::vector<std::string> shaper_presets();               // bow, reed1, reed2, lip, jet, hard, sine, saw, triangle
void shaper_preset(Session& s, std::string_view name);   // the curve shown; with morph the other a copy
void clear_shaper (Session& s);                          // the identity, on both curves while it morphs
void add_morph    (Session& s);                          // curve B a copy of A, B shown
void remove_morph (Session& s);                          // the curve shown kept as A, then no B
void show_curve   (Session& s, bool curveB);
// A confirm box: asked, then answered (yes: its edit is made).
void ask_shape_confirm   (Session& s, ShapeConfirm what);
void answer_shape_confirm(Session& s, bool yes);

// The Segment's own: the train's points replace the shape and its time mode
// becomes samples, in one step.
void make_pulse_train(Session& s, const PulseTrain& train);
// The same with a new seed drawn from session.seeds (kept in the train's
// fields, as "Reuse seed" then reuses it).
void make_pulse_train_new_seed(Session& s, PulseTrain train);
std::vector<Point> pulse_train_points(const PulseTrain& train);
// The generator's fields as typed, and the "Show variance" box: the window's
// own, nothing written.
void set_pulse_train(Session& s, const PulseTrain& train);
void show_variance  (Session& s, bool on);

// What the window draws beside the points, asked of the engine: values at
// the xs the window gives, or empty with the reason in words.
struct ShapeTrace {
  std::vector<float> ys;
  std::string why;
};
ShapeTrace shape_curve(const Session& s, std::span<const float> xs);   // the curve shown
ShapeTrace other_curve(const Session& s, std::span<const float> xs);   // a morphing Shaper's other, its ghost
ShapeTrace blend_curve(const Session& s, std::span<const float> xs);   // at the morph pin, when above 0.001
// The words under a drawing of `n` that stands each of `pins` a wire feeds
// at the pin's default: for each such pin a line "drawn with '<pin>' at its
// default: '<pin>' is fed by a wire: its value is known only in a render";
// empty when none of them is wired. The shape window and the panel's
// previews both say theirs through it.
std::string wired_default_words(const Node& n, std::initializer_list<const char*> pins);
// A Segment's passes over `points` times, at an amplitude of 1 so they lie
// over its points: the pass itself, and while Show variance is on and a
// varPct pin holds a number above 0, three other draws. `why` says when a
// wired `width` or `gap` stands at its default, and when a wired varPct
// leaves the other draws out.
// `length` is the first pass's length, `lengths` each pass's, in the unit
// its rows are in: seconds when `seconds`, else samples.
struct SegmentTraces {
  std::vector<std::vector<float>> passes;
  float length{0};
  std::vector<float> lengths;
  bool seconds{false};
  std::string why;
};
SegmentTraces segment_traces(const Session& s, int points);

}  // namespace mforce::ui
