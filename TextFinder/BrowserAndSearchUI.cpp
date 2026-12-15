#include "BrowserAndSearchUI.h"
#include "FileData.h"
#include "CustomUI.h"

// 紧凑型复选框：勾选框边长严格等于字体高度，并自动在当前行内垂直居中
bool CompactCheckbox(const char* label, bool* v)
{
    ImGuiStyle& style = ImGui::GetStyle();
    float oldPaddingY = style.FramePadding.y;
    float fontSize = ImGui::GetFontSize();

    // 1. 计算当前行的参考高度（若前面有按钮/输入框则取其行高，否则取标准帧高）
    float prevLineHeight = ImGui::GetItemRectSize().y;
    float targetLineHeight = (prevLineHeight > fontSize) ? prevLineHeight : (fontSize + oldPaddingY * 2.0f);

    // 2. 计算垂直居中偏移量，向下微调光标位置
    float offsetY = (targetLineHeight - fontSize) * 0.5f;
    if (offsetY > 0.0f) {
        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + offsetY);
    }

    // 3. 临时将垂直内边距设为 0，使勾选框高度严格等于文字高度
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(style.FramePadding.x, 0.0f));
    bool pressed = ImGui::Checkbox(label, v);
    ImGui::PopStyleVar();

    return pressed;
}

