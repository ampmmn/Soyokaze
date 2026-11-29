#include "pch.h"
#include "hotkey/HotKeyCaptureWindow.h"
#include "hotkey/VirtualKeyDefine.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

namespace {
	constexpr int CAPTURE_WINDOW_WIDTH = 300;
	constexpr int CAPTURE_WINDOW_HEIGHT = 88;
}

struct HotKeyCaptureWindow::PImpl
{
	bool mIsCapturing{false};
	bool mIsCaptured{false};
	bool mIsFinishing{false};
	bool mPendingCaptureResult{false};
	bool mAllowWin{false};
	bool mParentWasEnabled{false};
	HWND mParentHwnd{nullptr};
	HHOOK mKeyboardHook{nullptr};
	HOTKEY_ATTR mCapturedAttribute;
	bool mKeyStates[256]{};
	UINT mFinishingVirtualKey{0};
};

HotKeyCaptureWindow* HotKeyCaptureWindow::sActiveCaptureWindow = nullptr;

BEGIN_MESSAGE_MAP(HotKeyCaptureWindow, CWnd)
	ON_WM_PAINT()
	ON_WM_CLOSE()
END_MESSAGE_MAP()

/**
  キーキャプチャ用ウインドウを生成する
*/
HotKeyCaptureWindow::HotKeyCaptureWindow() : in(new PImpl)
{
}

/**
  キーキャプチャ用ウインドウを破棄する
*/
HotKeyCaptureWindow::~HotKeyCaptureWindow()
{
	if (GetSafeHwnd() != nullptr) {
		DestroyWindow();
	}
}

/**
  キー入力を受け付け、ホットキー属性を返す
  @return true:入力成功  false:Escキーによるキャンセルまたはウインドウ作成失敗
  @param[in]  parent    親ウインドウ
  @param[out] attr      入力されたホットキー属性
  @param[in]  allowWin  Winキーを修飾キーとして受け付けるか
*/
bool HotKeyCaptureWindow::Capture(CWnd* parent, HOTKEY_ATTR& attr, bool allowWin)
{
	in->mIsCapturing = false;
	in->mIsCaptured = false;
	in->mIsFinishing = false;
	in->mPendingCaptureResult = false;
	in->mAllowWin = allowWin;
	in->mParentHwnd = parent == nullptr ? nullptr : parent->GetSafeHwnd();
	in->mParentWasEnabled = in->mParentHwnd != nullptr && ::IsWindowEnabled(in->mParentHwnd) != FALSE;
	in->mCapturedAttribute.Reset();
	in->mFinishingVirtualKey = 0;

	if (sActiveCaptureWindow != nullptr) {
		return false;
	}

	LPCTSTR className = AfxRegisterWndClass(
		CS_DBLCLKS,
		::LoadCursor(nullptr, IDC_ARROW),
		(HBRUSH)(COLOR_WINDOW + 1),
		nullptr);

	CRect windowRect(0, 0, CAPTURE_WINDOW_WIDTH, CAPTURE_WINDOW_HEIGHT);
	if (in->mParentHwnd != nullptr && ::IsWindow(in->mParentHwnd)) {
		CRect parentRect;
		::GetWindowRect(in->mParentHwnd, &parentRect);
		windowRect.OffsetRect(
			parentRect.left + (parentRect.Width() - windowRect.Width()) / 2,
			parentRect.top + (parentRect.Height() - windowRect.Height()) / 2);
	}
	else {
		int screenWidth = ::GetSystemMetrics(SM_CXSCREEN);
		int screenHeight = ::GetSystemMetrics(SM_CYSCREEN);
		windowRect.OffsetRect(
			(screenWidth - windowRect.Width()) / 2,
			(screenHeight - windowRect.Height()) / 2);
	}

	if (CreateEx(
		WS_EX_TOOLWINDOW,
		className,
		_T(""),
		WS_POPUP | WS_BORDER,
		windowRect,
		parent,
		0) == FALSE) {
		return false;
	}

	for (int vk = 0; vk < 256; ++vk) {
		in->mKeyStates[vk] = (::GetAsyncKeyState(vk) & 0x8000) != 0;
	}

	in->mKeyboardHook = ::SetWindowsHookEx(
		WH_KEYBOARD_LL,
		LowLevelKeyboardProc,
		::GetModuleHandle(nullptr),
		0);
	if (in->mKeyboardHook == nullptr) {
		DestroyWindow();
		return false;
	}

	sActiveCaptureWindow = this;
	// 親を一時的に無効化し、キャプチャ中に親の操作が行われないようにする。
	if (in->mParentWasEnabled) {
		::EnableWindow(in->mParentHwnd, FALSE);
	}
	in->mIsCapturing = true;
	ShowWindow(SW_SHOW);
	UpdateWindow();
	SetForegroundWindow();
	SetFocus();

	// MFCのメッセージ前処理を保ちながら、入力が完了するまでUIスレッドのメッセージを処理する。
	MSG msg;
	while (in->mIsCapturing) {
		bool hasMessage = false;
		while (in->mIsCapturing && ::PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) {
			hasMessage = true;
			if (msg.message == WM_QUIT) {
				::PostQuitMessage((int)msg.wParam);
				in->mIsCapturing = false;
				break;
			}

			if (msg.hwnd == GetSafeHwnd() || AfxGetApp()->PreTranslateMessage(&msg) == FALSE) {
				::TranslateMessage(&msg);
				::DispatchMessage(&msg);
			}
		}

		if (in->mIsCapturing && hasMessage == false) {
			::WaitMessage();
		}
	}

	if (in->mKeyboardHook != nullptr) {
		::UnhookWindowsHookEx(in->mKeyboardHook);
		in->mKeyboardHook = nullptr;
	}
	sActiveCaptureWindow = nullptr;
	if (GetSafeHwnd() != nullptr) {
		DestroyWindow();
	}

	if (in->mParentWasEnabled && in->mParentHwnd != nullptr && ::IsWindow(in->mParentHwnd)) {
		::EnableWindow(in->mParentHwnd, TRUE);
		::SetActiveWindow(in->mParentHwnd);
	}

	if (in->mIsCaptured) {
		attr = in->mCapturedAttribute;
		return true;
	}
	return false;
}

