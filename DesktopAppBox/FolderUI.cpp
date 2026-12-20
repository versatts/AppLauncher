#include "FolderUI.h"
#include "FolderUIData.h"
#include "link.h"    // StripOrderPrefix（改名時保留排序前綴）
#include "AppConfig.h"
#include "Application.h"
#include <thread>
#include "ResLoader.h"
#include "FontPreview.h"
#include "CustomUI.h"
// 來自 main.cpp：檔案拖入/拖出功能總開關
extern AppConfig gCfg;
extern ResLoader gRes;
extern HWND g_hwnd;
extern Application theApp;
// 來自 main.cpp：拖出確認後刪除 lnk 檔案，並排隊幀末熱重載當前分頁
void AppRemoveDragOutItem(const std::wstring& lnkPath);

void ShowCustomUIDemoModal(ImTextureID arrowIcon)
{
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));

    bool isOpen = true;
    if (ImGui::BeginPopupModal("控件組合演示##CustomUIDemo", &isOpen, ImGuiWindowFlags_AlwaysAutoResize))
    {
        static std::vector<std::string> vecItems = { "60", "120", "144", "240" };
        static std::string sCombo1 = "60", sCombo2 = "120", sCombo3 = "144", sCombo4 = "240";
        static std::string sInput1 = "100", sInput2 = "200", sInput3 = "300", sInput4 = "400";

        const float colW = 190.0f;

        // =========================================================================
        // 一、 Combo2 的四種組合展示
        // =========================================================================
        ImGui::TextDisabled("Combo2 組合演示");
        ImGui::Separator();

        // 1. 單純 Combo2
        ImGui::SetNextItemWidth(colW);
        CustomUI::Combo2("1. 基礎 Combo2##c1", sCombo1, vecItems, -1, arrowIcon);

        ImGui::SameLine();

        // 2. Combo2 + AppendText（第一行右側提示）
        ImGui::SetNextItemWidth(colW);
        CustomUI::Combo2("2. 帶右上提示##c2", sCombo2, vecItems, -1, arrowIcon);
        CustomUI::AppendText("推薦");

        ImGui::Spacing();

        // 3. Combo2 + AppendText2（第二行內部單位，自動讓出箭頭）
        ImGui::SetNextItemWidth(colW);
        CustomUI::Combo2("3. 帶右側單位##c3", sCombo3, vecItems, -1, arrowIcon);
        CustomUI::AppendText2("Hz");

        ImGui::SameLine();

        // 4. Combo2 + AppendText + AppendText2（完整組合）
        ImGui::SetNextItemWidth(colW);
        CustomUI::Combo2("4. 完整組合##c4", sCombo4, vecItems, -1, arrowIcon);
        CustomUI::AppendText("已鎖定", IM_COL32(100, 210, 120, 255));
        CustomUI::AppendText2("Hz");

        ImGui::Dummy(ImVec2(0.0f, 8.0f));

        // =========================================================================
        // 二、 InputText2 的四種組合展示
        // =========================================================================
        ImGui::TextDisabled("InputText2 組合演示");
        ImGui::Separator();

        // 1. 單純 InputText2
        ImGui::SetNextItemWidth(colW);
        CustomUI::InputText2("1. 基礎 InputText2##i1", &sInput1);

        ImGui::SameLine();

        // 2. InputText2 + AppendText（第一行右側提示）
        ImGui::SetNextItemWidth(colW);
        CustomUI::InputText2("2. 帶右上提示##i2", &sInput2);
        CustomUI::AppendText("必填", IM_COL32(255, 110, 110, 255));

        ImGui::Spacing();

        // 3. InputText2 + AppendText2（第二行內部單位）
        ImGui::SetNextItemWidth(colW);
        CustomUI::InputText2("3. 帶右側單位##i3", &sInput3);
        CustomUI::AppendText2("ms");

        ImGui::SameLine();

        // 4. InputText2 + AppendText + AppendText2（完整組合）
        ImGui::SetNextItemWidth(colW);
        CustomUI::InputText2("4. 完整組合##i4", &sInput4);
        CustomUI::AppendText("範圍 0~999");
        CustomUI::AppendText2("ms");

        ImGui::Dummy(ImVec2(0.0f, 8.0f));
        ImGui::Separator();
        ImGui::Spacing();

        if (ImGui::Button("關閉演示", ImVec2(100.0f, 0.0f)) || ImGui::IsKeyPressed(ImGuiKey_Escape))
        {
            ImGui::CloseCurrentPopup();
        }

        ImGui::EndPopup();
    }
}


bool IsPath(const std::string& inputStr)
{
    if (inputStr.empty()) return false;

    // 1. 🚀 核心升級：優先進行網路 UNC 路徑結構判斷 (例如 \\192.168.1.1\mydir)
    // 檢查是否以雙反斜線 "\\ " 開頭
    if (inputStr.size() >= 2 && inputStr[0] == '\\' && inputStr[1] == '\\')
    {
        // 💡 網路路徑防禦：
        // 只要是 \\ 開頭，不管尾端有沒有帶反斜線，它在本質上代表的都是一個「伺服器共享資料夾」或「目錄」
        // 我們直接將其視為路徑，這樣即使網路斷線或需要密碼，也絕對不會誤判或卡死！
        return true;
    }

    // 2. 💡 本地路徑攔截：處理末尾帶有斜槓的明確目錄 (例如 D:\abc\)
    char lastChar = inputStr.back();
    if (lastChar == '\\' || lastChar == '/')
    {
        return true;
    }

    // 3. 實體檔案系統檢查 (主要針對本地磁碟如 D:\mydir)
    DWORD attributes = ::GetFileAttributesA(inputStr.c_str());

    if (attributes != INVALID_FILE_ATTRIBUTES)
    {
        // 檢查是否含有資料夾旗標
        if (attributes & FILE_ATTRIBUTE_DIRECTORY)
        {
            return true;
        }
    }

    return false; // 代表它是常規檔案 (例如 .exe, .txt) 或無效路徑
}

void MoveAppElement(std::vector<ST_APP>& vApp, int fromIndex, int toIndex)
{
    if (fromIndex == toIndex || fromIndex < 0 || toIndex < 0 ||
        fromIndex >= (int)vApp.size() || toIndex >= (int)vApp.size()) {
        return;
    }

    // 儲存被拖曳的項目
    ST_APP targetApp = std::move(vApp[fromIndex]);

    // 從原位置刪除
    vApp.erase(vApp.begin() + fromIndex);

    // 插入到新位置
    vApp.insert(vApp.begin() + toIndex, std::move(targetApp));
}

    
    // 依當前子視窗寬度與項目數量，計算換行與置中所需的全部幾何
