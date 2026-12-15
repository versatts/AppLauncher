// Dear ImGui: standalone example application for Windows API + DirectX 11

#include "ImGuiObj.h"
#include <d3d11.h>
#include <tchar.h>
#include <vector>
#include <algorithm>
#include <chrono>
#include <ctime>
#include <cmath>    // std::floor
#include <string>
#include <cstdio>   // std::snprintf
#include <climits>  // INT_MIN

#include <shellapi.h>   // Explorer 檔案拖放 (WM_DROPFILES / DragQueryFileW)
#pragma comment(lib, "shell32.lib")
#include <dwmapi.h>
#pragma comment(lib, "dwmapi.lib")

#include "ImGuiObj.h"
// 內部結構宣告，用於折疊時同步修改 ImGui 快取
#include <imgui_internal.h>

// 在全域宣告一組變數用來保存最後一刻的視窗幾何資訊
static int g_FinalWinX = 0, g_FinalWinY = 0, g_FinalWinW = 0, g_FinalWinH = 0;
static bool g_HasFinalGeometry = false;
static bool g_bStart = false;
#include "AppConfig.h"
#include "AppData.h"
#include "BrowserAndSearchUI.h"
AppConfig gCfg(L"TextFinder");
AppData theApp;
// Data
static bool g_SwapChainOccluded = false;
static UINT g_ResizeWidth = 0, g_ResizeHeight = 0;

LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
void RenderOneFrame();




// 全局幾何變數
HWND g_hwnd = nullptr;      // Win32 Host 窗口 HWND

static constexpr int DEFAULT_IMGUI_W = 600;
static constexpr int DEFAULT_IMGUI_H = 400;

static bool g_HasSavedOnExit = false; // 防止關機與正常退出重複保存

