#pragma once
#include <cstddef>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>
#include "mforce/patch/preview.h"

namespace mforce::ui {

struct Session;

// The waveform strips of the last render, as plain data: how they are looked
// at, which there are, the least and greatest sample of each pixel column,
// and what each gesture does to the view. A view reports what the hand did
// (a notch of the wheel, a drag of so many pixels, a key) and draws; every
// amount is worked out here.

// A strip's left margin, holding its label and its plot's two values; the rest of its
// width is its plot, the width every amount below is reckoned in.
constexpr int kStripMargin = 45;
// The zoom the arrows reach, in samples per pixel column.
constexpr int kMostZoom = 4096;
// The note keys the strips take while the mouse is over them: `=` zooms in, `0` fits.
constexpr std::string_view kStripNoteKeys = "=0";

// How the strips are looked at. Not part of the patch; kept between renders.
struct WaveView {
  int  zoom{1};          // samples per pixel column: the arrows keep 1 to 4096, Fit may go above
  int  scroll{0};        // the first sample shown
  int  columns{1};       // 1 to 4
  bool envelopes{true};  // envelope strips shown
  bool fitted{false};    // the first fit has been made
  float scrub{0};        // the Scrub slider: where in the take (0 to 1) the partial sets are shown; 0 for none
};

// A strip popped out into a window of its own. Its number is never given to
// another in the session; its window is named by it.
struct PopOut {
  int         number{0};
  std::string node;      // empty for the Output
  WaveView    view;      // starts as the pane's
};

// One strip to draw: its words, whose signal, and where its samples are.
// `samples` is a view into the session's take (C#'s ReadOnlySpan<float>): it
// is good until the take is replaced, so a strip is made each frame and
// never kept.
struct Strip {
  std::string label;                 // "Output", or the node's id
  std::string node;                  // empty for the Output
  bool envelope{false};              // a node of the Envelope family
  std::span<const float> samples;    // empty for a node the take did not capture
};

// The strips the pane draws, in order: the Output (the take as one line),
// then each node the take captured that is not a Note's, in the patch's node
// order, envelopes left out while session.waves.envelopes is off. A node the
// patch no longer has gets none. With no take: the Output alone, with no
// samples. A plain sound's, Chords' and Drums' takes show the Output alone.
std::vector<Strip> strips_of(const Session& s);
// The strip a pop-out shows: `node`'s, an envelope whether or not the pane
// shows envelopes; the Output for an empty name; a node that is gone, or was
// not captured, a strip with no samples.
Strip strip_of(const Session& s, const std::string& node);

// The least and the greatest of a run of samples, or of a plot's values.
struct Extent { float lo{0}, hi{0}; };

// The tables `extents` reads from: for each strip of one take, the least and
// greatest of every 64 samples and of all of them. A table is made the first
// time a strip is asked for, and every table is dropped when another take is
// asked for. It holds numbers only: no view into the take. A view owns one.
class ExtentCache {
public:
  static constexpr int kBucket = 64;
  struct Table {
    std::size_t count{0};            // the samples it was made from
    Extent all;                      // of every finite sample; 0 and 0 with none
    std::vector<Extent> buckets;     // of samples [64k, 64k + 64)
  };
  // The table of the strip of `node` in take number `take` (session.takes),
  // made from `samples` when it has none or was made from another count.
  const Table& table(int take, const std::string& node, std::span<const float> samples);

private:
  int take_{-1};
  std::map<std::string, Table> tables_;
};

// Pixel columns of `strip`, take number `take`, from sample `scroll`, `zoom`
// samples each, into `into`: column c holds the least and the greatest of
// exactly samples [scroll + c * zoom, scroll + (c + 1) * zoom), the last one
// fewer where the take ends. Returns how many columns hold samples; the
// rest of `into` is left as it was.
int extents(const Strip& strip, int take, int zoom, int scroll, std::span<Extent> into, ExtentCache& cache);
// The values a strip's plot runs between, lo at its bottom and hi at its top;
// its margin names both. A signal's: its greatest size either side of zero,
// so zero is the middle. An envelope's: its own least and greatest, so it
// fills the plot and has no middle; one that never moves runs from zero to
// where it stays. A strip with no samples, or none further than 0.0001 from
// zero: -1 to 1. A sample that is no number, or no finite one, is left out.
Extent plot_range(const Strip& strip, int take, ExtentCache& cache);

// --- the view, over a take of `total` samples and a plot `plotWidth` wide ---
// The scroll put back within 0 and max_scroll: a view that zoomed out,
// changed its columns or outlived a longer take still shows samples. A view
// calls it each frame once it knows its plot's width.
void keep_inside(WaveView& v, int total, int plotWidth);
void zoom_in(WaveView& v);                         // halve, down to 1
void zoom_out(WaveView& v);                        // double, up to 4096; nothing from 4096 up
// The whole take in one plot's width: total / plotWidth samples a column, at
// least 1, with no upper limit; the scroll at the start. Nothing for an empty take.
void fit(WaveView& v, int total, int plotWidth);
// Fit, once in the view's life: when it has not been made and there is a
// take and a width.
void first_fit(WaveView& v, int total, int plotWidth);
// The furthest the scroll goes: max(0, total - plotWidth * zoom).
int  max_scroll(const WaveView& v, int total, int plotWidth);
void scroll_by(WaveView& v, int samples, int total, int plotWidth);   // kept within 0 and max_scroll
void scroll_to(WaveView& v, int sample, int total, int plotWidth);
// The wheel turned `notches` (a part of one too; positive away from the
// hand): a notch scrolls a tenth of the plot's samples, away to the left;
// with Ctrl, up halves the zoom and down doubles it.
void wheel(WaveView& v, float notches, bool ctrl, int total, int plotWidth);
// A left drag of `pixels` across: the samples under the mouse follow it.
void drag(WaveView& v, float pixels, int total, int plotWidth);
// The strips' keys while the mouse is over them: Left and Right scroll a
// tenth of a page (a page with Shift), Home and End go to the ends, ZoomIn
// (= and keypad +) halves the zoom, ZoomOut (- and keypad -) doubles it, Fit (0).
enum class WaveKey { Left, Right, Home, End, ZoomIn, ZoomOut, Fit };
void wave_key(WaveView& v, WaveKey key, bool shift, int total, int plotWidth);
void set_columns(WaveView& v, int columns);        // kept within 1 to 4
void show_envelopes(WaveView& v, bool shown);
void set_scrub(WaveView& v, float at);             // kept within 0 to 1

// --- the part strips: a partial set's levels and a formant's gains ---

// What a part strip draws, asked of the engine (patch/preview.h), with or
// without a take. Numbers only: no view into the take, so it may be kept.
//   Partials (a FullPartials, a SequencePartials, an ExplicitPartials): each
//     partial's multiplier and level.
//   Formant (a FormantPeaks, a FormantBands, a FormantSequence): its gain at
//     each frequency.
// A CompositePartials has none.
struct PartStrip {
  enum class Kind { Partials, Formant };
  std::string label;                  // the node's id; a FormantSequence whose blend is wired says it is shown at blend 0
  std::string node;
  Kind kind{Kind::Partials};
  std::vector<PartialLevel> levels;   // Partials: with multEnv, amplEnv and roEnv at 0 (part_strips_at: as at the scrub)
  std::vector<PartialLevel> evolved;  // Partials: with them at 1, when a multiplier or a level differs; else empty
  std::vector<float> hz;              // Formant: the frequencies, log-spaced from 20 Hz to 20 kHz
  std::vector<float> gains;           // Formant: the gain at each
  std::string why;                    // part_strips_at: why the set has nothing at the scrub; else empty
};
// The fewest frequencies a formant strip is asked at, however narrow its plot.
constexpr int kLeastFormantPoints = 64;

// Every partial set and formant of the patch, in its node order: a formant at
// `formantPoints` frequencies (at least kLeastFormantPoints, one a plot
// column is the view's ask). A FormantSequence whose blend is wired is shown
// at blend 0.
std::vector<PartStrip> part_strips(const Session& s, int formantPoints);
// The partial sets as they stood at `at` (0 to 1) of the take: each of
// multEnv, amplEnv and roEnv is the number it holds, or, wired, the sample of
// its feed's strip in the take at that place, kept within 0 and 1 (voices
// summed may pass 1). A set with a wired pin whose feed has no strip there
// (no take, a take that captured nothing, a node made since) has no levels
// and says why. At 0 (or below): none at all. Formants are not in it.
std::vector<PartStrip> part_strips_at(const Session& s, float at);

// One strip of the pane in the order the pane draws them: the Output, then
// each node in the patch's order, as a signal strip (an index into
// strips_of's list) or a part strip (an index into part_strips' list).
struct PaneStrip {
  bool part{false};
  std::size_t index{0};
};
std::vector<PaneStrip> pane_order(const Session& s, std::span<const Strip> strips, std::span<const PartStrip> parts);

// The part strips kept between frames: made again only when the patch has
// changed (session.changes), the take was replaced (session.takes), the
// pane's scrub moved, or another count of frequencies is asked; else the
// lists last made. A view owns one.
class PartStripCache {
public:
  const std::vector<PartStrip>& strips(const Session& s, int formantPoints);     // part_strips
  const std::vector<PartStrip>& at_scrub(const Session& s, int formantPoints);   // part_strips_at the pane's scrub
  int made() const { return made_; }   // how many times the lists have been made

private:
  struct Key {
    int changes{-1}, takes{-1}, points{-1};
    float scrub{-1};
    bool operator==(const Key&) const = default;
  };
  void keep_up(const Session& s, int formantPoints);
  Key key_;
  std::vector<PartStrip> strips_, atScrub_;
  int made_{0};
};

// Pops `node`'s strip out (empty: the Output), its view starting as the
// pane's; the same strip may be popped out more than once.
void open_pop_out(Session& s, const std::string& node);
void close_pop_out(Session& s, int number);

// Whether the mouse was over the strips (the pane's or a pop-out's) this
// frame: the next frame, the strips have their keys, and the keyboard and the
// canvas leave those keys alone.
void set_over_strips(Session& s, bool over);

}  // namespace mforce::ui
