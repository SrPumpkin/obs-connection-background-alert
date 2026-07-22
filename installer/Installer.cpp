// SPDX-FileCopyrightText: 2026 SrPumpkin
// SPDX-License-Identifier: GPL-2.0-or-later

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <shellapi.h>
#include <shobjidl.h>
#include <shlobj_core.h>
#include <tlhelp32.h>

#include <algorithm>
#include <cwctype>
#include <exception>
#include <filesystem>
#include <iterator>
#include <optional>
#include <sstream>
#include <string>
#include <system_error>
#include <vector>

namespace fs = std::filesystem;

namespace {
constexpr wchar_t kTitleRu[] = L"OBS Connection Quality Indicator — установка";
constexpr wchar_t kTitleEn[] = L"OBS Connection Quality Indicator — Setup";
constexpr wchar_t kPluginName[] = L"obs-connection-background-alert";
constexpr wchar_t kPluginDll[] = L"obs-connection-background-alert.dll";
constexpr wchar_t kLocaleEn[] = L"en-US.ini";
constexpr wchar_t kLocaleRu[] = L"ru-RU.ini";

struct InstallPaths {
  fs::path plugin;
  fs::path localeDirectory;
  bool portable = false;
};

bool isPortableObs(const fs::path &root)
{
  std::error_code error;
  return fs::exists(root / L"portable_mode.txt", error) ||
         fs::exists(root / L"portable_mode", error);
}

std::optional<fs::path> programDataDirectory()
{
  PWSTR rawPath = nullptr;
  const HRESULT result =
    SHGetKnownFolderPath(FOLDERID_ProgramData, KF_FLAG_DEFAULT, nullptr, &rawPath);
  if (FAILED(result) || rawPath == nullptr) {
    return std::nullopt;
  }
  const fs::path path(rawPath);
  CoTaskMemFree(rawPath);
  return path;
}

std::optional<InstallPaths> installPathsFor(const fs::path &obsRoot)
{
  if (isPortableObs(obsRoot)) {
    return InstallPaths{
      obsRoot / L"obs-plugins" / L"64bit" / kPluginDll,
      obsRoot / L"data" / L"obs-plugins" / kPluginName / L"locale",
      true,
    };
  }

  const auto programData = programDataDirectory();
  if (!programData.has_value()) {
    return std::nullopt;
  }
  const fs::path pluginRoot =
    *programData / L"obs-studio" / L"plugins" / kPluginName;
  return InstallPaths{
    pluginRoot / L"bin" / L"64bit" / kPluginDll,
    pluginRoot / L"data" / L"locale",
    false,
  };
}

void removeLegacyInstallation(const fs::path &obsRoot)
{
  // Versions up to 1.1.2 installed into OBS's legacy application directory.
  // Remove only this plugin's known files after the recommended ProgramData
  // installation succeeds, preventing duplicate module discovery.
  std::error_code ignored;
  fs::remove(obsRoot / L"obs-plugins" / L"64bit" / kPluginDll, ignored);
  fs::remove(obsRoot / L"data" / L"obs-plugins" / kPluginName / L"locale" / kLocaleEn,
             ignored);
  fs::remove(obsRoot / L"data" / L"obs-plugins" / kPluginName / L"locale" / kLocaleRu,
             ignored);
  fs::remove(obsRoot / L"data" / L"obs-plugins" / kPluginName / L"locale", ignored);
  fs::remove(obsRoot / L"data" / L"obs-plugins" / kPluginName, ignored);
}

bool isRussianUi()
{
  return PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_RUSSIAN;
}

const wchar_t *title()
{
  return isRussianUi() ? kTitleRu : kTitleEn;
}

const wchar_t *tr(const wchar_t *ru, const wchar_t *en)
{
  return isRussianUi() ? ru : en;
}

std::wstring toLower(std::wstring value)
{
  std::transform(value.begin(), value.end(), value.begin(),
                 [](const wchar_t ch) { return static_cast<wchar_t>(std::towlower(ch)); });
  return value;
}

bool containsInsensitive(const std::wstring &value, const std::wstring &needle)
{
  return toLower(value).find(toLower(needle)) != std::wstring::npos;
}

bool pathsEqual(const fs::path &left, const fs::path &right)
{
  return CompareStringOrdinal(left.c_str(), -1, right.c_str(), -1, TRUE) == CSTR_EQUAL;
}

fs::path selfPath()
{
  std::vector<wchar_t> buffer(32768);
  const DWORD length = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
  if (length == 0 || length >= buffer.size()) {
    return {};
  }
  return fs::path(std::wstring(buffer.data(), length));
}

std::wstring formatWindowsError(const DWORD error)
{
  wchar_t *message = nullptr;
  const DWORD length = FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM |
                                        FORMAT_MESSAGE_IGNORE_INSERTS,
                                      nullptr, error, 0, reinterpret_cast<wchar_t *>(&message), 0,
                                      nullptr);
  std::wstring result = length != 0 && message != nullptr ? std::wstring(message, length)
                                                           : L"Windows error " + std::to_wstring(error);
  if (message != nullptr) {
    LocalFree(message);
  }
  while (!result.empty() && (result.back() == L'\r' || result.back() == L'\n' || result.back() == L' ')) {
    result.pop_back();
  }
  return result;
}