GridLayout FolderUI::CalcGridLayout(bool bShowText, size_t itemCount)
{
    ImGuiStyle& style = ImGui::GetStyle();
    GridLayout g;
    g.bShowText = bShowText;
    float w = g.iconSize.x + btnPadding * 2.0f;
    float h = g.iconSize.y + btnPadding * 2.0f;
    g.btnSize.x = w;
    g.btnSize.y = h;
    g.totalCellHeight = h;
    if (bShowText)
    {
        ImGui::PushFont(theApp.m_vFont[2]);
        g.totalCellHeight = h + g.textGap + ImGui::GetTextLineHeight() + g.textGap;
        ImGui::PopFont();
    }

    // 💡 穩定寬度：GetContentRegionAvail().x 是動態值（滾動條出現時自動扣減），
    //    這裡改用子視窗自身總寬 GetWindowSize().x（恆定，滾動條僅懸浮不佔位）
    float windowWidth = ImGui::GetWindowSize().x;
    float oneItemW = w + 2 * g.itemSpacingX;
    g.maxItemsPerRow = (int)((windowWidth - 2 * g.sidePadding) / oneItemW);
    if (g.maxItemsPerRow < 1) g.maxItemsPerRow = 1;

    float totalItemsWidth = g.maxItemsPerRow * oneItemW - 2 * g.itemSpacingX;

    g.dynamicPadding = (windowWidth - totalItemsWidth) / 2.0f;

    // 💡 先套用頂部間距，避免內容黏在子視窗最上緣
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + g.topPadding);
    g.startPos = ImGui::GetCursorPos();
    return g;
}

    // UTF-8 安全截斷：超出 maxWidth 時保留完整多位元組字元並補 "..."
    std::string FolderUI::TruncateUtf8WithEllipsis(const std::string& text, float maxWidth)
    {
        if (ImGui::CalcTextSize(text.c_str()).x <= maxWidth)
        {
            return text;
        }

        const std::string ellipsis3 = "...";
        const std::string ellipsis2 = "..";
        float ellipsisWidth = ImGui::CalcTextSize(ellipsis3.c_str()).x;
        if (ellipsisWidth >= maxWidth)
        {
            return text; // 連 "..." 都放不下時，維持原字串
        }

        std::string result;
        size_t charIdx = 0;
        // 用 while 完整控制 UTF-8 多位元組字元的追蹤，避免斷字造成亂碼
        while (charIdx < text.size())
        {
            size_t byteCount = 1;
            unsigned char c = text[charIdx];

            if (c >= 0x80) {
                if ((c & 0xE0) == 0xC0) byteCount = 2;
                else if ((c & 0xF0) == 0xE0) byteCount = 3;
                else if ((c & 0xF8) == 0xF0) byteCount = 4;
            }

            if (charIdx + byteCount > text.size()) break;

            std::string nextChar = text.substr(charIdx, byteCount);
            if (ImGui::CalcTextSize((result + nextChar).c_str()).x + ellipsisWidth > maxWidth)
            {
                break;
            }

            result += nextChar;
            charIdx += byteCount;
        }
        return result + ellipsis2;
    }


    static int s_editingIdx = -1;
    static char s_renameBuf[256] = {0};
    static bool s_justStartedEdit = false;

    void FolderUI::RenderAppButton(HWND hwnd, ST_APP& app, const char* btnId, size_t itemIdx,
        GridLayout& g, int padding, int& moveFrom, int& moveTo)
    {
        ImGui::PushID((int)itemIdx);

        bool isEditing = (s_editingIdx == (int)itemIdx);
        bool textDoubleClicked = false;
        // 編輯態時，按鈕本身不畫文字（show_text = false），改由下方 InputText 接手
        bool clicked = ImageTextButton(
            btnId,
            (ImTextureID)app.iconSrv,
            g.iconSize,
            padding,
            g.bShowText && !isEditing,
            app.sDisplay.c_str(),
            theApp.m_vFont[2],
            g.textGap,//padding * 1.3f,
            &textDoubleClicked, &app.bounceStartTime
        );

        static int s_editFrames = 0;

        if (textDoubleClicked)
        {
            s_editingIdx = (int)itemIdx;
            s_editFrames = 0;
            strncpy_s(s_renameBuf, sizeof(s_renameBuf), app.sDisplay.c_str(), _TRUNCATE);

            ::SetForegroundWindow(hwnd);
            ::SetFocus(hwnd);
        }

        // 單擊按鈕（且非雙擊文字）：啟動目標程式
        else if (clicked)
        {
            s_editingIdx = -1;
            // 1. 在主執行緒安全複製字串（注意：判斷第一個字元是否為 L'\0' 需加上）
            std::wstring args = (app.exeArgsBuf[0] != L'\0') ? app.exeArgsBuf : L"";
            std::wstring targetPath;
            std::wstring workDir;

            const wchar_t* pSlash = wcsrchr(app.exePathBuf, L'\\');
            if (pSlash)
            {
                workDir.assign(app.exePathBuf, pSlash - app.exePathBuf);
                targetPath = app.sLnkPath;
            }
            else
            {
                targetPath = app.exePathBuf;
            }

            // 2. 使用移動/值捕獲啟動獨立背景執行緒，完全不依賴外部 ST_APP& app 的生命週期
            std::thread([targetPath = std::move(targetPath),
                args = std::move(args),
                workDir = std::move(workDir)]()
                {
                    // 背景執行緒呼叫 ShellExecuteW 解析 .lnk 捷徑前，必須先初始化 COM
                    HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);

                    const wchar_t* pArgs = args.empty() ? nullptr : args.c_str();
                    const wchar_t* pWorkDir = workDir.empty() ? nullptr : workDir.c_str();

                    // 背景執行緒中建議傳入 nullptr 作為 hwnd，避免跨執行緒視窗訊息阻塞或 UAC 焦點異常
                    ShellExecuteW(nullptr, L"open", targetPath.c_str(), pArgs, pWorkDir, SW_SHOW);

                    if (SUCCEEDED(hr))
                    {
                        CoUninitialize();
                    }
                }).detach();
        }

        // 1. 拖曳來源 (Source) —— 直接綁定在上面的 ImageTextButton 上
        if (gCfg.m_bEnableFileDragIO && ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceAllowNullID))
        {
            int currentIdx = (int)itemIdx;
            ImGui::SetDragDropPayload("APP_GRID_ITEM", &currentIdx, sizeof(int));

            // 拖曳時同時顯示圖示與文字
            ImVec2 dragIconSize(24.0f, 24.0f);
            ImGui::Image((ImTextureID)app.iconSrv, dragIconSize);
            ImGui::SameLine();
            ImGui::SetCursorPosY(ImGui::GetCursorPosY() + (dragIconSize.y - ImGui::GetTextLineHeight()) * 0.5f);
            ImGui::Text("移動: %s", app.sDisplay.c_str());

            if (gCfg.m_bEnableFileDragIO && !app.sLnkPath.empty())
            {
                POINT pt;
                ::GetCursorPos(&pt);
                ::ScreenToClient(hwnd, &pt);
                RECT rc;
                ::GetClientRect(hwnd, &rc);
                const int margin = 30;
                if (pt.x < -margin || pt.y < -margin || pt.x > rc.right + margin || pt.y > rc.bottom + margin)
                {
                    ImGui::EndDragDropSource();
                    s_dragOutArmed = true;
                    s_dragOutFromIdx = (int)itemIdx;
                    bool bCustomIcon = app.sCustomIconPath.length();
                    s_dragOutLnkPath = bCustomIcon ? app.sCustomIconPath : app.sLnkPath;

                    ImGui::PopID();
                    return;
                }
            }

            ImGui::EndDragDropSource();
        }
