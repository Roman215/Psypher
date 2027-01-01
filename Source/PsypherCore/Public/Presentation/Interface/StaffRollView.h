#pragma once

#include "Presentation/DisplayList.h"
#include "Presentation/Interface/InterfaceArtwork.h"
#include "Simulation/Classic/ClassicFade.h"
#include "Simulation/Sprites/Sprite.h"
#include "Text/StaffRollLayout.h"

#include <array>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace Psypher::Presentation
{
	/**
	 * The staff roll: its lines go up over an ending's pictures for as long as the ending's music lasts. A line that comes in may
	 * bring up a picture beside them or one of its own, and the last one the ending's, which stands a while before all goes
	 * dark. Whoever has seen it before may leave it.
	 */
	class FStaffRollView
	{
	public:
		/** How it went, once it is over: left, or seen to its end. */
		enum class EEnd : int32 { None = 0, Left = 2, Seen = 3 };

		/** The whole ending's roll or the first one's, over the steps its music has left. */
		PSYPHERCORE_API static TResult<FStaffRollView> Make(const FSpriteSheet& Roll, const FSpriteSheet& Ending,
			std::span<const std::string> Lines, bool bWhole, int32 Steps, bool bMayLeave);

		/** A step, the button that leaves it pressed or not; true as it has been left: what is heard goes. */
		PSYPHERCORE_API bool Step(bool bLeaves);
		PSYPHERCORE_API void Draw(FDisplayList& List);
		/** Its pictures stepped, once they are drawn. */
		PSYPHERCORE_API void Finish();
		EEnd End() const { return bOver ? Ends : EEnd::None; }

		/** How many of its lines have come in. */
		std::size_t LinesIn() const;

	private:
		struct FLine
		{
			FStaffRollLine Laid;
			float Down = 0.0f;
			bool bIn = false;
			std::optional<Simulation::FSprite> Decoration;
		};
		enum class EPart : uint8 { Rolls, Stands, Darkens };
		enum ESprite : std::size_t { Ground, Letters, Beside, Front, Last, Sprites };

		FStaffRollView() = default;
		void ComeIn(FLine& Line);
		void DrawLine(FDisplayList& List, const FLine& Line);

		uint32 RollPicture = 0, EndingPicture = 0;
		std::array<Simulation::FSprite, Sprites> Pictures;
		std::vector<FLine> Lines;
		bool bWholeOne = false, bMay = false, bOver = false;
		int32 Length = 1, Now = 0;
		/** The steps the ending's picture still stands (below 0: it has not come). */
		int32 Holds = -1;
		EPart Part = EPart::Rolls;
		EEnd Ends = EEnd::None;
		Simulation::FClassicFade Dark;
	};
}
