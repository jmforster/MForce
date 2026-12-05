# Reading guide for an outside reviewer

For a C++ developer who has an afternoon and has not seen this code. It
says what MForce is, how to build it, where to start reading, what the
build and the tests hold true, and where the known debt is. Numbers were
measured on 2026-12-03; `python tools/structure/check.py` prints them
again.

The code was written by Claude Code, an AI coding agent, to designs Matt
Forster decided or signed. Matt's own background is design and
development in C# and Java, not C++. The question put to you is the one
he cannot answer himself: is this code you would be content to work in,
and if not, where is it wrong?

## 1. What it is

A C++20 platform for making sound and music, in three layers joined by
data:

- **Sound.** A graph of nodes (oscillators, filters, envelopes, physical
  models) in which any parameter can be fed by another node. A graph plus
  how it is played is a *patch*, a JSON file under `patches/`.
- **Music.** Value types for rhythm, pitch, melody and harmony, and
  algorithmic composition built from them.
- **Hosts.** `mforce_cli` renders and composes from the command line.
  `mforce_editor` is a node editor (Dear ImGui, imnodes, RtAudio) that
  edits a patch and plays it live.

It began as a port of a C# program. From October to December 2026 it went
through a refactor with no feature work: the engine was cut into modules
and the editor, which had been one file of 13,506 lines, was deleted and
written again. What you are reading is the result.

## 2. Build and run

Windows, Visual Studio 2022, CMake 3.20 or later, Python 3 with `lizard`.
`README.md` has the detail.

```
git clone --recurse-submodules <url>
cmake -S . -B build -G "Visual Studio 17 2022" -DMFORCE_SHELVED=ON
cmake --build build --config Release --parallel
python tools/gates.py
build\editor\ui_app\Release\mforce_editor.exe patches\library\winds\oboe1.json
```

A clean build takes ten to twelve minutes on four cores. Run everything
from the repo root.

## 3. Shape and size

749 C++ files, 92,215 lines, tests included. One folder per module, each
with `include/`, `src/` and `tests/`. "May use" is the whole list: the
build refuses anything else (section 5).

| Module | Does | May use | Source lines | Test lines |
|---|---|---|---|---|
| `engine/core` | The signal contract (`ValueSource`), pins, the node registry, shared DSP primitives | nothing | 2,400 | 1,100 |
| `engine/contract` | The types that cross from performance to sound | nothing | 160 | |
| `engine/util` | FFT and signal statistics | nothing | 130 | |
| `engine/source` | Every node type, one folder per family | core | 9,400 | 6,300 |
| `engine/patch` | A patch as plain data: records, the JSON codec, `check()`, edits, the graph build | core, source | 4,500 | 4,500 |
| `engine/render` | Instruments, voices, mixing, the live player, WAV | core, source, patch, contract | 2,700 | 7,000 |
| `engine/music` | The value types of music and their codecs | core | 4,100 | 300 |
| `engine/voicing` | How a chord symbol is voiced | core, music | 770 | 70 |
| `engine/compose` | Templates, strategies, figure builders | core, music, voicing | 7,700 | 620 |
| `engine/shelved` | Strategies kept but not built on; off unless `-DMFORCE_SHELVED=ON` | core, music, voicing, compose | 2,700 | 1,900 |
| `engine/perform` | A piece turned into performed notes | core, music, voicing, contract | 1,100 | 450 |
| `engine/play` | Performance and sound end to end, as one function | core, source, patch, render, music, perform, contract | 320 | 1,000 |
| `editor/ui_model` | The open patch, undo history, layout, recent files | patch | 1,500 | 1,200 |
| `editor/ui_audio` | The sound card, the callback, MIDI in | render, RtAudio, RtMidi | 620 | 250 |
| `editor/ui_control` | The editor's state (`Session`) and every function that changes it | ui_model, ui_audio, patch, render, contract, core, music, perform, play, util | 6,300 | 4,600 |
| `editor/ui_views` | The windows, one class each; drawing only | ui_model, ui_control, patch, core, ImGui | 6,900 | 3,700 |
| `editor/ui_app` | `main`, the GLFW window, the frame loop, Win32 dialogs | ui_model, ui_audio, ui_control, ui_views, ImGui, GLFW | 1,300 | |

`docs/architecture/MODULES.md` is the same map, generated from
`tools/structure/modules.json`. The tools are `tools/mforce_cli/` (1,600
lines) and `tools/durn_converter/` (3,000 lines, a notation converter).

## 4. A reading order

About two hours, lowest layer first.

1. **The signal contract.** `engine/core/include/mforce/core/dsp_value_source.h`,
   then `pins.h` and `component.h` beside it. A node declares its pins as
   members; each pin files itself with its owner as it is constructed, so
   the member declarations are the node's pin table. This is the one
   inheritance hierarchy the engine leans on.
2. **Two nodes.** `engine/source/include/mforce/source/oscillator/sine_source.h`
   (18 lines, the smallest) and `.../envelope/envelope.h` (652 lines, the
   largest, and over the file limit).
