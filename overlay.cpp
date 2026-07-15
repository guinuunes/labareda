#include "render/overlay.hpp"

#include "util/log.hpp"
#include "util/strings.hpp"

#include <d3d11.h>
#include <dwmapi.h>

#include "imgui.h"
#include "imgui_impl_dx11.h"
#include "imgui_impl_win32.h"

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "dwmapi.lib")

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam,
                                                            LPARAM lParam);

namespace render {
namespace {

BOOL CALLBACK EnumWindowsProc(HWND hwnd, LPARAM lParam) {
  auto* out = reinterpret_cast<HWND*>(lParam);
  if (!IsWindowVisible(hwnd))
    return TRUE;

  DWORD pid = 0;
  GetWindowThreadProcessId(hwnd, &pid);
  // filled later via process pid match from outside — use title heuristic here
  wchar_t title[256]{};
  GetWindowTextW(hwnd, title, 256);
  if (title[0] == 0)
    return TRUE;

  // Rust client window title is typically "Rust"
  if (_wcsicmp(title, L"Rust") == 0) {
    *out = hwnd;
    return FALSE;
  }
  return TRUE;
}

HWND FindRustWindow() {
  HWND found = nullptr;
  EnumWindows(EnumWindowsProc, reinterpret_cast<LPARAM>(&found));
  return found;
}

}  // namespace

LRESULT CALLBACK Overlay::WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
  if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam))
    return true;

  switch (msg) {
    case WM_SIZE:
      return 0;
    case WM_DESTROY:
      PostQuitMessage(0);
      return 0;
    default:
      break;
  }
  return DefWindowProcW(hWnd, msg, wParam, lParam);
}

bool Overlay::Create(const wchar_t* /*targetWindowHint*/) {
  game_hwnd_ = FindRustWindow();
  if (!game_hwnd_) {
    LOG_WRN("Rust window not found yet — using primary monitor size");
  }

  wc_ = {};
  wc_.cbSize = sizeof(wc_);
  wc_.style = CS_HREDRAW | CS_VREDRAW;
  wc_.lpfnWndProc = WndProc;
  wc_.hInstance = GetModuleHandleW(nullptr);
  wc_.lpszClassName = L"RustExternalOverlayCls";
  RegisterClassExW(&wc_);

  int x = 0, y = 0, w = GetSystemMetrics(SM_CXSCREEN), h = GetSystemMetrics(SM_CYSCREEN);
  if (game_hwnd_) {
    RECT r{};
    GetClientRect(game_hwnd_, &r);
    POINT tl{r.left, r.top};
    ClientToScreen(game_hwnd_, &tl);
    x = tl.x;
    y = tl.y;
    w = r.right - r.left;
    h = r.bottom - r.top;
  }
  width_ = w;
  height_ = h;

  hwnd_ = CreateWindowExW(
      WS_EX_TOPMOST | WS_EX_TRANSPARENT | WS_EX_LAYERED | WS_EX_TOOLWINDOW,
      wc_.lpszClassName, L" ", WS_POPUP, x, y, w, h, nullptr, nullptr, wc_.hInstance, nullptr);

  if (!hwnd_) {
    LOG_ERR("CreateWindowEx failed (%lu)", GetLastError());
    return false;
  }

  SetLayeredWindowAttributes(hwnd_, RGB(0, 0, 0), 255, LWA_ALPHA);
  MARGINS margins{-1};
  DwmExtendFrameIntoClientArea(hwnd_, &margins);

  // Hide overlay from recordings / screenshots (WDA_EXCLUDEFROMCAPTURE).
  // Fall back to WDA_MONITOR on older builds (appears black in capture).
  if (!SetWindowDisplayAffinity(hwnd_, WDA_EXCLUDEFROMCAPTURE)) {
    if (!SetWindowDisplayAffinity(hwnd_, WDA_MONITOR)) {
      LOG_WRN("SetWindowDisplayAffinity failed (%lu)", GetLastError());
    } else {
      LOG_INF("display affinity: WDA_MONITOR");
    }
  } else {
    LOG_INF("display affinity: WDA_EXCLUDEFROMCAPTURE");
  }

  if (!CreateDeviceD3D()) {
    LOG_ERR("D3D11 device creation failed");
    Shutdown();
    return false;
  }

  ShowWindow(hwnd_, SW_SHOWDEFAULT);
  UpdateWindow(hwnd_);

  IMGUI_CHECKVERSION();
  ImGui::CreateContext();
  ImGuiIO& io = ImGui::GetIO();
  io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
  io.IniFilename = nullptr;

  ImGui::StyleColorsDark();
  ImGui_ImplWin32_Init(hwnd_);
  ImGui_ImplDX11_Init(device_, context_);
  imgui_ready_ = true;
  running_ = true;
  click_through_ = true;

  LOG_INF("overlay ready %dx%d", width_, height_);
  return true;
}

void Overlay::Shutdown() {
  if (imgui_ready_) {
    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    imgui_ready_ = false;
  }
  CleanupDeviceD3D();
  if (hwnd_) {
    DestroyWindow(hwnd_);
    hwnd_ = nullptr;
  }
  UnregisterClassW(wc_.lpszClassName, wc_.hInstance);
  running_ = false;
}

