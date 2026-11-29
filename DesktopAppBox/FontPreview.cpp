#include "FontPreview.h"
#include <dwrite.h>
#include <shlobj.h>
#include <cmath>
#include <algorithm>

#pragma comment(lib, "dwrite.lib")

static std::wstring Utf8ToWide(const std::string& str)
{
    if (str.empty()) return L"";
    int len = ::MultiByteToWideChar(CP_UTF8, 0, str.c_str(), -1, nullptr, 0);
    if (len <= 0) return L"";
    std::wstring res(len - 1, L'\0');
    ::MultiByteToWideChar(CP_UTF8, 0, str.c_str(), -1, &res[0], len);
    return res;
}

static std::wstring ResolveFontFilePath(const std::wstring& wFont)
{
    if (wFont.size() > 4 && wFont.find(L'\\') == std::wstring::npos && wFont.find(L'/') == std::wstring::npos)
    {
        const wchar_t* ext = wFont.c_str() + wFont.size() - 4;
        if (_wcsicmp(ext, L".ttf") == 0 ||
            _wcsicmp(ext, L".ttc") == 0 ||
            _wcsicmp(ext, L".otf") == 0)
        {
            std::wstring sysPath = L"C:\\Windows\\Fonts\\" + wFont;
            if (::GetFileAttributesW(sysPath.c_str()) != INVALID_FILE_ATTRIBUTES)
                return sysPath;

            wchar_t szLocalAppData[MAX_PATH] = { 0 };
            if (SUCCEEDED(::SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, szLocalAppData)))
            {
                std::wstring userPath = std::wstring(szLocalAppData) + L"\\Microsoft\\Windows\\Fonts\\" + wFont;
                if (::GetFileAttributesW(userPath.c_str()) != INVALID_FILE_ATTRIBUTES)
                    return userPath;
            }
            return sysPath;
        }
    }
    return wFont;
}

void FontPreview::Release()
{
    if (pTexture)
    {
        pTexture->Release();
        pTexture = nullptr;
    }
    texSize = ImVec2(0, 0);
}

bool FontPreview::CreatePreviewW(ID3D11Device* device, const std::string& fontNameOrPathUtf8, int fontSizePx,
    const wchar_t* previewText, bool isBold, bool isItalic)
{
    std::wstring wFont = ResolveFontFilePath(Utf8ToWide(fontNameOrPathUtf8));
    return CreatePreview(device, wFont.c_str(), fontSizePx, previewText, isBold, isItalic);
}

bool FontPreview::CreatePreviewUTF8(ID3D11Device* device, const std::string& fontNameOrPathUtf8, int fontSizePx,
    const std::string& previewTextUtf8, bool isBold, bool isItalic)
{
    std::wstring wFont = ResolveFontFilePath(Utf8ToWide(fontNameOrPathUtf8));
    std::wstring wText = Utf8ToWide(previewTextUtf8);
    return CreatePreview(device, wFont.c_str(), fontSizePx, wText.c_str(), isBold, isItalic);
}

