#include "Games/SceneResources.h"

#include "Games/GameFiles.h"
#include "Games/RefinedSpriteResource.h"
#include "Presentation/Interface/SceneCardView.h"
#include "Reading.h"

#include <algorithm>

namespace Psypher
{
	namespace
	{
		std::size_t IndexOf(const std::vector<std::string>& Names, const std::string& Name)
		{
			return static_cast<std::size_t>(std::ranges::find(Names, Name) - Names.begin());
		}

		std::string LowerCase(std::string_view Name)
		{
			std::string Lower(Name);
			std::ranges::transform(Lower, Lower.begin(),
				[](char Letter) { return 'A' <= Letter && Letter <= 'Z' ? static_cast<char>(Letter - 'A' + 'a') : Letter; });
			return Lower;
		}
	}

	TResult<uint32> FScenePictures::Load(const FGameFiles& Files, std::string_view Path, EKept Kept)
	{
		const std::string Key(Path);
		if (const std::size_t At = IndexOf(Paths, Key); At < Paths.size())
		{
			Wanted[At] = 1;
			Keeping[At] = std::max(Keeping[At], Kept);
			return static_cast<uint32>(At);
		}
		auto Textures = Files.ReadPictures(Path);
		if (!Textures) { return Textures.Error(); }
		return Keep(Paths.size(), Key, std::move(*Textures), Kept);
	}

	uint32 FScenePictures::Put(std::string_view Name, std::vector<FTexture> Textures)
	{
		const std::string Key(Name);
		return Keep(IndexOf(Paths, Key), Key, std::move(Textures), EKept::ForScene);
	}

	uint32 FScenePictures::Keep(std::size_t At, std::string Name, std::vector<FTexture> Textures, EKept Kept)
	{
		// The place of one dropped is taken first.
		At = At < Paths.size() ? At : IndexOf(Paths, std::string());
		if (At == Paths.size())
		{
			Paths.emplace_back();
			Sets.emplace_back();
			Versions.push_back(0);
			Keeping.push_back(Kept);
			Wanted.push_back(1);
		}
		Paths[At] = std::move(Name);
		Sets[At] = std::move(Textures);
		++Versions[At];
		Keeping[At] = Kept;
		Wanted[At] = 1;
		return static_cast<uint32>(At);
	}

	void FScenePictures::Drop(uint32 Set)
	{
		Paths[Set].clear();
		Sets[Set] = {};
		Wanted[Set] = 0;
		++Versions[Set];
	}

	void FScenePictures::LeaveStage()
	{
		for (std::size_t At = 0; At < Paths.size(); ++At)
		{
			Wanted[At] = Keeping[At] == EKept::ForScene ? 1 : 0;
		}
	}

	void FScenePictures::DropUnused()
	{
		for (std::size_t At = 0; At < Paths.size(); ++At)
		{
			if (!Wanted[At] && !Paths[At].empty())
			{
				Drop(static_cast<uint32>(At));
			}
		}
	}

	TResult<const FSpriteAnimationSet*> FSceneAnimations::Load(const FGameFiles& GameFiles, std::string_view Path, EKept Kept)
	{
		return Find(GameFiles, Path, {}, std::nullopt, Kept);
	}

	TResult<const FSpriteAnimationSet*> FSceneAnimations::Load(const FGameFiles& GameFiles, const FRefinedActorAssets& Assets,
		EKept Kept)
	{
		std::optional<std::string_view> Sounds;
		if (!Assets.SoundTimeline.empty() && GameFiles.Has(Assets.SoundTimeline))
		{
			Sounds = Assets.SoundTimeline;
		}
		return Find(GameFiles, Assets.Animation, LowerCase(Assets.Picture) + '|' + LowerCase(Assets.SoundTimeline), Sounds, Kept);
	}

	TResult<const FSpriteAnimationSet*> FSceneAnimations::Find(const FGameFiles& GameFiles, std::string_view Path,
		std::string Look, std::optional<std::string_view> Sounds, EKept Kept)
	{
		for (std::size_t At = 0; At < Read.size(); ++At)
		{
			if (Files[At] == Path && Kinds[At].Look == Look)
			{
				Kinds[At].bWanted = true;
				Kinds[At].Kept = std::max(Kinds[At].Kept, Kept);
				return Read[At].get();
			}
		}
		const FReading Reading(GameFiles.WhileReading);
		auto Set = LoadRefinedSprite(GameFiles, Path, Sounds);
		if (!Set) { return MakeError(std::string(Path) + ": " + Set.Error().Message); }
		Read.push_back(std::make_unique<FSpriteAnimationSet>(std::move(*Set)));
		Files.emplace_back(Path);
		Kinds.push_back({std::move(Look), Kept, true});
		return Read.back().get();
	}

	void FSceneAnimations::LeaveStage()
	{
		for (FKind& Kind : Kinds)
		{
			Kind.bWanted = Kind.Kept == EKept::ForScene;
		}
	}

	std::optional<Presentation::FCardCaption> CaptionOf(const FGameFiles& Files, const Presentation::FSceneCard& Card, uint32 FirstFont)
	{
		constexpr std::size_t FirstName = 0x6B4;
		if (!Presentation::NamesCards(Files.Language())) { return std::nullopt; }
		const auto Messages = Files.ReadMessages("msgsheet/SystemMsg.fms");
		const std::size_t Number = FirstName + static_cast<std::size_t>(Presentation::CardPlaceNumber(Card.Name));
		if (!Messages || Messages->size() <= Number) { return std::nullopt; }
		return Presentation::FCardCaption{(*Messages)[Number], Files.Letters(), FirstFont};
	}

	void FSceneAnimations::Remove(std::size_t At)
	{
		const auto Index = static_cast<std::ptrdiff_t>(At);
		Read.erase(Read.begin() + Index);
		Files.erase(Files.begin() + Index);
		Kinds.erase(Kinds.begin() + Index);
	}
}
