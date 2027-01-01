#pragma once

#include "Presentation/Classic/ClassicPanels.h"

namespace Psypher::Simulation
{
	class FClassicFade;
	class FClassicPad;
}

namespace Psypher::Presentation
{
	/** What a book of the Classic game opens with, to a music of its own, before its first stage: whose it is and what it tells of. */
	class FClassicPrologue
	{
	public:
		static constexpr std::string_view AnimationFile = "INSTALLATION.MBS", PictureFile = "INSTALLATION.FTX";
		static constexpr int32 Music = 0x2E;

		/** A pen with its own art. */
		PSYPHERCORE_API FClassicPrologue(const FClassicPen& InPen, int32 InBook);

		/** `bMusicReady`: what it waits for before it begins. */
		PSYPHERCORE_API void Step(const Simulation::FClassicPad& Pad, bool bMusicReady, Simulation::FClassicFade& Light);
		PSYPHERCORE_API void Draw(FDisplayList& List);
		/** It has begun, and its music with it; it is over, and all is dark. */
		bool HasBegun() const { return Phase != EPhase::Waits; }
		bool IsOver() const { return Phase == EPhase::Over; }

	private:
		enum class EPhase : uint8 { Waits, Tells, Darkens, Over };

		FClassicPen Pen;
		std::size_t Book;
		Simulation::FSprite Page;
		EPhase Phase = EPhase::Waits;
		int32 Steps = 0;
	};
}