void SaveAppDataOnExit()
{
    if (g_HasSavedOnExit)
        return;
    g_HasSavedOnExit = true;


    // 更新最新的窗口坐标与尺寸
    if (g_HasFinalGeometry)
    {
        gCfg.m_nWinX = g_FinalWinX;
        gCfg.m_nWinY = g_FinalWinY;
        gCfg.m_nWinW = g_FinalWinW;
        gCfg.m_nWinH = g_FinalWinH;
    }
    else if (g_hwnd && ::IsWindow(g_hwnd))
    {
        RECT rcWin;
        if (::GetWindowRect(g_hwnd, &rcWin))
        {
            gCfg.m_nWinX = rcWin.left;
            gCfg.m_nWinY = rcWin.top;
            gCfg.m_nWinW = rcWin.right - rcWin.left;
            gCfg.m_nWinH = rcWin.bottom - rcWin.top;
        }
    }

    gCfg.SetHistoryList(theApp.m_file.m_historyList);
    // 3. 统一写入注册表
    gCfg.Save();
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow)
{
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();

    ImGuiIO& io = ImGui::GetIO(); (void)io;

    // 🟢 讓 ImGui 啟用原生自動存檔載入機制
    ImGui::LoadIniSettingsFromDisk(io.IniFilename);
    ImGui_ImplWin32_EnableDpiAwareness();
    float main_scale = ImGui_ImplWin32_GetDpiScaleForMonitor(::MonitorFromPoint(POINT{ 0, 0 }, MONITOR_DEFAULTTOPRIMARY));

    WNDCLASSEXW wc = { sizeof(wc), CS_CLASSDC, WndProc, 0L, 0L, GetModuleHandle(nullptr), nullptr, nullptr, nullptr, nullptr, L"ImGui-001", nullptr };
    ::RegisterClassExW(&wc);


    gCfg.Load(100, 100, (int)(DEFAULT_IMGUI_W * main_scale), (int)(DEFAULT_IMGUI_H * main_scale));
    theApp.m_file.m_historyList = gCfg.m_historyList;
    gCfg.m_nWinW = max(400, gCfg.m_nWinW);
    gCfg.m_nWinH = max(300, gCfg.m_nWinH);
    HWND hwnd = ::CreateWindowExW(
        0,//WS_EX_TOOLWINDOW,/* | WS_EX_NOACTIVATE*///这个NOACTIVATE有什么用？
        wc.lpszClassName,
        gCfg.m_AppName.c_str(),
        WS_POPUP/* | WS_CLIPCHILDREN*/,
        gCfg.m_nWinX, gCfg.m_nWinY, gCfg.m_nWinW, gCfg.m_nWinH,
        nullptr, nullptr, wc.hInstance, nullptr
    );
    g_hwnd = hwnd;

    // 🚀 【核心修正：開啟 Win32 視窗系統級透明】
    // 將邊設為 -1，代表將透明區域擴展到整個視窗的客戶區（Sheet of Glass 效果）45
    MARGINS margins = { -1, -1, -1, -1 };
    ::DwmExtendFrameIntoClientArea(hwnd, &margins);
#if 0
    //窗口阴影
    DWMNCRENDERINGPOLICY policy = DWMNCRP_ENABLED;
    ::DwmSetWindowAttribute(hwnd, DWMWA_NCRENDERING_POLICY, &policy, sizeof(policy));
#endif
#if 0
    //显示桌面时不会被隐藏
    if (HWND hProgman = ::FindWindowW(L"Progman", L"Program Manager"))
    {
        ::SetWindowLongPtrW(hwnd, GWLP_HWNDPARENT, (LONG_PTR)hProgman);
    }
#endif

    if (!theApp.CreateDeviceD3D(hwnd))
    {
        theApp.CleanupDeviceD3D();
        ::UnregisterClassW(wc.lpszClassName, wc.hInstance);
        return 1;
    }

    theApp.Init();

    ::ShowWindow(hwnd, SW_SHOW);
    ::UpdateWindow(hwnd);


    ::DragAcceptFiles(hwnd, gCfg.m_bEnableFileDragIO ? TRUE : FALSE);

    theApp.InitImGuiContext(main_scale);

    ImGui_ImplWin32_Init(hwnd);
    ImGui_ImplDX11_Init(theApp.m_pD, theApp.m_pDC);

   
    ImGuiStyle& style = ImGui::GetStyle();
    ImVec4 clear_color = ImVec4(1.0f, 1.0f, 1.0f, 0.0f);


    // 程式啟動時先沉到最底層
    //::SetWindowPos(hwnd, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);


    bool done = false;
    while (!done)
    {
        MSG msg;
        while (::PeekMessage(&msg, nullptr, 0U, 0U, PM_REMOVE))
        {
            ::TranslateMessage(&msg);
            ::DispatchMessage(&msg);
            if (msg.message == WM_QUIT)
                done = true;
        }
        if (done)
            break;

        RenderOneFrame();
    }

    SaveAppDataOnExit();

    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    theApp.CleanupDeviceD3D();
    ::DestroyWindow(hwnd);

    ::UnregisterClassW(wc.lpszClassName, wc.hInstance);
    CoUninitialize();
    if (g_bStart)
    {
        // 1. 自動獲取當前 EXE 的完整絕對路徑
        wchar_t szExePath[MAX_PATH];
        ::GetModuleFileNameW(nullptr, szExePath, MAX_PATH);

        // 2. 啟動新的 EXE 行程
        // 使用 ShellExecuteW 是最簡單且安全的方式
        ::ShellExecuteW(nullptr, L"open", szExePath, nullptr, nullptr, SW_SHOW);
    }
    return 0;
}
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{

    if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam))
        return true;
    switch (msg)
    {
        // 【新增】解决无边框窗口最大化遮挡任务栏的问题
    case WM_GETMINMAXINFO:
    {
        MINMAXINFO* mmi = reinterpret_cast<MINMAXINFO*>(lParam);
        // 获取窗口当前所在显示器的工作区（自动扣除任务栏高度/宽度，兼容多显示器及自动隐藏任务栏）
        HMONITOR hMonitor = ::MonitorFromWindow(hWnd, MONITOR_DEFAULTTONEAREST);
        if (hMonitor)
        {
            MONITORINFO mi = { sizeof(mi) };
            if (::GetMonitorInfoW(hMonitor, &mi))
            {
                RECT rcWork = mi.rcWork;
                RECT rcMonitor = mi.rcMonitor;
                mmi->ptMaxPosition.x = rcWork.left - rcMonitor.left;
                mmi->ptMaxPosition.y = rcWork.top - rcMonitor.top;
                mmi->ptMaxSize.x = rcWork.right - rcWork.left;
                mmi->ptMaxSize.y = rcWork.bottom - rcWork.top;
            }
        }
        return 0;
    }

    case WM_NCHITTEST:
    {
        POINT screenPt = { (int)(short)LOWORD(lParam), (int)(short)HIWORD(lParam) };
        RECT rcWin;
        ::GetWindowRect(hWnd, &rcWin);

        BOOL isMaximized = ::IsZoomed(hWnd);

        // 1. 仅在【非最大化】状态下才检测四边与四角的缩放感应区
        if (!isMaximized)
        {
            const int border = 6;
            bool onLeft = (screenPt.x >= rcWin.left && screenPt.x < rcWin.left + border);
            bool onRight = (screenPt.x <= rcWin.right && screenPt.x > rcWin.right - border);
            bool onTop = (screenPt.y >= rcWin.top && screenPt.y < rcWin.top + border);
            bool onBottom = (screenPt.y <= rcWin.bottom && screenPt.y > rcWin.bottom - border);

            if (onTop && onLeft)     return HTTOPLEFT;
            if (onTop && onRight)    return HTTOPRIGHT;
            if (onBottom && onLeft)  return HTBOTTOMLEFT;
            if (onBottom && onRight) return HTBOTTOMRIGHT;
            if (onTop)               return HTTOP;
            if (onBottom)            return HTBOTTOM;
            if (onLeft)              return HTLEFT;
            if (onRight)             return HTRIGHT;
        }

        // 2. 判断自定义标题栏区域
        POINT clientPt = screenPt;
        ::ScreenToClient(hWnd, &clientPt);

        // 注意：这里的 titleHeight 计算必须与 RenderOneFrame() 中的实际高度保持一致！
        float frPadY = ImGui::GetStyle().FramePadding.y;
        float titleHeight = (std::max)(ImGui::GetFontSize() + frPadY * 2.0f, 24.0f + frPadY * 2.0f);
        int winWidth = rcWin.right - rcWin.left;

        // 最大化时顶部没有缩放边框，从 clientPt.y >= 0 开始整个标题栏都有效
        int topEdge = isMaximized ? 0 : 6;
        int leftEdge = isMaximized ? 0 : 6;
        int rightButtonsWidth = static_cast<int>(titleHeight * 3.0f);

        if (clientPt.y >= topEdge && clientPt.y < static_cast<int>(titleHeight) &&
            clientPt.x >= leftEdge && clientPt.x < (winWidth - rightButtonsWidth))
        {
            return HTCAPTION; // 返回 HTCAPTION 后，Windows 原生支持拖动以及双击最大化/还原
        }

        return HTCLIENT;
    }

    case WM_CLOSE:
    {
        // 【修改】使用 GetWindowPlacement 获取正常（非最大化/非最小化）状态下的窗口位置与尺寸
        WINDOWPLACEMENT wp = { sizeof(WINDOWPLACEMENT) };
        if (::GetWindowPlacement(hWnd, &wp))
        {
            RECT rcNormal = wp.rcNormalPosition;
            g_FinalWinX = rcNormal.left;
            g_FinalWinY = rcNormal.top;
            g_FinalWinW = rcNormal.right - rcNormal.left;
            g_FinalWinH = rcNormal.bottom - rcNormal.top;
            g_HasFinalGeometry = true;
        }
        g_bStart = (1 == (int)wParam);
    }
    break;
    case WM_NCLBUTTONDBLCLK:
    {
        // 当用户在 HTCAPTION（自定义标题栏区域）双击鼠标左键时触发
        if (wParam == HTCAPTION)
        {
            BOOL isMaximized = ::IsZoomed(hWnd);
            ::ShowWindow(hWnd, isMaximized ? SW_RESTORE : SW_MAXIMIZE);
            return 0; // 拦截已处理，不交给 DefWindowProc
        }
        break;
    }
    case WM_CREATE:
        break;
    case WM_QUERYENDSESSION:
    {
        // 僅告知系統同意關機，不要在這裡 SendMessage(WM_CLOSE)，讓後續 WM_ENDSESSION 完整執行保存
        return TRUE;
    }

    case WM_ENDSESSION:
    {
        if (wParam == TRUE)
        {
            // 🟢 系統確定關機：在這裡同步完成所有資料與 ini 存檔後，才 return 0 放行關機！
            ::PostQuitMessage(0);
        }
        return 0;
    }

    case WM_SIZE:
    {
        if (wParam == SIZE_MINIMIZED)
            return 0;

        g_ResizeWidth = (UINT)LOWORD(lParam);
        g_ResizeHeight = (UINT)HIWORD(lParam);

        // 🟢 拖曳縮放期間立即重繪一幀，解決放開滑鼠才刷新的卡頓問題
        static bool s_isRenderingInSize = false;
        if (!s_isRenderingInSize && theApp.m_pD != nullptr)
        {
            s_isRenderingInSize = true;
            RenderOneFrame();
            s_isRenderingInSize = false;
        }
        return 0;
    }
    case WM_DROPFILES:
        return 0;
    case WM_SYSCOMMAND:
        if ((wParam & 0xfff0) == SC_KEYMENU)
            return 0;
        break;
    case WM_DESTROY:
        ::PostQuitMessage(0);
        return 0;
    }
    return ::DefWindowProcW(hWnd, msg, wParam, lParam);
}

