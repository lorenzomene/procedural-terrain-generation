#ifndef NOMINMAX
#define NOMINMAX
#endif
#define GLFW_INCLUDE_NONE
#define GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3.h>
#include <GLFW/glfw3native.h>

#include "ui.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdlib>
#include <cwchar>
#include <sstream>
#include <stdexcept>

namespace terrain {
namespace {

constexpr int kGenerateButtonId = 1001;
constexpr int kBackendComboId = 1002;
constexpr int kResolutionComboId = 1003;
constexpr int kOctavesEditId = 1004;
constexpr int kErosionComboId = 1005;
constexpr int kPanelWidth = 292;
constexpr int kPanelHeight = 310;
constexpr int kControlLeft = 16;
constexpr int kControlWidth = 260;
constexpr int kResultPaddingX = 8;
constexpr int kResultPaddingY = 6;

constexpr std::array<int, 5> kResolutions = {100, 256, 512, 1024, 2048};
constexpr std::array<int, 6> kErosionIterations = {0, 5, 10, 25, 50, 100};

HWND createStatic(HWND parent, const wchar_t* text, int x, int y, int width, int height,
                  int controlId = 0, DWORD style = 0) {
  return CreateWindowExW(0, L"STATIC", text, WS_CHILD | WS_VISIBLE | style,
                         x, y, width, height, parent,
                         reinterpret_cast<HMENU>(static_cast<INT_PTR>(controlId)),
                         GetModuleHandleW(nullptr), nullptr);
}

void drawResultBox(const DRAWITEMSTRUCT& item, HFONT font) {
  const int savedDc = SaveDC(item.hDC);
  FillRect(item.hDC, &item.rcItem, GetSysColorBrush(COLOR_BTNFACE));
  SelectObject(item.hDC, font);
  SetBkMode(item.hDC, TRANSPARENT);
  SetTextColor(item.hDC, GetSysColor(COLOR_BTNTEXT));

  RECT textRect = item.rcItem;
  InflateRect(&textRect, -kResultPaddingX, -kResultPaddingY);
  const int length = GetWindowTextLengthW(item.hwndItem);
  std::wstring text(static_cast<std::size_t>(length) + 1, L'\0');
  const int copied = GetWindowTextW(item.hwndItem, text.data(), length + 1);
  DrawTextW(item.hDC, text.data(), copied, &textRect,
            DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX);
  RestoreDC(item.hDC, savedDc);
}

template <std::size_t Count>
int comboSelection(HWND combo, const std::array<int, Count>& values, const char* name) {
  const LRESULT selected = SendMessageW(combo, CB_GETCURSEL, 0, 0);
  if (selected < 0 || selected >= static_cast<LRESULT>(values.size())) {
    throw std::runtime_error(std::string("Invalid selection for ") + name + ".");
  }
  return values[static_cast<std::size_t>(selected)];
}

int editInteger(HWND edit, const char* name, int minimum, int maximum) {
  const int length = GetWindowTextLengthW(edit);
  std::wstring text(static_cast<std::size_t>(length) + 1, L'\0');
  const int copied = GetWindowTextW(edit, text.data(), length + 1);
  text.resize(static_cast<std::size_t>(copied));
  wchar_t* end = nullptr;
  const long value = std::wcstol(text.c_str(), &end, 10);
  if (text.empty() || end == text.c_str() || *end != L'\0' ||
      value < minimum || value > maximum) {
    throw std::runtime_error(std::string(name) + " must be between " +
                             std::to_string(minimum) + " and " + std::to_string(maximum) + ".");
  }
  return static_cast<int>(value);
}

}

NativeUi::NativeUi(GLFWwindow* window, const GenerationRequest& initialRequest)
    : parent_(glfwGetWin32Window(window)),
      font_(static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT))) {
  if (!parent_) {
    throw std::runtime_error("Could not access the native GLFW window for the controls.");
  }

  SetPropW(parent_, L"TerrainNativeUi", this);
  previousWindowProcedure_ = reinterpret_cast<WNDPROC>(SetWindowLongPtrW(
      parent_, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&NativeUi::windowProcedure)));
  createControls(initialRequest);

  RECT clientRect{};
  GetClientRect(parent_, &clientRect);
  positionControls(clientRect.right - clientRect.left, clientRect.bottom - clientRect.top);
}

NativeUi::~NativeUi() {
  if (parent_) {
    SetWindowLongPtrW(parent_, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(previousWindowProcedure_));
    RemovePropW(parent_, L"TerrainNativeUi");
  }
}

LRESULT CALLBACK NativeUi::windowProcedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
  auto* ui = static_cast<NativeUi*>(GetPropW(window, L"TerrainNativeUi"));
  if (ui) {
    if (message == WM_DRAWITEM && lParam != 0) {
      const auto& item = *reinterpret_cast<const DRAWITEMSTRUCT*>(lParam);
      if (item.hwndItem == ui->statusLabel_ || item.hwndItem == ui->timingLabel_) {
        drawResultBox(item, ui->font_);
        return TRUE;
      }
    }
    ui->handleMessage(message, wParam, lParam);
    if (message == WM_COMMAND && LOWORD(wParam) == kGenerateButtonId &&
        HIWORD(wParam) == BN_CLICKED) {
      return 0;
    }
  }

  return ui && ui->previousWindowProcedure_
             ? CallWindowProcW(ui->previousWindowProcedure_, window, message, wParam, lParam)
             : DefWindowProcW(window, message, wParam, lParam);
}

