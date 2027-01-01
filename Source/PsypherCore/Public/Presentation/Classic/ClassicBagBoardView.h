#pragma once

#include "Presentation/Classic/ClassicPanels.h"
#include "Simulation/Classic/ClassicActor.h"

#include <array>

namespace Psypher::Simulation { class FClassicPlayer; }

namespace Psypher::Presentation
{
	class FClassicWindows;

	/** The board on which she puts her bags in order: the bags with their strips and what lies in them, where she points, and what
	 * she has picked up. */
	class FClassicBagBoardView
	{
	public:
		/** `InThings`: the art they are drawn from. */
		PSYPHERCORE_API FClassicBagBoardView(const FClassicPen& InPen, const Simulation::FClassicArt& InThings);

		/** A step of it: what she points at is named and told of. */
		PSYPHERCORE_API void Step(const Simulation::FClassicPlayer& Her, FClassicWindows& Windows) const;
		PSYPHERCORE_API void Draw(FDisplayList& List, const Simulation::FClassicPlayer& Her);

	private:
		static constexpr std::size_t Places = 8, MostBags = 6;
		/** What is drawn of a place: the thing there, and the tens of its number. */
		struct FPlace
		{
			Simulation::FClassicPicture Thing, Tens;
		};

		void DrawAt(FDisplayList& List, Simulation::FSprite& Sprite, const std::array<float, 2>& At) const;

		FClassicPen Pen;
		Simulation::FClassicArt Things;
		std::array<std::array<FPlace, Places>, MostBags> Shown;
		Simulation::FSprite Points, Picks, IsOpen;
	};
}
