#include "FileData.h"
#include <fstream>
#include <sstream>
#include <filesystem> // 需要 C++17 標準
#include <cctype>
namespace fs = std::filesystem;

std::string FileData::ReadTextFile(const std::string& filePath) {
    std::ifstream file(filePath, std::ios::in | std::ios::binary);
    if (!file.is_open()) {
        return "[Error] 無法打開文件: " + filePath;
    }

    // 1. 將原始二進制數據讀入 string
    std::string raw((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    if (raw.empty()) {
        return "";
    }

    // 2. 檢測 UTF-16 LE BOM (0xFF 0xFE)
    if (raw.size() >= 2 && static_cast<unsigned char>(raw[0]) == 0xFF && static_cast<unsigned char>(raw[1]) == 0xFE) {
        // 跳過前 2 個字節的 BOM，計算寬字符 (wchar_t) 數量
        const wchar_t* wstr = reinterpret_cast<const wchar_t*>(raw.data() + 2);
        int wcharCount = static_cast<int>((raw.size() - 2) / sizeof(wchar_t));

        if (wcharCount <= 0) return "";

        // 計算轉換為 UTF-8 所需的字節數
        int utf8Size = WideCharToMultiByte(CP_UTF8, 0, wstr, wcharCount, nullptr, 0, nullptr, nullptr);
        if (utf8Size > 0) {
            std::string utf8Str(utf8Size, '\0');
            WideCharToMultiByte(CP_UTF8, 0, wstr, wcharCount, &utf8Str[0], utf8Size, nullptr, nullptr);
            return utf8Str;
        }
    }

    // 3. 如果是 UTF-8 帶 BOM (0xEF 0xBB 0xBF)，順便去掉 BOM 防止開頭出現異常符號
    if (raw.size() >= 3 &&
        static_cast<unsigned char>(raw[0]) == 0xEF &&
        static_cast<unsigned char>(raw[1]) == 0xBB &&
        static_cast<unsigned char>(raw[2]) == 0xBF) {
        return raw.substr(3);
    }

    // 4. 默認按普通 UTF-8 返回
    return raw;
}
std::vector<std::string> FileData::SplitLines(const std::string& content) {
    std::vector<std::string> lines;
    std::istringstream stream(content);
    std::string line;
    while (std::getline(stream, line)) {
        // 去除 Windows 换行符残留的 '\r'
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        lines.push_back(std::move(line));
    }
    return lines;
}

std::vector<std::string> FileData::ParseFilePath()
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
        }
    }

    return resultPaths;
}
void FileData::LoadFiles()
{
    m_arrFile = ParseFilePath();

    m_vInfodicSearch.resize(m_arrFile.size());
    m_allFileLines.clear();
    for (auto a : m_arrFile)
    {
        m_allFileLines.push_back(SplitLines(ReadTextFile(a)));
    }

}



static bool ContainsIgnoreCase(const std::string& line, const std::string& query) {
    if (query.empty()) return false;
    auto it = std::search(
        line.begin(), line.end(),
        query.begin(), query.end(),
        [](char ch1, char ch2) {
            return std::toupper(static_cast<unsigned char>(ch1)) == std::toupper(static_cast<unsigned char>(ch2));
        }
    );
    return it != line.end();
}

static bool ContainsQuery(const std::string& line, const std::string& query, bool matchCase) {
    if (query.empty()) return false;

    if (matchCase) {
        // 严格大小写：直接使用标准库 find
        return line.find(query) != std::string::npos;
    }
    else {
        // 忽略大小写
        auto it = std::search(
            line.begin(), line.end(),
            query.begin(), query.end(),
            [](char ch1, char ch2) {
                return std::toupper(static_cast<unsigned char>(ch1)) == std::toupper(static_cast<unsigned char>(ch2));
            }
        );
        return it != line.end();
    }
}

