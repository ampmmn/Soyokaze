#pragma once

#include "hotkey/HotKeyAttribute.h"
#include <memory>

/**
  キー入力を受け付けるウインドウ
*/
class HotKeyCaptureWindow : public CWnd
{
public:
	/**
	  キーキャプチャ用ウインドウを生成する
	*/
	HotKeyCaptureWindow();
	/**
	  キーキャプチャ用ウインドウを破棄する
	*/
	~HotKeyCaptureWindow() override;

	/**
	  キー入力を受け付け、ホットキー属性を返す
	  @return true:入力成功  false:Escキーによるキャンセルまたはウインドウ作成失敗
	  @param[in]  parent    親ウインドウ
	  @param[out] attr      入力されたホットキー属性
	  @param[in]  allowWin  Winキーを修飾キーとして受け付けるか
	*/
	bool Capture(CWnd* parent, HOTKEY_ATTR& attr, bool allowWin);

	/**
	  仮想キーコードと修飾キーからホットキー属性を生成する
	  @return true:属性を生成できた  false:定義されていないキーまたはEscキー
	  @param[in]  virtualKey  仮想キーコード
	  @param[in]  modifiers   修飾キー
	  @param[in]  allowWin    Winキーを修飾キーとして受け付けるか
	  @param[out] attr        生成されたホットキー属性
	*/
	static bool CreateAttributeFromKey(UINT virtualKey, UINT modifiers, bool allowWin, HOTKEY_ATTR& attr);

protected:
	DECLARE_MESSAGE_MAP()
	afx_msg void OnPaint();
	afx_msg void OnClose();

private:
	static LRESULT CALLBACK LowLevelKeyboardProc(int code, WPARAM wParam, LPARAM lParam);
	static UINT NormalizeVirtualKey(const KBDLLHOOKSTRUCT& keyboardEvent);
	bool HandleKeyboardEvent(WPARAM message, const KBDLLHOOKSTRUCT& keyboardEvent);
	void HandleKeyDown(UINT virtualKey);
	void FinishCapture(bool isCaptured);
	UINT GetCurrentModifiers() const;
	bool IsModifierKey(UINT virtualKey) const;

	static HotKeyCaptureWindow* sActiveCaptureWindow;

	struct PImpl;
	std::unique_ptr<PImpl> in;
};
