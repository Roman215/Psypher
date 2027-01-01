#pragma once

#include "Presentation/Classic/ClassicFigures.h"

#include <array>
#include <optional>
#include <vector>

namespace Psypher::Presentation
{
	/** How far a book of the Classic game has been played, as its plate tells it. */
	struct FClassicBookStanding
	{
		/** Her levels, from 1, what she owns, and the steps played. */
		int32 Level = 1, PsypherLevel = 1, Money = 0;
		uint64 Steps = 0;
		/** The messages of the act the story stands at and of the place she is in (none: it has not begun). */
		struct FAt
		{
			int32 Act = 0, Place = 0;
		};
		std::optional<FAt> At;
		/** The last battles' book's: who was sent to each of them (-1: none yet). */
		std::array<int32, 5> Sent{-1, -1, -1, -1, -1};
	};

	/** What is told of the book Alice stands by, over the room: whose it is, how strong its heroine has grown, and how far it has come; of
	 * the last battles' who was sent to each; of the last of all nothing. */
	class FClassicBookPlate
	{
	public:
		static constexpr int32 LastBattles = 5;

		PSYPHERCORE_API explicit FClassicBookPlate(const FClassicPen& InPen);

		PSYPHERCORE_API void Tell(int32 Book, const FClassicBookStanding& Standing);
		PSYPHERCORE_API void Draw(FDisplayList& List);
		int32 Book() const { return Told; }
		/** What its numbers say, and the messages of its lines (0: none). */
		PSYPHERCORE_API std::vector<std::string> Numbers() const;
		std::array<int32, 2> LinesTold() const { return {Lines[0].Message, Lines[1].Message}; }
		/** The messages of an act of a chapter, and of an area as the plate of a book names it (it has no name: 0). */
		static constexpr int32 ActLine(int32 Chapter, int32 Act) { return 0x4A1 + Chapter * 7 + Act; }
		PSYPHERCORE_API static int32 AreaLine(int32 Area, int32 OfBook);

	private:
		FClassicPen Pen;
		int32 Told = -1;
		std::vector<Simulation::FSprite> Sprites;
		std::vector<FClassicFigures> Figures;
		struct FLine
		{
			int32 Message = 0;
			FClassicPen::FWords Words;
		};
		std::array<FLine, 2> Lines;
	};
}