bool FontPreview::CreatePreview(ID3D11Device* device, const wchar_t* fontNameOrPath, int fontSizePx,
    const wchar_t* previewText, bool isBold, bool isItalic)
{
    Release();
    if (!device || !fontNameOrPath || !previewText || *previewText == L'\0')
        return false;

    IDWriteFactory* pDWriteFactory = nullptr;
    if (FAILED(::DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), reinterpret_cast<IUnknown**>(&pDWriteFactory))))
        return false;

    IDWriteFontFace* pFontFace = nullptr;
    bool isFilePath = (wcschr(fontNameOrPath, L'\\') != nullptr || wcschr(fontNameOrPath, L'/') != nullptr);

    // 情況 A：傳入的是實體字體檔案路徑 (.ttf / .ttc / .otf)
    if (isFilePath)
    {
        IDWriteFontFile* pFontFile = nullptr;
        if (SUCCEEDED(pDWriteFactory->CreateFontFileReference(fontNameOrPath, nullptr, &pFontFile)))
        {
            BOOL isSupported = FALSE;
            DWRITE_FONT_FILE_TYPE fileType;
            DWRITE_FONT_FACE_TYPE faceType;
            UINT32 numFaces = 0;

            if (SUCCEEDED(pFontFile->Analyze(&isSupported, &fileType, &faceType, &numFaces)) && isSupported)
            {
                DWRITE_FONT_SIMULATIONS sim = DWRITE_FONT_SIMULATIONS_NONE;
                if (isBold) sim |= DWRITE_FONT_SIMULATIONS_BOLD;
                if (isItalic) sim |= DWRITE_FONT_SIMULATIONS_OBLIQUE;

                pDWriteFactory->CreateFontFace(faceType, 1, &pFontFile, 0, sim, &pFontFace);
            }
            pFontFile->Release();
        }
    }
    // 情況 B：傳入的是系統已安裝的字體名稱 (例如 L"Microsoft YaHei" / L"Consolas")
    else
    {
        IDWriteFontCollection* pSysCollection = nullptr;
        if (SUCCEEDED(pDWriteFactory->GetSystemFontCollection(&pSysCollection)))
        {
            UINT32 index = 0;
            BOOL exists = FALSE;
            if (SUCCEEDED(pSysCollection->FindFamilyName(fontNameOrPath, &index, &exists)) && exists)
            {
                IDWriteFontFamily* pFamily = nullptr;
                if (SUCCEEDED(pSysCollection->GetFontFamily(index, &pFamily)))
                {
                    IDWriteFont* pFont = nullptr;
                    DWRITE_FONT_WEIGHT weight = isBold ? DWRITE_FONT_WEIGHT_BOLD : DWRITE_FONT_WEIGHT_NORMAL;
                    DWRITE_FONT_STYLE style = isItalic ? DWRITE_FONT_STYLE_ITALIC : DWRITE_FONT_STYLE_NORMAL;

                    if (SUCCEEDED(pFamily->GetFirstMatchingFont(weight, DWRITE_FONT_STRETCH_NORMAL, style, &pFont)))
                    {
                        pFont->CreateFontFace(&pFontFace);
                        pFont->Release();
                    }
                    pFamily->Release();
                }
            }
            pSysCollection->Release();
        }
    }

    if (!pFontFace)
    {
        pDWriteFactory->Release();
        return false;
    }

    // 開始透過 DirectWrite 軟體渲染目標繪製字形
    IDWriteGdiInterop* pGdiInterop = nullptr;
    if (SUCCEEDED(pDWriteFactory->GetGdiInterop(&pGdiInterop)))
    {
        DWRITE_FONT_METRICS fontMetrics;
        pFontFace->GetMetrics(&fontMetrics);
        float scale = (float)fontSizePx / (float)fontMetrics.designUnitsPerEm;
        float ascent = fontMetrics.ascent * scale;
        float descent = fontMetrics.descent * scale;
        float lineGap = fontMetrics.lineGap * scale;
        float lineHeight = ascent + descent + (lineGap > 0.0f ? lineGap : fontSizePx * 0.15f);

        // 依換行符 (\n / \r\n) 拆分為多行資料
        struct LineGlyphData
        {
            std::vector<UINT16> indices;
            std::vector<FLOAT>  advances;
            float width = 0.0f;
        };
        std::vector<LineGlyphData> lines;
        std::vector<UINT32> curCodePoints;

        auto FlushLine = [&]()
            {
                LineGlyphData lineData;
                size_t count = curCodePoints.size();
                if (count > 0)
                {
                    lineData.indices.resize(count);
                    pFontFace->GetGlyphIndices(curCodePoints.data(), (UINT32)count, lineData.indices.data());

                    std::vector<DWRITE_GLYPH_METRICS> metrics(count);
                    pFontFace->GetDesignGlyphMetrics(lineData.indices.data(), (UINT32)count, metrics.data(), FALSE);

                    lineData.advances.resize(count);
                    for (size_t i = 0; i < count; ++i)
                    {
                        lineData.advances[i] = metrics[i].advanceWidth * scale;
                        lineData.width += lineData.advances[i];
                    }
                }
                lines.push_back(std::move(lineData));
                curCodePoints.clear();
            };

        for (const wchar_t* p = previewText; *p != L'\0'; ++p)
        {
            if (*p == L'\r') continue;
            if (*p == L'\n') { FlushLine(); continue; }

            if (*p >= 0xD800 && *p <= 0xDBFF && *(p + 1) >= 0xDC00 && *(p + 1) <= 0xDFFF)
            {
                UINT32 high = *p - 0xD800;
                UINT32 low = *(p + 1) - 0xDC00;
                curCodePoints.push_back(0x10000 + ((high << 10) | low));
                ++p;
            }
            else
            {
                curCodePoints.push_back(*p);
            }
        }
        FlushLine();

        float maxLineWidth = 0.0f;
        for (const auto& line : lines)
        {
            if (line.width > maxLineWidth)
                maxLineWidth = line.width;
        }

        int outW = (int)std::ceil(maxLineWidth) + 8;
        int outH = (int)std::ceil((float)lines.size() * lineHeight) + 8;

        if (outW > 8 && outH > 8)
        {
            IDWriteBitmapRenderTarget* pRenderTarget = nullptr;
            if (SUCCEEDED(pGdiInterop->CreateBitmapRenderTarget(nullptr, outW, outH, &pRenderTarget)))
            {
                pRenderTarget->SetPixelsPerDip(1.0f);
                HDC memDC = pRenderTarget->GetMemoryDC();

                RECT rcClear = { 0, 0, outW, outH };
                ::FillRect(memDC, &rcClear, (HBRUSH)::GetStockObject(BLACK_BRUSH));

                IDWriteRenderingParams* pRenderingParams = nullptr;
                pDWriteFactory->CreateCustomRenderingParams(
                    1.8f, 0.0f, 0.0f, DWRITE_PIXEL_GEOMETRY_FLAT,
                    DWRITE_RENDERING_MODE_NATURAL_SYMMETRIC, &pRenderingParams);

                float baselineY = 4.0f + ascent;
                for (const auto& line : lines)
                {
                    if (!line.indices.empty())
                    {
                        DWRITE_GLYPH_RUN glyphRun = {};
                        glyphRun.fontFace = pFontFace;
                        glyphRun.fontEmSize = (FLOAT)fontSizePx;
                        glyphRun.glyphCount = (UINT32)line.indices.size();
                        glyphRun.glyphIndices = line.indices.data();
                        glyphRun.glyphAdvances = line.advances.data();

                        pRenderTarget->DrawGlyphRun(
                            4.0f, baselineY,
                            DWRITE_MEASURING_MODE_NATURAL,
                            &glyphRun, pRenderingParams, RGB(255, 255, 255), nullptr);
                    }
                    baselineY += lineHeight;
                }

                HBITMAP hBmp = (HBITMAP)::GetCurrentObject(memDC, OBJ_BITMAP);
                BITMAP bmp = {};
                ::GetObject(hBmp, sizeof(BITMAP), &bmp);

                if (bmp.bmBits)
                {
                    std::vector<unsigned int> rgbaPixels(outW * outH);
                    unsigned int* srcPixels = (unsigned int*)bmp.bmBits;
                    for (int i = 0; i < outW * outH; ++i)
                        for (int i = 0; i < outW * outH; ++i)
                        {
                            unsigned int px = srcPixels[i];
                            unsigned int r = (px >> 16) & 0xFF;
                            unsigned int g = (px >> 8) & 0xFF;
                            unsigned int b = px & 0xFF;
                            unsigned int alpha = (r + g + b) / 3;
                            rgbaPixels[i] = (alpha << 24) | 0x00FFFFFF;
                        }

                    D3D11_TEXTURE2D_DESC desc = {};
                    desc.Width = outW;
                    desc.Height = outH;
                    desc.MipLevels = 1;
                    desc.ArraySize = 1;
                    desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
                    desc.SampleDesc.Count = 1;
                    desc.Usage = D3D11_USAGE_DEFAULT;
                    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;

                    D3D11_SUBRESOURCE_DATA subResource = {};
                    subResource.pSysMem = rgbaPixels.data();
                    subResource.SysMemPitch = outW * 4;

                    ID3D11Texture2D* pTex2D = nullptr;
                    if (SUCCEEDED(device->CreateTexture2D(&desc, &subResource, &pTex2D)))
                    {
                        D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc = {};
                        srvDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
                        srvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
                        srvDesc.Texture2D.MipLevels = 1;

                        if (SUCCEEDED(device->CreateShaderResourceView(pTex2D, &srvDesc, &pTexture)))
                        {
                            texSize = ImVec2((float)outW, (float)outH);
                        }
                        pTex2D->Release();
                    }
                }

                if (pRenderingParams) pRenderingParams->Release();
                pRenderTarget->Release();
            }
        }
        pGdiInterop->Release();
    }

    pFontFace->Release();
    pDWriteFactory->Release();
    return (pTexture != nullptr);
}