#include "stdafx.h"
#include "d3d9.h"
#include "Hotkeys.h"
#include "ChineseText.h"
#include "ImGui/imgui_impl_dx9.h"
#include "ImGui/imgui_internal.h"

std::vector<void(*)()> content;
std::vector<void(*)(bool)> windows;
std::vector<std::tuple<LPCSTR, float, ImFont**>> fonts;
void onLostDevice() { ImGui_ImplDX9_InvalidateDeviceObjects(); }
void onResetDevice() { ImGui_ImplDX9_CreateDeviceObjects(); }
static ImWchar g_cnGlyphRanges[8192];

static const ImWchar* BuildChineseGlyphRanges()
{
	// 收集全部中文界面字符串实际用到的字符，动态生成字库区间（避免烘焙两万汉字导致启动卡顿）
	std::vector<unsigned int> cps;
	for (size_t i = 0; i < g_cnUIStringsCount; i++)
	{
		const unsigned char* s = (const unsigned char*)g_cnUIStrings[i];
		while (*s)
		{
			unsigned int c = s[0];
			int len = 1;
			if ((c & 0xE0) == 0xC0) len = 2;
			else if ((c & 0xF0) == 0xE0) len = 3;
			else if ((c & 0xF8) == 0xF0) len = 4;
			if (len == 1) { s += 1; continue; }
			unsigned int cp = c & (0xFF >> (len + 1));
			bool ok = true;
			for (int k = 1; k < len; k++)
			{
				if ((s[k] & 0xC0) != 0x80) { ok = false; break; }
				cp = (cp << 6) | (s[k] & 0x3F);
			}
			if (ok && cp > 0xFF)
				cps.push_back(cp);
			s += len;
		}
	}
	std::sort(cps.begin(), cps.end());
	cps.erase(std::unique(cps.begin(), cps.end()), cps.end());
	size_t n = 0;
	g_cnGlyphRanges[n++] = 0x20;
	g_cnGlyphRanges[n++] = 0xFF;
	for (size_t i = 0; i < cps.size() && n + 2 < sizeof(g_cnGlyphRanges) / sizeof(g_cnGlyphRanges[0]); i++)
	{
		g_cnGlyphRanges[n++] = (ImWchar)cps[i];
		g_cnGlyphRanges[n++] = (ImWchar)cps[i];
	}
	g_cnGlyphRanges[n++] = 0;
	return g_cnGlyphRanges;
}

void onCreateDevice(LPDIRECT3DDEVICE9 pD3DDevice)
{
	ImGui_ImplDX9_Init(pD3DDevice);
	ImGui::GetIO().IniFilename = nullptr;
	ImGui::GetStyle().WindowTitleAlign = ImGuiAlign_Center;
	ImGui::GetStyle().WindowFillAlphaDefault = 0.95f;
	ImGui::GetIO().Fonts->TexDesiredWidth = 1024;
	const ImWchar* cnRanges = BuildChineseGlyphRanges();
	{
		// 默认字体改用系统中文字体（微软雅黑等），保证菜单中文正常显示
		CHAR cnpath[MAX_PATH];
		GetWindowsDirectoryA(cnpath, MAX_PATH);
		strcat_s(cnpath, "\\Fonts\\");
		const char* cnFontNames[] = { "msyh.ttc", "msyhbd.ttc", "simhei.ttf", "simsun.ttc" };
		const char* cnFont = nullptr;
		for (int ci = 0; ci < 4 && !cnFont; ci++)
		{
			char probe[MAX_PATH];
			strcpy_s(probe, cnpath);
			strcat_s(probe, cnFontNames[ci]);
			if (GetFileAttributesA(probe) != INVALID_FILE_ATTRIBUTES)
				cnFont = cnFontNames[ci];
		}
		if (cnFont)
		{
			strcat_s(cnpath, cnFont);
			ImGui::GetIO().Fonts->AddFontFromFileTTF(cnpath, 13.0f, nullptr, cnRanges);
		}
		else
			ImGui::GetIO().Fonts->AddFontDefault();
	}
	for (size_t i = 0; i < fonts.size(); i++)
	{
		CHAR syspath[MAX_PATH];
		GetWindowsDirectory(syspath, MAX_PATH);
		strcat_s(syspath, "\\Fonts\\");
		strcat_s(syspath, std::get<0>(fonts[i]));

		ImFont **font = std::get<2>(fonts[i]);
		*font = ImGui::GetIO().Fonts->AddFontFromFileTTF(syspath, std::get<1>(fonts[i]));
		if (!*font)
			logFile << "InGameClock: failed to load font - " << syspath << std::endl;
	}
}