/**
  仮想キーコードと修飾キーからホットキー属性を生成する
  @return true:属性を生成できた  false:定義されていないキーまたはEscキー
  @param[in]  virtualKey  仮想キーコード
  @param[in]  modifiers   修飾キー
  @param[in]  allowWin    Winキーを修飾キーとして受け付けるか
  @param[out] attr        生成されたホットキー属性
*/
bool HotKeyCaptureWindow::CreateAttributeFromKey(UINT virtualKey, UINT modifiers, bool allowWin, HOTKEY_ATTR& attr)
{
	if (virtualKey == VK_ESCAPE) {
		return false;
	}

	if (allowWin == false) {
		modifiers &= ~MOD_WIN;
	}

	auto keyDefine = VirtualKeyDefine::GetInstance();
	for (int index = 0; index < keyDefine->GetItemCount(); ++index) {
		if (keyDefine->GetItem(index).mVKCode != virtualKey) {
			continue;
		}
		attr = HOTKEY_ATTR(modifiers, virtualKey);
		return attr.IsValid();
	}
	return false;
}

/**
  入力待ちメッセージを描画する
*/
void HotKeyCaptureWindow::OnPaint()
{
	CPaintDC dc(this);
	CRect clientRect;
	GetClientRect(&clientRect);
	dc.DrawText(_T("なにかキーを押してください"), &clientRect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

/**
  キャプチャウインドウの閉じる操作を無効にする
*/
void HotKeyCaptureWindow::OnClose()
{
}

/**
  キー入力をホットキー属性に変換する
  @param[in] virtualKey 仮想キーコード
*/
void HotKeyCaptureWindow::HandleKeyDown(UINT virtualKey)
{
	if (virtualKey == VK_ESCAPE) {
		in->mIsFinishing = true;
		in->mPendingCaptureResult = false;
		in->mFinishingVirtualKey = virtualKey;
		return;
	}
	if (IsModifierKey(virtualKey)) {
		return;
	}

	HOTKEY_ATTR attr;
	if (CreateAttributeFromKey(virtualKey, GetCurrentModifiers(), in->mAllowWin, attr) == false) {
		return;
	}
	in->mCapturedAttribute = attr;
	in->mIsFinishing = true;
	in->mPendingCaptureResult = true;
	in->mFinishingVirtualKey = virtualKey;
}

/**
  キー入力受け付けを終了する
  @param[in] isCaptured キー入力に成功したか
*/
void HotKeyCaptureWindow::FinishCapture(bool isCaptured)
{
	in->mIsCaptured = isCaptured;
	in->mIsCapturing = false;
}

/**
  システム全体のキー入力を監視する
  @param[in] code フックコード
  @param[in] wParam キーボードメッセージ
  @param[in] lParam キーイベント情報
  @return 次のフックへ渡した結果
*/
LRESULT CALLBACK HotKeyCaptureWindow::LowLevelKeyboardProc(int code, WPARAM wParam, LPARAM lParam)
{
	if (code == HC_ACTION && sActiveCaptureWindow != nullptr && sActiveCaptureWindow->in->mIsCapturing) {
		const auto& keyboardEvent = *reinterpret_cast<const KBDLLHOOKSTRUCT*>(lParam);
		if (sActiveCaptureWindow->HandleKeyboardEvent(wParam, keyboardEvent)) {
			return 1;
		}
	}
	return ::CallNextHookEx(nullptr, code, wParam, lParam);
}

/**
  左右を識別できる仮想キーコードに正規化する
  @param[in] keyboardEvent キーイベント情報
  @return 正規化した仮想キーコード
*/
UINT HotKeyCaptureWindow::NormalizeVirtualKey(const KBDLLHOOKSTRUCT& keyboardEvent)
{
	UINT virtualKey = keyboardEvent.vkCode;
	if (virtualKey == VK_SHIFT) {
		UINT mappedKey = ::MapVirtualKey(keyboardEvent.scanCode, MAPVK_VSC_TO_VK_EX);
		if (mappedKey == VK_LSHIFT || mappedKey == VK_RSHIFT) {
			return mappedKey;
		}
		return VK_LSHIFT;
	}
	if (virtualKey == VK_CONTROL) {
		return (keyboardEvent.flags & LLKHF_EXTENDED) != 0 ? VK_RCONTROL : VK_LCONTROL;
	}
	if (virtualKey == VK_MENU) {
		return (keyboardEvent.flags & LLKHF_EXTENDED) != 0 ? VK_RMENU : VK_LMENU;
	}
	return virtualKey;
}

/**
  フックから受け取ったキー状態を更新し、押下を処理する
  @param[in] message キーボードメッセージ
  @param[in] keyboardEvent キーイベント情報
*/
bool HotKeyCaptureWindow::HandleKeyboardEvent(WPARAM message, const KBDLLHOOKSTRUCT& keyboardEvent)
{
	bool isKeyDown = message == WM_KEYDOWN || message == WM_SYSKEYDOWN;
	bool isKeyUp = message == WM_KEYUP || message == WM_SYSKEYUP;
	if (isKeyDown == false && isKeyUp == false) {
		return false;
	}

	UINT virtualKey = NormalizeVirtualKey(keyboardEvent);
	if (virtualKey >= 256) {
		return false;
	}

	if (isKeyDown) {
		bool wasDown = in->mKeyStates[virtualKey];
		in->mKeyStates[virtualKey] = true;
		if (wasDown == false) {
			HandleKeyDown(virtualKey);
		}
	}
	else {
		in->mKeyStates[virtualKey] = false;
	}

	if (in->mIsFinishing) {
		if (isKeyUp && virtualKey == in->mFinishingVirtualKey) {
			FinishCapture(in->mPendingCaptureResult);
		}
		// 確定・キャンセルに使ったキーの押下と解放を外部へ伝えない。
		return true;
	}
	return false;
}

/**
  現在押されている修飾キーを取得する
  @return 押されている修飾キーの組み合わせ
*/
UINT HotKeyCaptureWindow::GetCurrentModifiers() const
{
	UINT modifiers = 0;
	if (in->mKeyStates[VK_LSHIFT] || in->mKeyStates[VK_RSHIFT]) {
		modifiers |= MOD_SHIFT;
	}
	if (in->mKeyStates[VK_LCONTROL] || in->mKeyStates[VK_RCONTROL]) {
		modifiers |= MOD_CONTROL;
	}
	if (in->mKeyStates[VK_LMENU] || in->mKeyStates[VK_RMENU]) {
		modifiers |= MOD_ALT;
	}
	if (in->mKeyStates[VK_LWIN] || in->mKeyStates[VK_RWIN]) {
		modifiers |= MOD_WIN;
	}
	return modifiers;
}

/**
  仮想キーコードが修飾キーかどうかを判定する
  @return true:修飾キー  false:それ以外
  @param[in] virtualKey 仮想キーコード
*/
bool HotKeyCaptureWindow::IsModifierKey(UINT virtualKey) const
{
	switch (virtualKey) {
	case VK_SHIFT:
	case VK_LSHIFT:
	case VK_RSHIFT:
	case VK_CONTROL:
	case VK_LCONTROL:
	case VK_RCONTROL:
	case VK_MENU:
	case VK_LMENU:
	case VK_RMENU:
	case VK_LWIN:
	case VK_RWIN:
		return true;
	default:
		return false;
	}
}