#if 0//默认的dragdrop效果及实现
        // 2. 接收目標 (Target)
        if (ImGui::BeginDragDropTarget())
        {
            if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("APP_GRID_ITEM"))
            {
                moveFrom = *(const int*)payload->Data;
                moveTo = (int)itemIdx;
            }
            ImGui::EndDragDropTarget();
        }
#else
        // 2. 接收目標 (Target)
        if (ImGui::BeginDragDropTarget())
        {
            ImGuiDragDropFlags acceptFlags = ImGuiDragDropFlags_AcceptNoDrawDefaultRect | ImGuiDragDropFlags_AcceptBeforeDelivery;
            if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("APP_GRID_ITEM", acceptFlags))
            {
                int from = *(const int*)payload->Data;
                int to = (int)itemIdx;
                if (from != to)
                {
                    ImVec2 itemMin = ImGui::GetItemRectMin();
                    ImVec2 itemMax = ImGui::GetItemRectMax();

                    // 網格每個格子左右各有 g.itemSpacingX 間距，相鄰兩格縫隙總寬為 g.itemSpacingX * 2.0f
                    float barW = g.itemSpacingX;
                    ImU32 dropCol = ImGui::GetColorU32(ImGuiCol_DragDropTarget);

                    ImVec2 rectMin = (from < to)
                        ? ImVec2(itemMax.x + g.itemSpacingX - barW * 0.5f, itemMin.y)
                        : ImVec2(itemMin.x - g.itemSpacingX - barW * 0.5f, itemMin.y);
                    ImVec2 rectMax = ImVec2(rectMin.x + barW, itemMax.y);

                    ImGui::GetWindowDrawList()->AddRectFilled(rectMin, rectMax, dropCol);

                    if (payload->IsDelivery())
                    {
                        moveFrom = from;
                        moveTo = to;
                    }
                }
            }
            ImGui::EndDragDropTarget();
        }
