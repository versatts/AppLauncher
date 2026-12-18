#include "Application.h"
#include <algorithm>
#include "AppConfig.h"
#include "imguiobj.h"

// 從 Windows 註冊表獲取當前系統強調色，並返回 "#RRGGBB" 格式字串
std::string GetWindowsAccentColor() {
    DWORD bgrColor = 0;
    DWORD dataSize = sizeof(bgrColor);

    // 讀取註冊表中的強調色
    LSTATUS status = ::RegGetValueW(
        HKEY_CURRENT_USER,
        L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Accent",
        L"AccentColorMenu",
        RRF_RT_REG_DWORD,
        nullptr,
        &bgrColor,
        &dataSize
    );

    // 如果讀取失敗
    if (status != ERROR_SUCCESS || bgrColor == 0xFFFFFFFF) {
        return "#7092BE";
    }

    // 註冊表中的格式通常為 ABGR (0xAABBGGRR)
    // 我們需要將其提取並重組成 RGB 順序
    int r = (bgrColor >> 0) & 0xFF;
    int g = (bgrColor >> 8) & 0xFF;
    int b = (bgrColor >> 16) & 0xFF;

    // 格式化為 #RRGGBB 字串
    char hexBuffer[9];
    std::snprintf(hexBuffer, sizeof(hexBuffer), "#%02X%02X%02X", r, g, b);

    return std::string(hexBuffer);
}

// Helper functions
bool Application::CreateDeviceD3D(HWND hWnd)
{
    // Setup swap chain
    // This is a basic setup. Optimally could use e.g. DXGI_SWAP_EFFECT_FLIP_DISCARD and handle fullscreen mode differently. See #8979 for suggestions.
    DXGI_SWAP_CHAIN_DESC sd;
    ZeroMemory(&sd, sizeof(sd));
    sd.BufferCount = 2;
    sd.BufferDesc.Width = 0;
    sd.BufferDesc.Height = 0;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferDesc.RefreshRate.Numerator = 60;
    sd.BufferDesc.RefreshRate.Denominator = 1;
    sd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hWnd;
    sd.SampleDesc.Count = 1;
    sd.SampleDesc.Quality = 0;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    UINT createDeviceFlags = 0;
    //createDeviceFlags |= D3D11_CREATE_DEVICE_DEBUG;
    D3D_FEATURE_LEVEL featureLevel;
    const D3D_FEATURE_LEVEL featureLevelArray[2] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0, };
    HRESULT res = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, createDeviceFlags, featureLevelArray, 2, D3D11_SDK_VERSION, &sd, &m_pSC, &m_pD, &featureLevel, &m_pDC);
    if (res == DXGI_ERROR_UNSUPPORTED) // Try high-performance WARP software driver if hardware is not available.
        res = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, createDeviceFlags, featureLevelArray, 2, D3D11_SDK_VERSION, &sd, &m_pSC, &m_pD, &featureLevel, &m_pDC);
    if (res != S_OK)
        return false;

    // Disable DXGI's default Alt+Enter fullscreen behavior.
    // - You are free to leave this enabled, but it will not work properly with multiple viewports.
    // - This must be done for all windows associated to the device. Our DX11 backend does this automatically for secondary viewports that it creates.
    IDXGIFactory* pSwapChainFactory;
    if (SUCCEEDED(m_pSC->GetParent(IID_PPV_ARGS(&pSwapChainFactory))))
    {
        pSwapChainFactory->MakeWindowAssociation(hWnd, DXGI_MWA_NO_ALT_ENTER);
        pSwapChainFactory->Release();
    }

    CreateRenderTarget();
    return true;
}

void Application::CleanupDeviceD3D()
{
    CleanupRenderTarget();
    if (m_pSC) { m_pSC->Release(); m_pSC = nullptr; }
    if (m_pDC) { m_pDC->Release(); m_pDC = nullptr; }
    if (m_pD) { m_pD->Release(); m_pD = nullptr; }
}

void Application::CreateRenderTarget()
{
    ID3D11Texture2D* pBackBuffer;
    m_pSC->GetBuffer(0, IID_PPV_ARGS(&pBackBuffer));
    m_pD->CreateRenderTargetView(pBackBuffer, nullptr, &m_pMainView);
    pBackBuffer->Release();
}

void Application::CleanupRenderTarget()
{
    if (m_pMainView) { m_pMainView->Release(); m_pMainView = nullptr; }
}

