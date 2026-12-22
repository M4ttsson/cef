// Copyright (c) 2026 The Chromium Embedded Framework Authors. All rights
// reserved. Use of this source code is governed by a BSD-style license that
// can be found in the LICENSE file.

#include <windows.h>

#include <vector>

#include "include/base/cef_callback.h"
#include "include/test/cef_test_helpers.h"
#include "include/wrapper/cef_closure_task.h"
#include "tests/ceftests/test_handler.h"
#include "tests/ceftests/test_util.h"
#include "tests/gtest/include/gtest/gtest.h"

#if CEF_API_ADDED(CEF_EXPERIMENTAL)

namespace {

constexpr int kViewWidth = 784;
constexpr int kViewHeight = 700;

class OsrModalDialogTestHandler : public TestHandler,
                                  public CefRenderHandler,
                                  public CefTestModalDialogCallback {
 public:
  void RunTest() override {
    SetSignalTestCompletionCount(1);
    SetTestTimeout();
    CefPostTask(TID_UI,
                base::BindOnce(&OsrModalDialogTestHandler::Create, this));
  }

  CefRefPtr<CefRenderHandler> GetRenderHandler() override { return this; }

  void GetViewRect(CefRefPtr<CefBrowser> browser, CefRect& rect) override {
    rect = CefRect(0, 0, kViewWidth, kViewHeight);
  }

  void OnPaint(CefRefPtr<CefBrowser> browser,
               PaintElementType type,
               const RectList& dirtyRects,
               const void* buffer,
               int width,
               int height) override {}

  void OnLoadEnd(CefRefPtr<CefBrowser> browser,
                 CefRefPtr<CefFrame> frame,
                 int httpStatusCode) override {
    const CefSize compact(250, 40);
    const CefSize tall(250, 220);
    EXPECT_TRUE(CefRunWindowlessModalDialogForTests(
        browser, {compact, tall, compact}, this));
    EXPECT_EQ(3U, heights_.size());
    if (heights_.size() == 3U) {
      EXPECT_GT(heights_[1], heights_[0]);
      EXPECT_EQ(heights_[0], heights_[2]);
    }
    // Let WebContents finish notifying load observers before closing it.
    CefPostTask(TID_UI,
                base::BindOnce(&OsrModalDialogTestHandler::DestroyTest, this));
  }

  void OnDialogPositioned(CefWindowHandle dialog,
                          const CefSize& preferred_size) override {
    SCOPED_TRACE(heights_.size());
    EXPECT_EQ(owner_, ::GetWindow(dialog, GW_OWNER));
    RECT owner_rect;
    RECT actual;
    ASSERT_TRUE(::GetWindowRect(owner_, &owner_rect));
    ASSERT_TRUE(::GetWindowRect(dialog, &actual));
    heights_.push_back(actual.bottom - actual.top);
    EXPECT_EQ(preferred_size.width, actual.right - actual.left);
    EXPECT_EQ(preferred_size.height, actual.bottom - actual.top);
    EXPECT_EQ(
        owner_rect.left +
            (owner_rect.right - owner_rect.left - preferred_size.width) / 2,
        actual.left);
    EXPECT_EQ(
        owner_rect.top +
            (owner_rect.bottom - owner_rect.top - preferred_size.height) / 2,
        actual.top);
  }

  void OnBeforeClose(CefRefPtr<CefBrowser> browser) override {
    EXPECT_TRUE(::DestroyWindow(owner_));
    TestHandler::OnBeforeClose(browser);
  }

 private:
  void Create() {
    const auto dpi = ::GetDpiForSystem();
    owner_ = ::CreateWindowExW(
        0, L"STATIC", L"", WS_POPUP, 40, 40,
        ::MulDiv(kViewWidth, dpi, USER_DEFAULT_SCREEN_DPI),
        ::MulDiv(kViewHeight, dpi, USER_DEFAULT_SCREEN_DPI), nullptr, nullptr,
        ::GetModuleHandleW(nullptr), nullptr);
    CefWindowInfo info;
    info.SetAsWindowless(owner_);
    if (!owner_ || !CefBrowserHost::CreateBrowserSync(info, this, "about:blank",
                                                      CefBrowserSettings(),
                                                      nullptr, nullptr)) {
      ADD_FAILURE() << "Could not create the windowless browser and its owner";
      if (owner_) {
        ::DestroyWindow(owner_);
      }
      DestroyTest();
    }
    SignalTestCompletion();
  }

  HWND owner_ = nullptr;
  std::vector<int> heights_;

  IMPLEMENT_REFCOUNTING(OsrModalDialogTestHandler);
};

}  // namespace

TEST(OSRTest, ModalDialogResizesAroundNativeOwner) {
  CefRefPtr<OsrModalDialogTestHandler> handler =
      new OsrModalDialogTestHandler();
  handler->ExecuteTest();
  ReleaseAndWaitForDestructor(handler);
}

#endif  // CEF_API_ADDED(CEF_EXPERIMENTAL)