bool isAdministrator()
{
  SID_IDENTIFIER_AUTHORITY authority = SECURITY_NT_AUTHORITY;
  PSID administrators = nullptr;
  if (!AllocateAndInitializeSid(&authority, 2, SECURITY_BUILTIN_DOMAIN_RID,
                                DOMAIN_ALIAS_RID_ADMINS, 0, 0, 0, 0, 0, 0, &administrators)) {
    return false;
  }

  BOOL member = FALSE;
  const BOOL checked = CheckTokenMembership(nullptr, administrators, &member);
  FreeSid(administrators);
  return checked != FALSE && member != FALSE;
}

bool relaunchElevated(const fs::path &executable)
{
  const HINSTANCE result = ShellExecuteW(nullptr, L"runas", executable.c_str(), nullptr,
                                         executable.parent_path().c_str(), SW_SHOWNORMAL);
  return reinterpret_cast<INT_PTR>(result) > 32;
}

bool isObsRunning()
{
  const HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
  if (snapshot == INVALID_HANDLE_VALUE) {
    return false;
  }

  PROCESSENTRY32W entry{};
  entry.dwSize = sizeof(entry);
  bool running = false;
  if (Process32FirstW(snapshot, &entry)) {
    do {
      if (_wcsicmp(entry.szExeFile, L"obs64.exe") == 0 || _wcsicmp(entry.szExeFile, L"obs32.exe") == 0) {
        running = true;
        break;
      }
    } while (Process32NextW(snapshot, &entry));
  }
  CloseHandle(snapshot);
  return running;
}

std::optional<std::wstring> readRegistryString(HKEY key, const wchar_t *valueName)
{
  DWORD type = 0;
  DWORD size = 0;
  if (RegQueryValueExW(key, valueName, nullptr, &type, nullptr, &size) != ERROR_SUCCESS ||
      (type != REG_SZ && type != REG_EXPAND_SZ) || size < sizeof(wchar_t)) {
    return std::nullopt;
  }

  std::vector<wchar_t> buffer(size / sizeof(wchar_t) + 1, L'\0');
  if (RegQueryValueExW(key, valueName, nullptr, &type, reinterpret_cast<BYTE *>(buffer.data()),
                       &size) != ERROR_SUCCESS) {
    return std::nullopt;
  }

  std::wstring value(buffer.data());
  if (type == REG_EXPAND_SZ) {
    const DWORD required = ExpandEnvironmentStringsW(value.c_str(), nullptr, 0);
    if (required > 0) {
      std::vector<wchar_t> expanded(required);
      if (ExpandEnvironmentStringsW(value.c_str(), expanded.data(), required) != 0) {
        value.assign(expanded.data());
      }
    }
  }
  return value;
}

std::wstring executablePathFromRegistryValue(std::wstring value)
{
  if (value.empty()) {
    return value;
  }
  if (value.front() == L'"') {
    const size_t closing = value.find(L'"', 1);
    if (closing != std::wstring::npos) {
      return value.substr(1, closing - 1);
    }
  }
  const size_t comma = value.find(L',');
  if (comma != std::wstring::npos) {
    value.resize(comma);
  }
  return value;
}

bool isObsRoot(const fs::path &root)
{
  std::error_code error;
  return fs::is_regular_file(root / L"bin" / L"64bit" / L"obs64.exe", error);
}

