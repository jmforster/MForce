#include "win32_file_dialogs.h"
#include <algorithm>
#include <array>
#include <cstring>
#include <filesystem>
#ifdef _WIN32
// Only the parts of the Windows headers this file needs, and no min/max macros.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <commdlg.h>
#include <shobjidl.h>
#endif

namespace mforce::ui {

namespace {

// The folder memory's name for each of Audition's folders.
const char* folder_memory_name(FileKind kind) {
  return kind == FileKind::AuditionSource ? "auditionSource" : "auditionTarget";
}

}  // namespace

std::string Win32FileDialogs::remembered_folder(FileKind kind) {
  return start_folder(folders_, folder_memory_name(kind));
}

#ifdef _WIN32

namespace {

// What each kind of file is asked for with: the filter (pairs of a
// description and a pattern, each ended by a zero, the list by a second
// zero), the extension a typed name gets, the name a save offers, the
// folder memory's name for the kind, and the folder under the working
// folder a first dialog starts in (empty for none).
struct Kind {
  const char* filter;
  const char* extension;
  const char* defaultName;
  const char* memory;
  const char* firstFolder;
};

Kind kind_of(FileKind kind) {
  switch (kind) {
    case FileKind::Wav:
      return {"WAV Files (*.wav)\0*.wav\0All Files (*.*)\0*.*\0", "wav", "output.wav", "wav", "renders"};
    case FileKind::Passage:
      return {"Passage Files (*.psg)\0*.psg\0Text Files (*.txt)\0*.txt\0All Files (*.*)\0*.*\0", "psg", "passage.psg",
              "passage", ""};
    case FileKind::Chords:
      return {"Chord Files (*.chd)\0*.chd\0Text Files (*.txt)\0*.txt\0All Files (*.*)\0*.*\0", "chd", "chords.chd",
              "chords", ""};
    case FileKind::Patch:
    case FileKind::AuditionSource:                 // a folder: pick_folder
    case FileKind::AuditionTarget:
      break;
  }
  return {"Patches (*.json)\0*.json\0All files (*.*)\0*.*\0", "json", "", kPatchFiles, "patches"};
}

// The folder a file of the kind was last picked from, else its first folder
// when that is there, else none.
std::string start_in(const FolderMemory& folders, const Kind& k) {
  const std::string remembered = start_folder(folders, k.memory);
  if (!remembered.empty() || !*k.firstFolder) return remembered;
  std::error_code failed;
  const auto folder = std::filesystem::absolute(k.firstFolder, failed);
  return !failed && std::filesystem::is_directory(folder) ? folder.string() : std::string();
}

// The dialog's common fields: the buffer it writes the chosen path into, the
// filter, the folder it starts in. OFN_NOCHANGEDIR keeps the working folder.
OPENFILENAMEA dialog_fields(std::array<char, MAX_PATH>& path, const std::string& folder, const Kind& k) {
  OPENFILENAMEA d{};
  d.lStructSize = sizeof d;
  d.lpstrFilter = k.filter;
  d.lpstrFile = path.data();
  d.nMaxFile = DWORD(path.size());
  d.lpstrInitialDir = folder.empty() ? nullptr : folder.c_str();
  d.lpstrDefExt = k.extension;
  d.Flags = OFN_NOCHANGEDIR;
  return d;
}

// A path the system gives (UTF-16) in the ANSI code page, as the engine's
// narrow paths are; and back.
std::string narrow(const wchar_t* wide) {
  const int n = WideCharToMultiByte(CP_ACP, 0, wide, -1, nullptr, 0, nullptr, nullptr);
  if (n <= 1) return {};
  std::string text(std::size_t(n - 1), '\0');
  (void)WideCharToMultiByte(CP_ACP, 0, wide, -1, text.data(), n, nullptr, nullptr);
  return text;
}

std::wstring widen(const std::string& text) {
  const int n = MultiByteToWideChar(CP_ACP, 0, text.c_str(), -1, nullptr, 0);
  if (n <= 1) return {};
  std::wstring wide(std::size_t(n - 1), L'\0');
  (void)MultiByteToWideChar(CP_ACP, 0, text.c_str(), -1, wide.data(), n);
  return wide;
}

// The system's folder picker (a COM object: made, asked, released) starting
// at `start` when there is one; the folder picked, or empty.
std::string ask_folder(IFileOpenDialog& dialog, const std::string& start) {
  DWORD options = 0;
  if (FAILED(dialog.GetOptions(&options)) || FAILED(dialog.SetOptions(options | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM)))
    return {};
  IShellItem* folder = nullptr;
  if (!start.empty() && SUCCEEDED(SHCreateItemFromParsingName(widen(start).c_str(), nullptr, IID_PPV_ARGS(&folder)))) {
    (void)dialog.SetFolder(folder);
    folder->Release();
  }
  IShellItem* item = nullptr;
  if (FAILED(dialog.Show(nullptr)) || FAILED(dialog.GetResult(&item))) return {};
  std::string picked;
  PWSTR path = nullptr;
  if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path))) {
    picked = narrow(path);
    CoTaskMemFree(path);
  }
  item->Release();
  return picked;
}

}  // namespace

// COM is started for the one dialog and stopped after it, on this thread.
std::string Win32FileDialogs::pick_folder(FileKind kind) {
  const char* memory = folder_memory_name(kind);
  const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
  std::string picked;
  IFileOpenDialog* dialog = nullptr;
  if (SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog)))) {
    picked = ask_folder(*dialog, start_folder(folders_, memory));
    dialog->Release();
  }
  if (SUCCEEDED(com)) CoUninitialize();
  std::error_code failed;
  if (!picked.empty() && std::filesystem::is_directory(picked, failed) && !failed) folders_.folders[memory] = picked;
  return picked;
}

std::string Win32FileDialogs::pick_open(FileKind kind) {
  const Kind k = kind_of(kind);
  std::array<char, MAX_PATH> path{};
  const std::string folder = start_in(folders_, k);
  OPENFILENAMEA d = dialog_fields(path, folder, k);
  d.Flags |= OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
  if (!GetOpenFileNameA(&d)) return {};
  remember_folder(folders_, k.memory, path.data());
  return path.data();
}

std::string Win32FileDialogs::pick_save(FileKind kind, const std::string& suggested) {
  const Kind k = kind_of(kind);
  const std::string name = suggested.empty() ? std::string(k.defaultName) : suggested;
  std::array<char, MAX_PATH> path{};
  std::memcpy(path.data(), name.c_str(), std::min(name.size(), path.size() - 1));
  const std::string folder = start_in(folders_, k);
  OPENFILENAMEA d = dialog_fields(path, folder, k);
  d.Flags |= OFN_OVERWRITEPROMPT;
  if (!GetSaveFileNameA(&d)) return {};
  remember_folder(folders_, k.memory, path.data());
  return path.data();
}

#else

std::string Win32FileDialogs::pick_open(FileKind) { return {}; }
std::string Win32FileDialogs::pick_save(FileKind, const std::string&) { return {}; }
std::string Win32FileDialogs::pick_folder(FileKind) { return {}; }

#endif

}  // namespace mforce::ui