void Application::InitImGuiContext(float fScale)
{

    ImGuiIO& io = ImGui::GetIO();

    io.IniFilename = nullptr;

    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;     // Enable Keyboard Controls
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;      // Enable Gamepad Controls
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;         // Enable Docking
#if ENABLE_VIEWPORTS
    io.ConfigFlags |= ImGuiConfigFlags_ViewportsEnable;       // Enable Multi-Viewport / Platform Windows
#endif 
    //io.ConfigViewportsNoAutoMerge = true;
    //io.ConfigViewportsNoTaskBarIcon = true;
    //io.ConfigDockingAlwaysTabBar = true;
    //io.ConfigDockingTransparentPayload = true;

    // Setup Dear ImGui style
    ImGui::StyleColorsDark();
    //ImGui::StyleColorsLight();
    //ImGui::StyleColorsClassic();

    // Setup scaling
    ImGuiStyle& style = ImGui::GetStyle();
    style.ScaleAllSizes(fScale);        // Bake a fixed style scale. (until we have a solution for dynamic style scaling, changing this requires resetting Style + calling this again)
    style.FontScaleDpi = fScale;        // Set initial font scale. (in docking branch: using io.ConfigDpiScaleFonts=true automatically overrides this for every window depending on the current monitor)
    io.ConfigDpiScaleFonts = true;          // [Experimental] Automatically overwrite style.FontScaleDpi in Begin() when Monitor DPI changes. This will scale fonts but _NOT_ scale sizes/padding for now.
    io.ConfigDpiScaleViewports = true;      // [Experimental] Scale Dear ImGui and Platform Windows when Monitor DPI changes.

    style.FramePadding.x = 4.0f; // 增大，标题栏变高；减小，标题栏变矮
    style.FramePadding.y = 4.0f; // 增大，标题栏变高；减小，标题栏变矮
    style.FrameBorderSize = 1.0f;
    style.FrameRounding = 0;

    style.ScrollbarSize = 12.0f; // 🚀 細滾動條（配合 FolderUI 的自動隱藏滾動條；須在 ScaleAllSizes 之後設定）

    style.TabRounding = style.FramePadding.x * 2; // Rounded tops
    style.TabBorderSize = 0.0f; // 💡 CHANGED: Force 1-pixel frame around the tab headers

    ImVec4* colors = style.Colors;
#if 1
    auto MagicColor = [](const ImVec4& color, double factor) -> ImVec4 {
        auto adjust = [factor](float c) -> float {
            float val = (factor >= 0.0f) ? (c + (1.0f - c) * factor) : (c + c * factor);
            return std::clamp(val, 0.0f, 1.0f);
            };

        return ImVec4(
            adjust(color.x),
            adjust(color.y),
            adjust(color.z),
            color.w
        );
        };
    // 1. 獲取系統 Windows 強調色字串 (例如 "#4B4B52")
    std::string winColorStr = GetWindowsAccentColor();
    ImVec4 ac = IMVEC4(winColorStr);
    ImVec4 arrMC[] = {
        //0-4
        MagicColor(ac, -0.65), MagicColor(ac, -0.6), MagicColor(ac, -0.5), MagicColor(ac, -0.46), MagicColor(ac, -0.1),
        ac,
        //6-10
        MagicColor(ac, 0.1), MagicColor(ac, 0.2), MagicColor(ac, 0.3), MagicColor(ac, 0.4), MagicColor(ac, 0.5)
    };
    // 2. 核心背景色設置
    colors[ImGuiCol_TitleBg] = arrMC[0];
    colors[ImGuiCol_TitleBgActive] = arrMC[0];
    colors[ImGuiCol_TitleBgCollapsed] = arrMC[0];

    // 視窗背景 (WindowBg) 與 標題列 (TitleBg) 都套用系統主色
    colors[ImGuiCol_WindowBg] = arrMC[1];
    colors[ImGuiCol_ChildBg] = arrMC[2];
    colors[ImGuiCol_Border] = arrMC[5];
    colors[ImGuiCol_Border].w = 0.8;

    colors[ImGuiCol_FrameBg] = arrMC[4];
    colors[ImGuiCol_FrameBgHovered] = arrMC[6];
    colors[ImGuiCol_FrameBgActive] = arrMC[5];
        

    colors[ImGuiCol_TextDisabled] = arrMC[10];

    colors[ImGuiCol_Tab] = arrMC[4];
    colors[ImGuiCol_TabHovered] = arrMC[6];
    colors[ImGuiCol_TabActive] = arrMC[5];


    // 🚀 隱藏右下角 resize grip 的三條斜線（小三角圖示）：保留可拖拽 resize 的行為，
    //    僅把 grip 顏色設為完全透明，使用者看不到三角形但仍能拖右下角改變大小。
    colors[ImGuiCol_ResizeGrip]            = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
    colors[ImGuiCol_ResizeGripHovered]     = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
    colors[ImGuiCol_ResizeGripActive]      = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);

    colors[ImGuiCol_Button] = arrMC[4];
    colors[ImGuiCol_ButtonActive] = arrMC[3];
    colors[ImGuiCol_ButtonHovered] = arrMC[5];

    // 🚀 滾動條顏色：5px 細滾動條需要高對比，正常狀態的滑塊(grab)也要清晰可見
    colors[ImGuiCol_ScrollbarBg] = arrMC[3];
    colors[ImGuiCol_ScrollbarGrab] = arrMC[4];
    colors[ImGuiCol_ScrollbarGrabHovered] = arrMC[6];
    colors[ImGuiCol_ScrollbarGrabActive] = arrMC[5];

    // 3. 自動計算「文字反差色」
    // 解析出 RGB 的 0.0f - 1.0f 數值
    ImVec4 bg = colors[ImGuiCol_ChildBg];

    // W3C 相對亮度公式 (Relative Luminance)
    // 綠色對人眼最敏感，藍色最不敏感，公式比例：R*0.299 + G*0.587 + B*0.114
    float luminance = (bg.x * 0.299f) + (bg.y * 0.587f) + (bg.z * 0.114f);

    // 如果背景亮度大於 0.5 (偏亮/淺色)，文字就用黑色；反之用白色
    ImVec4 textColor = (luminance > 0.5f) ? ImVec4(0.0f, 0.0f, 0.0f, 0.95f) : ImVec4(1.0f, 1.0f, 1.0f, 0.95f);
    ImVec4 disabledTextColor = ImVec4(textColor.x, textColor.y, textColor.z, 0.5f); // 半透明做為停用文字

    // 4. 套用文字反差色
    colors[ImGuiCol_Text] = textColor;
    colors[ImGuiCol_TextDisabled] = disabledTextColor;
    colors[ImGuiCol_TableHeaderBg] = IMVEC4(winColorStr, 0.8f);
    colors[ImGuiCol_CheckMark] = textColor;
    
