#include "memory/process.hpp"

#include "util/log.hpp"

#include <tlhelp32.h>

namespace memory {

bool Process::Attach(const wchar_t* processName) {
  Close();

  HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
  if (snap == INVALID_HANDLE_VALUE) {
    LOG_ERR("CreateToolhelp32Snapshot(PROCESS) failed (%lu)", GetLastError());
    return false;
  }

  PROCESSENTRY32W pe{sizeof(pe)};
  DWORD foundPid = 0;
  if (Process32FirstW(snap, &pe)) {
    do {
      if (_wcsicmp(pe.szExeFile, processName) == 0) {
        foundPid = pe.th32ProcessID;
        break;
      }
    } while (Process32NextW(snap, &pe));
  }
  CloseHandle(snap);

  if (!foundPid) {
    LOG_WRN("process not found: waiting...");
    return false;
  }

  handle_ = OpenProcess(PROCESS_VM_READ | PROCESS_VM_WRITE | PROCESS_QUERY_INFORMATION,
                        FALSE, foundPid);
  if (!handle_) {
    LOG_ERR("OpenProcess failed pid=%lu err=%lu", foundPid, GetLastError());
    return false;
  }

  pid_ = foundPid;
  LOG_INF("attached pid=%lu", pid_);
  return true;
}

void Process::Close() {
  if (handle_ && handle_ != INVALID_HANDLE_VALUE) {
    CloseHandle(handle_);
  }
  handle_ = nullptr;
  pid_ = 0;
}

bool Process::IsAlive() const {
  if (!IsOpen())
    return false;
  DWORD code = 0;
  if (!GetExitCodeProcess(handle_, &code))
    return false;
  return code == STILL_ACTIVE;
}

uintptr_t Process::ModuleBase(const wchar_t* moduleName) const {
  if (!IsOpen())
    return 0;

  HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid_);
  if (snap == INVALID_HANDLE_VALUE) {
    LOG_ERR("CreateToolhelp32Snapshot(MODULE) failed (%lu)", GetLastError());
    return 0;
  }

  MODULEENTRY32W me{sizeof(me)};
  uintptr_t base = 0;
  if (Module32FirstW(snap, &me)) {
    do {
      if (_wcsicmp(me.szModule, moduleName) == 0) {
        base = reinterpret_cast<uintptr_t>(me.modBaseAddr);
        break;
      }
    } while (Module32NextW(snap, &me));
  }
  CloseHandle(snap);
  return base;
}

bool Process::RefreshModule(const wchar_t* moduleName, uintptr_t& outBase) {
  outBase = ModuleBase(moduleName);
  return outBase != 0;
}

bool Process::ReadRaw(uintptr_t address, void* buffer, size_t size) const {
  if (!IsOpen() || !buffer || !size || !IsLikelyUserPtr(address))
    return false;
  SIZE_T read = 0;
  if (!ReadProcessMemory(handle_, reinterpret_cast<LPCVOID>(address), buffer, size, &read))
    return false;
  return read == size;
}

bool Process::WriteRaw(uintptr_t address, const void* buffer, size_t size) const {
  if (!IsOpen() || !buffer || !size || !IsLikelyUserPtr(address))
    return false;
  SIZE_T written = 0;
  if (!WriteProcessMemory(handle_, reinterpret_cast<LPVOID>(address), buffer, size, &written))
    return false;
  return written == size;
}

}  // namespace memory
