#pragma once
#include "Application.h"
#include "TagData.h"
#include "ResLoader.h"
class AppData : public Application
{
public:
	void Init();
	std::string m_sAppPath;
    std::string GetExeDirectory();

	std::vector<std::string> ParseFilePath();

	TagData m_tag;

	ResLoader m_res;
};

extern AppData theApp;

