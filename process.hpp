#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include <windows.h>

namespace memory {

class Process {
public:
  Process() = default;
  ~Process() { Close(); }

  Process(const Process&) = delete;
  Process& operator=(const Process&) = delete;

  bool Attach(const wchar_t* processName);
  void Close();
  bool IsOpen() const { return handle_ != nullptr && handle_ != INVALID_HANDLE_VALUE; }
  bool IsAlive() const;

  DWORD Pid() const { return pid_; }
  HANDLE Handle() const { return handle_; }

  uintptr_t ModuleBase(const wchar_t* moduleName) const;
  bool RefreshModule(const wchar_t* moduleName, uintptr_t& outBase);

  bool ReadRaw(uintptr_t address, void* buffer, size_t size) const;
  bool WriteRaw(uintptr_t address, const void* buffer, size_t size) const;

  template <typename T>
  T Read(uintptr_t address) const {
    T value{};
    ReadRaw(address, &value, sizeof(T));
    return value;
  }

  template <typename T>
  bool Read(uintptr_t address, T& out) const {
    return ReadRaw(address, &out, sizeof(T));
  }

  template <typename T>
  bool Write(uintptr_t address, const T& value) const {
    return WriteRaw(address, &value, sizeof(T));
  }

  static bool IsLikelyUserPtr(uintptr_t p) {
    return p >= 0x10000ULL && p < 0x00007FFFFFFFFFFFULL;
  }

private:
  HANDLE handle_ = nullptr;
  DWORD pid_ = 0;
};

// Global attached process
inline Process g_proc;

}  // namespace memory