#endif

        // 3. 若處於編輯態，在圖示下方直接渲染 InputText
        if (g.bShowText && isEditing)
        {
            ImGui::PushFont(theApp.m_vFont[3]);
            ImGui::SetNextItemWidth(g.iconSize.x + padding * 2.0f);

            if (s_editFrames == 1)
            {
                ImGui::SetKeyboardFocusHere();
            }

            ImVec2 pos = ImGui::GetCursorScreenPos();
            pos.x += g.dynamicPadding;
            pos.x += (g.btnSize.x + g.itemSpacingX * 2) * (itemIdx % g.maxItemsPerRow);
            pos.y -= (g.textGap + ImGui::GetStyle().FramePadding.y);
            ImGui::SetCursorScreenPos(pos);

            ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 2.0f);
            ImGui::PushStyleColor(ImGuiCol_Border, IMVEC4("#75F94D"));
            ImGui::PushStyleColor(ImGuiCol_NavHighlight, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
            ImGuiInputTextFlags flags = ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll;
            bool enterPressed = ImGui::InputText("##rename_input", s_renameBuf, sizeof(s_renameBuf), flags);
            ImGui::PopStyleColor(2);
            ImGui::PopStyleVar();
            bool escPressed = ImGui::IsKeyPressed(ImGuiKey_Escape);
            bool deactivated = (s_editFrames > 1) && ImGui::IsItemDeactivated();

            if (enterPressed || (deactivated && !escPressed))
            {
                if (s_renameBuf[0] != '\0')
                {
                    app.sDisplay = s_renameBuf;
                }
                s_editingIdx = -1;
                ApplyItemRename(app, app.sDisplay.c_str());
            }
            else if (escPressed)
            {
                s_editingIdx = -1;
            }
            else
            {
                s_editFrames++;
            }
            ImGui::PopFont();
        }

        ImGui::PopID();
    }




    // ============================================================
    // 文字塊：懸停時底色同按鈕懸停色；長文本懸停時跑馬燈滾動
    // ============================================================
    // ============================================================
    // 🚀 雙擊文字塊改名：把新名稱寫回磁碟（自動保留 "NNNN-" 排序前綴）
    //    同名覆蓋圖標（.png/.ico）跟著一起改名，並同步更新記憶體
    // ============================================================
    void FolderUI::ApplyItemRename(ST_APP& app, const char* newNameUtf8)
    {
        if (!newNameUtf8 || newNameUtf8[0] == '\0') return; // 空：視為取消（含 ESC 清空）
        if (app.sLnkPath.empty()) return;

        // UTF-8 → 寬字元
        int wlen = MultiByteToWideChar(CP_UTF8, 0, newNameUtf8, -1, NULL, 0);
        if (wlen <= 1) return;
        std::wstring newName((size_t)wlen - 1, L'\0');
        MultiByteToWideChar(CP_UTF8, 0, newNameUtf8, -1, &newName[0], wlen);

        // 解析舊路徑：dir / 舊主檔名（含前綴）/ 副檔名
        size_t slash = app.sLnkPath.find_last_of(L"\\/");
        if (slash == std::wstring::npos) return;
        std::wstring dir = app.sLnkPath.substr(0, slash);
        std::wstring fileName = app.sLnkPath.substr(slash + 1);
        size_t dot = fileName.find_last_of(L'.');
        if (dot == std::wstring::npos || dot == 0) return;
        std::wstring oldStem = fileName.substr(0, dot); // 如 "0003-微信"
        std::wstring ext = fileName.substr(dot);        // 如 ".lnk" / ".url"

        // 新主檔名 = 舊排序前綴 + 新名稱（前綴保持原順序；無前綴則不加）
        std::wstring stripped = StripOrderPrefix(oldStem);
        std::wstring newStem = (stripped == oldStem)
            ? newName
            : (oldStem.substr(0, oldStem.size() - stripped.size()) + newName);

        std::wstring newPath = dir + L"\\" + newStem + ext;
        if (_wcsicmp(newPath.c_str(), app.sLnkPath.c_str()) == 0) return; // 沒變

        // 目標已存在（與其他項目撞名）→ 放棄，避免覆蓋
        if (::GetFileAttributesW(newPath.c_str()) != INVALID_FILE_ATTRIBUTES) return;

        if (!::MoveFileExW(app.sLnkPath.c_str(), newPath.c_str(), 0)) return;

        // 同名覆蓋圖標跟著改名（存在才改），否則改名後圖標會失聯
        const wchar_t* iconExts[] = { L".png", L".ico" };
        for (const wchar_t* e : iconExts)
        {
            std::wstring oldIcon = dir + L"\\" + oldStem + e;
            std::wstring newIcon = dir + L"\\" + newStem + e;
            DWORD attr = ::GetFileAttributesW(oldIcon.c_str());
            if (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY))
            {
                ::MoveFileExW(oldIcon.c_str(), newIcon.c_str(), 0);
                app.sCustomIconPath = newIcon;
            }
        }

        // 同步記憶體（不重載：圖標 SRV 不受影響，命中矩形每幀重建）
        app.sLnkPath = newPath;
        app.sDisplay = newNameUtf8;
    }

    // ============================================================
    // 懸停 Tooltip：顯示啟動目標路徑
    // ============================================================
    void FolderUI::DrawItemTooltip(const ST_APP& app, const GridLayout& g)
    {
        float hoverHeightOffset = g.bShowText ? (g.textGap + g.textBlockHeight) : 0.0f;
        ImVec2 maxHoverPos = ImVec2(ImGui::GetItemRectMax().x, ImGui::GetItemRectMax().y + hoverHeightOffset);

        if (ImGui::IsItemHovered() || ImGui::IsMouseHoveringRect(ImGui::GetItemRectMin(), maxHoverPos))
        {
            if (IsPath(app.sPath))
            {
                ImGui::SetTooltip(app.sPath.c_str());
            }
        }
    }


    void FolderUI::RenderSetting()
    {
        ImGui::PushFont(theApp.m_vFont[0]);
        if (ImGui::BeginChild("SettingWindow"))
        {
            // 關閉視窗的按鈕
            if (ImGui::Button("立即关闭", ImVec2(120, 0)))
            {
                ::PostMessage(g_hwnd, WM_CLOSE, 0, 0);
            }
            ImGui::SameLine();
            if (ImGui::Button("立即重启", ImVec2(120, 0)))
            {
                ::PostMessage(g_hwnd, WM_CLOSE, 1, 0);
            }

            ImGui::Separator();
            ImGui::Checkbox("启用拖动", &gCfg.m_bEnableFileDragIO);

            // ==================== 新增的字體選擇設定區域 ====================
            ImGui::Spacing();
            ImGui::SeparatorText("字體設定");

            static FontPreview s_fontPreview;
            static bool s_needRefreshPreview = true; // 首次開啟時自動生成一次

            ImVec2 pos0 = ImGui::GetCursorPos();
            pos0.x += (ImGui::GetStyle().ItemSpacing.x + 200);
            // 1. 選擇字體下拉框
            if (!gCfg.m_vSystemFonts.empty())
            {
                ImGui::SetNextItemWidth(200);
                if (CustomUI::Combo2("選擇字體", gCfg.m_sEnFont, gCfg.m_vSystemFonts))
                {
                    s_needRefreshPreview = true;
                }
            }

            // 2. 字號、粗體、斜體控制項（任一項被修改就觸發刷新）
            ImGui::SetNextItemWidth(200);
            if (ImGui::SliderInt("##fontsize", &gCfg.m_nFontSize, 8, 72, "%d px"))
                s_needRefreshPreview = true;

            ImGui::SetNextItemWidth(200);
            if (ImGui::Checkbox("粗體 (Bold)", &gCfg.m_bFontBold))
                s_needRefreshPreview = true;

            ImVec2 pos1 = ImGui::GetCursorPos();
            pos1.x += (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x);
            pos1.y -= ImGui::GetStyle().ItemSpacing.y;


            // 3. 自動重建並展示預覽圖片
            if (s_needRefreshPreview && !gCfg.m_sEnFont.empty())
            {
                s_needRefreshPreview = false;

                s_fontPreview.CreatePreviewW(
                    theApp.m_pD,
                    gCfg.m_sEnFont,
                    gCfg.m_nFontSize,
                    _T("字體預覽 \n Preview 0123"),
                    gCfg.m_bFontBold,
                    gCfg.m_bFontItalic
                );
            }

            if (s_fontPreview.pTexture)
            {
                ImGui::SetCursorPos(pos0);
                ImGui::BeginChild("FontPreviewBox", ImVec2(pos1.x - pos0.x, pos1.y - pos0.y), true, ImGuiWindowFlags_HorizontalScrollbar);
                ImGui::Image((ImTextureID)s_fontPreview.pTexture, s_fontPreview.texSize);
                ImGui::EndChild();
            }

            // 3. 關閉設定視窗或不需要時，隨時釋放顯存
            // s_fontPreview.Release();

                       
            if (ImGui::Button("打开目录", ImVec2(120, 0)))
            {
                OpenCurrentExeDirectory();
            }
            ImGui::SameLine();
            if (ImGui::Button("CustomUI", ImVec2(120, 0)))
            {
                ImGui::OpenPopup("控件組合演示##CustomUIDemo");
            }
            ShowCustomUIDemoModal(0);

            ImGui::Separator();

            // ==================== 【系統圖標展示區：剩餘高度（至少 4 行）、平滑滾動 3 行】 ====================
            const float btnSize = 72.0f;
            const float spacingX = ImGui::GetStyle().ItemSpacing.x;
            const float spacingY = ImGui::GetStyle().ItemSpacing.y;
            const float rowHeight = btnSize + spacingY;

            // 計算 4 行圖標的最小所需高度（4 行按鈕 + 3 個行間距 + 子視窗上下內邊距）
            float minHeight = btnSize * 4.0f + spacingY * 3.0f + ImGui::GetStyle().WindowPadding.y * 2.0f;
            float availH = ImGui::GetContentRegionAvail().y;
            float childH = (availH > minHeight) ? availH : minHeight;

            ImGuiWindowFlags iconChildFlags = ImGuiWindowFlags_NoScrollWithMouse;
            if (ImGui::BeginChild("SysIconGalleryChild", ImVec2(0.0f, childH), ImGuiChildFlags_Borders, iconChildFlags))
            {
                auto& g_ShellIcons = gRes.m_vSysIcon;

                // 1. 計算平滑滾動（每次滾輪滾動 3 行圖標）
                static float s_iconTargetScrollY = 0.0f;
                static float s_iconCurrentScrollY = 0.0f;

                float maxScrollY = ImGui::GetScrollMaxY();
                float deltaTime = ImGui::GetIO().DeltaTime;

                if (ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows))
                {
                    float wheel = ImGui::GetIO().MouseWheel;
                    if (wheel != 0.0f)
                    {
                        const float scrollStep = rowHeight * 3.0f; // 每個波輪滾動 3 行圖標
                        s_iconTargetScrollY -= wheel * scrollStep;
                    }
                }

                if (s_iconTargetScrollY < 0.0f) s_iconTargetScrollY = 0.0f;
                if (s_iconTargetScrollY > maxScrollY) s_iconTargetScrollY = maxScrollY;

                const float smoothSpeed = 15.0f;
                float diff = s_iconTargetScrollY - s_iconCurrentScrollY;
                if (fabsf(diff) > 0.2f)
                {
                    float t = 1.0f - expf(-smoothSpeed * deltaTime);
                    s_iconCurrentScrollY += diff * t;
                }
                else
                {
                    s_iconCurrentScrollY = s_iconTargetScrollY;
                }
                ImGui::SetScrollY(s_iconCurrentScrollY);

                // 2. 計算每行容納的列數與總行數（動態適應實際高度 childH）
                float availW = ImGui::GetContentRegionAvail().x;
                int cols = (int)((availW + spacingX) / (btnSize + spacingX));
                if (cols < 1) cols = 1;

                int totalItems = (int)g_ShellIcons.size();
                int totalRows = (totalItems + cols - 1) / cols;

                int firstVisibleRow = (int)(s_iconCurrentScrollY / rowHeight) - 1;
                if (firstVisibleRow < 0) firstVisibleRow = 0;

                // 使用實際子視窗高度 ImGui::GetWindowHeight() 計算最後可視行
                int lastVisibleRow = (int)((s_iconCurrentScrollY + ImGui::GetWindowHeight()) / rowHeight) + 1;
                if (lastVisibleRow >= totalRows) lastVisibleRow = totalRows - 1;

                if (firstVisibleRow > 0)
                {
                    ImGui::Dummy(ImVec2(0.0f, firstVisibleRow * rowHeight - spacingY));
                }

                for (int r = firstVisibleRow; r <= lastVisibleRow; ++r)
                {
                    for (int c = 0; c < cols; ++c)
                    {
                        int i = r * cols + c;
                        if (i >= totalItems) break;

                        if (c > 0) ImGui::SameLine();

                        const auto& icon = g_ShellIcons[i];
                        ImGui::PushID(i);

                        if (CustomUI::IconTextButton(nullptr, (ImTextureID)icon.pSRV, ImVec2(btnSize, btnSize), ImVec2((float)icon.width, (float)icon.height)))
                        {
                            std::wstring s = GetRootDir();
                            s += ToUni(icon.dllName.c_str());
                            TCHAR szTemp[16];
                            _stprintf_s(szTemp, _T("_%04d.png"), icon.index);
                            s += szTemp;
                            gRes.ToPng(icon.pSRV, s);
                        }
                        if (ImGui::IsItemHovered())
                        {
                            ImGui::SetTooltip("Index: %d | dll: %s (%ux%u)", icon.index, icon.dllName.c_str(), icon.width, icon.height);
                        }

                        ImGui::PopID();
                    }
                }

                int remainingRows = totalRows - 1 - lastVisibleRow;
                if (remainingRows > 0)
                {
                    ImGui::Dummy(ImVec2(0.0f, remainingRows * rowHeight - spacingY));
                }
            }
            ImGui::EndChild();

        }
        ImGui::EndChild();

        ImGui::PopFont();
    }
