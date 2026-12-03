#pragma once
#include <string>

namespace mforce::ui {

// The crash log, on Windows: what faulted, or what was thrown and not
// caught, written to a file as ui_model's CrashRecord text, with the stack
// where it happened.

// %APPDATA%\MForce\mforce_editor_crash.log, its folder made; empty when it
// cannot be found or made.
std::string crash_log_path();

// The environment variable MFORCE_EDITOR_CRASH_LOG, when it is set, names
// the file the log goes to in place of crash_log_path(): the way to send it
// elsewhere, as a proof run does. The program reads it and never writes it.
// Its value; empty when it is not set.
std::string crash_log_variable();

// Where a record goes, worked out when it is written: the variable's file,
// else crash_log_path(); empty when neither can be had.
std::string crash_log_file();

// From here on a fault on any thread, and a C++ exception that leaves
// run_logged uncaught, is logged to crash_log_file(), then the program ends
// as it would have. The symbols are loaded here, once. `quiet` (a proof
// run): the system shows no box of its own for the fault.
void install_crash_log(bool quiet);

// `body(arg)`, inside a guard that logs a C++ exception leaving it uncaught,
// with the stack at the throw, and lets it go on to the caller's catch. An
// exception the program catches below it never reaches the guard: the
// system asks each frame from the throw outwards, and the first that
// catches it ends the asking. main uses it only once the log is installed.
int run_logged(int (*body)(void* arg), void* arg);

// The faults for the proof of the log (--crash-test), each named in the
// stack it leaves: a read through a null pointer, on this thread or on a
// thread of its own, and a std::runtime_error thrown.
int crash_test_fault();
void crash_test_thread();
[[noreturn]] void crash_test_throw();

}  // namespace mforce::ui