void BrowserAndSearchUI::Render(FileData* pFD, const ImVec2& size)
{
    const char* childWindowId = "##BrowserAndSearchUI";
    // 外层容器依然禁用滚动条，用来固定顶部搜索栏
    if (ImGui::BeginChild(childWindowId, size, true, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse))
    {
        // ================= 1. 顶部固定区：第一行（按钮组 + 复选框 + 历史记录下拉框） =================
        if (ImGui::Button(u8"重新加载##ReloadFiles")) {
            pFD->LoadFiles();
        }
        float prevBtnWidth = ImGui::GetItemRectSize().x;

        ImGui::SameLine();
        if (ImGui::Button(u8"粘贴##PasteSearch", ImVec2(prevBtnWidth, 0))) {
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
        if (ImGui::Button(u8"清空##ClearSearch", ImVec2(prevBtnWidth, 0.0f))) {
            pFD->m_searchBuffer[0] = '\0';
            pFD->SearchAndLocate();
        }

        ImGui::SameLine();
        if (ImGui::Button(u8"记录##RecordSearch", ImVec2(prevBtnWidth, 0.0f))) {
            pFD->AddToHistory(pFD->m_searchBuffer);
        }

        // 1. 绘制固定 400 宽度的历史记录 Combo
        ImGui::SameLine();
        ImGui::SetNextItemWidth(400.0f);
        char comboPreview[64];
        snprintf(comboPreview, sizeof(comboPreview), u8"历史记录 (%zu)", pFD->m_historyList.size());

        if (ImGui::BeginCombo("##HistoryCombo", comboPreview)) {
            if (pFD->m_historyList.empty()) {
                ImGui::TextDisabled(u8"(暂无历史记录)");
            }
            else {
                float availTextWidth = ImGui::GetContentRegionAvail().x;
                int idx = 0;

                for (const auto& item : pFD->m_historyList) {
                    ImGui::PushID(idx++);
                    if (ImGui::Selectable(item.c_str(), false)) {
                        ImGui::SetClipboardText(item.c_str());
                    }

                    if (ImGui::IsItemHovered() && ImGui::CalcTextSize(item.c_str()).x > availTextWidth) {
                        ImGui::SetTooltip("%s", item.c_str());
                    }
                    ImGui::PopID();
                }
            }
            ImGui::EndCombo();
        }

        // 2. 计算 Checkbox 宽度，并将光标推到最右侧对齐
        const char* cbLabel = u8"区分大小写##MatchCase";
        float cbBoxSize = ImGui::GetFontSize();
        float cbTextWidth = ImGui::CalcTextSize(cbLabel, nullptr, true).x;
        float checkboxTotalWidth = cbBoxSize + ImGui::GetStyle().ItemInnerSpacing.x + cbTextWidth;

        ImGui::SameLine();
        float availWidth = ImGui::GetContentRegionAvail().x;
        if (availWidth > checkboxTotalWidth) {
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + availWidth - checkboxTotalWidth);
        }

        if (CompactCheckbox(cbLabel, &pFD->m_bMatchCase)) {
            pFD->SearchAndLocate();
        }


        // ================= 第二行：全宽搜索输入框 =================
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (ImGui::InputTextWithHint("##GlobalSearch", u8"输入关键字查找...", pFD->m_searchBuffer, sizeof(pFD->m_searchBuffer))) {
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

void BrowserAndSearchUI::RenderTextWithLineNumbers(
    const char* id,
    FileData* pFD,
    const std::vector<std::string>& lines,
    ImVec2 size,
    FileSearchState& searchState)
{
    // 计算行号栏宽度（左右两侧共用同一套基准宽度）
    int maxDigits = 1;
    size_t tempCount = lines.size();
    while (tempCount >= 10) {
        tempCount /= 10;
        maxDigits++;
    }
    if (maxDigits < 3) maxDigits = 3;
    float gutterWidth = ImGui::CalcTextSize("0").x * (maxDigits + 1.5f);
    int currentTargetLine = searchState.GetCurrentTargetLine();

    // 抽离出的通用单行渲染 Lambda（供左侧全量列表与右侧匹配列表共用）
    auto renderSingleRow = [&](int actualRow, bool isRightPanel) {
        bool isCurrentTarget = (actualRow == currentTargetLine);
        bool isAnyMatch = isCurrentTarget || (!isRightPanel && std::binary_search(
            searchState.matchedLines.begin(),
            searchState.matchedLines.end(),
            actualRow
        ));

        // 1. 绘制原文件真实行号
        char lineNumBuf[32];
        snprintf(lineNumBuf, sizeof(lineNumBuf), "%*d ", maxDigits, actualRow + 1);
        ImGui::TextColored(ImVec4(0.55f, 0.55f, 0.55f, 1.0f), "%s", lineNumBuf);

        // 2. 绘制正文与交互
        ImGui::SameLine(gutterWidth);
        ImGui::PushID(actualRow);

        bool isSelected = (actualRow == searchState.selectedLine);
        if (isCurrentTarget) {
            ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(255, 240, 120, 255));
        }

        // 1. 点击右侧结果时，只触发左侧滚动（右侧自己不动，避免列表突然跳走）
        if (ImGui::Selectable(lines[actualRow].c_str(), isSelected, ImGuiSelectableFlags_SpanAllColumns)) {
            pFD->SelectLine(lines, searchState, actualRow);

            if (isRightPanel) {
                auto it = std::lower_bound(searchState.matchedLines.begin(), searchState.matchedLines.end(), actualRow);
                if (it != searchState.matchedLines.end() && *it == actualRow) {
                    searchState.currentMatchIdx = static_cast<int>(std::distance(searchState.matchedLines.begin(), it));
                    searchState.needScrollLeft = true; // 通知左侧在下一帧跳转到该行
                }
            }
        }

        if (isCurrentTarget) {
            ImGui::PopStyleColor();
        }

        // 3. 绘制高亮背景
        if (isCurrentTarget || isAnyMatch) {
            ImVec2 itemMin = ImGui::GetItemRectMin();
            ImVec2 itemMax = ImGui::GetItemRectMax();
            float halfSpacingY = ImGui::GetStyle().ItemSpacing.y * 0.5f;
            itemMin.y -= halfSpacingY;
            itemMax.y += halfSpacingY;

            ImU32 bgCol = isCurrentTarget ? IM_COL32(230, 140, 20, 95) : IM_COL32(255, 235, 80, 40);
            ImGui::GetWindowDrawList()->AddRectFilled(itemMin, itemMax, bgCol);
        }

        // 右键菜单：自动分词并点击复制词条
        if (ImGui::BeginPopupContextItem()) {
            if (searchState.selectedLine != actualRow || searchState.currentTokens.empty()) {
                pFD->SelectLine(lines, searchState, actualRow);
            }

            ImGui::TextDisabled(u8"点击复制词条 (第 %d 行):", actualRow + 1);
            ImGui::Separator();

            if (searchState.currentTokens.empty()) {
                ImGui::TextDisabled(u8"(无有效词条)");
            }
            else {
                for (size_t i = 0; i < searchState.currentTokens.size(); ++i) {
                    ImGui::PushID(static_cast<int>(i));
                    if (ImGui::MenuItem(searchState.currentTokens[i].c_str())) {
                        ImGui::SetClipboardText(searchState.currentTokens[i].c_str());
                        pFD->AddToHistory(searchState.currentTokens[i]); // 存入历史队列并去重置顶
                    }
                    ImGui::PopID();
                }
            }

            ImGui::Separator();
            if (ImGui::MenuItem(u8"复制整行内容")) {
                ImGui::SetClipboardText(lines[actualRow].c_str());
                pFD->AddToHistory(lines[actualRow]); // 存入历史队列并去重置顶
            }

            ImGui::EndPopup();
        }

        ImGui::PopID();
        };

    // 计算左右分屏宽度（各占一半，扣除中间间距）
    float availWidth = ImGui::GetContentRegionAvail().x;
    if (size.x > 0.0f) availWidth = size.x;
    float spacingX = ImGui::GetStyle().ItemSpacing.x;
    float halfWidth = (availWidth - spacingX) * 0.5f;
    if (halfWidth < 50.0f) halfWidth = 50.0f;

    // 外层无边框容器，统一包裹左右两个分屏并处理 Ctrl+C
    char containerId[64];
    snprintf(containerId, sizeof(containerId), "%s_Container", id);
    if (ImGui::BeginChild(containerId, size, false, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse)) {

        // 任一侧聚焦时支持 Ctrl + C 复制当前选中整行
        if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) &&
            ImGui::GetIO().KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_C)) {
            if (searchState.selectedLine >= 0 && searchState.selectedLine < static_cast<int>(lines.size())) {
                ImGui::SetClipboardText(lines[searchState.selectedLine].c_str());
            }
        }

        // ================= 左侧窗口：完整文件内容 =================
        if (ImGui::BeginChild(id, ImVec2(halfWidth, -FLT_MIN), true, ImGuiWindowFlags_HorizontalScrollbar)) {
            if (lines.empty()) {
                ImGui::TextDisabled(u8"(空文件)");
            }
            else {
                ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 2));
                float lineHeight = ImGui::GetTextLineHeightWithSpacing();

                // ================= 左侧窗口内部 =================
                if (searchState.needScrollLeft && currentTargetLine >= 0 && currentTargetLine < static_cast<int>(lines.size())) {
                    float targetY = currentTargetLine * lineHeight - ImGui::GetWindowHeight() * 0.4f;
                    if (targetY < 0.0f) targetY = 0.0f;
                    ImGui::SetScrollY(targetY);
                    searchState.needScrollLeft = false; // 左侧自己消费完再重置
                }

                ImGuiListClipper clipper;
                clipper.Begin(static_cast<int>(lines.size()), lineHeight);
                while (clipper.Step()) {
                    for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; row++) {
                        renderSingleRow(row, false);
                    }
                }
                ImGui::PopStyleVar();
            }
        }
        ImGui::EndChild();

        ImGui::SameLine();

        // ================= 右侧窗口：当前文件匹配的所有行 =================
        char rightId[64];
        snprintf(rightId, sizeof(rightId), "%s_Matches", id);
        if (ImGui::BeginChild(rightId, ImVec2(-FLT_MIN, -FLT_MIN), true, ImGuiWindowFlags_HorizontalScrollbar)) {
            if (searchState.matchedLines.empty()) {
                ImGui::TextDisabled(u8"(无匹配结果)");
            }
            else {
                ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 2));
                float lineHeight = ImGui::GetTextLineHeightWithSpacing();

                // ================= 右侧窗口内部 =================
                if (searchState.needScrollRight && searchState.currentMatchIdx >= 0 &&
                    searchState.currentMatchIdx < static_cast<int>(searchState.matchedLines.size())) {
                    float targetY = searchState.currentMatchIdx * lineHeight - ImGui::GetWindowHeight() * 0.4f;
                    if (targetY < 0.0f) targetY = 0.0f;
                    ImGui::SetScrollY(targetY);
                    searchState.needScrollRight = false; // 右侧自己消费完再重置
                }

                ImGuiListClipper clipper;
                clipper.Begin(static_cast<int>(searchState.matchedLines.size()), lineHeight);
                while (clipper.Step()) {
                    for (int idx = clipper.DisplayStart; idx < clipper.DisplayEnd; idx++) {
                        int actualRow = searchState.matchedLines[idx];
                        renderSingleRow(actualRow, true);
                    }
                }
                ImGui::PopStyleVar();
            }
        }
        ImGui::EndChild();

        // 左右两侧的滚动均已消费完毕，重置标记
        searchState.needScroll = false;
    }
    ImGui::EndChild();
}
