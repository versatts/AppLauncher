#include "TagBrowserAndSearchUI.h"
#include "TagData.h"

void TagBrowserAndSearchUI::Render(TagData* pTD, const ImVec2& size)
{
    const char* childWindowId = "##TagBrowserAndSearchUI";
    if (ImGui::BeginChild(childWindowId, size, true, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse)) {

        // ================= 顶部全局工具与搜索栏 =================
        // 1. 最左侧：刷新按钮（重新读取文件并保留当前搜索条件重新定位）
        if (ImGui::Button(u8"重新载入##ReloadFiles")) {
            pTD->LoadFiles();
        }

        // 2. 中间：粘贴按钮
        ImGui::SameLine();
        if (ImGui::Button(u8"粘贴##PasteSearch")) {
            const char* clipText = ImGui::GetClipboardText();
            if (clipText && clipText[0] != '\0') {
                strncpy_s(pTD->m_searchBuffer, sizeof(pTD->m_searchBuffer), clipText, _TRUNCATE);

                // 去除粘贴文本末尾可能附带的换行符
                size_t len = strlen(pTD->m_searchBuffer);
                while (len > 0 && (pTD->m_searchBuffer[len - 1] == '\r' || pTD->m_searchBuffer[len - 1] == '\n')) {
                    pTD->m_searchBuffer[--len] = '\0';
                }

                pTD->SearchAndLocate();
            }
        }

        // 3. 右侧：搜索输入框（占满同行剩余宽度）
        ImGui::SameLine();
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (ImGui::InputTextWithHint("##GlobalSearch", u8"输入关键字查找并定位...", pTD->m_searchBuffer, sizeof(pTD->m_searchBuffer))) {
            pTD->SearchAndLocate();
        }
        ImGui::Separator();

        float availableHeight = ImGui::GetContentRegionAvail().y;
        float headersHeight = ImGui::GetFrameHeightWithSpacing() * 2.0f + ImGui::GetStyle().ItemSpacing.y * 2.0f;
        int nFile = pTD->m_arrFile.size();
        float oneHeight = (availableHeight - headersHeight) / nFile;
        if (oneHeight < 50.0f) oneHeight = 50.0f;

        float iconw = 24;
        for (int i = 0; i < nFile; i++)
        {
            ImGui::PushID(i);
            ImGui::AlignTextToFramePadding();
            ImGui::Image(pTD->m_texFile, ImVec2(iconw, iconw));
            ImGui::SameLine();
            ImGui::Text(u8"%s (共 %zu 行)", pTD->m_arrFile[i].c_str(), pTD->m_allFileLines[i].size());
            ImGui::SameLine();
            if (ImGui::Button(u8"上一个##InfodicPrev")) {
                pTD->m_vInfodicSearch[i].PrevMatch();
            }
            ImGui::SameLine();
            if (ImGui::Button(u8"下一个##InfodicNext")) {
                pTD->m_vInfodicSearch[i].NextMatch();
            }
            if (!pTD->m_vInfodicSearch[i].matchedLines.empty()) {
                ImGui::SameLine();
                ImGui::TextColored(ImVec4(0.4f, 0.9f, 0.4f, 1.0f), u8"(%d/%zu)",
                    pTD->m_vInfodicSearch[i].currentMatchIdx + 1, pTD->m_vInfodicSearch[i].matchedLines.size());
            }

            RenderTextWithLineNumbers(
                "##InfodicLines",
                pTD,
                pTD->m_allFileLines[i],
                ImVec2(-FLT_MIN, oneHeight),
                pTD->m_vInfodicSearch[i]
            );

            ImGui::PopID();
            if (i < nFile - 1)
            {
                ImGui::Separator();
            }
        }
     
    }
    ImGui::EndChild();
}

