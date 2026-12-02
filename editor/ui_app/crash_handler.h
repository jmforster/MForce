#pragma once
#include <string>

namespace mforce::ui {

// The crash log, on Windows: what faulted, or what was thrown and not
// caught, written to a file as ui_model's CrashRecord text, with the stack
// where it happened.

// %APPDATA%\MForce\mforce_editor_crash.log, its folder made; empty when it
// cannot be found or made.
std::string crash_log_path();

// From here on a fault on any thread, and a C++ exception that leaves
// run_logged uncaught, is logged to `path`, then the program ends as it
// would have. The symbols are loaded here, once. `quiet` (a proof run):
// the system shows no box of its own for the fault. An empty path: no log.
void install_crash_log(const std::string& path, bool quiet);

// `body(arg)`, inside a guard that logs a C++ exception leaving it uncaught,
// with the stack at the throw, and lets it go on to the caller's catch. An
// exception the program catches below it never reaches the guard: the
// system asks each frame from the throw outwards, and the first that
// catches it ends the asking. Before install_crash_log the guard logs nothing.
int run_logged(int (*body)(void* arg), void* arg);

// The faults for the proof of the log (--crash-test), each named in the
// stack it leaves: a read through a null pointer, on this thread or on a
// thread of its own, and a std::runtime_error thrown.
int crash_test_fault();
void crash_test_thread();
[[noreturn]] void crash_test_throw();

}  // namespace mforce::ui
