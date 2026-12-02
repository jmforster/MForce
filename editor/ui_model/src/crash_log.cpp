#include "mforce/ui_model/crash_log.h"
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <system_error>

namespace mforce::ui {

namespace {

// A line made as printf makes it (C#: string.Format), up to 1 KB.
template <typename... Args>
std::string line(const char* format, Args... args) {
  char text[1024];
  std::snprintf(text, sizeof(text), format, args...);
  return text;
}

// An address as the old log printed a pointer: sixteen hex digits after "0x".
std::string pointer(std::uint64_t address) { return line("0x%016llX", static_cast<unsigned long long>(address)); }

const char* access_words(CrashRecord::Access a) {
  switch (a) {
    case CrashRecord::Access::Read: return "read of";
    case CrashRecord::Access::Write: return "write to";
    case CrashRecord::Access::Execute: return "exec at";
    case CrashRecord::Access::Other:
    case CrashRecord::Access::None: break;
  }
  return "?";
}

// The kind's words: "SEH crash" for a fault, then its code, address, access
// and symbol; for an exception its type and words, as the old catch wrote them.
std::string heading(const CrashRecord& r) {
  if (r.kind == CrashRecord::Kind::UnknownException) return "Unknown C++ exception (non-std::exception)\n";
  if (r.kind == CrashRecord::Kind::CppException)
    return "C++ exception: " + r.typeName + (r.standard ? " (" + r.what + ")" : std::string()) + "\n";
  std::string text = "SEH crash\n";
  text += line("  exception code:    0x%08lx\n", static_cast<unsigned long>(r.code));
  text += "  exception address: " + pointer(r.address) + "\n";
  if (r.access != CrashRecord::Access::None)
    text += line("  access violation:  %s 0x%llx\n", access_words(r.access),
                 static_cast<unsigned long long>(r.accessAddress));
  if (!r.symbol.empty())
    text += line("  faulting symbol:   %s + 0x%llx\n", r.symbol.c_str(), static_cast<unsigned long long>(r.symbolOffset));
  return text + "Stack:\n";
}

}  // namespace

std::string crash_text(const CrashRecord& record, const std::string& time) {
  std::string text = "\n========================================\n[" + time + "] " + heading(record);
  for (std::size_t i = 0; i < record.frames.size(); ++i) {
    const CrashFrame& f = record.frames[i];
    text += line("  #%-2d %s + 0x%llx  ", int(i), f.name.c_str(), static_cast<unsigned long long>(f.offset));
    text += f.file.empty() ? "(" + pointer(f.address) + ")\n" : line("(%s:%u)\n", f.file.c_str(), f.line);
  }
  return text;
}

bool append_crash(const CrashRecord& record, const std::string& time, const std::string& path) noexcept {
  try {
    const std::filesystem::path file(path);
    std::error_code failed;
    if (file.has_parent_path()) std::filesystem::create_directories(file.parent_path(), failed);
    if (failed) return false;
    std::ofstream out(file, std::ios::binary | std::ios::app);
    if (!out) return false;
    out << crash_text(record, time);
    return bool(out.flush());
  } catch (...) {                                   // out of memory, or a path that cannot be a path
    return false;
  }
}

}  // namespace mforce::ui
