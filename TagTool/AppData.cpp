#include "AppData.h"
#include <fstream>
#include <sstream>
#include <filesystem> // 需要 C++17 標準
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

std::vector<std::string> AppData::ParseFilePath()
{
    std::vector<std::string> resultPaths;

    std::error_code ec;
    if (!fs::exists(m_sAppPath, ec) || !fs::is_directory(m_sAppPath, ec)) {
        return resultPaths;
    }

    // 1. 遍历 m_sAppPath 同级目录，查找后缀为 .path 的文件
    for (const auto& entry : fs::directory_iterator(m_sAppPath, ec)) {
        if (!entry.is_regular_file(ec)) {
            continue;
        }

        fs::path filePath = entry.path();
        if (filePath.extension() == ".path") {
            // 获取去掉 ".path" 后缀后的纯文件名
            // 例如 "..@abc@infodic.h#..@abc@def@language.ini.path" -> "..@abc@infodic.h#..@abc@def@language.ini"
            std::string rawStem = filePath.stem().string();

            // 2. 按 '#' 分割多个路径片段
            size_t start = 0;
            while (start <= rawStem.size()) {
                size_t end = rawStem.find('#', start);
                std::string segment = (end == std::string::npos)
                    ? rawStem.substr(start)
                    : rawStem.substr(start, end - start);

                if (!segment.empty()) {
                    // 3. 将 '@' 替换为 '\\'
                    std::replace(segment.begin(), segment.end(), '@', '\\');

                    // 4. 与 m_sAppPath（结尾已包含 '\\'）拼接，并规范化路径（自动消除多余的 "..\\"）
                    fs::path fullPath = fs::path(m_sAppPath + segment).lexically_normal();
                    resultPaths.push_back(fullPath.string());
                }

                if (end == std::string::npos) {
                    break;
                }
                start = end + 1;
            }

            // 找到并解析第一个 .path 文件后即可结束（如果允许存在多个 .path 文件，去掉此 break 即可）
            break;
        }
    }

    return resultPaths;
}

void AppData::Init()
{
    GetExeDirectory();

    m_tag.m_arrFile = ParseFilePath();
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
