#include "pch.h"
#include "framework.h"
#include "HotKeyDialog.h"
#include "hotkey/HotKeyCaptureWindow.h"
#include "utility/Accessibility.h"
#include "resource.h"
#include <utility>

#ifdef _DEBUG
#define new DEBUG_NEW
#endif


HotKeyDialog::HotKeyDialog(const HOTKEY_ATTR& attr, CWnd* parent) : 
	launcherapp::control::SinglePageDialog(IDD_HOTKEY, parent),
	mHotKeyAttr(attr)
{
	SetHelpPageId("HotKey");
}

HotKeyDialog::~HotKeyDialog()
{
}

void HotKeyDialog::SetTargetName(const CString& name)
{
	mTargetName = name;
}

void HotKeyDialog::DoDataExchange(CDataExchange* pDX)
{
	__super::DoDataExchange(pDX);
	DDX_Check(pDX, IDC_CHECK_SHIFT, mHotKeyAttr.mUseShift);
	DDX_Check(pDX, IDC_CHECK_ALT, mHotKeyAttr.mUseAlt);
	DDX_Check(pDX, IDC_CHECK_CTRL, mHotKeyAttr.mUseCtrl);
	DDX_Check(pDX, IDC_CHECK_WIN, mHotKeyAttr.mUseWin);
	DDX_CBIndex(pDX, IDC_COMBO_VK, mHotKeyAttr.mVirtualKeyIdx);
	DDX_Text(pDX, IDC_STATIC_STATUSMSG, mMessage);
}

BEGIN_MESSAGE_MAP(HotKeyDialog, launcherapp::control::SinglePageDialog)
	ON_COMMAND(IDC_CHECK_SHIFT, UpdateStatus)
	ON_COMMAND(IDC_CHECK_ALT, UpdateStatus)
	ON_COMMAND(IDC_CHECK_CTRL, UpdateStatus)
	ON_COMMAND(IDC_CHECK_WIN, UpdateStatus)
	ON_BN_CLICKED(IDC_BUTTON_BROWSE, OnCaptureKey)
	ON_CBN_SELCHANGE(IDC_COMBO_VK, UpdateStatus)
	ON_WM_CTLCOLOR()
END_MESSAGE_MAP()

void HotKeyDialog::GetAttribute(HOTKEY_ATTR& attr)
{
	attr = mHotKeyAttr;
}

BOOL HotKeyDialog::OnInitDialog()
{
	__super::OnInitDialog();
	mHotKeyAttr.mUseWin = false;
	UpdateData(FALSE);
	GetDlgItem(IDC_CHECK_WIN)->EnableWindow(FALSE);
	GetDlgItem(IDC_BUTTON_BROWSE)->ShowWindow(SW_SHOW);

	if (mTargetName.IsEmpty() == FALSE) {
		CString caption;
		GetWindowText(caption);

		caption += _T(" - ");
		caption += mTargetName;

		SetWindowText(caption);
	}

	// ダイアログリソース(IDD_HOTKEY)をコマンド用ホットキーと共有するが、
	// アプリのホットキー設定では使わない項目を非表示にする
	GetDlgItem(IDC_COMBO_TYPE)->ShowWindow(SW_HIDE);

	UpdateStatus();

	return TRUE;
}

/**
  キャプチャしたキー入力をホットキー設定に反映する
*/
void HotKeyDialog::OnCaptureKey()
{
	UpdateData();
	HotKeyCaptureWindow captureWindow;
	HOTKEY_ATTR capturedAttr;
	if (captureWindow.Capture(this, capturedAttr, false) == false) {
		return;
	}
	mHotKeyAttr = capturedAttr;
	UpdateData(FALSE);
	UpdateStatus();
	UpdateData(FALSE);
}

void HotKeyDialog::UpdateStatus()
{
	UpdateData();
	mHotKeyAttr.mUseWin = false;

	if (mHotKeyAttr.IsReservedKey()) {
		GetDlgItem(IDOK)->EnableWindow(false);
		mMessage.LoadString(IDS_ERR_HOTKEYRESERVED);
	}
	else {
		bool canRegister = mHotKeyAttr.TryRegister(GetSafeHwnd());
		GetDlgItem(IDOK)->EnableWindow(canRegister);

		mMessage.Empty();
		if (canRegister == false) {
			mMessage.LoadString(IDS_ERR_HOTKEYALREADYUSE);
		}
	}

	UpdateData(FALSE);
}

/**
 *  エラーの時に一部コントロールの色を変える
 */
HBRUSH HotKeyDialog::OnCtlColor(CDC* pDC, CWnd* pWnd, UINT nCtlColor)
{
	HBRUSH br = __super::OnCtlColor(pDC, pWnd, nCtlColor);
	if (::utility::IsHighContrastMode()) {
		return br;
	}

	if (pWnd->GetDlgCtrlID() == IDC_STATIC_STATUSMSG) {
		COLORREF crTxt = mMessage.IsEmpty() ? RGB(0,0,0) : RGB(255, 0, 0);
		pDC->SetTextColor(crTxt);
	}

	return br;
}