bool Overlay::CreateDeviceD3D() {
  // BitBlt / DISCARD is required for WS_EX_LAYERED + DwmExtendFrameIntoClientArea
  // transparency. FLIP_DISCARD fills the window opaque/black and breaks the overlay.
  DXGI_SWAP_CHAIN_DESC sd{};
  sd.BufferCount = 2;
  sd.BufferDesc.Width = static_cast<UINT>(width_);
  sd.BufferDesc.Height = static_cast<UINT>(height_);
  sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
  sd.BufferDesc.RefreshRate.Numerator = 0;
  sd.BufferDesc.RefreshRate.Denominator = 1;
  sd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
  sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
  sd.OutputWindow = hwnd_;
  sd.SampleDesc.Count = 1;
  sd.Windowed = TRUE;
  sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

  const D3D_FEATURE_LEVEL levels[] = {D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0};
  D3D_FEATURE_LEVEL fl{};
  HRESULT hr = D3D11CreateDeviceAndSwapChain(
      nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, levels, 2, D3D11_SDK_VERSION, &sd, &swap_,
      &device_, &fl, &context_);
  if (FAILED(hr))
    return false;

  IDXGIDevice1* dxgiDevice = nullptr;
  if (SUCCEEDED(device_->QueryInterface(__uuidof(IDXGIDevice1), (void**)&dxgiDevice))) {
    dxgiDevice->SetMaximumFrameLatency(1);
    dxgiDevice->Release();
  }

  CreateRenderTarget();
  return true;
}

void Overlay::CleanupDeviceD3D() {
  CleanupRenderTarget();
  if (swap_) {
    swap_->Release();
    swap_ = nullptr;
  }
  if (context_) {
    context_->Release();
    context_ = nullptr;
  }
  if (device_) {
    device_->Release();
    device_ = nullptr;
  }
}

void Overlay::CreateRenderTarget() {
  ID3D11Texture2D* back = nullptr;
  swap_->GetBuffer(0, IID_PPV_ARGS(&back));
  if (back) {
    device_->CreateRenderTargetView(back, nullptr, &rtv_);
    back->Release();
  }
}

void Overlay::CleanupRenderTarget() {
  if (rtv_) {
    rtv_->Release();
    rtv_ = nullptr;
  }
}

bool Overlay::SyncToGameWindow() {
  if (!game_hwnd_ || !IsWindow(game_hwnd_)) {
    game_hwnd_ = FindRustWindow();
    if (!game_hwnd_)
      return false;
  }

  RECT r{};
  if (!GetClientRect(game_hwnd_, &r))
    return false;
  POINT tl{0, 0};
  ClientToScreen(game_hwnd_, &tl);
  const int w = r.right - r.left;
  const int h = r.bottom - r.top;
  if (w <= 0 || h <= 0)
    return false;

  RECT cur{};
  GetWindowRect(hwnd_, &cur);
  if (cur.left != tl.x || cur.top != tl.y || width_ != w || height_ != h) {
    width_ = w;
    height_ = h;
    SetWindowPos(hwnd_, HWND_TOPMOST, tl.x, tl.y, w, h, SWP_NOACTIVATE);

    if (swap_) {
      CleanupRenderTarget();
      swap_->ResizeBuffers(0, static_cast<UINT>(w), static_cast<UINT>(h), DXGI_FORMAT_UNKNOWN, 0);
      CreateRenderTarget();
    }
  }
  return true;
}

void Overlay::SetClickThrough(bool enabled) {
  if (!hwnd_ || click_through_ == enabled)
    return;
  click_through_ = enabled;
  LONG_PTR ex = GetWindowLongPtrW(hwnd_, GWL_EXSTYLE);
  if (enabled)
    ex |= WS_EX_TRANSPARENT;
  else
    ex &= ~WS_EX_TRANSPARENT;
  SetWindowLongPtrW(hwnd_, GWL_EXSTYLE, ex);
}

bool Overlay::PollMessages() {
  MSG msg;
  while (PeekMessageW(&msg, nullptr, 0U, 0U, PM_REMOVE)) {
    TranslateMessage(&msg);
    DispatchMessageW(&msg);
    if (msg.message == WM_QUIT) {
      running_ = false;
      return false;
    }
  }
  return true;
}

bool Overlay::BeginFrame() {
  if (!running_ || !imgui_ready_)
    return false;

  ImGui_ImplDX11_NewFrame();
  ImGui_ImplWin32_NewFrame();
  ImGui::NewFrame();
  return true;
}

void Overlay::EndFrame() {
  ImGui::Render();
  const float clear[4] = {0.f, 0.f, 0.f, 0.f};
  context_->OMSetRenderTargets(1, &rtv_, nullptr);
  context_->ClearRenderTargetView(rtv_, clear);
  ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
  // SyncInterval 0 = uncapped; flip/tearing is incompatible with layered alpha overlays
  swap_->Present(0, 0);
}

}  // namespace render
