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
    case WM_NCHITTEST:
    {
        POINT screenPt = { (int)(short)LOWORD(lParam), (int)(short)HIWORD(lParam) };
        RECT rcWin;
        ::GetWindowRect(hWnd, &rcWin);

        // 1. 先判斷視窗四邊與四角的縮放感應區（6 像素寬）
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

        // 2. 再判斷自訂標題列拖曳移動區域
        POINT clientPt = screenPt;
        ::ScreenToClient(hWnd, &clientPt);

        float titleHeight = ImGui::GetFontSize() + ImGui::GetStyle().FramePadding.y * 2.0f;
        int winWidth = rcWin.right - rcWin.left;

        // 標題列區域（扣除頂部縮放邊緣與右側自訂按鈕寬度）
        if (clientPt.y >= border && clientPt.y < (int)titleHeight &&
            clientPt.x >= border && clientPt.x < (winWidth - (int)titleHeight))
        {
            return HTCAPTION;
        }

        return HTCLIENT;
    }
    case WM_CREATE:
        break;
    case WM_CLOSE:
    {
        RECT rcWin;
        if (::GetWindowRect(hWnd, &rcWin))
        {
            g_FinalWinX = rcWin.left;
            g_FinalWinY = rcWin.top;
            g_FinalWinW = rcWin.right - rcWin.left;
            g_FinalWinH = rcWin.bottom - rcWin.top;
            g_HasFinalGeometry = true;
        }
        g_bStart = (1 == (int)wParam);
    }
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
    if (!theApp.m_pD || !theApp.m_pSC)
        return;

    if (g_SwapChainOccluded && theApp.m_pSC->Present(0, DXGI_PRESENT_TEST) == DXGI_STATUS_OCCLUDED)
        return;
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

            // ==================== 【精簡版自訂標題列】 ====================
            ImVec2 winPos = ImGui::GetWindowPos();
            float winWidth = ImGui::GetWindowWidth();
            float padX = ImGui::GetStyle().WindowPadding.x;
            float frPadY = ImGui::GetStyle().FramePadding.y;
            float titleHeight = ImGui::GetFontSize() + frPadY * 2.0f;
            float iconSize = 24;
            float TH1 = iconSize + frPadY * 2; 
            titleHeight = max(titleHeight, TH1);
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
            if (theApp.m_file.m_texTitle) // 判空保護，避免無效紋理導致黑塊
            {
                float iconOffsetY = (titleHeight - iconSize) * 0.5f;
                drawList->AddImage(
                    theApp.m_file.m_texTitle,
                    ImVec2(currentX, winPos.y + iconOffsetY),
                    ImVec2(currentX + iconSize, winPos.y + iconOffsetY + iconSize)
                );
                currentX += iconSize + 6.0f; // 圖示與文字之間留出 6px 間距
            }

            float textOffsetY = (titleHeight - ImGui::GetFontSize()) * 0.5f;
            drawList->AddText(
                ImVec2(currentX, winPos.y + textOffsetY),
                IMU32("#FaFaFa"),
                TOU8(gCfg.m_AppName.c_str()).c_str()
            );

            {
                // 5. 最右側：自訂圖示按鈕
                ImVec2 rightBtnPos(winPos.x + winWidth - titleHeight, winPos.y);
                ImGui::SetCursorScreenPos(rightBtnPos);
                if (ImGui::InvisibleButton("##TitleRightActionBtn", ImVec2(titleHeight, titleHeight)))
                {
                    // 🎯 在這裡執行您想要的功能（例如：沉到底層 / 關閉確認）
                    ::PostMessage(g_hwnd, WM_CLOSE, 0, 0);
                }
                bool rightHovered = ImGui::IsItemHovered();
                if (rightHovered)
                {
                    drawList->AddRectFilled(
                        ImVec2(rightBtnPos.x + 3, rightBtnPos.y + 3),
                        ImVec2(rightBtnPos.x + titleHeight - 3, rightBtnPos.y + titleHeight - 3),
                        IM_COL32(255, 255, 255, 45), 4.0f
                    );
                }
                // 繪製自訂圖示（例如：向下收納箭頭，或換成 drawList->AddImage）
                {
                    ImVec2 c(rightBtnPos.x + titleHeight * 0.5f, rightBtnPos.y + titleHeight * 0.5f);
                    float r = titleHeight * 0.22f;
                    ImU32 iconCol = rightHovered ? IM_COL32(255, 255, 255, 255) : IM_COL32(210, 210, 210, 230);

                    drawList->AddLine(ImVec2(c.x - r, c.y - r), ImVec2(c.x + r, c.y + r), iconCol, 1.8f);
                    drawList->AddLine(ImVec2(c.x + r, c.y - r), ImVec2(c.x - r, c.y + r), iconCol, 1.8f);
//                    drawList->AddLine(ImVec2(c.x - r, c.y - r * 0.4f), ImVec2(c.x, c.y + r * 0.5f), iconCol, 1.8f);
 //                   drawList->AddLine(ImVec2(c.x, c.y + r * 0.5f), ImVec2(c.x + r, c.y - r * 0.4f), iconCol, 1.8f);
                }

                // 6. 將游標移到標題列正下方，直接渲染分頁與資料夾內容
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


}
