#pragma once

#include "Presentation/Classic/ClassicFigures.h"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace Psypher::Simulation
{
	class FClassicActor;
	class FClassicWorld;
}

namespace Psypher::Presentation
{
	/**
	 * What rises over the bodies of a fight: the life each lost or was given back, as a number, and in words what has befallen
	 * them. Of the same body one waits until that before it is well on its way.
	 */
	class FClassicRisings
	{
	public:
		PSYPHERCORE_API explicit FClassicRisings(const FClassicPen& InPen) : Pen(InPen) {}

		PSYPHERCORE_API void Tell(const Simulation::FClassicActor& Of, int32 Amount, bool bMended);
		PSYPHERCORE_API void Tell(const Simulation::FClassicActor& Of, std::string Words);
		/** That an ailment is kept off, in words of a number: they rise not at all while what rose last over the same body is still
		 * there with that number (numbers and other words have none: 0). */
		PSYPHERCORE_API void Resisted(const Simulation::FClassicActor& Of, std::string Words, int32 Word);
		PSYPHERCORE_API void Step(const Simulation::FClassicWorld& World, float Zoom, Simulation::FLibraryRand& Random);
		PSYPHERCORE_API void Draw(FDisplayList& List);

		struct FRising
		{
			/** Nothing is asked of it once it is gone from the area. */
			const Simulation::FClassicActor* Of;
			std::string Text;
			FSpriteColour Colour;
			bool bWords;
			FClassicFigures Figures;
			/** The steps it has been seen for (none: it waits yet). */
			std::optional<int32> Clock;
			/** The number of its words, as what is kept off has them. */
			int32 Word = 0;
		};
		const std::vector<FRising>& All() const { return Risings; }

	private:
		FClassicPen Pen;
		std::vector<FRising> Risings;
	};

	/** Her strength or her life has come to another level: it is written over her, with the number of that level. */
	class FClassicLevelUp
	{
	public:
		PSYPHERCORE_API FClassicLevelUp(const FClassicPen& InPen, const Simulation::FClassicActor& InOf, int32 Level, bool bOfLife);

		/** The number of the sound to be heard (none: 0). */
		PSYPHERCORE_API int32 Step(const Simulation::FClassicWorld& World, float Zoom);
		PSYPHERCORE_API void Draw(FDisplayList& List);
		bool IsOver() const { return bOver; }

	private:
		FClassicPen Pen;
		const Simulation::FClassicActor& Of;
		Simulation::FSprite Sprite;
		FClassicFigures Figures;
		int32 Clock = 0;
		bool bOver = false;
	};
}
