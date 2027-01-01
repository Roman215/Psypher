#pragma once

#include "Presentation/Classic/ClassicPanels.h"
#include "Simulation/Classic/ClassicFade.h"
#include "Simulation/Classic/ClassicSpells.h"

#include <array>
#include <optional>
#include <vector>

namespace Psypher::Simulation
{
	class FClassicPlayer;
	class FClassicWorld;
}

namespace Psypher::Presentation
{
	class FClassicWindows;

	/** What she sees of the ring of spells: the dark behind it, the bands that open about her and stand over the screen's left, and
	 * the spells along them, each with what it costs and its name, and what the chosen one does told. */
	class FClassicSpellRingView
	{
	public:
		PSYPHERCORE_API explicit FClassicSpellRingView(const FClassicPen& InPen);

		/** A step of it: the dark comes and goes, and the chosen spell is told of. */
		PSYPHERCORE_API void Step(const Simulation::FClassicPlayer& Her, FClassicWindows& Windows);
		PSYPHERCORE_API void Draw(FDisplayList& List, const Simulation::FClassicWorld& World, const Simulation::FClassicPlayer& Her);

		const Simulation::FClassicFade& Dark() const { return Behind; }

	private:
		using FPoint = std::array<float, 2>;

		/** A band of the ring: from one radius to another in so many steps from one of the opening's, so wide (below 0: clear
		 * outward), between two angles, about a place. */
		struct FBand
		{
			float From, To;
			int32 First, Steps;
			int32 Pieces;
			float Width;
			float Begins, Ends;
			FPoint About;
		};
		void DrawBand(FDisplayList& List, const FBand& Band, int32 Step, bool bBlue) const;
		void DrawSpells(FDisplayList& List, const Simulation::FClassicPlayer& Her, const Simulation::FClassicSpellRing::FDrawn& Drawn, float Radius);

		FClassicPen Pen;
		Simulation::FClassicFade Behind;
		/** What stands at each spell, what it costs, and what stands at the chosen one, by the look of her psypher. */
		Simulation::FSprite Frame, Cost, Cursor;
		/** The spells' names, as the ring opened. */
		std::vector<FClassicPen::FWords> Names;
		/** Where she stood on the screen as it opened (not yet seen: none). */
		std::optional<FPoint> Her;
		Simulation::FClassicSpellRing::EState Was = Simulation::FClassicSpellRing::EState::Shut;
	};
}