void RenderOneFrame()
{
    static bool s_isRendering = false;
    if (s_isRendering)
        return; // 如果当前正在渲染某一帧，直接跳过重入调用

    if (!theApp.m_pD || !theApp.m_pSC)
        return;

    if (g_SwapChainOccluded && theApp.m_pSC->Present(0, DXGI_PRESENT_TEST) == DXGI_STATUS_OCCLUDED)
        return;

    s_isRendering = true;
    g_SwapChainOccluded = false;

    // 處理視窗大小改變時的 SwapChain 重建
    if (g_ResizeWidth != 0 && g_ResizeHeight != 0)
    {
        theApp.CleanupRenderTarget();
        theApp.m_pSC->ResizeBuffers(0, g_ResizeWidth, g_ResizeHeight, DXGI_FORMAT_UNKNOWN, 0);
        g_ResizeWidth = g_ResizeHeight = 0; // 記得重置為 0，避免每幀重複重建！
        theApp.CreateRenderTarget();
    }

    ImGui_ImplDX11_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();

    {

        ImGuiViewport* mvp = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f));
        ImGui::SetNextWindowSize(mvp->Size);

        ImGuiWindowFlags win_flags = ImGuiWindowFlags_NoDocking
            | ImGuiWindowFlags_NoTitleBar
            | ImGuiWindowFlags_NoCollapse
            | ImGuiWindowFlags_NoMove
            | ImGuiWindowFlags_NoResize
            | ImGuiWindowFlags_NoBringToFrontOnFocus;

        static float f = 0.0f;
        static int counter = 0;
        {
            ImGui::Begin("###MainWindow", nullptr, win_flags);

            // ==================== 【完整版自訂標題列】 ====================
            ImVec2 winPos = ImGui::GetWindowPos();
            float winWidth = ImGui::GetWindowWidth();
            float padX = ImGui::GetStyle().WindowPadding.x;
            float frPadY = ImGui::GetStyle().FramePadding.y;
            float titleHeight = ImGui::GetFontSize() + frPadY * 2.0f;
            float iconSize = 24.0f;
            float TH1 = iconSize + frPadY * 2.0f;
            titleHeight = (std::max)(titleHeight, TH1);
            ImDrawList* drawList = ImGui::GetWindowDrawList();

            // 1. 繪製自訂標題列背景
            drawList->AddRectFilled(
                winPos,
                ImVec2(winPos.x + winWidth, winPos.y + titleHeight),
                ImGui::GetColorU32(ImGuiCol_TitleBgActive),
                ImGui::GetStyle().WindowRounding,
                ImDrawFlags_RoundCornersTop
            );

            // 2. 左側圖示與標題文字
            float currentX = winPos.x + padX;
            if (theApp.m_file.m_texTitle)
            {
                float iconOffsetY = (titleHeight - iconSize) * 0.5f;
                drawList->AddImage(
                    theApp.m_file.m_texTitle,
                    ImVec2(currentX, winPos.y + iconOffsetY),
                    ImVec2(currentX + iconSize, winPos.y + iconOffsetY + iconSize)
                );
                currentX += iconSize + 6.0f;
            }

            float textOffsetY = (titleHeight - ImGui::GetFontSize()) * 0.5f;
            drawList->AddText(
                ImVec2(currentX, winPos.y + textOffsetY),
                IMU32("#FaFaFa"),
                TOU8(gCfg.m_AppName.c_str()).c_str()
            );

            {
                float btnW = titleHeight; // 每個按鈕為正方形 (寬度 = 標題欄高度)
                BOOL isMaximized = ::IsZoomed(g_hwnd); // 查詢 Win32 視窗是否處於最大化狀態

                // 3. 標題欄空白區域：支援滑鼠雙擊 最大化 / 還原（需排除右側 3 個按鈕區域）
                float dragAreaWidth = winWidth - btnW * 3.0f;
                if (dragAreaWidth > 0.0f)
                {
                    ImGui::SetCursorScreenPos(winPos);
                    ImGui::InvisibleButton("##TitleBarDoubleClickArea", ImVec2(dragAreaWidth, titleHeight));
                    if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
                    {
                        ::ShowWindow(g_hwnd, isMaximized ? SW_RESTORE : SW_MAXIMIZE);
                    }
                }

                // 4. 最右側第 3 個（左起第一個控制鈕）：最小化按鈕
                ImVec2 minBtnPos(winPos.x + winWidth - btnW * 3.0f, winPos.y);
                ImGui::SetCursorScreenPos(minBtnPos);
                if (ImGui::InvisibleButton("##TitleMinBtn", ImVec2(btnW, titleHeight)))
                {
                    ::PostMessage(g_hwnd, WM_SYSCOMMAND, SC_MINIMIZE, 0);
                }
                bool minHovered = ImGui::IsItemHovered();
                if (minHovered)
                {
                    drawList->AddRectFilled(
                        ImVec2(minBtnPos.x + 3, minBtnPos.y + 3),
                        ImVec2(minBtnPos.x + btnW - 3, minBtnPos.y + titleHeight - 3),
                        IM_COL32(255, 255, 255, 45), 4.0f
                    );
                }
                {
                    ImVec2 c(minBtnPos.x + btnW * 0.5f, minBtnPos.y + titleHeight * 0.5f);
                    float r = titleHeight * 0.22f;
                    ImU32 iconCol = minHovered ? IM_COL32(255, 255, 255, 255) : IM_COL32(210, 210, 210, 230);
                    // 繪製水平一橫 (最小化圖示)
                    drawList->AddLine(ImVec2(c.x - r, c.y), ImVec2(c.x + r, c.y), iconCol, 1.8f);
                }

                // 5. 最右側第 2 個：最大化 / 還原按鈕
                ImVec2 maxBtnPos(winPos.x + winWidth - btnW * 2.0f, winPos.y);
                ImGui::SetCursorScreenPos(maxBtnPos);
                if (ImGui::InvisibleButton("##TitleMaxBtn", ImVec2(btnW, titleHeight)))
                {
                    ::PostMessage(g_hwnd, WM_SYSCOMMAND, isMaximized ? SC_RESTORE : SC_MAXIMIZE, 0);
                }
                bool maxHovered = ImGui::IsItemHovered();
                if (maxHovered)
                {
                    drawList->AddRectFilled(
                        ImVec2(maxBtnPos.x + 3, maxBtnPos.y + 3),
                        ImVec2(maxBtnPos.x + btnW - 3, maxBtnPos.y + titleHeight - 3),
                        IM_COL32(255, 255, 255, 45), 4.0f
                    );
                }
                {
                    ImVec2 c(maxBtnPos.x + btnW * 0.5f, maxBtnPos.y + titleHeight * 0.5f);
                    float r = titleHeight * 0.20f;
                    ImU32 iconCol = maxHovered ? IM_COL32(255, 255, 255, 255) : IM_COL32(210, 210, 210, 230);

                    if (isMaximized)
                    {
                        // 已最大化：繪製雙重疊方框 (還原圖示)
                        float off = r * 0.35f;
                        // 後方方框（僅畫頂邊與右邊，避免重疊雜亂）
                        drawList->AddLine(ImVec2(c.x - r + off, c.y - r - off), ImVec2(c.x + r + off, c.y - r - off), iconCol, 1.5f);
                        drawList->AddLine(ImVec2(c.x + r + off, c.y - r - off), ImVec2(c.x + r + off, c.y + r - off), iconCol, 1.5f);
                        // 前方主方框
                        drawList->AddRect(ImVec2(c.x - r, c.y - r + off), ImVec2(c.x + r - off, c.y + r), iconCol, 0.0f, 0, 1.6f);
                    }
                    else
                    {
                        // 正常狀態：繪製單個方框 (最大化圖示)
                        drawList->AddRect(ImVec2(c.x - r, c.y - r), ImVec2(c.x + r, c.y + r), iconCol, 0.0f, 0, 1.6f);
                    }
                }

                // 6. 最右側第 1 個：關閉按鈕
                ImVec2 closeBtnPos(winPos.x + winWidth - btnW, winPos.y);
                ImGui::SetCursorScreenPos(closeBtnPos);
                if (ImGui::InvisibleButton("##TitleRightActionBtn", ImVec2(btnW, titleHeight)))
                {
                    ::PostMessage(g_hwnd, WM_CLOSE, 0, 0);
                }
                bool closeHovered = ImGui::IsItemHovered();
                if (closeHovered)
                {
                    drawList->AddRectFilled(
                        ImVec2(closeBtnPos.x + 3.0f, closeBtnPos.y + 3.0f),
                        ImVec2(closeBtnPos.x + btnW - 3.0f, closeBtnPos.y + titleHeight - 3.0f),
                        IM_COL32(232, 17, 35, 220), 4.0f
                    );
                }
                {
                    // 1. 对中心坐标向下取整，消除奇数宽高带来的 0.5px 偏移
                    float cx = std::floor(closeBtnPos.x + btnW * 0.5f) - 0.5f; // 抵消 AddLine 斜线向 +X 的半像素偏移
                    float cy = std::floor(closeBtnPos.y + titleHeight * 0.5f);
                    
                    // 2. 半径也取整数（通常 5.0f ~ 6.0f 最清晰），确保两条对角线完全对称交叉
                    float r = std::floor(titleHeight * 0.20f);
                    if (r < 4.0f) r = 4.0f;

                    ImU32 iconCol = closeHovered ? IM_COL32(255, 255, 255, 255) : IM_COL32(210, 210, 210, 230);


                    drawList->AddLine(ImVec2(cx - r, cy - r), ImVec2(cx + r, cy + r), iconCol, 1.6f);
                    drawList->AddLine(ImVec2(cx + r, cy - r), ImVec2(cx - r, cy + r), iconCol, 1.6f);
                }

                // 7. 將游標移到標題列正下方，繼續渲染下方主內容
                ImGui::SetCursorScreenPos(ImVec2(winPos.x + padX, winPos.y + titleHeight + ImGui::GetStyle().ItemSpacing.y));
            }

            ImVec2 availSize = ImGui::GetContentRegionAvail();
            BrowserAndSearchUI::Render(&theApp.m_file, availSize);


            ImGui::End();
        }
    }

    ImGui::Render();
    const float clear_color_with_alpha[] = {0.0f, 0.0f, 0.0f, 0.0f};
    theApp.m_pDC->OMSetRenderTargets(1, &theApp.m_pMainView, nullptr);
    theApp.m_pDC->ClearRenderTargetView(theApp.m_pMainView, clear_color_with_alpha);
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());

    HRESULT hr = theApp.m_pSC->Present(1, 0);
    g_SwapChainOccluded = (hr == DXGI_STATUS_OCCLUDED);

    s_isRendering = false; // 本帧彻底结束后释放锁
}
