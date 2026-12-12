#pragma once
#include "ImGuiObj.h"
#include <vector>
class TagData;
struct FileSearchState;
class TagBrowserAndSearchUI
{
public:
	static void Render(TagData* pTD, const ImVec2& size);

	static void RenderTextWithLineNumbers(const char* id, TagData* pTD, const std::vector<std::string>& lines, ImVec2 size, FileSearchState& searchState);
};

