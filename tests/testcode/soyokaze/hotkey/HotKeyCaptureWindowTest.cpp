#include "stdafx.h"
#include "gtest/gtest.h"
#include "hotkey/HotKeyCaptureWindow.h"

// 定義済みキーと修飾キーからホットキー属性を作成できること
TEST(HotKeyCaptureWindow, testCreateAttributeFromKey)
{
	HOTKEY_ATTR attr;
	EXPECT_TRUE(HotKeyCaptureWindow::CreateAttributeFromKey(
		0x41,
		MOD_SHIFT | MOD_CONTROL | MOD_ALT | MOD_WIN,
		true,
		attr));
	EXPECT_EQ(0, attr.mVirtualKeyIdx);
	EXPECT_TRUE(attr.mUseShift);
	EXPECT_TRUE(attr.mUseCtrl);
	EXPECT_TRUE(attr.mUseAlt);
	EXPECT_TRUE(attr.mUseWin);
}

// Winキーを無効にした場合は他の修飾キーだけが属性に反映されること
TEST(HotKeyCaptureWindow, testCreateAttributeWithoutWin)
{
	HOTKEY_ATTR attr;
	EXPECT_TRUE(HotKeyCaptureWindow::CreateAttributeFromKey(
		0x41,
		MOD_SHIFT | MOD_WIN,
		false,
		attr));
	EXPECT_TRUE(attr.mUseShift);
	EXPECT_FALSE(attr.mUseWin);
}

// Escキーと定義されていないキーはホットキー属性に変換されないこと
TEST(HotKeyCaptureWindow, testRejectEscapeAndUndefinedKey)
{
	HOTKEY_ATTR attr(MOD_ALT, VK_F1);
	HOTKEY_ATTR original(attr);

	EXPECT_FALSE(HotKeyCaptureWindow::CreateAttributeFromKey(VK_ESCAPE, MOD_CONTROL | MOD_WIN, true, attr));
	EXPECT_TRUE(original == attr);
	EXPECT_FALSE(HotKeyCaptureWindow::CreateAttributeFromKey(0xEE, 0, true, attr));
	EXPECT_TRUE(original == attr);
}