LRESULT NativeUi::handleMessage(UINT message, WPARAM wParam, LPARAM lParam) {
  if (message == WM_COMMAND && LOWORD(wParam) == kGenerateButtonId &&
      HIWORD(wParam) == BN_CLICKED && !generating_) {
    generateRequested_ = true;
  } else if (message == WM_SIZE) {
    positionControls(static_cast<int>(LOWORD(lParam)), static_cast<int>(HIWORD(lParam)));
  }
  return 0;
}

void NativeUi::createControls(const GenerationRequest& initialRequest) {
  panel_ = CreateWindowExW(WS_EX_CLIENTEDGE, L"STATIC", L"", WS_CHILD | WS_VISIBLE | SS_GRAYFRAME,
                           0, 0, kPanelWidth, kPanelHeight, parent_, nullptr,
                           GetModuleHandleW(nullptr), nullptr);
  statusLabel_ = createStatic(parent_, L"Pronto.", 16, 16, 500, 42, 0, SS_OWNERDRAW);
  timingLabel_ = createStatic(parent_, L"fBM: --\r\nErosion: --\r\nMesh: --", 16, 66, 420, 100,
                              0, SS_OWNERDRAW);
  backendLabel_ = createStatic(parent_, L"Backend", 0, 0, 1, 1);
  resolutionLabel_ = createStatic(parent_, L"Resolution", 0, 0, 1, 1);
  octavesLabel_ = createStatic(parent_, L"fBM octaves", 0, 0, 1, 1);
  erosionLabel_ = createStatic(parent_, L"Erosion iterations", 0, 0, 1, 1);

  backendCombo_ = CreateWindowExW(0, L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST,
                                  0, 0, 1, 1, parent_,
                                  reinterpret_cast<HMENU>(static_cast<INT_PTR>(kBackendComboId)),
                                  GetModuleHandleW(nullptr), nullptr);
  SendMessageW(backendCombo_, CB_ADDSTRING, 0,
               reinterpret_cast<LPARAM>(L"CPU sequential"));
  SendMessageW(backendCombo_, CB_ADDSTRING, 0,
               reinterpret_cast<LPARAM>(L"GPU compute (OpenGL)"));
  SendMessageW(backendCombo_, CB_SETCURSEL, 0, 0);

  resolutionCombo_ = CreateWindowExW(0, L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST,
                                     0, 0, 1, 1, parent_,
                                     reinterpret_cast<HMENU>(static_cast<INT_PTR>(kResolutionComboId)),
                                     GetModuleHandleW(nullptr), nullptr);
  for (const int resolution : kResolutions) {
    const std::wstring text = std::to_wstring(resolution) + L"x" + std::to_wstring(resolution);
    SendMessageW(resolutionCombo_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(text.c_str()));
  }
  const auto resolutionIt = std::find(kResolutions.begin(), kResolutions.end(), initialRequest.gridSize);
  SendMessageW(resolutionCombo_, CB_SETCURSEL,
               resolutionIt == kResolutions.end() ? 0 : resolutionIt - kResolutions.begin(), 0);

  octavesEdit_ = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_NUMBER,
                                 0, 0, 1, 1, parent_,
                                 reinterpret_cast<HMENU>(static_cast<INT_PTR>(kOctavesEditId)),
                                 GetModuleHandleW(nullptr), nullptr);
  SetWindowTextW(octavesEdit_, std::to_wstring(initialRequest.octaves).c_str());

  erosionCombo_ = CreateWindowExW(0, L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST,
                                  0, 0, 1, 1, parent_,
                                  reinterpret_cast<HMENU>(static_cast<INT_PTR>(kErosionComboId)),
                                  GetModuleHandleW(nullptr), nullptr);
  for (const int iterations : kErosionIterations) {
    const std::wstring text = std::to_wstring(iterations);
    SendMessageW(erosionCombo_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(text.c_str()));
  }
  const auto erosionIt = std::find(kErosionIterations.begin(), kErosionIterations.end(),
                                   initialRequest.erosionIterations);
  SendMessageW(erosionCombo_, CB_SETCURSEL,
               erosionIt == kErosionIterations.end() ? 0 : erosionIt - kErosionIterations.begin(), 0);

  generateButton_ = CreateWindowExW(0, L"BUTTON", L"Generate", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                                    0, 0, 1, 1, parent_,
                                    reinterpret_cast<HMENU>(static_cast<INT_PTR>(kGenerateButtonId)),
                                    GetModuleHandleW(nullptr), nullptr);

  for (HWND control : {panel_, statusLabel_, timingLabel_, backendLabel_, backendCombo_,
                       resolutionLabel_, resolutionCombo_, octavesLabel_, octavesEdit_,
                       erosionLabel_, erosionCombo_, generateButton_}) {
    setControlFont(control);
  }
}

