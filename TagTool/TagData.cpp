#include "TagData.h"
#include <fstream>
#include <sstream>
#include <filesystem> // 需要 C++17 標準
#include <cctype>

std::string TagData::ReadTextFile(const std::string& filePath) {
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
std::vector<std::string> TagData::SplitLines(const std::string& content) {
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

void TagData::LoadFiles()
{
    m_infodicContent = ReadTextFile(m_arrFile[0]);
    m_languageContent = ReadTextFile(m_arrFile[1]);

    m_infodicLines = SplitLines(m_infodicContent);
    m_languageLines = SplitLines(m_languageContent);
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

static void SearchInLines(const std::vector<std::string>& lines, const std::string& query, FileSearchState& outState) {
    outState.Clear();
    if (query.empty()) return;

    for (int i = 0; i < static_cast<int>(lines.size()); ++i) {
        if (ContainsIgnoreCase(lines[i], query)) {
            outState.matchedLines.push_back(i);
        }
    }

    if (!outState.matchedLines.empty()) {
        outState.currentMatchIdx = 0;
        outState.needScroll = true;
    }
}

void TagData::SearchAndLocate() {
    std::string query(m_searchBuffer);
    SearchInLines(m_infodicLines, query, m_infodicSearch);
    SearchInLines(m_languageLines, query, m_languageSearch);
}


void TagData::SelectLine(const std::vector<std::string>& lines, FileSearchState& state, int lineIdx) {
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
std::vector<std::string> TagData::TokenizeLine(const std::string& line) {
    std::vector<std::string> tokens;
    const std::string delimiters = ",)( \t\r\n=";

    // 1. 循环提取所有完整的 (...) 整体（支持多组如 ()() 以及内部嵌套）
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
                    tokens.push_back(line.substr(openParen, i - openParen + 1));
                    searchPos = i + 1; // 从当前右括号的下一个字符继续寻找下一组 ()
                    closed = true;
                    break;
                }
            }
        }

        // 如果左括号没有对应的右括号闭合，跳过当前左括号继续向后查找
        if (!closed) {
            searchPos = openParen + 1;
        }
    }

    // 2. 按原有规则拆分所有独立词条
    size_t start = line.find_first_not_of(delimiters);
    while (start != std::string::npos) {
        size_t end = line.find_first_of(delimiters, start);
        if (end == std::string::npos) {
            tokens.push_back(line.substr(start));
            break;
        }
        tokens.push_back(line.substr(start, end - start));
        start = line.find_first_not_of(delimiters, end);
    }

    return tokens;
}
