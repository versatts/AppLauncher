#include "BrowserAndSearchUI.h"
#include "FileData.h"
#include "CustomUI.h"
void BrowserAndSearchUI::Render(FileData* pFD, const ImVec2& size)
{
    const char* childWindowId = "##BrowserAndSearchUI";
    // 外层容器依然禁用滚动条，用来固定顶部搜索栏
    if (ImGui::BeginChild(childWindowId, size, true, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse))
    {
        // ================= 1. 顶部固定区：全局工具与搜索栏 =================
        if (ImGui::Button(u8"重新载入##ReloadFiles")) {
            pFD->LoadFiles();
        }

        ImGui::SameLine();
        if (ImGui::Button(u8"粘贴##PasteSearch")) {
            const char* clipText = ImGui::GetClipboardText();
            if (clipText && clipText[0] != '\0') {
                strncpy_s(pFD->m_searchBuffer, sizeof(pFD->m_searchBuffer), clipText, _TRUNCATE);
                size_t len = strlen(pFD->m_searchBuffer);
                while (len > 0 && (pFD->m_searchBuffer[len - 1] == '\r' || pFD->m_searchBuffer[len - 1] == '\n')) {
                    pFD->m_searchBuffer[--len] = '\0';
                }
                pFD->SearchAndLocate();
            }
        }

        ImGui::SameLine();
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (ImGui::InputTextWithHint("##GlobalSearch", u8"输入关键字查找并定位...", pFD->m_searchBuffer, sizeof(pFD->m_searchBuffer))) {
            pFD->SearchAndLocate();
        }
        ImGui::Separator();

        // ================= 2. 高度计算与滚动判定 =================
        float availableHeight = ImGui::GetContentRegionAvail().y;
        float iconw = 20.0f;
        float itemSpacingY = ImGui::GetStyle().ItemSpacing.y;
        float headerLineHeight = (std::max)(ImGui::GetFrameHeight(), iconw) + itemSpacingY;

        int nFile = static_cast<int>(pFD->m_arrFile.size());
        float oneHeight = 0.0f;
        int nSpace = 2;
        bool needListScroll = false;

        if (nFile > 0)
        {
            oneHeight = (availableHeight + itemSpacingY) / nFile - headerLineHeight - itemSpacingY * (1 + nSpace);
            if (oneHeight < 100) {
                oneHeight = 100;
                needListScroll = true; // 单块高度触底，开启外层列表容器的垂直滚动
            }
        }

        // ================= 3. 下方多文件列表容器（支持动态滚动） =================
        ImGuiWindowFlags listFlags = needListScroll
            ? ImGuiWindowFlags_None
            : (ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);

        // 无边框子窗口（false），填满剩余全部空间
        if (ImGui::BeginChild("##FileListScrollArea", ImVec2(-FLT_MIN, -FLT_MIN), false, listFlags))
        {
            int iconBtnW = 16;
            for (int i = 0; i < nFile; i++)
            {
                for (int j = 0; j < nSpace; j++)
                {
                    ImGui::Spacing();
                }

                ImGui::PushID(i);
                ImGui::AlignTextToFramePadding();

                if (ImGui::ImageButton(u8"上一个##InfodicPrev", pFD->m_texPrev, ImVec2(iconBtnW, iconBtnW)))
                {
                    pFD->m_vInfodicSearch[i].PrevMatch();
                }
                ImGui::SameLine();
                if (ImGui::ImageButton(u8"下一个##InfodicNext", pFD->m_texPrev, ImVec2(iconBtnW, iconBtnW), ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f)))
                {
                    pFD->m_vInfodicSearch[i].NextMatch();
                }

                float btnBottomY = ImGui::GetItemRectMax().y;
                ImGui::SameLine();
                ImVec2 curScreenPos = ImGui::GetCursorScreenPos();
                ImGui::SetCursorScreenPos(ImVec2(curScreenPos.x, btnBottomY - iconw));
                ImVec4 tCol = ImGui::GetStyleColorVec4(ImGuiCol_Border);
                ImGui::Image(pFD->m_texFile, ImVec2(iconw, iconw), ImVec2(0.0f, 0.0f), ImVec2(1.0f, 1.0f),
                    tCol, ImVec4(1.0f, 0.8f, 0.2f, 0.0f));
                
                btnBottomY = ImGui::GetItemRectMax().y;
                ImGui::SameLine(0, 1);
                curScreenPos = ImGui::GetCursorScreenPos();
                ImGui::SetCursorScreenPos(ImVec2(curScreenPos.x, btnBottomY - ImGui::GetTextLineHeight() - ImGui::GetStyle().FramePadding.y));
                ImGui::TextDisabled(u8"%s (共 %zu 行)", pFD->m_arrFile[i].c_str(), pFD->m_allFileLines[i].size());

                if (!pFD->m_vInfodicSearch[i].matchedLines.empty()) {
                    ImGui::SameLine();
                    ImGui::TextColored(ImVec4(0.4f, 0.9f, 0.4f, 1.0f), u8"(%d/%zu)",
                        pFD->m_vInfodicSearch[i].currentMatchIdx + 1, pFD->m_vInfodicSearch[i].matchedLines.size());
                }

                RenderTextWithLineNumbers(
                    "##InfodicLines",
                    pFD,
                    pFD->m_allFileLines[i],
                    ImVec2(-FLT_MIN, oneHeight),
                    pFD->m_vInfodicSearch[i]
                );

                ImGui::PopID();
            }
        }
        ImGui::EndChild();
    }
    ImGui::EndChild();
}

