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

    m_tag.m_arrFile[0] = m_sAppPath + "infodic.h";
    m_tag.m_arrFile[1] = m_sAppPath + "language.ini";
    m_tag.LoadFiles();

    m_res.m_pDevice = m_pD;
    std::wstring path = L"C:\\Windows\\System32\\shell32.dll";//compstui.dll";
    m_res.LoadAllIconsFromDll(m_res.m_pDevice, path.c_str(), 32);
    int idx = 55;//54;
    if (m_res.m_vSysIcon.size() > idx)
    {
        m_tag.m_texFile = (ImTextureID)m_res.m_vSysIcon[idx].pSRV;
    }
}