std::optional<fs::path> normalizeObsRoot(fs::path candidate)
{
  if (candidate.empty()) {
    return std::nullopt;
  }

  std::error_code error;
  if (fs::is_regular_file(candidate, error)) {
    candidate = candidate.parent_path();
  }

  for (int depth = 0; depth < 5 && !candidate.empty(); ++depth) {
    if (isObsRoot(candidate)) {
      return candidate.lexically_normal();
    }
    candidate = candidate.parent_path();
  }
  return std::nullopt;
}

void addCandidate(std::vector<fs::path> &roots, const fs::path &candidate)
{
  const auto normalized = normalizeObsRoot(candidate);
  if (!normalized.has_value()) {
    return;
  }
  const bool duplicate = std::any_of(roots.begin(), roots.end(), [&](const fs::path &existing) {
    return pathsEqual(existing, *normalized);
  });
  if (!duplicate) {
    roots.push_back(*normalized);
  }
}

void addEnvironmentCandidate(std::vector<fs::path> &roots, const wchar_t *variable)
{
  const DWORD required = GetEnvironmentVariableW(variable, nullptr, 0);
  if (required == 0) {
    return;
  }
  std::vector<wchar_t> buffer(required);
  if (GetEnvironmentVariableW(variable, buffer.data(), required) != 0) {
    addCandidate(roots, fs::path(buffer.data()) / L"obs-studio");
  }
}

void addAppPathCandidate(std::vector<fs::path> &roots, HKEY hive, REGSAM view)
{
  HKEY key = nullptr;
  constexpr wchar_t subkey[] =
    L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\App Paths\\obs64.exe";
  if (RegOpenKeyExW(hive, subkey, 0, KEY_READ | view, &key) != ERROR_SUCCESS) {
    return;
  }
  if (const auto value = readRegistryString(key, nullptr); value.has_value()) {
    addCandidate(roots, executablePathFromRegistryValue(*value));
  }
  RegCloseKey(key);
}

void addUninstallCandidates(std::vector<fs::path> &roots, HKEY hive, REGSAM view)
{
  HKEY uninstall = nullptr;
  constexpr wchar_t path[] = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall";
  if (RegOpenKeyExW(hive, path, 0, KEY_READ | view, &uninstall) != ERROR_SUCCESS) {
    return;
  }

  DWORD index = 0;
  wchar_t name[512];
  DWORD nameLength = static_cast<DWORD>(std::size(name));
  while (RegEnumKeyExW(uninstall, index, name, &nameLength, nullptr, nullptr, nullptr, nullptr) ==
         ERROR_SUCCESS) {
    HKEY app = nullptr;
    if (RegOpenKeyExW(uninstall, name, 0, KEY_READ | view, &app) == ERROR_SUCCESS) {
      const auto displayName = readRegistryString(app, L"DisplayName");
      if (displayName.has_value() && containsInsensitive(*displayName, L"OBS Studio")) {
        if (const auto installLocation = readRegistryString(app, L"InstallLocation");
            installLocation.has_value()) {
          addCandidate(roots, *installLocation);
        }
        if (const auto displayIcon = readRegistryString(app, L"DisplayIcon");
            displayIcon.has_value()) {
          addCandidate(roots, executablePathFromRegistryValue(*displayIcon));
        }
      }
      RegCloseKey(app);
    }
    ++index;
    nameLength = static_cast<DWORD>(std::size(name));
  }
  RegCloseKey(uninstall);
}

std::vector<fs::path> findObsInstallations()
{
  std::vector<fs::path> roots;

  addAppPathCandidate(roots, HKEY_LOCAL_MACHINE, KEY_WOW64_64KEY);
  addAppPathCandidate(roots, HKEY_CURRENT_USER, KEY_WOW64_64KEY);
  addAppPathCandidate(roots, HKEY_LOCAL_MACHINE, KEY_WOW64_32KEY);
  addAppPathCandidate(roots, HKEY_CURRENT_USER, KEY_WOW64_32KEY);

  addUninstallCandidates(roots, HKEY_LOCAL_MACHINE, KEY_WOW64_64KEY);
  addUninstallCandidates(roots, HKEY_CURRENT_USER, KEY_WOW64_64KEY);
  addUninstallCandidates(roots, HKEY_LOCAL_MACHINE, KEY_WOW64_32KEY);
  addUninstallCandidates(roots, HKEY_CURRENT_USER, KEY_WOW64_32KEY);

  addEnvironmentCandidate(roots, L"ProgramW6432");
  addEnvironmentCandidate(roots, L"ProgramFiles");
  addEnvironmentCandidate(roots, L"ProgramFiles(x86)");
  addEnvironmentCandidate(roots, L"LOCALAPPDATA");

  return roots;
}

