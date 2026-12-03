# MForce

MForce is a C++ platform for making sound and music. Sound is a graph of
generators, filters, modulators and envelopes in which any parameter can
itself be a signal. Music is an object model of rhythm, pitch, melody and
harmony, and composition is built algorithmically from those parts.

The engine is driven from the command line (`mforce_cli`) and from a node
editor (`mforce_editor`). It is built and tested on Windows only.

Reading the code for the first time: start at `docs/READING_GUIDE.md`.

## What you need

- Visual Studio 2022 with the C++ desktop workload
- CMake 3.20 or later
- Python 3 with `lizard` (`pip install lizard`). CMake will not configure
  without Python: several of the tests are Python scripts.

## Build

```
cmake -S . -B build -G "Visual Studio 17 2022"
cmake --build build --config Release --parallel
```

Every compiler warning is an error. A clean build takes ten to twelve
minutes on four cores.

Add `-DMFORCE_SHELVED=ON` to the first command to also build the shelved
composition strategies, their tests and `ppl_to_json`. Seven of the
templates in `scores/baselines/` need them.

The editor, `mforce_editor`, needs its libraries, which are git submodules
under `third_party/`: clone with `git clone --recurse-submodules`, or run
`git submodule update --init` in an existing clone. Without them the engine,
the tools and every test build as before, and configure says what is missing.

## Test

```
python tools/gates.py --fast
python tools/gates.py
```

The first runs the test programs (one for each module of the engine and
the editor that has tests), the structure gate and the tool tests: about
five minutes. The second adds three slower gates, about four minutes
more: every library and baseline patch renders to the same bytes as its
recorded hash, no patch allocates memory while a note sounds, and every
baseline template composes to the same bytes. The last of these needs a
build with `-DMFORCE_SHELVED=ON`; without it the full run says so and
fails.

Neither command builds. Both read their list of tests from CMake, so
`ctest --test-dir build -C Release` runs the same set.

## Hear something

```
build\tools\mforce_cli\Release\mforce_cli.exe patches\library\winds\oboe1.json renders\oboe1.wav
```

The tool does not create folders. `renders/` is not tracked; it exists
once the tests have run, otherwise create it first.

A patch (`patches/`) is an instrument: a sound graph and how it is
played. Most carry a short score of their own, which is what this
renders. Among the tool's other modes, `--compose` composes a piece from
a template in `scores/` and `--check` reads and builds patches without
rendering them.

## Edit a patch

```
build\editor\ui_app\Release\mforce_editor.exe patches\library\winds\oboe1.json
```

Run it from the repo root. It opens the patch as a graph of nodes, plays
it from the on-screen keys or a MIDI keyboard, and follows each edit.

## Where things are

| Folder | What it holds |
|---|---|
| `engine/<module>/` | One folder per module: `include/`, `src/`, `tests/`. A module's `CMakeLists.txt` names the modules it may use, and the compiler refuses an include of any other. |
| `engine/testing/` | The test harness every module's tests use. |
| `editor/<module>/` | The editor, made the same way: `ui_model`, `ui_audio`, `ui_control`, `ui_views`, `ui_app`. |
| `tools/mforce_cli/` | The command-line renderer and composer. |
| `tools/structure/` | The structure gate: file and function size limits and the module map. |
| `patches/library/`, `patches/baselines/` | Finished instruments, and the patches the gates render. |
| `scores/` | Composition templates and scores. |
| `docs/architecture/` | The design of each part, and `MODULES.md`, the module map. |
