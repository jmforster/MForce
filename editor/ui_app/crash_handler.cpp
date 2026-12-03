// The crash log's Windows side: a record filled from what Windows hands a
// filter (the code, the address, the faulting symbol, the stack walked from
// the fault's own context), or from a C++ exception's own record (its type
// and what()), appended to the log as ui_model's text.
#include "crash_handler.h"
#include <windows.h>
#include <dbghelp.h>
#include <cstdint>
#include <cstring>
#include <ctime>
#include <exception>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>
#include "settings_folder.h"
#include "mforce/ui_model/crash_log.h"

namespace mforce::ui {

namespace {

constexpr char kLogVariable[] = "MFORCE_EDITOR_CRASH_LOG";   // crash_log_variable's name
constexpr DWORD kCppException = 0xE06D7363;        // what MSVC raises for every C++ throw
constexpr int kMostFrames = 40;

// A C++ throw's record, as MSVC lays it out on x64: offsets (RVAs) from the
// image base the exception record carries.
struct ThrowInfo { unsigned attributes; int unwind, forwardCompat, catchableTypes; };
struct CatchableTypes { int count; int types[1]; };
struct CatchableType { unsigned properties; int type, mdisp, pdisp, vdisp, size, copy; };
struct TypeDescriptor { const void* vtable; void* spare; char name[1]; };

std::string now() {
  const std::time_t t = std::time(nullptr);
  std::tm local{};
  localtime_s(&local, &t);
  char text[32];
  std::strftime(text, sizeof(text), "%Y-%m-%d %H:%M:%S", &local);
  return text;
}

// The function holding `address`, and how far into it; false when no symbol names it.
bool symbol_at(DWORD64 address, std::string& name, std::uint64_t& offset) {
  alignas(SYMBOL_INFO) char buffer[sizeof(SYMBOL_INFO) + 256] = {};
  auto* symbol = reinterpret_cast<SYMBOL_INFO*>(buffer);   // the name follows the struct in the same buffer
  symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
  symbol->MaxNameLen = 255;
  DWORD64 into = 0;
  if (!SymFromAddr(GetCurrentProcess(), address, &into, symbol)) return false;
  name = symbol->Name;
  offset = into;
  return true;
}

// Up to 40 frames, walked from `at`: each one's function, offset, and file
// and line when the symbols have them.
std::vector<CrashFrame> stack_of(const CONTEXT& at) {
  std::vector<CrashFrame> frames;
#if defined(_M_X64)
  CONTEXT context = at;
  STACKFRAME64 frame{};
  frame.AddrPC = {context.Rip, 0, AddrModeFlat};
  frame.AddrFrame = {context.Rbp, 0, AddrModeFlat};
  frame.AddrStack = {context.Rsp, 0, AddrModeFlat};
  const HANDLE process = GetCurrentProcess();
  for (int i = 0; i < kMostFrames; ++i) {
    if (!StackWalk64(IMAGE_FILE_MACHINE_AMD64, process, GetCurrentThread(), &frame, &context, nullptr,
                     SymFunctionTableAccess64, SymGetModuleBase64, nullptr) ||
        frame.AddrPC.Offset == 0)
      break;
    CrashFrame f;
    f.address = frame.AddrPC.Offset;
    if (!symbol_at(f.address, f.name, f.offset)) f.name = "???";
    IMAGEHLP_LINE64 line{};
    line.SizeOfStruct = sizeof(line);
    DWORD column = 0;
    if (SymGetLineFromAddr64(process, f.address, &column, &line)) {
      f.file = line.FileName;
      f.line = line.LineNumber;
    }
    frames.push_back(f);
  }
#else
  (void)at;
#endif
  return frames;
}

// A thrown type's decorated name (".?AVruntime_error@std@@") as C++ writes it.
std::string readable(const char* decorated) {
  char text[512];
  if (decorated[0] == '.' && UnDecorateSymbolName(decorated + 1, text, sizeof(text), UNDNAME_NO_ARGUMENTS | UNDNAME_32_BIT_DECODE))
    return text;
  return decorated;
}

// The type thrown (the first of the types it can be caught as) and, when one
// of them is std::exception, its what().
void read_thrown(const EXCEPTION_RECORD& e, CrashRecord& r) {
  r.kind = CrashRecord::Kind::UnknownException;
  if (e.NumberParameters < 4 || !e.ExceptionInformation[2] || !e.ExceptionInformation[3]) return;
  const std::uintptr_t object = e.ExceptionInformation[1], base = e.ExceptionInformation[3];
  const auto* info = reinterpret_cast<const ThrowInfo*>(e.ExceptionInformation[2]);
  const auto* types = reinterpret_cast<const CatchableTypes*>(base + std::uintptr_t(info->catchableTypes));
  const int* rvas = types->types;
  for (int i = 0; i < types->count; ++i) {
    const auto* type = reinterpret_cast<const CatchableType*>(base + std::uintptr_t(rvas[i]));
    const auto* named = reinterpret_cast<const TypeDescriptor*>(base + std::uintptr_t(type->type));
    if (i == 0) {
      r.kind = CrashRecord::Kind::CppException;
      r.typeName = readable(named->name);
    }
    if (std::strcmp(named->name, ".?AVexception@std@@") == 0 && object) {
      r.standard = true;
      r.what = reinterpret_cast<const std::exception*>(object + std::uintptr_t(type->mdisp))->what();
    }
  }
}

CrashRecord record_of(const EXCEPTION_POINTERS& p) {
  const EXCEPTION_RECORD& e = *p.ExceptionRecord;
  CrashRecord r;
  r.code = e.ExceptionCode;
  r.address = reinterpret_cast<std::uintptr_t>(e.ExceptionAddress);
  if (e.ExceptionCode == kCppException) {
    read_thrown(e, r);
  } else {
    if (e.ExceptionCode == EXCEPTION_ACCESS_VIOLATION && e.NumberParameters >= 2) {
      const ULONG_PTR rw = e.ExceptionInformation[0];
      r.access = rw == 0 ? CrashRecord::Access::Read
               : rw == 1 ? CrashRecord::Access::Write
               : rw == 8 ? CrashRecord::Access::Execute : CrashRecord::Access::Other;
      r.accessAddress = e.ExceptionInformation[1];
    }
    if (!symbol_at(r.address, r.symbol, r.symbolOffset)) r.symbol.clear();
  }
  r.frames = stack_of(*p.ContextRecord);
  return r;
}

// The record appended to the log, its path worked out now (crash_log_file).
// Nothing escapes: a log that cannot be found or made is given up on.
void write_record(const EXCEPTION_POINTERS* p) {
  if (!p) return;
  try {
    const std::string path = crash_log_file();
    if (!path.empty()) (void)append_crash(record_of(*p), now(), path);
  } catch (...) {                                  // out of memory while filling the record
  }
}

// The process's filter: every fault on any thread that nothing handled.
LONG WINAPI log_fault(EXCEPTION_POINTERS* p) {
  write_record(p);
  return EXCEPTION_CONTINUE_SEARCH;               // the process ends as it would have
}

// The guard's filter: a C++ exception leaving the guarded run, logged at the
// throw; a fault is left to the process's filter, so it is logged once.
LONG log_thrown(const EXCEPTION_POINTERS* p) {
  if (p && p->ExceptionRecord->ExceptionCode == kCppException) write_record(p);
  return EXCEPTION_CONTINUE_SEARCH;               // on to the caller's catch
}

}  // namespace

std::string crash_log_path() {
  const std::string recent = settings_files().recentFiles;
  if (recent.empty()) return {};
  return (std::filesystem::path(recent).parent_path() / "mforce_editor_crash.log").string();
}

std::string crash_log_variable() {
  char path[2 * MAX_PATH];
  const DWORD n = GetEnvironmentVariableA(kLogVariable, path, sizeof(path));
  return n == 0 || n >= sizeof(path) ? std::string() : std::string(path, n);
}

std::string crash_log_file() {
  const std::string named = crash_log_variable();
  return named.empty() ? crash_log_path() : named;
}

void install_crash_log(bool quiet) {
  if (quiet) SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
  SymSetOptions(SYMOPT_LOAD_LINES | SYMOPT_DEFERRED_LOADS | SYMOPT_UNDNAME);
  SymInitialize(GetCurrentProcess(), nullptr, TRUE);
  SetUnhandledExceptionFilter(log_fault);
}

// __try and __except are Windows' own exception guard (structured exception
// handling); a function holding one may hold no C++ object with a destructor.
int run_logged(int (*body)(void* arg), void* arg) {
  __try {
    return body(arg);
  } __except (log_thrown(GetExceptionInformation())) {
    return 1;                                     // never: the filter always lets the search go on
  }
}

__declspec(noinline) int crash_test_fault() {
  int* volatile nowhere = nullptr;                // volatile: the read is made, not reasoned away
  return *nowhere;
}

void crash_test_thread() {
  std::thread faulting(crash_test_fault);
  faulting.join();
}

__declspec(noinline) void crash_test_throw() { throw std::runtime_error("crash test: thrown, caught by nothing below main"); }

}  // namespace mforce::ui
