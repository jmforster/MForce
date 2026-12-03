# The editor, slice 6: shape

Status: **SIGNED by Matt 2026-12-02 ("Yes, curves only. ... slice 6
signed."): the fifteen rulings of section 4, the eleventh changed by him
(the mapping table lists only what a note's field drives directly or
through curves). BUILT 2026-12-02; section 7 says where the build
differs from the text above, and it wins.**
Parent: `editor.md` (signed 2026-11-23; its three rules, five modules and
limits hold here unchanged). This is the last slice. What it must restore
is row 6 of `editor-parity.md`, A1: about 40 lines of the list, about
2,810 lines of the old editor. The page was written after the old code
was read line by line for each of them, with its numbers, its words and
its own stated reasons (`renders/scratch/ed6/old_read.md`, 1,104 lines, by
a reader that changed nothing). Where the old editor did something odd,
section 4 says so and rules on it.

## 1. What you can do when it is done

1. **Edit a node's tables in the panel**: a column of numbers, or several
   side by side with one row count; a row added, a row removed.
2. **The Envelope**: its stage table, the preset box with Apply, and a
   plot of its shape.
3. **The Curve**: the panel is its editor: points or expressions, the
   three interpolations, the table, the plot.
4. **The Segment and the Shaper**: their point rows and a preview of the
   shape each makes.
5. **The shape editor**: double-click a Curve's, a Segment's or a Shaper's
   preview for a window where you drag the points on a grid. The Shaper's
   curved segments, presets and morph (A and B); the Segment's pulse-train
   generator.
6. **The partials and formant strips** in the Waveforms tab, and the
   Scrub slider that shows the partials at a point of the render.
7. **Edit > Parameter mapping**: the table of what the note drives.
8. **File > Audition**: step through a folder of WAVs, save the patch
   behind one you like to a folder you choose.
9. **A crash log**, when the program dies.

## 2. The interfaces

### 2.1 A shape is points, in the record (`patch/edit.h`)

The old editor wrote a Shaper's curve as a flat list of numbers, so
removing one row turned every later x into a y. A Curve's knots, a
Shaper's curve and a Segment's (width, value) rows are all a list of
pairs, and the record gets one edit for them:

```cpp
struct Point { float x{0}, y{0}; };
// The node's shape as pairs: a CurveNode's knots, a Shaper's curve (A or
// B), a SegmentSource's (width, value) rows.
std::vector<Point> points_of(const Patch&, std::string_view node, std::string_view which);
// The whole shape at once. Knots and a Shaper's curve are kept in order
// of x (sorted here, as the old editor sorted on commit); a Shaper keeps
// at least two points; a Segment's time mode is pinned to what it was
// read as before its first width changes. Change::Structure.
Change set_points(Patch&, std::string_view node, std::string_view which, const std::vector<Point>& points);
```

`set_arrays` (it exists) stays for plain tables. `add_node` gives a new
node the rows its type really starts with (section 4, ruling 6).

### 2.2 A preview is the engine's own answer (one engine header)

The old previews called the engine's own curve and envelope code, and
where they did not (the Shaper's morph blend, the Segment's ghosts) they
drew something the render did not make. The editor's modules may not use
`source`, where that code lives. So the engine exports a few plain
functions that build the one node from the record, as the build does, and
ask it:

```cpp
// What a node's shape is, asked of the engine object the build would make of it.
std::vector<float> curve_values(const Node&, std::span<const float> xs);   // a CurveNode or a Shaper: y at each x
std::vector<float> envelope_shape(const Node&, int points);                // the stages, as the plot draws them
std::vector<float> segment_shape(const Node&, int points);                 // one pass of a SegmentSource
std::vector<float> partial_levels(const Node&, const std::map<std::string, float>& pins);   // a partial set's bars
std::vector<float> formant_gains(const Node&, std::span<const float> hz);  // a formant's gain at each frequency
```

They go in the engine module that already builds a node from the record
(step 1 says whether that is `patch` or `render`; either is within the
reach table as it stands). Nothing that renders changes.

### 2.3 Tables (`ui_control/tables.h`)

```cpp
// before: a table cannot be edited (the panel draws "<name>: N rows")
// after, from a cell being dragged:
edit_cell(session, node, "ampl1", row, value);   // each frame: the record changes and the plot follows
end_gesture(session);                             // at the release: one undo step, the player rebuilt once
```

```cpp
void edit_cell (Session&, std::string_view node, std::string_view column, std::size_t row, float v);
void add_row   (Session&, std::string_view node, std::string_view table);   // the old starting values for the new row
void remove_row(Session&, std::string_view node, std::string_view table, std::size_t row);
void apply_envelope_preset(Session&, std::string_view node, std::string_view preset);
void edit_points(Session&, std::string_view node, std::string_view which, const std::vector<Point>&);   // a row of a Curve, Segment or Shaper
```

### 2.4 The shape editor (`ui_control/shapes.h`)

The old one was a single function of about 930 lines with its state in
file-level variables. Here the state is plain data and each gesture a
function with a test:

```cpp
struct ShapeView {            // the window: which node, and how it is looked at
  std::string node, which;    // empty node: closed
  float x0{0}, x1{1}, y0{-1}, y1{1};   // what the canvas shows
  bool logX{false};
  int  held{-1};              // the point being dragged; -1: none
};
void open_shape   (Session&, std::string_view node);   // "Shape — <label>"; follows a rename; closes when its node goes
void close_shape  (Session&);
void insert_point (Session&, Point at);                // a left click on empty canvas
void move_point   (Session&, int point, Point to);     // a left drag; with Shift the tail slides with it
void delete_point (Session&, int point);               // a right click; never below the type's least
void zoom_shape   (Session&, float notches, bool vertical, Point about);
void pan_shape    (Session&, Vec2 pixels, Vec2 canvas);
void fit_shape    (Session&);
// The Shaper's own:
void bend_segment (Session&, int segment, float amount);   // a curved segment, and its reset
void clear_bends  (Session&);
void shaper_preset(Session&, std::string_view name);       // bow, reed1, reed2, lip, jet, hard, sine, saw, triangle
void clear_shaper (Session&);                              // to the identity
void add_morph(Session&);  void remove_morph(Session&);  void show_curve(Session&, std::string_view which);   // A | B
// The Segment's own:
struct PulseTrain { int pulses; float width, widthRamp, spacing, spacingRamp, peakEnd, varPct; bool bipolar; std::uint32_t seed; };
void make_pulse_train(Session&, const PulseTrain&);
```

One shape editor window, as before. Each drag is one undo step and the
sound follows at its release.

### 2.5 Partials, formants and the scrubber (`ui_control/waveforms.h`)

```cpp
// A strip that is bars or a gain curve, not samples: a partial set's
// levels or a formant's gains, from partial_levels and formant_gains.
struct PartStrip { std::string label, node; enum class Kind { Partials, Formant } kind; std::vector<float> values; };
std::vector<PartStrip> part_strips(const Session&);     // every partial set and formant of the patch, with or without a take
// The partial sets as they stood at `at` (0 to 1) of the take: each pin's
// value read from the take's strip of the node that feeds it, a pin that
// holds a number read as that number.
std::vector<PartStrip> part_strips_at(const Session&, float at);
```

`WaveView` gains `float scrub{0}`.

### 2.6 The mapping table, audition, the crash log

```cpp
// ui_control/mapping.h
struct MappingRow { std::string target, kind, drivenBy, shape; };   // "Target | Kind | Driven by | Shape"
std::vector<MappingRow> mapping(const Patch&);

// ui_control/audition.h
struct Audition {
  bool open{false};
  std::string source, target;            // folders; each remembered between runs
  std::vector<std::string> wavs;         // the source's, sorted
  int at{-1};                            // which is playing; -1: none
  bool repeat{false}, autoAdvance{false};
  std::vector<std::string> saved;        // the target's patches
};
void open_audition(Session&);  void close_audition(Session&);     // closing stops its sound
void set_audition_source(Session&, const std::string& folder);
void set_audition_target(Session&, const std::string& folder);
void play_variant(Session&, int which);  void next_variant(Session&);  void previous_variant(Session&);
void save_variant(Session&, const std::string& name, bool overwrite);   // copies <variant>.patch.json into the target
void retire_saved(Session&, const std::string& file);                    // section 4, ruling 4
void tick_audition(Session&);                                            // once a frame: repeat, or advance, when one ends

// ui_views/file_dialogs.h, added
virtual std::string pick_folder(FileKind) = 0;
```

A WAV is read into a `Take` and played on the Playback line through
`TakeSound`, which resamples it to the output's rate.

The crash log is `ui_app`'s (Windows code is allowed only there): a
handler for a fault and for an exception nobody caught, writing the kind
of fault, its address, the function and the stack to
`%APPDATA%\MForce\mforce_editor_crash.log`.

### 2.7 The views

- `PropertiesPanel`: a column, a table, the Envelope (preset, stages,
  plot), the Curve as its own editor, the Segment's and the Shaper's
  point rows and previews.
- `ShapeWindow` (new): the toolbar, the grid with its labels, the curve
  the engine makes over the grey skeleton being edited, the points, every
  gesture of 2.4, the confirm boxes.
- `WaveformsView`: the part strips and the Scrub slider.
- `MappingWindow` and `AuditionWindow` (new), opened from Edit and File.
- `HeadlessEditor` learns a drag with Shift held, a drag of the right
  button and of the middle button, and the wheel with Shift. A test's
  `FileDialogs` answers `pick_folder` with a folder the test made. Every
  gesture gets a test that moves the mouse or presses the key, found by
  name, checking what must still hold afterwards, with its handler
  switched off once to see the test fail.

## 3. Steps

1. **Read, probe and count** (read only): this page against today's
   code, block by block; two probes the read left open (what the build
   does with an Envelope's `sustainLevel` beside its stages; what it does
   with an ExplicitPartials' second columns while "evolve" is off); which
   measured patches, if any, hold a shape that breaks a rule of 2.1.
2. **The record and the previews** (engine): `points_of`, `set_points`,
   the starting rows, the five preview functions.
3. **The control**: tables, shapes, the part strips and the scrubber,
   the mapping, audition.
4. **The panel**: tables, the Envelope, the Curve, the Segment and Shaper
   rows and previews.
5. **The shape editor window.**
6. **The part strips and the scrubber; the mapping window; the audition
   window.**
7. **The crash log.**
8. **Review, fix wave, the parity check and its wave, report, on your
   desk.**

Two executors, the hand-over planned after step 4.

## 4. The rulings the signature accepts

The first five change what you see, hear or keep most.

1. **A table or a shape dragged is heard when you let go.** While you
   drag, the record changes and the plot follows your hand; at the
   release it is one undo step and the keys' player is rebuilt once
   (about 30 ms; a note sounding then is cut, as after any edit of the
   patch's structure today). The old editor wrote into its own copy every
   frame and you heard the change at the next note. Hearing it during the
   drag would need the engine to take a table while it plays, which is
   engine work this slice does not do.
2. **A preview shows what renders.** Every plot, preview and strip asks
   the engine object built from the node (2.2). That mends four old
   previews that did not: the Shaper's, which ignored its curved segments
   and its morph; the morph blend, whose arithmetic was not the engine's;
   the Curve's plot, which was not drawn at all when the first knot sat at
   x = 0 (six velocity curves in the three pianos, which therefore could
   not open the shape editor); and the Segment's ghosts, which read a
   stale number when their pin was wired. Where a pin is wired and its
   value cannot be known without a render, the ghost or blend is not
   drawn, and the window says so.
3. **The Shaper's curve is point rows in the panel**, like the Segment's.
   The old panel showed it as one flat list of numbers with a delete that
   removed one number, turning every later x into a y: the very fault its
   own Segment code had been mended for ("the generic per-float delete
   shifted the tail by one, turning widths into values").
4. **Audition never deletes a file.** The old Delete in the saved list
   removed the file from disk for good, after Enter. Your rule for the
   patches tree is that a rejected patch is moved to `patches/old/`,
   never deleted. So here Delete, then Enter, MOVES the file to
   `patches/old/` and the status says where it went. The old default
   target folder, `patches/curated`, no longer exists: there is no
   default, and Save waits until you have chosen a target (it is
   remembered).
5. **The crash log goes to `%APPDATA%\MForce\`**, not the folder the
   program was started in (which is the repository's root: the design's
   rule is that the editor writes nothing there). It holds the stack
   where the fault or the throw happened; the old one's stack for a C++
   exception was taken after the stack had unwound.
6. **A new node starts with the rows its type really has.** Today only
   the Envelope and the Curve do. A new ExplicitPartials shows "0 rows"
   while its build plays sixteen partials, and one "Add row" would
   replace the sixteen with one. `add_node` gives every type the rows its
   engine object starts with, as the old editor did. This is a change to
   the engine's `patch` module; it changes what a NEW node holds, never a
   file.
7. **The rules of a shape are kept by its edit, not by the file's
   reader.** `set_points` sorts knots, keeps a Shaper's two points and
   pins a Segment's time mode before its first width changes (the old
   panel lacked that guard and the shape editor had it: "an edit that
   pushed the first width under 1.0 ... silently flipped the whole shape
   to seconds — heard as silence"). `check()` does not change: a file
   that breaks a rule opens, as before, and step 1 says whether any
   measured file does.
8. **A typed cell is held to its column's declared range, as before**; a
   Segment's widths are left free, as before; a cell you do not touch is
   left as the file has it (91 formant gains in the cello and the viola
   sit above their declared 0 to 1, and stay there).
9. **In the shape editor a click selects a point without moving it**, and
   nothing is written until it moves. The old one jumped the point to the
   cursor and wrote on every frame the button was down.
10. **Revert goes; Undo does its work.** The old one-step Revert existed
    because, in its own words, the editor had no undo stack. The presets,
    Clear overrides and Clear to identity stay, with their confirm boxes.
11. **The mapping table lists only what a note's field drives directly
    or through curves** (Matt, 2026-12-02: "Yes, curves only."). A pin is
    a row when what feeds it is a field of the note, with nothing between
    them or with Curve nodes alone between them; a setting's pin by the
    same rule. The page as proposed kept the old rule and asked. That
    rule listed every pin whose signal came from the note through
    anything, up to six nodes back: run again on today's files by the
    reader it gave 508 rows over the measured patches, 19 on the oboe,
    about half of them through a node that is not a curve, which says
    only that a pin is somewhere downstream of the note.
12. **Audition plays a WAV at its own rate** (the old one played every
    file at the sound card's), on the line Play uses: the transport's
    Stop or Play ends the audition (in the old one, as its code reads, it
    made the audition skip to the next file).
13. **The partials and formant strips are drawn with or without a
    render**, as before, from the node as it stands. Under the Scrub
    slider a pin that holds a number reads as that number (the old one
    read 0). The formant strip does not follow the scrubber (the old one
    captured its snapshots and never used them).
14. **The engine gains** the points edit, the starting rows and the five
    preview functions, and nothing that renders changes.
15. **For tests**: a folder picker beside the file dialogs; WAVs and
    patches in folders the test makes; no test moves or writes a file
    outside those. The crash log's writing is tested on a fault record
    made by hand; no test crashes the test program.

## 5. After this slice

Nothing of the old editor is left to restore. By your words of
2026-11-23 the refactor is then done, the pause for outside eyes on the
code follows, and features resume on your word.

## 6. For the C# reader

`struct Point { float x{0}, y{0}; };` and `std::vector<Point>` in place of
two parallel lists of numbers is the idea to notice. The record stores a
Curve's knots as two columns, `x` and `y`, because that is how the file
has them and how the engine reads them. An editor that edits the columns
directly can leave them out of step: delete a row from one and not the
other, sort one and not the other. The old Shaper panel did exactly
that. `points_of` and `set_points` are the only way the editor touches a
shape, and they take and give whole pairs, so a pair cannot be split. In
C# this is a `List<(float x, float y)>` over two `float[]`: the type
makes the mistake impossible to write, where a comment would only ask
you not to make it.

## 7. What the build changed (2026-12-02)

Step 1 read this page against the code before any brief was written and
found twelve places where it could not be built as written and sixteen
questions it did not answer. Each was ruled on then (1 to 33), and seven
more at the review and the parity check (34 to 40). Ruling 4 amends
section 4's ruling 14, rulings 5 and 34 amend section 2.1, ruling 1
replaces section 2.2's signatures. Step 1's report is
`renders/scratch/ed6/s1/report.md` ("S1"); the slice's report is
`docs/autonomy/refactor/reports/2026-12-02-editor-slice6.md`.

**The engine**

1. **The previews live in `patch`, take the patch and the node's name,
   and a value for any pin by name** (`patch/preview.h`; `Pins`). The
   node is built as the build builds it, alone, with the nodes its slots
   name. A pin stands at the value given, else at the number the record
   holds, else (wired) at its declared default. The patch gives the rate.
2. **`envelope_shape` is the envelope run** over a note held for the
   seconds given, as a render has it (time mode, clamps, `timeScale`,
   `minValue` and `maxValue`), and says how long the run is.
3. **`segment_shape` is one pass at the patch's rate** and says how long
   it is in the rows' unit; another draw of its randomness is the node
   built with another seed, as a MultiplexSource changes a clone's.
4. **The partial set answers its own level.** `Partials` gained
   `partial_level`, a read-only query its own cache and sum are now built
   from, so a partial's level is written once (`additive/partials.h`).
   This is one engine file more than ruling 14 listed. The null,
   allocation and comp gates ended where they began.
5. **A Shaper's shape is set whole**: `shaper_shape` and
   `set_shaper_shape` over `ShaperShape` (two curves and a bend for each
   segment), beside `points_of` and `set_points` for a Curve's knots and
   a Segment's rows. They are in `patch/shape_edit.h`.
6. **`set_points` keeps** a Curve's knots in order of x, every coordinate
   finite, a Segment's widths at 0 or more and, whenever its time mode is
   auto, the mode written as what the rows read as before the edit (on
   every such edit, as the old shape editor did). The fewest points are
   the gestures' to keep, but for the Shaper's two.
7. **A new node's rows**: an Envelope and a CurveNode keep the ADSR and
   the two knots; every other type takes what its engine object starts
   with (four types start with rows: Shaper, ExplicitPartials,
   LayeredRedNoiseSource, TargetEvolution).
8. **The Envelope's preset is one edit** (`envelope_presets`,
   `set_envelope_preset`): the eight stage columns and the time mode.
9. **`check()` did not change**, and no file is read or written
   differently.

**The control**

10. **One gesture, one engine edit a frame, one rebuild.** A step under a
    gesture named `cell:` or `shape:` leaves the keys' player as it is;
    `end_gesture` rebuilds it once; any other step, Undo, Redo, an open,
    a new patch or Generate makes a held-back sound follow first.
    `Session::changes` counts the record's changes for a view that keeps
    a plot or a strip.
11. **Order is not disturbed under the hand.** A typed cell applies when
    it is committed; a dragged point is held between its neighbours.
12. **Expression rows are put in order of `exprX` by the control** at the
    commit; the first switch to expressions seeds one row.
13. **Evolve off is kept by the control.** The build does not mirror an
    ExplicitPartials' first columns into its second (S1's probe), so the
    editor does, in the same edit.
14. **The mapping** (section 4's ruling 11 as signed): a Curve's own
    input is not a row; the row of the pin it feeds names it. 210 rows
    over the measured set, 3 on oboe1.
15. **The scrubber**: a pin that holds a number reads as that number; a
    wired pin reads the take's strip of its feed, held to 0..1; with no
    such strip the set has nothing at the scrub and says so.
16. **Part strips**: a partial set's multipliers and levels with the
    envelopes at 0 and, when they differ, at 1; a formant's gains. No
    strip for a CompositePartials and no pop-out, as before.
17. **Audition**: its WAV is a take of its own; the transport's Stop,
    Play and Generate, and an open, end it without an advance; a retired
    patch is moved by a rename under the first free name, or not at all.
18. **Folders remembered**: `FileDialogs` gained `pick_folder` and the
    folder remembered for a kind.
19. **State**: the shape window, the audition and whether the mapping
    window is open are members of `Session`, and so is what each confirm
    box waits on.

**The views**

20. **On an Envelope the panel does not draw `sustainLevel` as a
    number.** Beside a stage table it does nothing at the build (S1's
    probe); the panel says it is the stage table's.
21. **The Envelope's cells keep the old drag ranges**, but in seconds
    mode the first column is headed "Secs" and drags to 99. The preset
    box starts on ADSR and its choice is the panel's.
22. **The Shaper in the panel** is the point rows of curve A and, while
    it morphs, of curve B; the bends are the shape window's.
23. **The Curve's plot** is sampled along its own axis and drawn whatever
    its first x.
24. **In the shape window** a Segment's y is held to -1..1; a tail slid
    with Shift is held to what a plain drag is held to; Clear overrides
    clears both curves' bends.
25. **Edit > Parameter mapping...** sits before "Restart audio".
26. **After Save in audition** the words go to the status line.
27. **`HeadlessEditor` takes the dialogs it is given.**

**The crash log**

28. **The record and its text are plain data in `ui_model`**, tested
    there; `ui_app` holds the Windows code that fills one.
29. **What is caught**: a fault on any thread, and a C++ exception nobody
    caught below `main`, with the stack at the throw. Not logged: a
    `std::terminate` and a stack overflow. Nothing is installed under
    `--frames`.
30. **`shobjidl.h` and `dbghelp.h` are "windows" needles** of the
    structure meter.

**While the briefs were written, and after the review**

31. **A Curve's typed x is held above 0 only on a log interp** (the six
    piano knots at x = 0 are left alone).
32. **Auto-advance starts on** (section 2.6 showed off).
33. **The control came in two steps.**
34. **`set_shaper_shape` refuses a curve that is not in order of x and
    sorts nothing**: a sort of each curve on its own left its bends on
    other segments.
35. **Undo and Redo let go of what the shape window holds.**
36. **Every drawing that stands a wired pin at its default says so.**
37. **A saved variant's name cannot hold ':' or leave the Target.**
38. **A row typed holds that row only**: a row not touched is left as the
    file has it (section 4's ruling 8).
39. **Left as built** (differences from the old editor the parity check
    found): the Curve's panel also draws its pins; a Segment's odd tail
    is not shown and the next edit writes it away; the mapping lists a
    node's pins before its driven settings; audition plays both
    channels; opening a patch ends a playing audition; a throw that is no
    `std::exception` is logged by its type's name.
40. **The crash log keeps no state**: the handler works its path out, and
    the environment variable `MFORCE_EDITOR_CRASH_LOG` only sends it
    elsewhere.
