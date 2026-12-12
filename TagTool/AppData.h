#pragma once
#include "Application.h"
#include "TagData.h"
class AppData : public Application
{
public:
	void Init();
	std::string m_sAppPath;
    std::string GetExeDirectory();
	TagData m_tag;
};

extern AppData theApp;