std::optional<fs::path> browseForObsRoot()
{
  const HRESULT initialized = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
  const bool shouldUninitialize = SUCCEEDED(initialized);

  IFileDialog *dialog = nullptr;
  HRESULT result = CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER,
                                    IID_PPV_ARGS(&dialog));
  if (FAILED(result) || dialog == nullptr) {
    if (shouldUninitialize) {
      CoUninitialize();
    }
    return std::nullopt;
  }

  DWORD options = 0;
  dialog->GetOptions(&options);
  dialog->SetOptions(options | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST);
  dialog->SetTitle(tr(L"Выберите корневую папку OBS Studio", L"Select the OBS Studio root folder"));

  std::optional<fs::path> selected;
  if (SUCCEEDED(dialog->Show(nullptr))) {
    IShellItem *item = nullptr;
    if (SUCCEEDED(dialog->GetResult(&item)) && item != nullptr) {
      PWSTR rawPath = nullptr;
      if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &rawPath)) && rawPath != nullptr) {
        selected = normalizeObsRoot(rawPath);
        CoTaskMemFree(rawPath);
      }
      item->Release();
    }
  }

  dialog->Release();
  if (shouldUninitialize) {
    CoUninitialize();
  }
  return selected;
}

std::optional<fs::path> chooseObsRoot()
{
  const std::vector<fs::path> found = findObsInstallations();
  if (!found.empty()) {
    std::wostringstream message;
    message << tr(L"Найдена OBS Studio:\n\n", L"OBS Studio was found at:\n\n")
            << found.front().wstring()
            << tr(L"\n\nУстановить плагин сюда?", L"\n\nInstall the plugin here?");
    const int answer = MessageBoxW(nullptr, message.str().c_str(), title(),
                                   MB_ICONQUESTION | MB_YESNOCANCEL | MB_DEFBUTTON1);
    if (answer == IDYES) {
      return found.front();
    }
    if (answer == IDCANCEL) {
      return std::nullopt;
    }
  } else {
    MessageBoxW(nullptr,
                tr(L"OBS Studio не найдена автоматически. Укажите её корневую папку вручную.",
                   L"OBS Studio was not found automatically. Select its root folder manually."),
                title(), MB_ICONINFORMATION | MB_OK);
  }
  return browseForObsRoot();
}

