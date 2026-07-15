#pragma once

#include <cstdint>
#include <windows.h>

struct ID3D11Device;
struct ID3D11DeviceContext;
struct IDXGISwapChain;
struct ID3D11RenderTargetView;

namespace render {

class Overlay {
public:
  bool Create(const wchar_t* targetWindowHint = nullptr);
  void Shutdown();

  bool BeginFrame();
  void EndFrame();

  // Sync overlay rect to game window; returns false if game window missing
  bool SyncToGameWindow();

  HWND Hwnd() const { return hwnd_; }
  float Width() const { return static_cast<float>(width_); }
  float Height() const { return static_cast<float>(height_); }

  void SetClickThrough(bool enabled);
  bool ClickThrough() const { return click_through_; }

  bool IsRunning() const { return running_; }
  void RequestClose() { running_ = false; }

  // Pump Win32 messages; returns false on WM_QUIT
  bool PollMessages();

private:
  bool CreateDeviceD3D();
  void CleanupDeviceD3D();
  void CreateRenderTarget();
  void CleanupRenderTarget();

  static LRESULT CALLBACK WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

  HWND hwnd_ = nullptr;
  HWND game_hwnd_ = nullptr;
  WNDCLASSEXW wc_{};

  ID3D11Device* device_ = nullptr;
  ID3D11DeviceContext* context_ = nullptr;
  IDXGISwapChain* swap_ = nullptr;
  ID3D11RenderTargetView* rtv_ = nullptr;

  int width_ = 0;
  int height_ = 0;
  bool running_ = false;
  bool click_through_ = true;
  bool imgui_ready_ = false;
};

}  // namespace render