// ============================================================
// 主渲染流程：換行排版 -> 逐項繪製（按鈕 / 文字塊 / Tooltip）-> 拖曳套用
// ============================================================
void FolderUI::Render(HWND hwnd, FolderUIData& fud)
{
    if (fud.m_pIdx == nullptr)
    {
        return;
    }

    int idx = *fud.m_pIdx;
    if (idx == fud.gvFolder.size())
    {
        RenderSetting();
        return;
    }
    else if (idx < 0)
    {
        return;
    }
    fud.gpvApp = &(fud.gvFolder[idx].vApp);

    // 💡 根據當前的分頁索引命名子視窗，例如 "AppGridRegion_0", "AppGridRegion_1"
    char childWindowId[64];
    sprintf_s(childWindowId, "AppGridRegion_%d", idx);

    // 🟢 1. 加上 ImGuiWindowFlags_NoScrollWithMouse，接管滑鼠滾輪由我們自己做平滑插值
    ImGuiWindowFlags win_flags = ImGuiWindowFlags_NoScrollbar;

#define SCROLL_FANCY 1
#if SCROLL_FANCY
    win_flags |= ImGuiWindowFlags_NoScrollWithMouse;
#endif
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGuiChildFlags c_flags = 0;

    if (ImGui::BeginChild(childWindowId, ImVec2(0.0f, 0.0f), c_flags, win_flags))
    {
        GridLayout g = CalcGridLayout(fud.m_bShowName, fud.gpvApp->size());

#if SCROLL_FANCY
        // ==================== 【平滑滾動控制邏輯】 ====================
        static int   s_lastTabIdx = -1;
        static float s_targetScrollY = 0.0f;
        static float s_currentScrollY = 0.0f;

        // 切換分頁時，立即同步當前分頁的滾動位置（避免從上一頁的位置飛過來）
        if (s_lastTabIdx != idx)
        {
            s_lastTabIdx = idx;
            s_currentScrollY = ImGui::GetScrollY();
            s_targetScrollY = s_currentScrollY;
        }

        float maxScrollY = ImGui::GetScrollMaxY();
        float deltaTime = ImGui::GetIO().DeltaTime;

        // 2. 偵測滑鼠滾輪輸入（僅當滑鼠懸停在圖標區域，且未處於編輯或拖曳鎖定狀態時）
        bool canScroll = ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows) && (s_editingIdx == -1);
        float wheel = ImGui::GetIO().MouseWheel;
        if (canScroll && wheel != 0.0f)
        {
            // 每次滾輪刻度滾動的像素距離（可依手感調整，預設約為 1.2 格高度或 90px）
            const float scrollStep = g.totalCellHeight + g.itemSpacingY * 2;
            s_targetScrollY -= wheel * scrollStep;
        }

        // 3. 將目標位置限制在合法範圍 [0, maxScrollY] 內
        if (s_targetScrollY < 0.0f) s_targetScrollY = 0.0f;
        if (s_targetScrollY > maxScrollY) s_targetScrollY = maxScrollY;

        // 4. 使用與幀率無關的指數平滑插值（Exponential Decay Lerp）
        //    smoothSpeed 越大跟手越快（建議 12.0f ~ 18.0f 之間）
        const float smoothSpeed = 15.0f;
        float diff = s_targetScrollY - s_currentScrollY;
        if (fabsf(diff) > 0.2f)
        {
            // 1 - exp(-speed * dt) 確保在 60Hz 與 144Hz 螢幕上減速手感完全一致
            float t = 1.0f - expf(-smoothSpeed * deltaTime);
            s_currentScrollY += diff * t;
        }
        else
        {
            s_currentScrollY = s_targetScrollY; // 距離極小時直接吸附，避免無意義的微小浮點運算
        }

        // 5. 將平滑計算後的座標寫回 ImGui 子視窗
        ImGui::SetScrollY(s_currentScrollY);
        // ============================================================
#endif

        float maxCalculatedY = g.startPos.y; // 用於追蹤最後一行涵蓋的最大高度位置
        int moveFrom = -1;
        int moveTo = -1;
        char szName[64];

        // 每幀重建項目命中矩形（Explorer 拖入 .ico/.png 時的落點判定用）
        m_dropRects.clear();
        m_hoverLnkPath.clear();

        for (size_t i = 0; i < fud.gpvApp->size(); ++i)
        {
            auto& a = (*fud.gpvApp)[i];

            sprintf_s(szName, "btn%d", (int)i);

            int col = (int)(i % g.maxItemsPerRow);
            int row = (int)(i / g.maxItemsPerRow);

            // 計算當前單元的絕對 X 與 Y 座標
            // X 用視窗座標（dynamicPadding 已是按鈕塊左緣的視窗座標，絕對居中）
            float targetX = g.dynamicPadding + (col * (g.btnSize.x + g.itemSpacingX * 2));
            float targetY = g.startPos.y + (row * (g.totalCellHeight + g.itemSpacingY * 2));

            // 更新最後一行涵蓋的最大高度
            if (targetY + g.totalCellHeight > maxCalculatedY) {
                maxCalculatedY = targetY + g.totalCellHeight;
            }

            // 設定排版起點，图标的起点整数对齐。
            ImGui::SetCursorPosX((int)targetX);
            ImGui::SetCursorPosY((int)targetY);

            float fPadding = (g.btnSize.x - g.iconSize.x) / 2;
            RenderAppButton(hwnd, a, szName, i, g, fPadding, moveFrom, moveTo);

            // 🚀 記錄該項目的格子矩形（按鈕+文字塊，與懸停判定範圍一致；客戶區絕對座標）
            {
                ItemRect r;
                ImVec2 bMin = ImGui::GetItemRectMin();
                ImVec2 bMax = ImGui::GetItemRectMax();
                r.MinX = bMin.x;
                r.MinY = bMin.y;
                r.MaxX = bMax.x;
                r.MaxY = bMax.y + (g.bShowText ? (g.textGap + g.textBlockHeight) : 0.0f);
                r.sLnkPath = a.sLnkPath;
                m_dropRects.push_back(r);
            }

            // 🚀 記錄當前懸停的項目（拖放命中兜底：Explorer 拖檔懸停時 hover 正常工作）
            if (ImGui::IsItemHovered())
            {
                m_hoverLnkPath = a.sLnkPath;
            }

            
            if (m_bShowTip)
            {
                DrawItemTooltip(a, g);
            }
        }

        if (moveFrom != -1 && moveTo != -1)
        {
            MoveAppElement(*fud.gpvApp, moveFrom, moveTo);
        }

        // ===== 🚀 拖出狀態機：鬆開滑鼠後判定「移除」或「移回排序」 =====
        if (s_dragOutArmed)
        {
            if (::GetAsyncKeyState(VK_ESCAPE) & 0x8000)
            {
                s_dragOutArmed = false; // ESC：取消，不做任何事
            }
            else if (!(::GetAsyncKeyState(VK_LBUTTON) & 0x8000)) // 左鍵已鬆開
            {
                s_dragOutArmed = false;

                POINT pt;
                ::GetCursorPos(&pt);
                ::ScreenToClient(hwnd, &pt);
                RECT rc;
                ::GetClientRect(hwnd, &rc);

                if (pt.x >= 0 && pt.y >= 0 && pt.x <= rc.right && pt.y <= rc.bottom)
                {
                    // ===== 拖回視窗內鬆開：視為普通排序，移到鬆開點所在格子 =====
                    if (s_dragOutFromIdx >= 0 && s_dragOutFromIdx < (int)fud.gpvApp->size())
                    {
                        // GetCursorPos + ScreenToClient 得到的是主視窗客戶區座標，
                        // 與 ImGui::GetWindowPos()（主視口 Pos 為 0,0）同座標系，再補上內容滾動量
                        ImVec2 winPos = ImGui::GetWindowPos();
                        float lx = (float)pt.x - winPos.x + ImGui::GetScrollX();
                        float ly = (float)pt.y - winPos.y + ImGui::GetScrollY();

                        // 與上方渲染 targetX / targetY 的步長公式完全一致（* 2.0f）
                        float baseX = g.dynamicPadding;
                        float baseY = g.startPos.y;
                        float stepX = g.btnSize.x + g.itemSpacingX * 2.0f;
                        float stepY = g.totalCellHeight + g.itemSpacingY * 2.0f;

                        // 直接用 floor 判定落入哪一格（避免負值截斷為 0 前的偏移誤差）
                        int col = (int)floorf((lx - baseX) / stepX);
                        int row = (int)floorf((ly - baseY) / stepY);
                        if (col < 0) col = 0;
                        if (row < 0) row = 0;
                        if (col > g.maxItemsPerRow - 1) col = g.maxItemsPerRow - 1;

                        int to = row * g.maxItemsPerRow + col;
                        int maxIdx = (int)fud.gpvApp->size() - 1;
                        if (to > maxIdx) to = maxIdx;

                        MoveAppElement(*fud.gpvApp, s_dragOutFromIdx, to);
                    }
                }
                else
                {
                    // ===== 在視窗外鬆開：直接刪除該捷徑（不拖放到任何目錄）=====
                    if (!s_dragOutLnkPath.empty())
                    {
                        AppRemoveDragOutItem(s_dragOutLnkPath);
                    }
                }

                s_dragOutFromIdx = -1;
                s_dragOutLnkPath.clear();
            }
            else
            {
                POINT pt;
                ::GetCursorPos(&pt);
                ::ScreenToClient(hwnd, &pt);
                RECT rc;
                ::GetClientRect(hwnd, &rc);

                bool isInsideWindow = (pt.x >= 0 && pt.y >= 0 && pt.x <= rc.right && pt.y <= rc.bottom);

                if (isInsideWindow)
                {
                    // 🟢 游標移回視窗內：隱藏桌面懸浮窗（或改用 false 顯示原本的「移動」樣式）
                }
                else
                {
                    // 🟢 游標在視窗外：若尚未顯示則重新顯示，並更新跟隨位置
                }
            }
        }

        // 我們必須主動將光標移到最後一行底部，並放置一個 Dummy 空白元件，
        // 來告訴 Child 視窗「內容到底了」，進而安全地觸發內部滾動條。
        ImGui::SetCursorPosY(maxCalculatedY);
        ImGui::Dummy(ImVec2(0.0f, 1.0f));
    }
    ImGui::PopStyleVar();

    ImGui::EndChild(); // 💡 結束子視窗
}