void TagBrowserAndSearchUI::RenderTextWithLineNumbers( const char* id, TagData* pTD, const std::vector<std::string>& lines, ImVec2 size, FileSearchState& searchState)
{
    if (ImGui::BeginChild(id, size, true, ImGuiWindowFlags_HorizontalScrollbar)) {
        if (lines.empty()) {
            ImGui::TextDisabled(u8"(空文件)");
            ImGui::EndChild();
            return;
        }

        // 支持在聚焦状态下按 Ctrl + C 复制当前选中整行
        if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) &&
            ImGui::GetIO().KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_C)) {
            if (searchState.selectedLine >= 0 && searchState.selectedLine < static_cast<int>(lines.size())) {
                ImGui::SetClipboardText(lines[searchState.selectedLine].c_str());
            }
        }

        // 计算行号栏宽度
        int maxDigits = 1;
        size_t tempCount = lines.size();
        while (tempCount >= 10) {
            tempCount /= 10;
            maxDigits++;
        }
        if (maxDigits < 3) maxDigits = 3;
        float gutterWidth = ImGui::CalcTextSize("0").x * (maxDigits + 1.5f);

        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 2));
        float lineHeight = ImGui::GetTextLineHeightWithSpacing();
        int currentTargetLine = searchState.GetCurrentTargetLine();

        // 触发一次性滚动定位
        if (searchState.needScroll && currentTargetLine >= 0 && currentTargetLine < static_cast<int>(lines.size())) {
            float targetY = currentTargetLine * lineHeight - ImGui::GetWindowHeight() * 0.4f;
            if (targetY < 0.0f) targetY = 0.0f;
            ImGui::SetScrollY(targetY);
            searchState.needScroll = false;
        }

        ImDrawList* drawList = ImGui::GetWindowDrawList();
        float windowWidth = ImGui::GetWindowWidth();
        float scrollX = ImGui::GetScrollX();

        ImGuiListClipper clipper;
        clipper.Begin(static_cast<int>(lines.size()), lineHeight);
        while (clipper.Step()) {
            for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; row++) {
                ImVec2 rowScreenPos = ImGui::GetCursorScreenPos();

                bool isCurrentTarget = (row == currentTargetLine);
                bool isAnyMatch = isCurrentTarget || std::binary_search(
                    searchState.matchedLines.begin(),
                    searchState.matchedLines.end(),
                    row
                );

                // 绘制搜索高亮背景
                if (isCurrentTarget) {
                    drawList->AddRectFilled(
                        ImVec2(rowScreenPos.x, rowScreenPos.y),
                        ImVec2(rowScreenPos.x + windowWidth + scrollX, rowScreenPos.y + lineHeight),
                        IM_COL32(230, 140, 20, 95)
                    );
                }
                else if (isAnyMatch) {
                    drawList->AddRectFilled(
                        ImVec2(rowScreenPos.x, rowScreenPos.y),
                        ImVec2(rowScreenPos.x + windowWidth + scrollX, rowScreenPos.y + lineHeight),
                        IM_COL32(255, 235, 80, 40)
                    );
                }

                // 绘制灰色行号
                char lineNumBuf[32];
                snprintf(lineNumBuf, sizeof(lineNumBuf), "%*d ", maxDigits, row + 1);
                ImGui::TextColored(ImVec4(0.55f, 0.55f, 0.55f, 1.0f), "%s", lineNumBuf);

                // 绘制正文与交互
                ImGui::SameLine(gutterWidth);
                ImGui::PushID(row);

                bool isSelected = (row == searchState.selectedLine);
                if (isCurrentTarget) {
                    ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(255, 240, 120, 255));
                }

                if (ImGui::Selectable(lines[row].c_str(), isSelected, ImGuiSelectableFlags_SpanAllColumns)) {
                    pTD->SelectLine(lines, searchState, row);
                }

                if (isCurrentTarget) {
                    ImGui::PopStyleColor();
                }

                // 右键菜单：自动分词并点击复制词条
                if (ImGui::BeginPopupContextItem()) {
                    if (searchState.selectedLine != row || searchState.currentTokens.empty()) {
                        pTD->SelectLine(lines, searchState, row);
                    }

                    ImGui::TextDisabled(u8"点击复制词条 (第 %d 行):", row + 1);
                    ImGui::Separator();

                    if (searchState.currentTokens.empty()) {
                        ImGui::TextDisabled(u8"(无有效词条)");
                    }
                    else {
                        for (size_t i = 0; i < searchState.currentTokens.size(); ++i) {
                            ImGui::PushID(static_cast<int>(i));
                            if (ImGui::MenuItem(searchState.currentTokens[i].c_str())) {
                                ImGui::SetClipboardText(searchState.currentTokens[i].c_str());
                            }
                            ImGui::PopID();
                        }
                    }

                    ImGui::Separator();
                    if (ImGui::MenuItem(u8"复制整行内容")) {
                        ImGui::SetClipboardText(lines[row].c_str());
                    }

                    ImGui::EndPopup();
                }

                ImGui::PopID();
            }
        }

        ImGui::PopStyleVar();
    }
    ImGui::EndChild();
}