bool copyAtomically(const fs::path &source, const fs::path &destination, std::wstring &errorText)
{
  std::error_code error;
  fs::create_directories(destination.parent_path(), error);
  if (error) {
    const std::string narrowError = error.message();
    const std::wstring wideError(narrowError.begin(), narrowError.end());
    errorText = tr(L"Не удалось создать папку: ", L"Could not create directory: ") +
                destination.parent_path().wstring() + L"\n" + wideError;
    return false;
  }

  fs::path temporary = destination;
  temporary += L".ocba-installing";
  DeleteFileW(temporary.c_str());

  if (!CopyFileW(source.c_str(), temporary.c_str(), FALSE)) {
    errorText = tr(L"Не удалось скопировать файл:\n", L"Could not copy file:\n") +
                source.wstring() + L"\n\n" + formatWindowsError(GetLastError());
    DeleteFileW(temporary.c_str());
    return false;
  }

  if (!MoveFileExW(temporary.c_str(), destination.c_str(),
                   MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
    errorText = tr(L"Не удалось заменить файл:\n", L"Could not replace file:\n") +
                destination.wstring() + L"\n\n" + formatWindowsError(GetLastError());
    DeleteFileW(temporary.c_str());
    return false;
  }
  return true;
}

bool verifyPayload(const fs::path &directory, std::wstring &errorText)
{
  const std::vector<fs::path> required = {
    directory / kPluginDll,
    directory / kLocaleEn,
    directory / kLocaleRu,
  };
  for (const fs::path &file : required) {
    std::error_code error;
    if (!fs::is_regular_file(file, error)) {
      errorText = tr(L"Рядом с установщиком отсутствует обязательный файл:\n",
                     L"A required file is missing next to the installer:\n") +
                  file.filename().wstring();
      return false;
    }
  }
  return true;
}

int runInstaller()
{
  const fs::path executable = selfPath();
  if (executable.empty()) {
    MessageBoxW(nullptr, tr(L"Не удалось определить путь к установщику.",
                            L"Could not determine the installer path."),
                title(), MB_ICONERROR | MB_OK);
    return 1;
  }

  std::wstring errorText;
  const fs::path payloadDirectory = executable.parent_path();
  if (!verifyPayload(payloadDirectory, errorText)) {
    MessageBoxW(nullptr, errorText.c_str(), title(), MB_ICONERROR | MB_OK);
    return 2;
  }

  if (!isAdministrator()) {
    if (!relaunchElevated(executable)) {
      MessageBoxW(nullptr,
                  tr(L"Для установки плагина нужны права администратора.",
                     L"Administrator permission is required to install the plugin."),
                  title(), MB_ICONERROR | MB_OK);
      return 3;
    }
    return 0;
  }

  if (isObsRunning()) {
    MessageBoxW(nullptr,
                tr(L"OBS Studio сейчас запущена. Полностью закройте OBS и запустите установщик ещё раз.",
                   L"OBS Studio is running. Close OBS completely, then run the installer again."),
                title(), MB_ICONWARNING | MB_OK);
    return 4;
  }

  const std::optional<fs::path> obsRoot = chooseObsRoot();
  if (!obsRoot.has_value()) {
    return 0;
  }
  if (!isObsRoot(*obsRoot)) {
    MessageBoxW(nullptr,
                tr(L"В выбранной папке не найден bin\\64bit\\obs64.exe. Установка отменена.",
                   L"bin\\64bit\\obs64.exe was not found in the selected folder. Setup was cancelled."),
                title(), MB_ICONERROR | MB_OK);
    return 5;
  }

  const std::optional<InstallPaths> paths = installPathsFor(*obsRoot);
  if (!paths.has_value()) {
    MessageBoxW(nullptr,
                tr(L"Не удалось определить системную папку ProgramData.",
                   L"Could not determine the system ProgramData folder."),
                title(), MB_ICONERROR | MB_OK);
    return 6;
  }

  const fs::path localeEnDestination = paths->localeDirectory / kLocaleEn;
  const fs::path localeRuDestination = paths->localeDirectory / kLocaleRu;
  if (!copyAtomically(payloadDirectory / kPluginDll, paths->plugin, errorText) ||
      !copyAtomically(payloadDirectory / kLocaleEn, localeEnDestination, errorText) ||
      !copyAtomically(payloadDirectory / kLocaleRu, localeRuDestination, errorText)) {
    MessageBoxW(nullptr, errorText.c_str(), title(), MB_ICONERROR | MB_OK);
    return 7;
  }

  if (!paths->portable) {
    removeLegacyInstallation(*obsRoot);
  }

  std::wostringstream success;
  success << tr(L"Плагин успешно установлен в OBS Studio.",
                L"The plugin was installed successfully in OBS Studio.")
          << (paths->portable
                ? tr(L"\n\nОбнаружен портативный режим: использована папка OBS.",
                     L"\n\nPortable mode was detected: the OBS directory was used.")
                : tr(L"\n\nИспользована рекомендуемая системная папка плагинов.",
                     L"\n\nThe recommended system plugin directory was used."))
          << tr(L"\n\nDLL:\n", L"\n\nDLL:\n") << paths->plugin.wstring()
          << tr(L"\n\nЛокализации:\n", L"\n\nLocales:\n")
          << paths->localeDirectory.wstring()
          << tr(L"\n\nТеперь запустите OBS Studio.", L"\n\nYou can now start OBS Studio.");
  MessageBoxW(nullptr, success.str().c_str(), title(), MB_ICONINFORMATION | MB_OK);
  return 0;
}

} // namespace

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int)
{
  try {
    return runInstaller();
  } catch (const std::exception &error) {
    const std::string narrow(error.what());
    const std::wstring wide(narrow.begin(), narrow.end());
    const std::wstring message =
      tr(L"Непредвиденная ошибка установщика:\n", L"Unexpected installer error:\n") + wide;
    MessageBoxW(nullptr, message.c_str(), title(), MB_ICONERROR | MB_OK);
    return 100;
  } catch (...) {
    MessageBoxW(nullptr,
                tr(L"Непредвиденная неизвестная ошибка установщика.",
                   L"An unexpected unknown installer error occurred."),
                title(), MB_ICONERROR | MB_OK);
    return 101;
  }
}
