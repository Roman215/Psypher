#include "Games/PictureShelf.h"

#include "Games/SceneResources.h"

namespace Psypher
{
	std::vector<std::size_t> FShelvedPictures::Take(const FScenePictures& Pictures, bool& bReplaced)
	{
		std::vector<std::size_t> New;
		Sets.resize(std::max(Sets.size(), Pictures.Sets.size()));
		for (std::size_t Index = 0; Index < Pictures.Sets.size(); ++Index)
		{
			FSet& Set = Sets[Index];
			if (Set.Version == Pictures.Versions[Index])
			{
				continue;
			}
			bReplaced |= !Set.Sizes.empty();
			Set.Version = Pictures.Versions[Index];
			Set.Sizes.clear();
			for (const FTexture& Texture : Pictures.Sets[Index]) { Set.Sizes.push_back({Texture.Width, Texture.Height}); }
			New.push_back(Index);
		}
		return New;
	}

	Presentation::FTextureSize FShelvedPictures::Size(Presentation::FTextureReference Reference) const
	{
		if (Sets.size() <= Reference.Set || Reference.Index < 0 || Sets[Reference.Set].Sizes.size() <= static_cast<std::size_t>(Reference.Index))
		{
			return {};
		}
		return Sets[Reference.Set].Sizes[static_cast<std::size_t>(Reference.Index)];
	}

	const FPictureOpacity* FKnownOpacities::Of(const FScenePictures& Pictures, const Presentation::FTextureReference& Reference)
	{
		if (Pictures.Sets.size() <= Reference.Set || Reference.Index < 0 || Pictures.Sets[Reference.Set].size() <= static_cast<std::size_t>(Reference.Index))
		{
			return nullptr;
		}
		Sets.resize(std::max(Sets.size(), Pictures.Sets.size()));
		FSet& Set = Sets[Reference.Set];
		const std::vector<FTexture>& Held = Pictures.Sets[Reference.Set];
		if (Set.Version != Pictures.Versions[Reference.Set])
		{
			Set.Version = Pictures.Versions[Reference.Set];
			Set.Known.clear();
		}
		Set.Known.resize(Held.size());
		std::optional<FPictureOpacity>& Known = Set.Known[static_cast<std::size_t>(Reference.Index)];
		if (!Known)
		{
			Known.emplace(Held[static_cast<std::size_t>(Reference.Index)]);
		}
		return &*Known;
	}
}
