#include "AppConfig.h"
#include <shlobj.h>
#include <algorithm>

AppConfig::AppConfig()
{
    LoadSystemFonts();
}

void AppConfig::Load(int defaultWinX, int defaultWinY, int defaultWinW, int defaultWinH)
{
    // 初始化默认值
    m_nWinX = defaultWinX;
    m_nWinY = defaultWinY;
    m_nWinW = defaultWinW;
    m_nWinH = defaultWinH;

    HKEY hKey = nullptr;
    if (::RegOpenKeyExW(HKEY_CURRENT_USER, REG_APP_PATH, 0, KEY_READ, &hKey) == ERROR_SUCCESS)
    {
        m_nWinX = static_cast<int>(RegReadDword(hKey, L"WinX", static_cast<DWORD>(m_nWinX)));
        m_nWinY = static_cast<int>(RegReadDword(hKey, L"WinY", static_cast<DWORD>(m_nWinY)));
        m_nWinW = static_cast<int>(RegReadDword(hKey, L"WinW", static_cast<DWORD>(m_nWinW)));
        m_nWinH = static_cast<int>(RegReadDword(hKey, L"WinH", static_cast<DWORD>(m_nWinH)));

        m_sEnFont = RegReadStringUtf8(hKey, L"EnFont", m_sEnFont);
        m_bEnableFileDragIO = (RegReadDword(hKey, L"EnableDrag", m_bEnableFileDragIO ? 1 : 0) != 0);
        m_bFontBold = (RegReadDword(hKey, L"FontBold", m_bFontBold ? 1 : 0) != 0);
        m_bFontItalic = (RegReadDword(hKey, L"FontItalic", m_bFontItalic ? 1 : 0) != 0);
        m_nFontSize = static_cast<int>(RegReadDword(hKey, L"FontSize", static_cast<DWORD>(m_nFontSize)));

        ::RegCloseKey(hKey);
    }

    // 多显示器边界安全检查：防止拔掉副屏后窗口留在屏幕外
    if (::MonitorFromPoint(POINT{ m_nWinX + 20, m_nWinY + 20 }, MONITOR_DEFAULTTONULL) == nullptr)
    {
        m_nWinX = defaultWinX;
        m_nWinY = defaultWinY;
    }

    // 根据读取到的 EnFont 自动还原下拉框索引 m_nCurrentFontIndex
    m_nCurrentFontIndex = 0;
    for (size_t idx = 0; idx < m_vSystemFonts.size(); ++idx)
    {
        if (_stricmp(m_vSystemFonts[idx].c_str(), m_sEnFont.c_str()) == 0)
        {
            m_nCurrentFontIndex = static_cast<int>(idx);
            break;
        }
    }
}

void AppConfig::Save()
{
    HKEY hKey = nullptr;
    if (::RegCreateKeyExW(HKEY_CURRENT_USER, REG_APP_PATH, 0, nullptr, 0, KEY_WRITE, nullptr, &hKey, nullptr) == ERROR_SUCCESS)
    {
        RegWriteDword(hKey, L"WinX", static_cast<DWORD>(m_nWinX));
        RegWriteDword(hKey, L"WinY", static_cast<DWORD>(m_nWinY));
        RegWriteDword(hKey, L"WinW", static_cast<DWORD>(m_nWinW));
        RegWriteDword(hKey, L"WinH", static_cast<DWORD>(m_nWinH));

        RegWriteStringUtf8(hKey, L"EnFont", m_sEnFont);
        RegWriteDword(hKey, L"EnableDrag", m_bEnableFileDragIO ? 1 : 0);
        RegWriteDword(hKey, L"FontBold", m_bFontBold ? 1 : 0);
        RegWriteDword(hKey, L"FontItalic", m_bFontItalic ? 1 : 0);
        RegWriteDword(hKey, L"FontSize", static_cast<DWORD>(m_nFontSize));

        ::RegCloseKey(hKey);
    }
}

void AppConfig::RegWriteDword(HKEY hKey, const wchar_t* name, DWORD val)
{
    ::RegSetValueExW(hKey, name, 0, REG_DWORD, reinterpret_cast<const BYTE*>(&val), sizeof(DWORD));
}

