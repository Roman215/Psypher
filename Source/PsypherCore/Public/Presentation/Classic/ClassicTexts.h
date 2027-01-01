#pragma once

#include "Presentation/Classic/ClassicPanels.h"
#include "Simulation/Classic/ClassicFlags.h"

#include <array>

namespace Psypher::Simulation { class FClassicPad; }

namespace Psypher::Presentation
{
	class FDisplayList;

	/** The texts that were found, to be read: a list of them on each of five leaves, and the chosen one beside it, page by page. */
	class FClassicTexts
	{
	public:
		static constexpr std::size_t Leaves = 5, Lines = 8;

		/** The bit of a text that was found, and the message of its name, by the number of the thing that tells it. */
		static constexpr int32 BitOf(int32 Number) { return Number - 0x62; }
		static constexpr int32 NameOf(int32 Number) { return Number + 0x176; }

		/** `Flags` know which were found and which were read, and outlast it. */
		PSYPHERCORE_API FClassicTexts(const FClassicPen& InPen, Simulation::FClassicFlags& InFlags);

		/** It shows a text, by the message of its name over it, as it opens on what was just found. */
		PSYPHERCORE_API void Open(int32 Message);
		/** The number of the sound for what was done (nothing was: 0), which the original does not have. */
		PSYPHERCORE_API int32 Step(const Simulation::FClassicPad& Pad);
		PSYPHERCORE_API void Draw(FDisplayList& List);
		bool IsOver() const { return bLeft; }

		std::size_t Leaf() const { return Chosen; }
		/** The text that is chosen on its leaf, and its page. */
		int32 Text() const { return View + Line; }
		int32 Page() const { return Turned; }
		PSYPHERCORE_API int32 PageCount() const;
		/** One of the leaf's texts was found; and it was read to its end. */
		PSYPHERCORE_API bool IsFound(int32 Which) const;
		PSYPHERCORE_API bool IsRead(int32 Which) const;

	private:
		void MarkRead();
		void GoLine(int32 Way);
		void GoLeaf(int32 Way);
		void TurnPage(int32 Way);
		/** The message of the text's page. */
		int32 Body() const;

		FClassicPen Pen;
		Simulation::FClassicFlags& Flags;
		std::size_t Chosen = 0;
		int32 Line = 0, View = 0, Turned = 0;
		bool bLeft = false;

		Simulation::FSprite Ground, Title, Bar, Up, Down, PageCounted, PageShown, Back, On;
		std::array<Simulation::FSprite, Leaves> Signs;
		struct FLine
		{
			Simulation::FSprite Ones, Tens, Mark, New;
		};
		std::array<FLine, Lines> Rows;
	};
}
