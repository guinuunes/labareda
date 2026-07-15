#pragma once

#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <mutex>
#include <string>
#include <windows.h>

namespace util {

enum class LogLevel { Dbg, Inf, Wrn, Err };

// Release: silent by default. Debug builds can enable verbose.
inline bool g_verbose =
#ifdef RUST_RELEASE
    false
#else
    true
#endif
    ;

inline const char* LevelTag(LogLevel l) {
  switch (l) {
    case LogLevel::Dbg: return "DBG";
    case LogLevel::Inf: return "INF";
    case LogLevel::Wrn: return "WRN";
    case LogLevel::Err: return "ERR";
  }
  return "???";
}

inline WORD LevelColor(LogLevel l) {
  switch (l) {
    case LogLevel::Dbg: return FOREGROUND_BLUE | FOREGROUND_GREEN | FOREGROUND_INTENSITY;
    case LogLevel::Inf: return FOREGROUND_GREEN | FOREGROUND_INTENSITY;
    case LogLevel::Wrn: return FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_INTENSITY;
    case LogLevel::Err: return FOREGROUND_RED | FOREGROUND_INTENSITY;
  }
  return FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE;
}

inline std::string NowStamp() {
  using namespace std::chrono;
  const auto now = system_clock::now();
  const auto ms = duration_cast<milliseconds>(now.time_since_epoch()) % 1000;
  const std::time_t t = system_clock::to_time_t(now);
  std::tm tm{};
  localtime_s(&tm, &t);
  char buf[32]{};
  std::snprintf(buf, sizeof(buf), "%02d:%02d:%02d.%03d",
                tm.tm_hour, tm.tm_min, tm.tm_sec, static_cast<int>(ms.count()));
  return buf;
}

inline void Log(LogLevel level, const char* fmt, ...) {
  // Release: no console spam
#ifdef RUST_RELEASE
  (void)level;
  (void)fmt;
  return;
#else
  if (level == LogLevel::Dbg && !g_verbose)
    return;

  static std::mutex mu;
  std::lock_guard lock(mu);

  char msg[2048]{};
  va_list args;
  va_start(args, fmt);
  std::vsnprintf(msg, sizeof(msg), fmt, args);
  va_end(args);

  HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
  CONSOLE_SCREEN_BUFFER_INFO info{};
  WORD old = FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE;
  if (h && GetConsoleScreenBufferInfo(h, &info))
    old = info.wAttributes;

  if (h)
    SetConsoleTextAttribute(h, LevelColor(level));

  std::printf("[%s] [%s] %s\n", NowStamp().c_str(), LevelTag(level), msg);

  if (h)
    SetConsoleTextAttribute(h, old);
#endif
}

#ifdef RUST_RELEASE
// Debug logs commented out for release builds
#define LOG_DBG(...) ((void)0)
#define LOG_INF(...) ((void)0)
#define LOG_WRN(...) ((void)0)
#define LOG_ERR(...) ((void)0)
#else
#define LOG_DBG(...) ::util::Log(::util::LogLevel::Dbg, __VA_ARGS__)
#define LOG_INF(...) ::util::Log(::util::LogLevel::Inf, __VA_ARGS__)
#define LOG_WRN(...) ::util::Log(::util::LogLevel::Wrn, __VA_ARGS__)
#define LOG_ERR(...) ::util::Log(::util::LogLevel::Err, __VA_ARGS__)
#endif

}  // namespace util
