#include "Games/ClassicArt.h"

#include <algorithm>

namespace Psypher
{
	namespace
	{
		constexpr std::string_view PictureEnding = ".ftx";
		constexpr std::string_view AnimationEnding = ".mbs";
	}

	std::string ClassicArtFile(std::string_view Name)
	{
		const std::size_t Point = Name.rfind('.');
		std::string Ending(Point == Name.npos ? std::string_view() : Name.substr(Point));
		std::ranges::transform(Ending, Ending.begin(), [](char C) { return 'A' <= C && C <= 'Z' ? static_cast<char>(C | 0x20) : C; });
		if (Ending == ".ftp") { Ending = PictureEnding; }
		else if (Ending == ".mbp") { Ending = AnimationEnding; }
		else { return std::string(Name); }
		return std::string(Name.substr(0, Point)) + Ending;
	}

	TResult<Presentation::FClassicAreaArt> LoadClassicAreaArt(const FGameFiles& Files, const FClassicArea& Area,
		FScenePictures& Pictures, FSceneAnimations& Animations)
	{
		Presentation::FClassicAreaArt Art;
		Art.Animations.resize(Area.Files.size());
		Art.Pictures.resize(Area.Files.size());
		for (std::size_t I = 0; I < Area.Files.size(); ++I)
		{
			const std::string File = ClassicArtFile(Area.Files[I]);
			if (File.ends_with(AnimationEnding))
			{
				const TResult<const FSpriteAnimationSet*> Set = Animations.Load(Files, File);
				if (!Set) { return Set.Error(); }
				Art.Animations[I] = *Set;
			}
			else
			{
				const TResult<uint32> Picture = Pictures.Load(Files, File);
				if (!Picture) { return Picture.Error(); }
				Art.Pictures[I] = *Picture;
			}
		}
		return Art;
	}
}