void NativeUi::positionControls(int clientWidth, int clientHeight) {
  if (!panel_) {
    return;
  }

  const int panelX = std::max(0, clientWidth - kPanelWidth - 16);
  const int panelY = 16;
  SetWindowPos(panel_, HWND_TOP, panelX, panelY, kPanelWidth, kPanelHeight, SWP_NOACTIVATE);

  const int labelX = panelX + kControlLeft;
  const int fieldX = panelX + 136;
  SetWindowPos(backendLabel_, HWND_TOP, labelX, panelY + 18, 112, 22, SWP_NOACTIVATE);
  SetWindowPos(backendCombo_, HWND_TOP, fieldX, panelY + 14, 128, 250, SWP_NOACTIVATE);
  SetWindowPos(resolutionLabel_, HWND_TOP, labelX, panelY + 62, 112, 22, SWP_NOACTIVATE);
  SetWindowPos(resolutionCombo_, HWND_TOP, fieldX, panelY + 58, 128, 250, SWP_NOACTIVATE);
  SetWindowPos(octavesLabel_, HWND_TOP, labelX, panelY + 106, 112, 22, SWP_NOACTIVATE);
  SetWindowPos(octavesEdit_, HWND_TOP, fieldX, panelY + 102, 128, 24, SWP_NOACTIVATE);
  SetWindowPos(erosionLabel_, HWND_TOP, labelX, panelY + 150, 112, 22, SWP_NOACTIVATE);
  SetWindowPos(erosionCombo_, HWND_TOP, fieldX, panelY + 146, 128, 250, SWP_NOACTIVATE);
  SetWindowPos(generateButton_, HWND_TOP, labelX, panelY + 198, kControlWidth, 32, SWP_NOACTIVATE);

  SetWindowPos(statusLabel_, HWND_TOP, 16, 16, std::max(220, panelX - 32), 42, SWP_NOACTIVATE);
  SetWindowPos(timingLabel_, HWND_TOP, 16, 66, std::max(220, panelX - 32), 100, SWP_NOACTIVATE);
  (void)clientHeight;
}

void NativeUi::setControlFont(HWND control) {
  SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(font_), TRUE);
}

bool NativeUi::consumeGenerateRequest() {
  const bool requested = generateRequested_;
  generateRequested_ = false;
  return requested;
}

GenerationBackend NativeUi::readBackend() const {
  const LRESULT selected = SendMessageW(backendCombo_, CB_GETCURSEL, 0, 0);
  return selected == 1 ? GenerationBackend::Compute : GenerationBackend::Sequential;
}

GenerationRequest NativeUi::readRequest() const {
  return {comboSelection(resolutionCombo_, kResolutions, "resolution"),
          editInteger(octavesEdit_, "Octaves", 2, 8),
          comboSelection(erosionCombo_, kErosionIterations, "erosion iterations")};
}

void NativeUi::setComputeAvailable(bool available) {
  if (available) {
    return;
  }
  SendMessageW(backendCombo_, CB_DELETESTRING, 1, 0);
  SendMessageW(backendCombo_, CB_SETCURSEL, 0, 0);
}

void NativeUi::setGenerating(bool generating) {
  generating_ = generating;
  EnableWindow(resolutionCombo_, !generating);
  EnableWindow(backendCombo_, !generating);
  EnableWindow(octavesEdit_, !generating);
  EnableWindow(erosionCombo_, !generating);
  EnableWindow(generateButton_, !generating);
}

void NativeUi::setStatus(const std::wstring& status) {
  SetWindowTextW(statusLabel_, status.c_str());
}

void NativeUi::setGenerationResult(GenerationBackend backend,
                                   const GenerationRequest& request,
                                   const GenerationResult& result) {
  const Timings& timings = result.timings;
  std::wostringstream status;
  status << L"Terrain " << request.gridSize << L"x" << request.gridSize
         << L" generated ("
         << (backend == GenerationBackend::Compute ? L"GPU compute" : L"CPU sequential")
         << L").";
  SetWindowTextW(statusLabel_, status.str().c_str());

  std::wostringstream timing;
  timing << L"fBM: " << formatDuration(timings.fbmMs) << L"\r\n"
       << L"Erosion: " << formatDuration(timings.erosionMs) << L"\r\n"
       << L"Mesh: " << formatDuration(timings.meshMs) << L"\r\n"
       << L"Total calculations: " << formatDuration(timings.calculationsMs) << L"\r\n"
       << L"Generation: " << formatDuration(timings.generationMs);
  SetWindowTextW(timingLabel_, timing.str().c_str());
}

std::wstring NativeUi::formatDuration(double milliseconds) {
  std::wostringstream text;
  text.setf(std::ios::fixed);
  text.precision(milliseconds < 1000.0 ? 2 : 1);
  if (milliseconds < 1000.0) {
    text << milliseconds << L" ms";
  } else {
    text << milliseconds / 1000.0 << L" s";
  }
  return text.str();
}

}