// ============================================================
// 🚀 Explorer 圖標拖入：把 .ico/.png 套用到「客戶區座標 pt 命中的項目」上
//    拷貝到該項目 lnk/url 的同目錄，並改名為同名覆蓋圖標（已存在則覆蓋）
// ============================================================
bool FolderUI::ApplyIconToItem(POINT screenPt, const std::wstring& srcIconPath)
{
    // ===== 命中 1（最可靠）：最近一幀懸停的項目 =====
    std::wstring targetLnk = m_hoverLnkPath;

    // ===== 命中 2：放置點落入哪個項目的格子矩形 =====
    if (targetLnk.empty())
    {
        for (const auto& r : m_dropRects)
        {
            // 🎯 這裡的 r.Min/Max 來自 ImGui 的螢幕絕對座標，現在與傳入的 screenPt 完美匹配！
            if ((float)screenPt.x >= r.MinX && (float)screenPt.y >= r.MinY &&
                (float)screenPt.x <= r.MaxX && (float)screenPt.y <= r.MaxY)
            {
                targetLnk = r.sLnkPath;
                break;
            }
        }
    }

    // ===== 命中 3（兜底）：距離最近的格子 =====
    if (targetLnk.empty() && !m_dropRects.empty())
    {
        const ItemRect* best = nullptr;
        float bestDist = 1e9f;
        for (const auto& r : m_dropRects)
        {
            float cx = (r.MinX + r.MaxX) * 0.5f;
            float cy = (r.MinY + r.MaxY) * 0.5f;
            float dx = (float)screenPt.x - cx;
            float dy = (float)screenPt.y - cy;
            float d = dx * dx + dy * dy;
            if (d < bestDist)
            {
                bestDist = d;
                best = &r;
            }
        }
        if (best && bestDist <= 60.0f * 60.0f)
        {
            targetLnk = best->sLnkPath;
        }
    }

    if (targetLnk.empty())
    {
        return false;
    }

    size_t slash = targetLnk.find_last_of(L"\\/");
    size_t dot = targetLnk.find_last_of(L'.');
    if (slash == std::wstring::npos || dot == std::wstring::npos || dot < slash)
    {
        return false;
    }
    std::wstring stem = targetLnk.substr(slash + 1, dot - slash - 1);
    std::wstring dir = targetLnk.substr(0, slash);

    size_t sdot = srcIconPath.find_last_of(L'.');
    if (sdot == std::wstring::npos || sdot + 4 > srcIconPath.size())
    {
        return false;
    }
    std::wstring iconExt = srcIconPath.substr(sdot);

    const wchar_t* otherExt = (_wcsicmp(iconExt.c_str(), L".ico") == 0) ? L".png" : L".ico";
    std::wstring otherIcon = dir + L"\\" + stem + otherExt;
    DWORD otherAttr = ::GetFileAttributesW(otherIcon.c_str());
    if (otherAttr != INVALID_FILE_ATTRIBUTES && !(otherAttr & FILE_ATTRIBUTE_DIRECTORY))
    {
        ::DeleteFileW(otherIcon.c_str());
    }

    std::wstring dstPath = dir + L"\\" + stem + iconExt;
    return ::CopyFileW(srcIconPath.c_str(), dstPath.c_str(), FALSE) ? true : false;
}

