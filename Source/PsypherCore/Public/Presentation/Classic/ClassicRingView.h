#pragma once

#include "Presentation/Classic/ClassicPanels.h"
#include "Simulation/Classic/ClassicActor.h"

#include <array>

namespace Psypher::Simulation
{
	class FClassicBags;
	class FClassicFlags;
	class FClassicMixing;
	class FClassicPlayer;
	class FClassicWorld;
	struct FClassicCarried;
}

namespace Psypher::Presentation
{
	class FClassicWindows;

	/** A picture of the things' art where it lies on the screen, so large, in a view of the area's or over all (none below 0). */
	void DrawClassicThing(FDisplayList& List, Simulation::FClassicPicture& Picture, const Simulation::FClassicArt& Things, int32 Drawing,
		const std::array<float, 2>& At, float Size, uint32 View);
	/** How many of the same share a place, over the thing there, drawn so large itself (one: nothing). */
	void DrawClassicStack(FDisplayList& List, const FClassicPen& Pen, int32 HowMany, const std::array<float, 2>& At, float Size, uint32 View);

	/** What she sees of her open bag: the things in a ring about her hand, what the one before her is, and over it all her bags; and
	 * where she mixes, beside her hand. */
	class FClassicRingView
	{
	public:
		/** `InThings`: the art they are drawn from; `Flags` outlasts it. */
		PSYPHERCORE_API FClassicRingView(const FClassicPen& InPen, const Simulation::FClassicArt& InThings, const Simulation::FClassicFlags& InFlags);

		/** A step of it: what lies before her is named and told of. */
		PSYPHERCORE_API void Step(const Simulation::FClassicWorld& World, const Simulation::FClassicPlayer& Her, float Zoom, FClassicWindows& Windows);
		PSYPHERCORE_API void Draw(FDisplayList& List, const Simulation::FClassicWorld& World, const Simulation::FClassicPlayer& Her);

	private:
		static constexpr std::size_t Places = 8, MostBags = 6;
		/** What is drawn of a place: the thing there, and the tens of its number. */
		struct FPlace
		{
			Simulation::FClassicPicture Thing, Tens;
		};

		void DrawBags(FDisplayList& List, const Simulation::FClassicBags& Bags, const std::array<float, 2>& Her, float Size);
		void DrawMixing(FDisplayList& List, const Simulation::FClassicMixing& Mixing);
		/** How white what stands before her shines: there and back again, from 0 to 1. */
		float Shines() const;

		FClassicPen Pen;
		Simulation::FClassicArt Things;
		const Simulation::FClassicFlags& Flags;
		std::array<FPlace, Places> Shown;
		/** What the mixing holds. */
		std::array<FPlace, 2> Mixed;
		std::array<Simulation::FClassicPicture, MostBags> Bags;
		/** The buttons that open the bag before it and the next. */
		std::array<Simulation::FSprite, 2> Turns;
		uint32 Clock = 0;
	};
}
