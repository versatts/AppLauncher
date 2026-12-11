#pragma once
#include "ImGuiObj.h"
#include <d3d11.h>
#include <vector>

#define ENABLE_VIEWPORTS 0
class Application
{
public:
	ID3D11Device* m_pD = nullptr;
	ID3D11DeviceContext* m_pDC = nullptr;
	IDXGISwapChain* m_pSC = nullptr;
	ID3D11RenderTargetView* m_pMainView = nullptr;


	void InitImGuiContext(float);
	// Forward declarations of helper functions
	bool CreateDeviceD3D(HWND hWnd);
	void CleanupDeviceD3D();
	void CreateRenderTarget();
	void CleanupRenderTarget();


	std::vector<ImFont*> m_vFont;
};

extern Application theApp;