3. **The registry.** `engine/core/include/mforce/core/source_registry.h`
   and `engine/source/src/source_registrations.cpp`: every node type is
   registered by name in one list. There is no reflection.
4. **A patch as data.** In `engine/patch/include/mforce/patch/`: `patch.h`,
   `graph.h`, `node.h`, then `type_declarations.h` (what a type has, read
   once into plain values), `edit.h` (every edit applies whole or throws
   and leaves the patch as it was) and `build_graph.h` (data in, live
   nodes out). `src/patch_json.cpp` is the only reader and writer of the
   file format.
5. **The audio thread.** `engine/render/include/mforce/render/live_player.h`:
   its opening comment states which thread owns what. Then
   `engine/core/include/mforce/core/spsc_queue.h`, and `voice.h` and
   `instrument.h` beside the player.
6. **End to end.** `engine/play/include/mforce/play/play.h`.
7. **The music side, at its worst.** `engine/compose/src/compose.cpp`, and
   `engine/compose/include/mforce/compose/anchor_selector.h`, which holds
   the longest function in the tree (299 lines).
8. **The editor.** `editor/ui_control/include/mforce/ui_control/session.h`
   (all of the editor's state in one struct), `edits.h` and
   `src/edits.cpp` (how a view changes it), then
   `editor/ui_views/include/mforce/ui_views/node_canvas.h` and
   `headless.h` (the views drawn with no window, for tests), then
   `editor/ui_app/main.cpp` and `app_loop.cpp` (the whole frame loop, 37
   lines).
9. **Tests.** One file from `engine/patch/tests/` and one from
   `editor/ui_views/tests/`. The harness is the project's own, three
   macros: `engine/testing/include/mforce/testing/check.h`.

## 5. What the build enforces

- **C++20, `/W4 /permissive- /WX`.** Every warning fails the build. The
  flags are written for MSVC only; no other compiler has built this tree.
- **The module map.** Each module is a CMake target that is handed its own
  `include/` and those of the modules it names (`cmake/MforceModule.cmake`).
  A module's headers are also compiled together in one generated file
  that is given those folders and nothing else, so a header that includes
  a module its own may not use fails the build whether or not any `.cpp`
  includes it. A Python meter then checks every `#include` in the tree
  against the map, because include folders pass on through a used module
  and the compiler alone would let a transitive include through.
- **Size limits.** A file may be 600 lines, a function 80, and there may be
  no file-level mutable variable. `tools/structure/check.py --gate` fails
  on a breach.
- **The baseline.** Code that broke a limit before the limits existed is
  listed in `tools/structure/baseline.json` and may not grow: 98 entries,
  all in the engine and the tools. The editor, written after the limits,
  has none.
- **Third-party walls.** JSON headers are allowed in a named list of codec
  files, the tests and the tools; Windows headers in `editor/ui_app/` and
  the allocation probe's two files. A module that links ImGui or RtAudio
  cannot name their types in its own headers.

## 6. What the tests prove, and what they do not

`python tools/gates.py` runs 21 registered tests through CTest (`--fast`
leaves out the three slow gates). None of them builds.

- **Fifteen test programs**, one for each module that has tests, about
  19,000 checks.
- **The null gate.** 77 patches (`patches/library/`, `patches/baselines/`)
  each render to a recorded SHA-256. It proves a change did not move the
  sound. It says nothing about whether the sound was right to begin with.
- **The allocation gate.** A counting allocator armed around every note of
  every patch in those two folders: no allocation while a note sounds.
- **The comp gate.** 22 composition templates compose to recorded bytes.
- **The structure gate** (section 5), and tests of the Python tools.

The editor's gestures are tested by `HeadlessEditor`: the real views drawn
in an ImGui context with no window, with the mouse moved and keys pressed
by the test. No test reaches a real sound card, a real MIDI port, a native
file dialog or the GLFW window.

Run once by hand in December 2026, and repeated by no gate:

- **AddressSanitizer** over the fifteen test programs, the 77 patches and
  the 22 templates. It found one defect, a read past the end of a list in
  `ExplicitPartials` while a patch was being built, which is fixed; after
  the fix it reports nothing.
- **The MSVC analyzer with the C++ Core Guidelines rules.** No defect from
  its flow checks. About 7,500 findings from the guideline rules, 81 for
  each 1,000 lines, and 72% of them four rules: an unchecked `[]`, a local
  that could be `const`, a cast written `float(x)` or `(float)x`, a
  function that could be `noexcept`. None of those four has been acted on
  as a rule. Two narrower findings have. The 31 members it found with no
  initial value now have one. And the per-sample calls are declared
  `noexcept`, from `ValueSource::next()` and `compute()` down through
  every helper they call, so the compiler refuses a node whose `compute()`
  does not say so. At that point the analyzer still found 25 calls from a
  `noexcept` function to one not declared so: 10 into ImGui, ImNodes and
  RtAudio from the editor's destructors, 5 into `std::filesystem` from
  test fixtures, 8 into the standard library's random engine, and two of
  this code's own, both reaching `start()`. Since then `start()` and
  `on_start()` are declared `noexcept` as well (a node starts another in
  the middle of a render), which removes one of the two. The other stays
  by design: `Voice::carry_on` lays a glide out with `prepare`, which
  throws when a host gives no sample rate and so cannot on a voice that is
  sounding. The analyzer has not been run again since, so what a note's
  start calls has not been followed down as the per-sample calls were.

Not there at all: continuous integration, any check for undefined
behaviour beyond memory errors, for reads of uninitialized memory or for
data races between threads (this compiler has no sanitizer for them),
clang-tidy, fuzzing of the patch reader, a second compiler, a second
platform.

## 7. Where the known debt is

Said plainly, so you can skip finding it and judge whether it matters.

1. **The engine is mostly header code.** 27,900 lines in headers against
   8,300 in `.cpp` files (`compose` 6,900 against 800; `source` 8,400
   against 1,000). The port wrote it that way and the refactor moved
   modules, not bodies. The editor is the reverse: 4,100 against 12,500.
2. **The music side had one pass, on its interfaces and folders.** Inside,
   `music`, `voicing`, `compose` and `shelved` are largely as ported. They
   hold 29 of the 50 functions over the limit, and their own tests are
   thin: `music` makes 133 checks and `voicing` one, and `compose` has 620
   lines of tests for 7,700 of source. What pins their behaviour is the
   comp gate's byte comparison.
3. **The meter's smaller counts.** File-level mutable variables: 22, in
   `music` (8), the test harness (6) and the STK reference tools (8).
   `dynamic_cast`: 54 lines, 44 of them in tests and 10 in the engine.
4. **Duplicated blocks: 194** by token comparison. The largest is 165
   lines of test-program boilerplate copied between `tests/main.cpp` files.
5. **Code kept only to keep renders byte-identical.** The refactor's rule
   was that a structural change must render the same bytes, so some old
   behaviour is preserved on purpose. About ninety such guard sites were
   counted in October and have not been retired
   (`docs/autonomy/refactor/BACKLOG.md`, rows 8 to 11, which also list
   `ValueSource::step()` and the test score embedded in a patch file).
6. **The tools.** `tools/mforce_cli/main.cpp` is 966 lines; the notation
   converter has three files over the limit.
7. **A list of more than 220 smaller suggestions:**
   `docs/autonomy/refactor/CLEANUP.md`.

## 8. What your eyes are most wanted on

1. **`ValueSource` and the self-registering pins.** Is the contract sound,
   and is a member that files itself with its owner a reasonable stand-in
   for reflection, or a trap?
2. **Ownership and lifetime.** The live graph is `shared_ptr` nodes;
   feedback loops close through tap nodes. Is every owner clear?
3. **The audio thread.** `LivePlayer` passes voices between two threads by
   message. Is there a race, a lock, an allocation or unbounded work on the
   `fill()` path that the gates do not see? The threading code is small
   and uses atomics: `live_player.h`, `spsc_queue.h`, `perform_source.h`,
   the fault byte in `dsp_value_source.h`, and in the editor
   `editor/ui_audio/include/mforce/ui_audio/sound_line.h`, which hands a
   whole sound to the audio thread through one atomic word and takes it
   back through four. The tree's one mutex is off the audio path, around
   a cache in `engine/patch/src/type_declarations.cpp`.
4. **Patch edits.** Each structural edit copies the patch, changes the
   copy, runs `check()` and adopts it. Clear, and at these sizes cheap; is
   it the right shape?
5. **The editor's split.** `Session` is one struct of all the editor's
   state, changed only through free functions in `ui_control`; the views
   draw and call them. Is that a model with a thin window over it, as the
   design claims, or a global by another name? `ui_control` is 74 files:
   did the size limits produce decomposition or fragmentation?
6. **Errors.** Exceptions with a one-sentence message where a patch is
   read, built or edited; fault bits, read by the host afterwards, on a
   render path, whose per-sample and note-start calls are declared
   `noexcept` (`ValueSource::next()`, `start()` and what they call). Is
   the line in the right place?
7. **Comments.** They are long and say why. Too long?

Findings in any form are useful. A file, a line and a sentence is enough.

## 9. Background, and what to skip

Worth a look:

- `docs/audits/2026-10-02-architecture-code-review.md`: the review that
  started the refactor.
- `docs/architecture/target-architecture.md`: the destination Matt signed,
  and `part2` to `part8` beside it, the design of each area (there is no
  `part7`: the editor's design took its place).
- `docs/architecture/editor.md` and `editor-slice2.md` to
  `editor-slice6.md`: the editor's design, each slice signed before its
  code. `editor-parity.md` lists some 230 things the old editor did, each
  checked against the new one.
- `docs/autonomy/refactor/reports/`: one report per checkpoint, each with
  the findings of an independent review of that step.
- The old editor, for the before picture:
  `git show 9f084c9^:tools/mforce_ui/main.cpp`.

Skip: the rest of `docs/` (working notes from sound and composition
experiments), the hundred or so `gen_*.py` and `_run_*.py` scripts in
`tools/` (one-off research, not product code), and `patches/`, `scores/`,
`corpus/` and `research/`, which are data.
