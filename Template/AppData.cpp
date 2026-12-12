#include "AppData.h"
#include <fstream>
#include <sstream>
#include <filesystem> // ÐèÒª C++17 ˜ËœÊ
namespace fs = std::filesystem;

std::string AppData::GetExeDirectory() 
{
    if (m_sAppPath.length())
    {
        return m_sAppPath;
    }
    char buffer[MAX_PATH] = { 0 };
    GetModuleFileNameA(NULL, buffer, MAX_PATH);
    fs::path exePath(buffer);
    m_sAppPath = exePath.parent_path().string() + "\\";
    return m_sAppPath;
}

void AppData::Init()
{
    GetExeDirectory();

    m_res.m_pDevice = m_pD;
    std::wstring path = L"C:\\Windows\\System32\\compstui.dll";
    m_res.LoadAllIconsFromDll(m_res.m_pDevice, path.c_str(), 32);
    m_texFile = (ImTextureID)m_res.m_vSysIcon[54].pSRV;
}