DWORD AppConfig::RegReadDword(HKEY hKey, const wchar_t* name, DWORD defaultVal)
{
    DWORD val = defaultVal;
    DWORD size = sizeof(DWORD);
    DWORD type = REG_DWORD;
    if (::RegQueryValueExW(hKey, name, nullptr, &type, reinterpret_cast<BYTE*>(&val), &size) == ERROR_SUCCESS && type == REG_DWORD)
    {
        return val;
    }
    return defaultVal;
}

void AppConfig::RegWriteStringUtf8(HKEY hKey, const wchar_t* name, const std::string& utf8Str)
{
    int wlen = ::MultiByteToWideChar(CP_UTF8, 0, utf8Str.c_str(), -1, nullptr, 0);
    if (wlen > 0)
    {
        std::wstring wStr(wlen, L'\0');
        ::MultiByteToWideChar(CP_UTF8, 0, utf8Str.c_str(), -1, &wStr[0], wlen);
        ::RegSetValueExW(hKey, name, 0, REG_SZ, reinterpret_cast<const BYTE*>(wStr.c_str()), wlen * sizeof(wchar_t));
    }
}

std::string AppConfig::RegReadStringUtf8(HKEY hKey, const wchar_t* name, const std::string& defaultVal)
{
    DWORD size = 0;
    DWORD type = REG_SZ;
    if (::RegQueryValueExW(hKey, name, nullptr, &type, nullptr, &size) == ERROR_SUCCESS && type == REG_SZ && size > 0)
    {
        std::wstring wStr(size / sizeof(wchar_t), L'\0');
        if (::RegQueryValueExW(hKey, name, nullptr, &type, reinterpret_cast<BYTE*>(&wStr[0]), &size) == ERROR_SUCCESS)
        {
            int utf8Len = ::WideCharToMultiByte(CP_UTF8, 0, wStr.c_str(), -1, nullptr, 0, nullptr, nullptr);
            if (utf8Len > 1)
            {
                std::string res(utf8Len - 1, '\0');
                ::WideCharToMultiByte(CP_UTF8, 0, wStr.c_str(), -1, &res[0], utf8Len, nullptr, nullptr);
                return res;
            }
        }
    }
    return defaultVal;
}

void AppConfig::LoadSystemFonts()
{
    m_vSystemFonts.clear();

    auto ScanFontDir = [this](const std::wstring& dirPath)
        {
            std::wstring searchPath = dirPath + L"\\*.*";
            WIN32_FIND_DATAW findData;
            HANDLE hFind = ::FindFirstFileW(searchPath.c_str(), &findData);
            if (hFind == INVALID_HANDLE_VALUE)
                return;

            do
            {
                if (findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
                    continue;

                std::wstring fileName(findData.cFileName);
                if (fileName.size() <= 4)
                    continue;

                const wchar_t* ext = fileName.c_str() + fileName.size() - 4;
                if (_wcsicmp(ext, L".ttf") == 0 ||
                    _wcsicmp(ext, L".ttc") == 0 ||
                    _wcsicmp(ext, L".otf") == 0)
                {
                    int utf8Len = ::WideCharToMultiByte(CP_UTF8, 0, fileName.c_str(), -1, nullptr, 0, nullptr, nullptr);
                    if (utf8Len > 1)
                    {
                        std::string utf8Name(utf8Len - 1, '\0');
                        ::WideCharToMultiByte(CP_UTF8, 0, fileName.c_str(), -1, &utf8Name[0], utf8Len, nullptr, nullptr);
                        m_vSystemFonts.push_back(utf8Name);
                    }
                }
            } while (::FindNextFileW(hFind, &findData));

            ::FindClose(hFind);
        };

    wchar_t szWinDir[MAX_PATH] = { 0 };
    if (::GetWindowsDirectoryW(szWinDir, MAX_PATH) > 0)
    {
        ScanFontDir(std::wstring(szWinDir) + L"\\Fonts");
    }

    wchar_t szLocalAppData[MAX_PATH] = { 0 };
    if (SUCCEEDED(::SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, szLocalAppData)))
    {
        ScanFontDir(std::wstring(szLocalAppData) + L"\\Microsoft\\Windows\\Fonts");
    }

    std::sort(m_vSystemFonts.begin(), m_vSystemFonts.end(), [](const std::string& a, const std::string& b) {
        return _stricmp(a.c_str(), b.c_str()) < 0;
        });
}
