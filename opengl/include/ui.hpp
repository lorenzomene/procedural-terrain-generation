#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "terrain.hpp"

#include <string>

struct GLFWwindow;

namespace terrain {

class NativeUi {
public:
  NativeUi(GLFWwindow* window, const GenerationRequest& initialRequest);
  ~NativeUi();

  NativeUi(const NativeUi&) = delete;
  NativeUi& operator=(const NativeUi&) = delete;

  bool consumeGenerateRequest();
  GenerationBackend readBackend() const;
  GenerationRequest readRequest() const;
  void setComputeAvailable(bool available);
  void setGenerating(bool generating);
  void setStatus(const std::wstring& status);
  void setGenerationResult(GenerationBackend backend,
                           const GenerationRequest& request,
                           const GenerationResult& result);

private:
  static LRESULT CALLBACK windowProcedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
  LRESULT handleMessage(UINT message, WPARAM wParam, LPARAM lParam);

  void createControls(const GenerationRequest& initialRequest);
  void positionControls(int clientWidth, int clientHeight);
  void setControlFont(HWND control);
  static std::wstring formatDuration(double milliseconds);

  HWND parent_ = nullptr;
  WNDPROC previousWindowProcedure_ = nullptr;
  HFONT font_ = nullptr;
  HWND panel_ = nullptr;
  HWND statusLabel_ = nullptr;
  HWND timingLabel_ = nullptr;
  HWND backendLabel_ = nullptr;
  HWND backendCombo_ = nullptr;
  HWND resolutionLabel_ = nullptr;
  HWND resolutionCombo_ = nullptr;
  HWND octavesLabel_ = nullptr;
  HWND octavesEdit_ = nullptr;
  HWND erosionLabel_ = nullptr;
  HWND erosionCombo_ = nullptr;
  HWND generateButton_ = nullptr;
  bool generateRequested_ = false;
  bool generating_ = false;
};

}