void BrowserAndSearchUI::RenderTextWithLineNumbers( const char* id, FileData* pFD, const std::vector<std::string>& lines, ImVec2 size, FileSearchState& searchState)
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

        ImGuiListClipper clipper;
        clipper.Begin(static_cast<int>(lines.size()), lineHeight);
        while (clipper.Step()) {
            for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; row++) {
                bool isCurrentTarget = (row == currentTargetLine);
                bool isAnyMatch = isCurrentTarget || std::binary_search(
                    searchState.matchedLines.begin(),
                    searchState.matchedLines.end(),
                    row
                );

                // 1. 绘制灰色行号
                char lineNumBuf[32];
                snprintf(lineNumBuf, sizeof(lineNumBuf), "%*d ", maxDigits, row + 1);
                ImGui::TextColored(ImVec4(0.55f, 0.55f, 0.55f, 1.0f), "%s", lineNumBuf);

                // 2. 绘制正文与交互
                ImGui::SameLine(gutterWidth);
                ImGui::PushID(row);

                bool isSelected = (row == searchState.selectedLine);
                if (isCurrentTarget) {
                    ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(255, 240, 120, 255));
                }

                if (ImGui::Selectable(lines[row].c_str(), isSelected, ImGuiSelectableFlags_SpanAllColumns)) {
                    pFD->SelectLine(lines, searchState, row);
                }

                if (isCurrentTarget) {
                    ImGui::PopStyleColor();
                }

                // 3. 直接获取 Selectable 刚刚生成的精确矩形坐标绘制高亮背景，与鼠标选中框分毫不差
                if (isCurrentTarget || isAnyMatch) {
                    ImVec2 itemMin = ImGui::GetItemRectMin();
                    ImVec2 itemMax = ImGui::GetItemRectMax();
                    // 补齐 Selectable 内部上下扩充的半个 ItemSpacing，使其与原生选中框一模一样
                    float halfSpacingY = ImGui::GetStyle().ItemSpacing.y * 0.5f;
                    itemMin.y -= halfSpacingY;
                    itemMax.y += halfSpacingY;

                    ImU32 bgCol = isCurrentTarget ? IM_COL32(230, 140, 20, 95) : IM_COL32(255, 235, 80, 40);
                    drawList->AddRectFilled(itemMin, itemMax, bgCol);
                }

                // 右键菜单：自动分词并点击复制词条
                if (ImGui::BeginPopupContextItem()) {
                    if (searchState.selectedLine != row || searchState.currentTokens.empty()) {
                        pFD->SelectLine(lines, searchState, row);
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