#endif


    // When viewports are enabled we tweak WindowRounding/WindowBg so platform windows can look identical to regular ones.
    if (io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable)
    {
        style.WindowRounding = 10.0f;
        style.Colors[ImGuiCol_WindowBg].w = 1.f;
    }

    m_vFont;
    // 2. Load font
    float fontSize = (gCfg.m_nFontSize > 0) ? static_cast<float>(gCfg.m_nFontSize) : 24.0f;

    ImFontConfig cfg;
    cfg.OversampleH = 2;
    cfg.OversampleV = 2;
    cfg.PixelSnapH = true;

    // ====== 新增：套用粗體與斜體設定 ======
    // 粗體處理：調高光柵化乘數來加粗線條（預設為 1.0f，1.3f~1.5f 左右有明顯的加粗效果）
    if (gCfg.m_bFontBold)
    {
        cfg.RasterizerMultiply = 1.35f;
    }

    std::string sFontPath = "C:\\Windows\\Fonts\\";
    std::string sFont = sFontPath + gCfg.m_sEnFont;

    std::string sFallback = sFontPath + "msyhbd.ttc"; // 微軟雅黑
    //ImFont* font0 = io.Fonts->AddFontFromFileTTF(sFallback.c_str(), fontSize, &cfg, io.Fonts->GetGlyphRangesChineseFull());
    //m_vFont.push_back(font0);

    // 檢查檔案是否存在，避免因設定錯誤字體導致崩潰
    ImFont* fontDefault = nullptr;
    float fs = fontSize;
    int nFont = 3;
    int arr[3] = {0, 4, 6};
    for (int i = 0; i < nFont; i++)
    {
        ImFont* font = nullptr;
        if (fontSize > arr[i])
        {
            fs = fontSize - arr[i];
        }
        cfg.MergeMode = false;
        cfg.GlyphOffset.y = 0;

        DWORD attrib = GetFileAttributesA(sFont.c_str());
        if (attrib != INVALID_FILE_ATTRIBUTES && !(attrib & FILE_ATTRIBUTE_DIRECTORY))
        {
            font = io.Fonts->AddFontFromFileTTF(sFont.c_str(), fs, &cfg);
        }
        else
        {
            std::string sFallback = sFontPath + "msyhbd.ttc"; // 微軟雅黑
            font = io.Fonts->AddFontFromFileTTF(sFallback.c_str(), fs, &cfg, io.Fonts->GetGlyphRangesChineseFull());
        }
        if (i == 0)
        {
            fontDefault = font;
        }
        {
            m_vFont.push_back(font);
        }

        cfg.MergeMode = true; 
        cfg.GlyphOffset.y = -1.f;
        io.Fonts->AddFontFromFileTTF( "C:\\Windows\\Fonts\\msyhbd.ttc", fs, &cfg, io.Fonts->GetGlyphRangesChineseFull());
    }
    
    if (fontDefault != nullptr) {
        io.FontDefault = fontDefault; // 設置全局預設字體
    }
    else {
        // 如果加載失敗的防禦方案：使用系統預設
        fontDefault = io.Fonts->AddFontDefault();
    }

    m_vFont.push_back(fontDefault);

    //  io.Fonts->Build();
}
