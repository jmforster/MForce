// The crash log's record and text: each kind's lines against the old log's,
// two records appended in order, a folder that cannot be made given up on.
#include "mforce/testing/check.h"
#include "mforce/ui_model/crash_log.h"
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

using namespace mforce::ui;

namespace {

const char* const kTime = "2026-12-02 12:34:56";
const char* const kRule = "\n========================================\n";

CrashRecord fault() {
  CrashRecord r;
  r.code = 0xC0000005u;
  r.address = 0x00007FF6A1B2C3D4ull;
  r.access = CrashRecord::Access::Read;
  r.accessAddress = 0;
  r.symbol = "mforce::ui::crash_now";
  r.symbolOffset = 0x1a;
  r.frames = {CrashFrame{"mforce::ui::crash_now", 0x1a, "C:\\src\\crash.cpp", 42, 0x00007FF6A1B2C3D4ull},
              CrashFrame{"???", 0, "", 0, 0x00007FFB12345678ull}};
  return r;
}

std::string read_all(const std::filesystem::path& file) {
  std::ifstream in(file, std::ios::binary);
  std::stringstream text;
  text << in.rdbuf();
  return text.str();
}

}  // namespace

void run_crash_text_tests() {
  CHECK(crash_text(fault(), kTime) == std::string(kRule) +
                                          "[2026-12-02 12:34:56] SEH crash\n"
                                          "  exception code:    0xc0000005\n"
                                          "  exception address: 0x00007FF6A1B2C3D4\n"
                                          "  access violation:  read of 0x0\n"
                                          "  faulting symbol:   mforce::ui::crash_now + 0x1a\n"
                                          "Stack:\n"
                                          "  #0  mforce::ui::crash_now + 0x1a  (C:\\src\\crash.cpp:42)\n"
                                          "  #1  ??? + 0x0  (0x00007FFB12345678)\n");
  CrashRecord divide;
  divide.code = 0xC0000094u;                          // no access violation, no symbol: those lines left out
  divide.address = 0x10;
  CHECK(crash_text(divide, kTime) == std::string(kRule) +
                                         "[2026-12-02 12:34:56] SEH crash\n"
                                         "  exception code:    0xc0000094\n"
                                         "  exception address: 0x0000000000000010\n"
                                         "Stack:\n");
  CrashRecord thrown;
  thrown.kind = CrashRecord::Kind::CppException;
  thrown.typeName = "class std::runtime_error";
  thrown.standard = true;
  thrown.what = "no such node";
  thrown.frames = {CrashFrame{"mforce::ui::throw_now", 0x30, "C:\\src\\crash.cpp", 50, 0}};
  CHECK(crash_text(thrown, kTime) == std::string(kRule) +
                                         "[2026-12-02 12:34:56] C++ exception: class std::runtime_error (no such node)\n"
                                         "  #0  mforce::ui::throw_now + 0x30  (C:\\src\\crash.cpp:50)\n");
  thrown.typeName = "int";
  thrown.standard = false;
  thrown.frames.clear();
  CHECK(crash_text(thrown, kTime) == std::string(kRule) + "[2026-12-02 12:34:56] C++ exception: int\n");
  CrashRecord unknown;
  unknown.kind = CrashRecord::Kind::UnknownException;
  CHECK(crash_text(unknown, kTime) ==
        std::string(kRule) + "[2026-12-02 12:34:56] Unknown C++ exception (non-std::exception)\n");
}

void run_crash_append_tests() {
  const std::filesystem::path folder = std::filesystem::temp_directory_path() / "mforce_ui_model_crash_log";
  std::error_code ignored;
  std::filesystem::remove_all(folder, ignored);
  const std::filesystem::path file = folder / "made" / "crash.log";   // the folder is made
  CrashRecord second;
  second.kind = CrashRecord::Kind::UnknownException;
  CHECK(append_crash(fault(), kTime, file.string()));
  CHECK(append_crash(second, "2026-12-02 12:35:00", file.string()));
  CHECK(read_all(file) == crash_text(fault(), kTime) + crash_text(second, "2026-12-02 12:35:00"));
  // A folder under a file cannot be made: given up on, nothing thrown.
  CHECK(!append_crash(fault(), kTime, (file / "below" / "crash.log").string()));
  CHECK(!append_crash(fault(), kTime, std::string()));
  std::filesystem::remove_all(folder, ignored);
}
