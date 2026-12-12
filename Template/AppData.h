#pragma once
#include "Application.h"
#include "ResLoader.h"
class AppData : public Application
{
public:
	void Init();
	std::string m_sAppPath;
    std::string GetExeDirectory();

	ResLoader m_res;
	ImTextureID m_texFile = 0;
};

extern AppData theApp;

