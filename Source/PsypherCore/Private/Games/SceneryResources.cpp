#include "Games/SceneryResources.h"

#include <string_view>

namespace Psypher
{
	namespace
	{
		std::string SceneryPath(std::string_view Source, bool Animation)
		{
			Source = Source.substr(0, 259);
			std::string Upper(Source);
			for (std::size_t I = 0; I < Upper.size(); ++I)
			{
				char& C = Upper[I];
				if (static_cast<uint8>(C) >= 128) { ++I; }
				else if (C >= 'a' && C <= 'z') { C = static_cast<char>(C - 'a' + 'A'); }
			}
			std::string_view Name(Upper);
			std::string_view Directory;
			if (Name.starts_with("CHARACTER")) { Directory = "CHARACTER/"; }
			else if (Name.starts_with("AREA")) { Directory = "AREA/"; }
			else { return std::string(Source); }

			const auto AfterLast = [&](std::string_view Marker) {
				const auto At = Name.rfind(Marker);
				if (At != Name.npos) { Name.remove_prefix(At + Marker.size()); }
			};
			AfterLast(Directory);
			if (Animation) { AfterLast("RE_"); }
			std::string Path(Directory);
			Path += Animation ? "REHD_" : "HD_";
			Path += Name.substr(0, 258 - Path.size());
			return Path;
		}
	}

	FSceneryResources SceneryResources(const FItemTree& Tree, const FItemSprite& Sprite)
	{
		return {SceneryPath(Tree.ResourcePath(Sprite.MbsResID), true), SceneryPath(Tree.ResourcePath(Sprite.FtxResID), false)};
	}
}
