# The editor, slice 6: shape (report R36)

2026-12-02, refactor session XXIX. The page: `docs/architecture/editor-slice6.md`,
signed 2026-12-02 ("Yes, curves only. ... slice 6 signed."), its ruling 11
changed by you; its section 7 holds the forty rulings made while building.
What it restores is row 6 of `docs/architecture/editor-parity.md`, the
last. Base `68d3c841`; commits `7a0ff65a` (the engine's part), `6f58bb56`
and `b22b37e6` (the control), `dddba848` (the panel), `e6cc19e2` (the
shape window), `afc21f0d` (the crash log), `cee51b97` (the strips and the
two windows), fix wave `96845f3d`. Fable 5.2 ruled on what the first step
found, wrote the briefs, read each report, looked at the pictures and
committed; five Opus 5.5 executors built it, one after another as each
one's context filled; a sixth Opus 5.5 agent reviewed the whole range and
a seventh checked the parity list line by line.

The session began with your three notes on slice 4 (R32), built the day
before and confirmed by you with the signature: the report's part for
those is section 10 of `2026-11-24-editor-slice4.md`.

## 1. What is on your desk

Build, then from the repository root:

```
cmake --build build --config Release --parallel
build\editor\ui_app\Release\mforce_editor.exe patches\library\winds\oboe1.json
```

REVIEW R36 has the list of what to try. What slice 6 added:

- **Tables in the panel**: a node's columns and tables, a cell typed, a
  row added and removed.
- **The Envelope**: the preset box and Apply, the stage table (drag a
  cell), and a plot of the envelope as it runs over a note of the
  keyboard's length.
- **The Curve**: its panel is its editor (mode, interp, knots or
  expression rows, the plot).
- **The Segment and the Shaper**: a preview and point rows each.
- **The shape editor**: double-click a Curve's, a Segment's or a Shaper's
  preview. Click to add a point, drag to move, right-click to delete,
  wheel to zoom, middle button to pan; a Shaper's bent segments, presets
  and morph; a Segment's pulse-train generator.
- **Partials and formant strips** among the waveforms, and the Scrub
  slider.
- **Edit > Parameter mapping...**: what the note drives, directly or
  through curves.
- **File > Audition...**: step through a folder of WAVs and save the
  patch behind one.
- **A crash log** in `%APPDATA%\MForce\`.

With this slice nothing of the old editor is left to restore: every line
of the parity list reads done, changed with its ruling, deleted, dropped
or never there (its section A10).

## 2. The shape

**A shape is pairs, in the record.** The old editor edited a Shaper's
curve as a flat list of numbers, and deleting one turned every later x
into a y. The record now has edits that take and give whole pairs, and
each keeps its shape's rules itself:

```cpp
// engine/patch/include/mforce/patch/shape_edit.h
struct Point { float x{0}, y{0}; };
std::vector<Point> points_of(const Patch&, std::string_view node, std::string_view which);   // a Curve's knots, a Segment's rows
Change set_points(Patch&, std::string_view node, std::string_view which, const std::vector<Point>& points);

struct ShaperShape { std::vector<Point> a, b; std::vector<Bend> bendsA, bendsB; };
ShaperShape shaper_shape(const Patch&, std::string_view node);
Change set_shaper_shape(Patch&, std::string_view node, const ShaperShape& shape);
```

The page had one `set_points` for all three. Step 1 found a Shaper could
not be done that way: its two curves must have as many points, and each
has a bend for each segment, so an insert on one curve alone leaves the
patch unbuildable. A Shaper's shape is therefore set whole.

**A preview asks the engine.** Every plot, strip and overlay is the
answer of the engine object the build would make of the node:

```cpp
// engine/patch/include/mforce/patch/preview.h
using Pins = std::map<std::string, float>;   // a pin's value by name, where the caller knows what the record does not
std::vector<float> curve_values(const Patch&, std::string_view node, std::span<const float> xs, const Pins& pins = Pins());
EnvelopeRun envelope_shape(const Patch&, std::string_view node, int points, float seconds, const Pins& pins = Pins());
SegmentPass segment_shape(const Patch&, std::string_view node, int points, int draw = 0, const Pins& pins = Pins());
std::vector<PartialLevel> partial_levels(const Patch&, std::string_view node, const Pins& pins = Pins());
std::vector<float> formant_gains(const Patch&, std::string_view node, std::span<const float> hz, const Pins& pins = Pins());
```

Before, the page's signatures took the node alone:

```cpp
std::vector<float> envelope_shape(const Node&, int points);      // no note length, no rate
```

An envelope's shape depends on how long the note is and at what rate it
runs, and a formant sequence blends other nodes, so the functions take
the patch, and a value for any pin the caller knows better than the
record (a Shaper's curve A alone is `{{"morph", 0}}`; the scrubber gives
the envelopes' values at a moment of the render). The names: `Pins`
because it is pins by name; `curve_values`, `envelope_shape` and the rest
say what is asked, not how.

One engine file outside `patch` changed, which the page had not listed. No
engine method gave a partial's level, and copying the arithmetic into a
preview is what the page's ruling 2 forbids. So `Partials` answers it
itself, and its own cache and sum are built from the same helpers:

```cpp
// engine/source/include/mforce/source/additive/partials.h
Level partial_level(int i, float multE, float amplE, float roE) const;
```

The null gate, the allocation gate and the comp gate ended where they
began, and `mforce_cli.exe` was byte for byte the same from that step to
the last.

**One gesture, one Undo, one rebuild.** A dragged cell or point changes
the record every frame, so the plot follows the hand, and the keys'
player is rebuilt once, when the drag ends:

```cpp
// before: every structural edit rebuilt the player at once (about 30 ms, 60 times a second in a drag)
// after, from a cell being dragged:
edit_cell(session, node, "endVal", row, value);   // each frame: a step of the gesture "cell:<node>.endVal.<row>"
end_gesture(session);                              // at the release: the sound follows, once
```

The rule is kept at the one door every edit goes through
(`ui_control/src/stepping.h`): a step of a gesture named `cell:` or
`shape:` leaves the player alone and marks the session as behind; any
other step, Undo, Redo, an open, a new patch or Generate makes the sound
follow first. So nothing can leave the player behind the record.

**The shape editor is data and functions.** The old one was a single
function of about 930 lines with its state in file-level variables. Here
the state is `Session::shape` (which node, the view, what is held, which
box waits) and each gesture is a function of `ui_control/shapes.h` with a
test that needs no window; `ShapeWindow` draws and reports what the hand
did, in four files of under 300 lines.

**Audition moves, never deletes.** The old Delete removed a saved patch
from disk. Here it is a rename into `patches/old/` under a free name, or
nothing; nothing under `editor/` removes a file.

**The crash log is a record and a writer.** What the program knew when
it died is plain data in `ui_model` with its text and its appending,
tested on records made by hand; `ui_app` holds the Windows code that
fills one (section 9.1).

## 3. The steps

| Step | What | Commit | Executor |
|---|---|---|---|
| 1 | The page against the code, two probes, the counts (read only) | – | first |
| 2 | The engine: shape edits, a new node's rows, the previews | `7a0ff65a` | first |
| 3 | The control: the gesture rule, tables, shapes | `6f58bb56` | first |
| 3b | The control: part strips and the scrubber, the mapping, audition | `b22b37e6` | second |
| 4 | The panel | `dddba848` | second |
| 5 | The shape editor window | `e6cc19e2` | third |
| 7 | The crash log | `afc21f0d` | third |
| 6 | The strips, the mapping window, the audition window | `cee51b97` | fourth |
| – | The review and the parity check, side by side | – | two more |
| – | The fix wave | `96845f3d` | fifth |

## 4. What was proven, and what no gate proves

`python tools/gates.py`: all pass at every step and at the close.
19,284 checks (17,336 at the base); the null gate, the allocation gate
and the comp gate pass, and no measured patch renders differently.

- **The engine's edits**: every measured Curve, Segment and Shaper goes
  through its edit and comes back the same; after an insert and a delete
  on a morphing Shaper with bends the patch still builds; each refusal by
  its sentence. Each preview against the engine object asked directly.
- **The control**: a cell dragged over five frames is one step of the
  history, the same player through the drag and another after it; the
  sound caught up on every other road; every table function leaves one
  row count, knots in order, a Shaper the engine builds.
- **Every gesture** in the panel, the shape window, the strips, the
  mapping and the audition windows runs under a test that moves the mouse
  or presses the key, found by name, and asserts afterwards what must
  still hold. Each new handler was switched off once and its test failed.
- **Audition's files**: its tests work in folders they make and compare
  every file afterwards, bytes included.
- **The crash log at real faults**, by hand, into a scratch file: a read
  through a null pointer on the main thread and on a second thread, a
  throw nobody caught (the stack names the function that threw, not
  `main`'s catch), and a refusal the editor catches itself, which wrote
  nothing. The logs are under `renders/scratch/ed6/fix/`.
- **Two probes** in step 1 settled what reading could only suppose: an
  Envelope's `sustainLevel` beside a stage table does nothing at the
  build, and an ExplicitPartials' `evolve` does nothing at the build.

What no gate proves:

- **Your hand at the window.** The gesture tests move a headless mouse;
  nobody has dragged a real one in slice 6. The shape window above all:
  it has the most gestures.
- **The system's folder picker** (Audition's two Browse buttons): a
  test's dialogs answer with a folder; the real one was not opened.
- **Audition's sound**: a test runs the output and counts frames; nobody
  heard a WAV.
- **A crash in real use**, and the log's default place: the proofs sent
  it to a scratch file so nothing was written under `%APPDATA%`.

## 5. The meter, against slice 5's close

| Measure | Before | After |
|---|---|---|
| files | 679 | 749 |
| lines | 82,521 | 92,215 |
| files over the limit | 8 | 8 |
| functions over the limit | 50 | 50 |
| file-level mutable variables | 22 | 22 |
| duplicate blocks (reported, not gated) | 181 | 194 |
| include violations | 0 | 0 |

Nothing under `editor/` is in the baseline; no engine file gained or
raised an entry, and one fell (`partial_value_impl`, 124 lines to 122).
The editor is 16,942 lines of code and 9,746 of tests (11,225 and 6,621
at slice 5's close, with the R32 wave's few hundred between); its
largest file is 355 lines. The engine gained about 1,300 lines, all in
`patch` but for the query in `partials.h`.

The meter's own report could not be run on this tree until the fix wave
mended it (section 8).

## 6. Decisions the session made

The far-reaching ones are in REVIEW R36 for you. These are the others,
each reversible, each in the page's section 7 by its number:

- **The engine gained one more thing than you signed**: `partial_level`
  on `Partials` (ruling 4). It is in REVIEW, because it is an interface
  of the engine.
- **A Shaper's shape is set whole** and `set_shaper_shape` refuses a
  curve out of order where it had sorted (rulings 5, 34). In REVIEW with
  the one above.
- **A new Envelope and a new Curve keep the ADSR and the two knots**;
  every other type starts with its engine object's rows (ruling 7).
- **Evolve off is kept by the editor** (ruling 13): the build does not
  mirror an ExplicitPartials' columns, so `evolve` only means something
  while editing.
- **`sustainLevel` is not a number on an Envelope's panel** (ruling 20):
  beside a stage table it does nothing at the build.
- **The mapping lists a Curve's target, not the Curve's own input**
  (ruling 14): 3 rows on the oboe, where I had told you about 5.
- **In seconds mode the stage table's first column is "Secs" and drags
  to 99** (ruling 21); the old said "Pct" and stopped at 1.
- **A Curve's typed x is held above 0 only on a log curve** (ruling 31),
  so the pianos' knots at x = 0 are left alone.
- **Clear overrides clears both curves' bends** (ruling 24).
- **A Segment's pass is drawn at amplitude 1 in the shape window**, so it
  lies on its points; the panel's preview shows the node as it sounds.
- **The stage table and the expression rows scroll sideways** in a
  narrow panel; drag the panel's edge wider to see them whole.
- **Words wherever a drawing stands a wired pin at its default**
  (ruling 36).
- **Audition**: plays both channels; a patch opened ends it; a name
  cannot leave the Target; Auto-advance starts on; the box that retires
  a patch says "Move ... to ..." because nothing is deleted.
- **The crash log's proof options** (`--crash-test`, with the
  environment variable `MFORCE_EDITOR_CRASH_LOG` naming where the log
  goes) exist only to prove the log at a real fault.
- **Seven differences from the old editor** the parity check found,
  left as built (ruling 39).

## 7. Debt, booked in CLEANUP

Rows 210 to 222: the structure meter reading `= {}` as a variable; what
the crash log does not catch (a `std::terminate`, a stack overflow, a
throw before the guard); the picture and proof options, seven more of
them;
tooltips and hover readouts under no test; the settings a node works out
from its rows (`sustainLevel`, `maxPartials`, and now `evolve`, which the
build ignores); a plain sound's take holding no node strips, so the
scrubber has nothing there; the two limits on a Segment's value; the
retire's one untested branch; a held drag followed by another edit
rebuilding the player twice; `partial_levels` leaving out an expand
rule's per-note expansion; a test program run from another folder
crashing where its patches are missing; the duplicate count; the looks
and words decided here.

## 8. The review

One independent review of the whole range, and the parity check beside
it. **No Major.** Three Minor, all mended in the fix wave with a test
that fails without the mend:

1. **After Undo in the middle of a shape drag, the held point named
   another point**, and the next mouse move dragged it. Undo and Redo
   now let go of what the window holds.
2. **A wired pin drawn at its default with no words**: a Segment's
   `width` on `piano_seg`, the panel's two previews. Now every such
   drawing says so.
3. **Audition's Save could write outside the Target**: a typed name with
   a drive prefix ("C:take") makes the filesystem's path join drop the
   folder. A name that holds ':' or would leave the Target is refused.

Four Notes: `set_shaper_shape` sorted each curve on its own and left the
bends behind (now it refuses an unordered curve); a row typed in a
Segment re-limited every row (now only the row touched); two kinds of
crash are not logged (booked); a label drawn over another (mended).

The parity check: all 43 lines done, one part dropped by the page
(Revert). Four gestures had no test that moved the mouse; they have one
now.

Three things of mine went into the same wave. The crash log kept its
path in a process environment variable, because Windows hands the handler
nothing and the editor may have no file-level variable: a global by
another name. Now the handler works the path out itself and the variable
only redirects it. The structure meter's report mode had stopped working:
it hands every file to the duplicate detector on one command line, and
the tree passed Windows' limit; only its gate mode is in the gates, so
nothing had said so. And two labels were drawn over others.

Sound, by the review: the change in `partials.h` multiplies in the same
order with the same expressions and allocates nothing; the fill code
moved out of `build_graph.cpp` gives the same constants in the same
order; the gesture rule holds on every road; a retire never names a file
it saw taken.

## 9. Lessons

### 9.1 An exception is found before it is unwound

The crash log records where a C++ exception was thrown, not where it was
caught. That is possible because Windows handles an exception in two
passes. In the first it walks the stack outwards from the throw asking
each frame "will you take this?"; nothing has been unwound yet, every
local is still alive, and the stack is exactly as it was at the throw.
Only when a frame says yes does the second pass run the destructors on
the way to it. A filter is code that runs in the first pass:

```cpp
// editor/ui_app/crash_handler.cpp
int run_logged(int (*body)(void* arg), void* arg) {
  __try {
    return body(arg);
  } __except (log_thrown(GetExceptionInformation())) {   // the filter: asked in the first pass
    return 1;                                            // never: the filter always lets the search go on
  }
}

LONG log_thrown(const EXCEPTION_POINTERS* p) {
  if (p && p->ExceptionRecord->ExceptionCode == kCppException) write_record(p);
  return EXCEPTION_CONTINUE_SEARCH;                      // "not mine": on to main's catch
}
```

`log_thrown` writes the log with the stack still whole and then answers
"not mine", so `main`'s ordinary `catch` takes the exception and shows
its box as before. An exception the editor catches itself lower down
never reaches the filter, because the first pass stops at the first
frame that says yes.

C# has the same thing in the language: `catch (Exception e) when
(Log(e))`. The `when` clause is a filter, it runs in the first pass, and
a `Log` that returns false is the idiom for "record it with the stack
intact, then let it go on". C++ itself has no such clause; `__try` and
`__except` are Windows' own, which is why they live in `ui_app`, the one
module allowed Windows code. The old editor took its stack in `main`'s
`catch`, in the second pass's wake, so every C++ crash it logged showed
`main`.

### 9.2 `const` on a member function

```cpp
// engine/source/include/mforce/source/additive/partials.h
Level partial_level(int i, float multE, float amplE, float roE) const {
  const float m = multiplier_at(i, multE);
  return {m, weight_at(i, amplE) * rolloff_gain(m, rolloff_at(roE))};
}
```

The `const` after the parameter list is a promise the compiler checks:
this function changes nothing in the object. It may be called on a
`const Partials&`, and inside it every member is read-only. C# has no
such mark on a class's method (a `readonly` member of a struct is the
nearest); there, "this query does not change the object" is a comment.
Here it is why a preview can ask a partial set for its levels without
any question of disturbing a render. The helpers it calls
(`multiplier_at`, `weight_at`, `rolloff_at`) are the ones the render's
cache and sum now call too, which is the point of the change: one
arithmetic, three callers. The alternative was a copy of four lines in
the preview, which is what the old strip had, under a comment saying
"same math the synth applies".

### 9.3 A function pointer and its `void*`

```cpp
int run_logged(int (*body)(void* arg), void* arg);       // the declaration
return run_logged(run_editor, &run);                     // the call, in main
```

`int (*body)(void* arg)` is a pointer to a function: C's way to pass
"what to call". It carries no data, so the data travels beside it as a
`void*`, a pointer to anything, which `body` turns back into what it
knows it is. Together the two are what a C# delegate is in one value (a
method and its target). The modern C++ way is a lambda or
`std::function`, which is what the rest of the editor uses; here the
plain pair is used on purpose, because a function holding `__try` may
hold no C++ object that needs unwinding, and a `std::function` is one.

The same lesson has a sharper edge in this slice. Windows calls the
fault filter with no `void*` at all, so the filter has nowhere to be
handed the log's path. The first version put the path in a process
environment variable to obey "no file-level variable": the letter of the
rule and not its point, since an environment variable is a global too.
The mend was to need no state: the filter works the path out when it
runs.

### 9.4 Mine, about the work

- **Step 1 paid again.** The page had been written from a line-by-line
  read of the old code, and the read-only first step still found twelve
  places it could not be built as written. Two of them changed an
  interface you had signed.
- **A probe beats a reading.** Whether `sustainLevel` does anything
  beside a stage table had been "inferred" for a week. Rendering two
  records that differ only in it took minutes and settled it.
- **An executor knows how full it is better than I do.** The token count
  I see for an agent ran well under what it reported, and the one that
  stopped before a step it could not finish was right. Five executors
  built this slice; each new one cost a reading-in, and each report
  written for the next reader made that cheap.
- **A tool that no gate runs is not known to work.** The meter's report
  mode had broken silently as the tree grew. It was found only because
  this report needed its numbers.
- **Pictures found what tests could not**: the stage table squashed
  into the panel, and a Segment's curve drawn half again above its own
  points.