bool FolderUI::ImageTextButton(
    const char* str_id,
    ImTextureID user_texture_id,
    const ImVec2& icon_size,
    int padding,
    bool show_text,
    const char* label,
    ImFont* text_font,
    float text_gap,
    bool* out_text_double_clicked,
    float* p_bounce_start_time)
{
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    if (window->SkipItems)
        return false;

    const ImGuiStyle& style = ImGui::GetStyle();
    const float btnWidth = icon_size.x + padding * 2.0f;
    const float btnHeight = icon_size.y + padding * 2.0f;

    // 1. 計算文字高度（僅在開啟文字且非編輯態時納入高度）
    float textHeight = 0.0f;
    ImVec2 textSize(0.0f, 0.0f);
    if (show_text && label != nullptr)
    {
        if (text_font) ImGui::PushFont(text_font);
        textSize = ImGui::CalcTextSize(label, nullptr, false, btnWidth);
        textHeight = text_gap + ImGui::GetTextLineHeight();
        if (text_font) ImGui::PopFont();
    }

    // 2. 計算整體透明按鈕的尺寸：關閉文字時與原 ImageButton 完全相同
    ImVec2 totalSize(btnWidth, btnHeight + textHeight);
    ImVec2 pos = ImGui::GetCursorScreenPos();

    // 3. 提交唯一的 InvisibleButton 統一掌管排版佔位、Hover、Active、點擊與拖曳
    bool pressed = ImGui::InvisibleButton(str_id, totalSize);
    bool hovered = ImGui::IsItemHovered();
    bool active = ImGui::IsItemActive();

    // 預先判斷滑鼠是否在下方文字區（供點擊與雙擊判定共用）
    ImVec2 textAreaMin(pos.x, pos.y + btnHeight + text_gap);
    ImVec2 textAreaMax(pos.x + btnWidth, pos.y + totalSize.y);
    bool isMouseInText = (show_text && label != nullptr) ? ImGui::IsMouseHoveringRect(textAreaMin, textAreaMax) : false;

    // 判斷是否點擊了「上方圖示按鈕區域」
    bool iconClicked = pressed && !isMouseInText;

    // 取得此元件專屬的 StateStorage（使用 PushID 避免 std::string 動態記憶體配置）
    ImGui::PushID(str_id);
    ImGuiStorage* storage = ImGui::GetStateStorage();
    ImGuiID hoverStartTimeId = ImGui::GetID("hover_t");
    ImGuiID bounceStartTimeId = ImGui::GetID("bounce_t");
    ImGuiID hoverScaleId = ImGui::GetID("hover_scale");
    ImGui::PopID();

    float now = (float)ImGui::GetTime();

    // 若點擊了圖示，記錄/重置跳動開始時間
    if (iconClicked)
    {
        storage->SetFloat(bounceStartTimeId, now);
    }

    // --- 計算 3 秒跳動垂直偏移量（獨立狀態，互不干擾） ---
    float bounceOffsetY = 0.0f;
    if (p_bounce_start_time != nullptr)
    {
        if (iconClicked)
        {
            *p_bounce_start_time = now;
        }

        float bounceElapsed = now - (*p_bounce_start_time);
        const float BOUNCE_DURATION = 3.0f;

        if (bounceElapsed >= 0.0f && bounceElapsed < BOUNCE_DURATION)
        {
            const float maxJumpHeight = icon_size.y * 0.22f;
            const float bounceFreq = 6.0f;
            const float decay = 1.1f;

            float wave = fabsf(sinf(bounceElapsed * bounceFreq));
            float damping = expf(-bounceElapsed * decay) * (1.0f - bounceElapsed / BOUNCE_DURATION);
            bounceOffsetY = -maxJumpHeight * wave * damping;
        }
    }

    ImDrawList* drawList = ImGui::GetWindowDrawList();

    // 先計算 Hover 過渡進度（0.0f = 常態，1.0f = 完全 Hover），供背景淡出與圖示放大共用
    bool isIconHovered = hovered && !isMouseInText;
    float targetScaleT = isIconHovered ? 1.0f : 0.0f;
    float currentScaleT = storage->GetFloat(hoverScaleId, 0.0f);

    const float scaleSpeed = 16.0f;
    float dt = ImGui::GetIO().DeltaTime;
    float diff = targetScaleT - currentScaleT;
    if (fabsf(diff) > 0.001f)
    {
        currentScaleT += diff * (1.0f - expf(-scaleSpeed * dt));
    }
    else
    {
        currentScaleT = targetScaleT;
    }
    storage->SetFloat(hoverScaleId, currentScaleT);

    // 4. 繪製上方圖示按鈕的背景框（隨 currentScaleT 同步漸變為透明）
    ImVec2 btnMin(pos.x, pos.y + bounceOffsetY);
    ImVec2 btnMax(pos.x + btnWidth, pos.y + btnHeight + bounceOffsetY);
    ImVec4 bgVec = ImGui::GetStyleColorVec4(active ? ImGuiCol_ButtonActive : ImGuiCol_Button);
    bgVec.w *= (1.0f - currentScaleT); // currentScaleT 從 0 -> 1 時，Alpha 從原透明度 -> 0（完全透明）
    if (bgVec.w > 0.001f)
    {
        drawList->AddRectFilled(btnMin, btnMax, ImGui::GetColorU32(bgVec), (float)(padding * 2.5));
    }

    // 5. 繪製應用程式圖示（同步套用跳動偏移 bounceOffsetY 與平滑 Hover 縮放）
    const float maxScale = 1.25f; // 最大放大倍率（1.15f = 放大 15%）
    float scale = 1.0f + (maxScale - 1.0f) * currentScaleT;

    ImVec2 center(pos.x + btnWidth * 0.5f, pos.y + btnHeight * 0.5f + bounceOffsetY);
    float halfW = icon_size.x * 0.5f * scale;
    float halfH = icon_size.y * 0.5f * scale;

    ImVec2 imgMin(center.x - halfW, center.y - halfH);
    ImVec2 imgMax(center.x + halfW, center.y + halfH);

    ImDrawList* iconDrawList = drawList;
    bool expandedClip = (scale > 1.0f);
    if (expandedClip)
    {
        // 將裁剪範圍往外擴出足夠空間（例如 16px），避免靠邊緣的圖示被 BeginChild 邊界切掉
        ImVec2 clipMin = iconDrawList->GetClipRectMin();
        ImVec2 clipMax = iconDrawList->GetClipRectMax();
        const float pad = 16.0f;
        iconDrawList->PushClipRect(
            ImVec2(clipMin.x - pad, clipMin.y - pad),
            ImVec2(clipMax.x + pad, clipMax.y + pad),
            false // false = 不與舊 ClipRect 取交集，真正往外放開裁剪邊界
        );
    }

    iconDrawList->AddImage(user_texture_id, imgMin, imgMax);

    if (expandedClip)
    {
        iconDrawList->PopClipRect();
    }

    // 6. 繪製下方文字與偵測文字區雙擊
    if (out_text_double_clicked) *out_text_double_clicked = false;

    if (show_text && label != nullptr)
    {
        if (text_font) ImGui::PushFont(text_font);

        // 計算「完整文字」的實際寬度，用來判斷是否超出按鈕寬度
        ImVec2 fullTextSize = ImGui::CalcTextSize(label);
        bool isOverflow = (fullTextSize.x > btnWidth);

        ImU32 textCol = ImGui::GetColorU32(ImGuiCol_Text);
        // 使用 ClipRect 防止超長檔名溢出到隔壁格子
        drawList->PushClipRect(textAreaMin, textAreaMax, true);

        if (hovered && isMouseInText && isOverflow)
        {
            float startTime = storage->GetFloat(hoverStartTimeId, -1.0f);

            if (startTime < 0.0f)
            {
                startTime = now;
                storage->SetFloat(hoverStartTimeId, startTime);
            }

            float elapsed = now - startTime;

            const float scrollSpeed = 35.0f;
            const float pauseStart = 0.6f;
            const float pauseEnd = 1.0f;

            float maxOffset = fullTextSize.x - btnWidth;
            float scrollDuration = maxOffset / scrollSpeed;
            float totalCycle = pauseStart + scrollDuration + pauseEnd;

            float cycleTime = fmodf(elapsed, totalCycle);
            float offsetX = 0.0f;

            if (cycleTime < pauseStart)
            {
                offsetX = 0.0f;
            }
            else if (cycleTime < pauseStart + scrollDuration)
            {
                float t = (cycleTime - pauseStart) / scrollDuration;
                offsetX = t * maxOffset;
            }
            else
            {
                offsetX = maxOffset;
            }

            float drawX = pos.x - offsetX;
            drawList->AddText(ImVec2(drawX, textAreaMin.y), textCol, label);
        }
        else
        {
            storage->SetFloat(hoverStartTimeId, -1.0f);

            std::string finalName = TruncateUtf8WithEllipsis(label, btnWidth);
            textSize = ImGui::CalcTextSize(finalName.c_str());
            float drawX = pos.x + (btnWidth - textSize.x) * 0.5f;
            if (drawX < pos.x) drawX = pos.x;

            drawList->AddText(ImVec2(drawX, textAreaMin.y), textCol, finalName.c_str());
        }

        drawList->PopClipRect();

        // 偵測滑鼠是否在「下方文字區」雙擊左鍵
        if (out_text_double_clicked && hovered && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
        {
            if (isMouseInText)
            {
                *out_text_double_clicked = true;
            }
        }

        if (text_font) ImGui::PopFont();
    }

    return iconClicked;
}

