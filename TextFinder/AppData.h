#pragma once
#include "Application.h"
#include "FileData.h"
#include "ResLoader.h"
class AppData : public Application
{
public:
	void Init();
	std::string m_sAppPath;
    std::string GetExeDirectory();

	std::vector<std::string> ParseFilePath();

	FileData m_file;

	ResLoader m_res;
};

extern AppData theApp;

