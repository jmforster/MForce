#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace mforce::ui {

// What the program knew when it died, as plain data: the program's Windows
// code fills one and appends its text to the crash log.

// One frame of the stack: the function's name and how far into it, then
// where in the source when that is known (a file and line), else the address.
struct CrashFrame {
  std::string name;              // "???" when no symbol names it
  std::uint64_t offset{0};       // from the function's start
  std::string file;              // empty: the address form
  unsigned line{0};
  std::uint64_t address{0};
};

struct CrashRecord {
  enum class Kind {
    Fault,                       // a system fault: an access violation, a division by zero ...
    CppException,                // a C++ exception of a known type: typeName, and what() when it is a std::exception
    UnknownException             // a C++ exception whose type could not be read
  };
  enum class Access { None, Read, Write, Execute, Other };   // an access violation's kind
  Kind kind{Kind::Fault};
  std::string typeName;          // CppException: the type thrown, as "class std::runtime_error"
  bool standard{false};          // CppException: it is a std::exception
  std::string what;              // and this is its what()
  std::uint32_t code{0};         // the system's exception code
  std::uint64_t address{0};      // where it was raised
  Access access{Access::None};
  std::uint64_t accessAddress{0};   // the address read, written or run
  std::string symbol;            // the function holding `address`; empty when none names it
  std::uint64_t symbolOffset{0};
  std::vector<CrashFrame> frames;
};

// The record's text, as the log has it: a blank line, a rule of forty "=",
// "[<time>] " and the kind, the code and the address, an access violation's
// kind and address, the faulting symbol, "Stack:", one line a frame.
// `time` is "YYYY-MM-DD HH:MM:SS".
std::string crash_text(const CrashRecord& record, const std::string& time);

// The record's text appended to the file at `path`, its folder made when
// missing. Throws nothing: a log that cannot be written is given up on, and
// the answer is false.
bool append_crash(const CrashRecord& record, const std::string& time, const std::string& path) noexcept;

}  // namespace mforce::ui