bool inGameUIEnabled = false;
void onEndScene()
{
	ImGui_ImplDX9_NewFrame();
	for (size_t i = 0; i < windows.size(); i++)
		windows[i](inGameUIEnabled);
	ImGui::Render();
}

void renderDDDAFixUI(bool getsInput)
{
	if (!getsInput)
		return;

	static char titleBuffer[64];
	sprintf_s(titleBuffer, "DDDAFix - %.1f FPS###DDDAFix", ImGui::GetIO().Framerate);
	ImGui::SetNextWindowPos(ImVec2(5, 5), ImGuiSetCond_Once);
	ImGui::Begin(titleBuffer, nullptr, ImVec2(450, 600));
	for (size_t i = 0; i < content.size(); i++)
	{
		ImGui::PushID(i);
		content[i]();
		ImGui::PopID();
	}
	ImGui::End();
}

LPBYTE pInGameUI, oInGameUI;
SHORT WINAPI HGetAsyncKeyState(int vKey) { return ImGui::IsAnyItemActive() ? 0 : GetAsyncKeyState(vKey); }
void __declspec(naked) HInGameUI()
{
	__asm	mov		ebp, HGetAsyncKeyState;
	__asm	jmp		oInGameUI;
}

WPARAM inGameUIHotkey;
LRESULT CALLBACK inGameUIEvent(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
	if (msg == WM_KEYDOWN && (HIWORD(lParam) & KF_REPEAT) == 0 && wParam == inGameUIHotkey)
		Hooks::SwitchHook("InGameUI", pInGameUI, inGameUIEnabled = !inGameUIEnabled);
	return inGameUIEnabled ? ImGui_ImplDX9_WndProcHandler(hwnd, msg, wParam, lParam) : 0;
}

LRESULT CALLBACK inGameUIInit(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
	if (Hooks::D3D9(onCreateDevice, onLostDevice, onResetDevice, onEndScene))
		Hooks::HotkeysHandler(inGameUIEvent);
	return 0;
}

bool Hooks::InGameUI()
{
	if (!config.getBool("inGameUI", "enabled", false))
	{
		logFile << "InGameUI: disabled" << std::endl;
		return false;
	}

	BYTE sigRun[] = { 0x8B, 0x2D, 0xCC, 0xCC, 0xCC, 0xCC,	//mov	ebp, ds:GetAsyncKeyState
					0x8D, 0x7E, 0x01 };						//lea	edi, [esi+1]
	if (FindSignature("InGameUI", sigRun, &pInGameUI))
	{
		CreateHook("InGameUI", pInGameUI, &HInGameUI, &oInGameUI, inGameUIEnabled);
		oInGameUI += 6;
	}

	inGameUIHotkey = config.getUInt("hotkeys", "keyUI", VK_F12) & 0xFF;
	InGameUIAddWindow(renderDDDAFixUI);
	HotkeysHandler(inGameUIInit);
	return true;
}

void Hooks::InGameUIAdd(void(*callback)()) { content.push_back(callback); }
void Hooks::InGameUIAddWindow(void(*callback)(bool getsInput)) { windows.push_back(callback); }
void Hooks::InGameUIAddFont(const char *filename, float size_pixels, ImFont **font) { fonts.emplace_back(filename, size_pixels, font); }

namespace ImGui
{
	bool InputFloatN(const char* label, float* v, int count, float item_width, float min, float max, int precision)
	{
		if (item_width > 0.0f)
			PushItemWidth(item_width * count);
		bool changed = InputFloatN(label, v, count, precision, 0);
		if (item_width > 0.0f)
			PopItemWidth();
		if (changed)
			for (int i = 0; i < count; i++)
			{
				if (v[i] < min)
					v[i] = min;
				if (v[i] > max)
					v[i] = max;
			}
		return changed;
	}

	bool InputFloatEx(const char* label, float* v, float step, float min, float max, int precision)
	{
		if (!InputFloat(label, v, step, step * 100, precision, 0))
			return false;
		if (*v < min)
			*v = min;
		if (*v > max)
			*v = max;
		return true;
	}

	void TextUnformatted(const char* label, float pos)
	{
		SameLine(pos);
		TextUnformatted(label);
	}
}