static void SearchInLines(const std::vector<std::string>& lines, const std::string& query, bool matchCase, FileSearchState& outState) {
    outState.Clear();
    if (query.empty()) return;

    for (int i = 0; i < static_cast<int>(lines.size()); ++i) {
        if (ContainsQuery(lines[i], query, matchCase)) {
            outState.matchedLines.push_back(i);
        }
    }

    if (!outState.matchedLines.empty()) {
        outState.currentMatchIdx = 0;
        outState.selectedLine = outState.matchedLines[0];
        outState.needScrollLeft = true;
        outState.needScrollRight = true;
    }
}

void FileData::SearchAndLocate() {
    std::string query(m_searchBuffer);
    for (size_t i = 0; i < m_allFileLines.size(); ++i) {
        SearchInLines(m_allFileLines[i], query, m_bMatchCase, m_vInfodicSearch[i]);
    }
}


void FileData::SelectLine(const std::vector<std::string>& lines, FileSearchState& state, int lineIdx) {
    state.selectedLine = lineIdx;
    if (lineIdx >= 0 && lineIdx < static_cast<int>(lines.size())) {
        state.currentTokens = TokenizeLine(lines[lineIdx]);
    }
    else {
        state.currentTokens.clear();
    }
}


// 【独立分词函数】
// 1. 提取行内所有完整的 (...) 整体（支持嵌套与多组独立括号），按出现顺序排在最前面
// 2. 其余按 ',' ')' '(' 空格 制表符 '=' 分割，丢弃分隔符
std::vector<std::string> FileData::TokenizeLine(const std::string& line) {
    std::vector<std::string> tokens;
    const std::string delimiters = ",)( \t\r\n=:/";

    // 辅助 Lambda：安全添加非空且不重复的词条
    auto addUniqueToken = [&tokens](const std::string& t) {
        if (!t.empty() && std::find(tokens.begin(), tokens.end(), t) == tokens.end()) {
            tokens.push_back(t);
        }
        };

    // 1. 提取 '=' 左右两侧的完整字符串（自动去除首尾空白符）
    size_t eqPos = line.find('=');
    if (eqPos != std::string::npos) {
        const std::string trimChars = " \t\r\n";

        // 左侧部分
        std::string leftPart = line.substr(0, eqPos);
        size_t lStart = leftPart.find_first_not_of(trimChars);
        if (lStart != std::string::npos) {
            size_t lEnd = leftPart.find_last_not_of(trimChars);
            addUniqueToken(leftPart.substr(lStart, lEnd - lStart + 1));
        }

        // 右侧部分
        std::string rightPart = line.substr(eqPos + 1);
        size_t rStart = rightPart.find_first_not_of(trimChars);
        if (rStart != std::string::npos) {
            size_t rEnd = rightPart.find_last_not_of(trimChars);
            addUniqueToken(rightPart.substr(rStart, rEnd - rStart + 1));
        }
    }

    // 2. 循环提取所有完整的 (...) 整体（支持多组如 ()() 以及内部嵌套）
    size_t searchPos = 0;
    while (searchPos < line.size()) {
        size_t openParen = line.find('(', searchPos);
        if (openParen == std::string::npos) {
            break;
        }

        int depth = 0;
        bool closed = false;
        for (size_t i = openParen; i < line.size(); ++i) {
            if (line[i] == '(') {
                depth++;
            }
            else if (line[i] == ')') {
                depth--;
                if (depth == 0) {
                    addUniqueToken(line.substr(openParen, i - openParen + 1));
                    searchPos = i + 1;
                    closed = true;
                    break;
                }
            }
        }

        if (!closed) {
            searchPos = openParen + 1;
        }
    }

    // 3. 按原有分隔符规则拆分所有独立词条
    size_t start = line.find_first_not_of(delimiters);
    while (start != std::string::npos) {
        size_t end = line.find_first_of(delimiters, start);
        if (end == std::string::npos) {
            addUniqueToken(line.substr(start));
            break;
        }
        addUniqueToken(line.substr(start, end - start));
        start = line.find_first_not_of(delimiters, end);
    }

    return tokens;
}
