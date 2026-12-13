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

    m_file.m_sAppPath = m_sAppPath;
    m_file.LoadFiles();

    m_res.m_pDevice = m_pD;
    int offset = m_res.m_vSysIcon.size();
    
    //1
    std::wstring path = L"C:\\Windows\\System32\\shell32.dll";
    m_res.LoadAllIconsFromDll(m_res.m_pDevice, path.c_str(), 32);
    int idx = 0;
    
#if 0
    idx = 80 + offset;
    if (m_res.m_vSysIcon.size() > idx)
    {
        m_file.m_texTitle = (ImTextureID)m_res.m_vSysIcon[idx].pSRV;
        m_res.m_vResInUse.push_back(m_res.m_vSysIcon[idx].pSRV);
    }

    idx = 310 + offset;
    if (m_res.m_vSysIcon.size() > idx)
    {
        m_file.m_texFile = (ImTextureID)m_res.m_vSysIcon[idx].pSRV;
        m_res.m_vResInUse.push_back(m_res.m_vSysIcon[idx].pSRV);
    }
#endif
    idx = 315 + offset;
    if (m_res.m_vSysIcon.size() > idx)
    {
        m_file.m_texPrev = (ImTextureID)m_res.m_vSysIcon[idx].pSRV;
        m_res.m_vResInUse.push_back(m_res.m_vSysIcon[idx].pSRV);
    }


    //2
#if 1
    offset = m_res.m_vSysIcon.size();
    path = L"C:\\Windows\\System32\\compstui.dll";
    m_res.LoadAllIconsFromDll(m_res.m_pDevice, path.c_str(), 32);
    idx = 40 + offset; 
    if (m_res.m_vSysIcon.size() > idx)
    {
        m_file.m_texTitle = (ImTextureID)m_res.m_vSysIcon[idx].pSRV;
        m_res.m_vResInUse.push_back(m_res.m_vSysIcon[idx].pSRV);
    }

    idx = 54 + offset;
    if (m_res.m_vSysIcon.size() > idx)
    {
        m_file.m_texFile = (ImTextureID)m_res.m_vSysIcon[idx].pSRV;
        m_res.m_vResInUse.push_back(m_res.m_vSysIcon[idx].pSRV);
    }
#endif


    m_res.ReleaseUseless();
}
