#pragma once
#include "ImGuiObj.h"
#include <vector>
class FileData;
struct FileSearchState;
class BrowserAndSearchUI
{
public:
	static void Render(FileData* pFD, const ImVec2& size);

	static void RenderTextWithLineNumbers(const char* id, FileData* pFD, const std::vector<std::string>& lines, ImVec2 size, FileSearchState& searchState);
};

