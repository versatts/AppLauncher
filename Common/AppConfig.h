#pragma once
#include <windows.h>
#include <string>
#include <vector>
#include <list>

class AppConfig
{
public:
    AppConfig(const std::wstring& sAppName);

    // 统一加载与保存接口（读写注册表）
    void Load(int defaultWinX = 100, int defaultWinY = 100, int defaultWinW = 600, int defaultWinH = 400);
    void Save();

    void LoadSystemFonts();

    // 【新增】退出前传入历史记录列表，供 Save() 保存到注册表
    void SetHistoryList(const std::list<std::string>& historyList) {
        m_historyList = historyList;
    }
public:
    std::wstring m_AppName;
    // 窗口几何信息
    int m_nWinX = 100;
    int m_nWinY = 100;
    int m_nWinW = 600;
    int m_nWinH = 400;

    // 功能与外观设置
    bool m_bEnableFileDragIO = true;
    std::string m_sEnFont = "consolas.ttf";
    bool m_bFontBold = false;
    bool m_bFontItalic = false;
    int m_nFontSize = 18;



    std::vector<std::string> m_vSystemFonts;
    std::list<std::string> m_historyList; // 【新增】缓存历史记录列表
private:
    std::wstring REG_APP_PATH = L"Software\\";

    static void RegWriteDword(HKEY hKey, const wchar_t* name, DWORD val);
    static DWORD RegReadDword(HKEY hKey, const wchar_t* name, DWORD defaultVal);
    static void RegWriteStringUtf8(HKEY hKey, const wchar_t* name, const std::string& utf8Str);
    static std::string RegReadStringUtf8(HKEY hKey, const wchar_t* name, const std::string& defaultVal);

    // 【新增】读写 REG_MULTI_SZ（字符串列表）的辅助函数
    static void RegWriteStringListUtf8(HKEY hKey, const wchar_t* name, const std::list<std::string>& strList);
    static std::list<std::string> RegReadStringListUtf8(HKEY hKey, const wchar_t* name);
};

extern AppConfig gCfg;
