#pragma once
#include <windows.h>
#include <string>
#include <vector>
#include <list>
#include <algorithm>

struct FileSearchState {
    std::vector<int> matchedLines;          // 所有匹配到的行号（0-based，严格升序）
    int currentMatchIdx = -1;               // 当前定位的匹配项索引（-1 表示无）
    int selectedLine = -1;                  // 当前选中的行号
    bool needScroll = false;                // 是否需要触发滚动定位
    std::vector<std::string> currentTokens; // 当前选中/右键行的自动分词结果

    int GetCurrentTargetLine() const {
        if (currentMatchIdx >= 0 && currentMatchIdx < static_cast<int>(matchedLines.size())) {
            return matchedLines[currentMatchIdx];
        }
        return -1;
    }

    bool needScrollLeft = false;  // 控制左侧完整列表滚动
    bool needScrollRight = false; // 控制右侧匹配列表滚动

    void PrevMatch() {
        if (matchedLines.empty()) return;
        int count = static_cast<int>(matchedLines.size());
        currentMatchIdx = (currentMatchIdx - 1 + count) % count;
        selectedLine = GetCurrentTargetLine();
        currentTokens.clear();
        needScrollLeft = true;
        needScrollRight = true;
    }

    void NextMatch() {
        if (matchedLines.empty()) return;
        int count = static_cast<int>(matchedLines.size());
        currentMatchIdx = (currentMatchIdx + 1) % count;
        selectedLine = GetCurrentTargetLine();
        currentTokens.clear();
        needScrollLeft = true;
        needScrollRight = true;
    }

    void Clear() {
        matchedLines.clear();
        currentMatchIdx = -1;
        selectedLine = -1;
        needScrollLeft = false;
        needScrollRight = false;
        currentTokens.clear();
    }
};

#ifndef ImTextureID
typedef unsigned long long ImTextureID;
#endif
class FileData
{
public:
	ImTextureID m_texFile = 0;
	ImTextureID m_texTitle = 0;
	ImTextureID m_texPrev = 0;

    std::string m_sAppPath;
    /************ load *************/
	// 從當前 exe 目錄加載兩個文件
    std::vector<std::string> ParseFilePath();
	void LoadFiles();

    std::vector<std::string> m_arrFile;
    std::vector<std::vector<std::string>> m_allFileLines;

    // 輔助函數：讀取純文本文件內容
    std::string ReadTextFile(const std::string& filePath);
    std::vector<std::string> SplitLines(const std::string& content);

    /************* search *************/
    // 搜索状态数据
    bool m_bMatchCase = false;
    char m_searchBuffer[256] = "";
    std::vector<FileSearchState> m_vInfodicSearch;
    // 执行搜索并更新目标行号
    void SearchAndLocate();
    // 选中某一行并刷新分词缓存
    void SelectLine(const std::vector<std::string>& lines, FileSearchState& state, int lineIdx);
    // 【独立分词函数】按规则分割字符串并丢弃分隔符，后续可直接在此修改规则
    static std::vector<std::string> TokenizeLine(const std::string& line);

    /************* history **************/
    std::list<std::string> m_historyList; // 历史记录队列（头部为最新加入的字符串）
    static constexpr size_t MAX_HISTORY_COUNT = 100; // 最大保留历史条数，防止无限增长

    // 将字符串加入历史队列：若已存在相同字符串则删除旧项，并将新项插入最前面
    void AddToHistory(const std::string& text) {
        if (text.empty()) return;
        m_historyList.remove(text); // 自动删除队列中所有相同的旧字符串
        m_historyList.push_front(text); // 插入到队列最前面
        if (m_historyList.size() > MAX_HISTORY_COUNT) {
            m_historyList.pop_back();
        }
    }
};

