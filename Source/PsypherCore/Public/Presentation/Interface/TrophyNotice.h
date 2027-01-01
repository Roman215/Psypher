#pragma once

#include "Formats/Texture.h"
#include "Formats/TrophyPack.h"
#include "Platforms/PlayStation3/SystemFiles.h"
#include "Platforms/PlayStation3/SystemResource.h"
#include "Presentation/Interface/Widget.h"
#include "Text/TrueTypeFont.h"

#include <array>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace Psypher::Presentation
{
	struct FInterfaceArtwork;

	/** What the PS3 dresses its notices in: its own pictures, words, chime and typeface. */
	struct FNoticeDress
	{
		FTexture Box;
		/** The cups, by their grades. */
		std::array<FTexture, 4> Cups;
		/** What it says over the trophy's name, in the game's language. */
		std::string Earned;
		/** Its typeface, the letters of the first file before the others'. */
		std::vector<FTrueTypeFont> Faces;
		PlayStation3::FSystemSound Chime;

		PSYPHERCORE_API static TResult<FNoticeDress> Read(PlayStation3::FSystemFiles Files, ELanguage Language);
	};

	/**
	 * The notice of a trophy earned, which comes up over the game, stays a while and goes: as the PS3 shows it, in its dress,
	 * or without that plainly, with the trophy's own picture and the game's letters. An achievement's is always plain.
	 */
	class FTrophyNotice
	{
	public:
		/** Over every view of the game's; and its frames: those it stands for, and of them those it comes and goes in. */
		static constexpr uint32 View = 82;
		static constexpr int32 Stands = 300, Fades = 12;

		/** The pictures one is drawn from, for a set of the scene's; an error when the trophy's own does not read. */
		PSYPHERCORE_API static TResult<std::vector<FTexture>> PicturesOf(const FTrophy& Trophy, const FNoticeDress* Dress);

		/** Drawn from its pictures' set; what it says in plain dress is laid out in the game's letters. It has stood for some
		 * frames when the letters it was made with are gone and it is made anew. */
		PSYPHERCORE_API FTrophyNotice(const FTrophy& Trophy, uint32 Pictures, const FNoticeDress* Dress,
			const FInterfaceArtwork& Artwork, int32 Stood = 0);
		/** Plainly: a line of the port's over a name, with the first picture of a set (none: no picture), so many texels across and down. */
		PSYPHERCORE_API FTrophyNotice(int32 Line, std::string_view Name, std::optional<uint32> Picture, const std::array<float, 2>& Texels,
			const FInterfaceArtwork& Artwork, int32 Stood = 0);

		PSYPHERCORE_API static void SetUpView(FDisplayList& List);
		PSYPHERCORE_API void Draw(FDisplayList& List);
		void Step() { ++Clock; }
		bool IsOver() const { return Stands <= Clock; }
		int32 Stood() const { return Clock; }

		/** The box's size, as high as its words need. */
		const std::array<float, 2>& Size() const { return BoxSize; }

	private:
		void BeginBox(std::size_t Lines);
		void BeginPlain(int32 Line, std::string_view Name, std::optional<uint32> Picture, const std::array<float, 2>& Texels,
			const FInterfaceArtwork& Artwork);

		FWidget Root;
		std::array<float, 2> BoxSize{};
		int32 Clock = 0;
	};

	/** One of the port's lines, told over the game in a plain notice's dress: it comes up at the top of the picture, stays a moment and
	 * goes. It is drawn in the notices' view. */
	class FToldLine
	{
	public:
		static constexpr int32 Stands = 180, Fades = 10;

		/** What was told before gives way. */
		void Tell(int32 InLine)
		{
			Line = InLine;
			Clock = 0;
		}
		/** What is told now (none: nothing is). */
		std::optional<int32> Told() const { return Clock < Stands ? std::optional(Line) : std::nullopt; }
		/** In the letters and the language of the game's interface; below a trophy's notice where one is up. */
		PSYPHERCORE_API void Draw(FDisplayList& List, const FInterfaceArtwork& Artwork, bool bBelowNotice) const;
		void Step() { ++Clock; }

	private:
		int32 Line = 0, Clock = Stands;
	};

	/** A text broken between words into lines no wider than a width, in a typeface's letters of a size. */
	PSYPHERCORE_API std::vector<std::u32string> BreakLines(std::span<const FTrueTypeFont> Faces, std::string_view Text, float Size,
		float Width);
}
