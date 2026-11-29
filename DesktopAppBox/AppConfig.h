#pragma once
#include <windows.h>
#include <string>
#include <vector>

class AppConfig
{
public:
    AppConfig();

    // 统一加载与保存接口（读写注册表）
    void Load(int defaultWinX = 100, int defaultWinY = 100, int defaultWinW = 600, int defaultWinH = 400);
    void Save();

    void LoadSystemFonts();

public:
    // 窗口几何信息
    int m_nWinX = 100;
    int m_nWinY = 100;
    int m_nWinW = 600;
    int m_nWinH = 400;

    // 功能与外观设置
    bool m_bEnableFileDragIO = true;
    std::string m_sEnFont = "tahomabd.ttf";
    int m_nCurrentFontIndex = 0;
    bool m_bFontBold = false;
    bool m_bFontItalic = false;
    int m_nFontSize = 18;

    std::vector<std::string> m_vSystemFonts;

private:
    static constexpr const wchar_t* REG_APP_PATH = L"Software\\AppBox";

    static void RegWriteDword(HKEY hKey, const wchar_t* name, DWORD val);
    static DWORD RegReadDword(HKEY hKey, const wchar_t* name, DWORD defaultVal);
    static void RegWriteStringUtf8(HKEY hKey, const wchar_t* name, const std::string& utf8Str);
    static std::string RegReadStringUtf8(HKEY hKey, const wchar_t* name, const std::string& defaultVal);
};

extern AppConfig gCfg;
