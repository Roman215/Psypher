#pragma once

#include "Presentation/Interface/ItemRingView.h"
#include "Presentation/Interface/TimedWidget.h"
#include "Simulation/Sprites/Sprite.h"

#include <memory>

namespace Psypher { struct FStageExit; }

namespace Psypher::Presentation
{
	/**
	 * What marks a stage's exits while no battle holds them shut: an arrow over each with what waits behind it, coming up
	 * as she nears, and a light on the ways out of the round, on those that carry her far and on the check points.
	 */
	class FExitSigns
	{
	public:
		PSYPHERCORE_API explicit FExitSigns(const FInterfaceArtwork& InArtwork);

		/** The common effects' sprites, the lights among them. */
		PSYPHERCORE_API void SetLights(const FSpriteSheet& Effects);
		/** Another stage's exits from now on. */
		PSYPHERCORE_API void Enter();
		PSYPHERCORE_API void Follow(const FInterfaceFrame& Frame, bool bCockpitAway);
		PSYPHERCORE_API void Draw(FDisplayList& List);
		PSYPHERCORE_API void Step();

	private:
		/** What an exit's sign is made by, another of which has it made again. */
		struct FTold
		{
			bool bOpen = false, bReached = false;
			int32 Track = 0, Stars = 0, Level = 0;
			bool operator==(const FTold&) const = default;
		};
		struct FMark
		{
			FMark(const FInterfaceArtwork& Artwork, const FSpriteSheet& Lights) : Sign(Artwork, -1), Light(Lights, -1) {}

			std::optional<FTold> Told;
			FSpriteWidget Sign, Light;
			bool bShown = false, bLit = false;
		};

		FTold Tell(const FStageExit& Exit, const FInterfaceFrame& Frame) const;
		void Make(FMark& Mark, const FStageExit& Exit, const FTold& Told, const FInterfaceFrame& Frame) const;

		const FInterfaceArtwork& Artwork;
		/** What the arrows are seen through: up by the cockpit's rule, and away with it or while she is at her items. */
		FStageWindow Window;
		bool bAway = false;
		FSpriteSheet Lights;
		/** By the exits' order; none for one that shows nothing. */
		std::vector<std::unique_ptr<FMark>> Marks;
		bool bMade = false, bDrawn = false;
	};
}
