#pragma once

#include "Presentation/Classic/ClassicPanels.h"

namespace Psypher::Simulation
{
	class FClassicFade;
	class FClassicPad;
}

namespace Psypher::Presentation
{
	/** The Classic game's staff roll: the names go by, then its last word stands over the scenes that follow until one of them has it go. */
	class FClassicStaffRoll
	{
	public:
		static constexpr std::string_view AnimationFile = "STAFFROLL.MBP", PictureFile = "STAFFROLL.FTP";
		/** The last word, as those who were sent into the last battles brought them to their right end, and as they did not. */
		static constexpr std::array<std::string_view, 2> RightEnd{"FIN1.MBP", "FIN1.FTP"}, OtherEnd{"FIN2.MBP", "FIN2.FTP"};

		/** How it goes, as the scripts ask: the names have gone by, it was left before its end, its last word has stood for its time. */
		enum class ETells : uint8 { Nothing, NamesOver, Left, Stands };

		/** A pen with the art of the names, and one with that of the last word. */
		PSYPHERCORE_API FClassicStaffRoll(const FClassicPen& InPen, const FClassicPen& InEndPen, bool bRight);

		PSYPHERCORE_API void Step(const Simulation::FClassicPad& Pad, Simulation::FClassicFade& Light);
		PSYPHERCORE_API void Draw(FDisplayList& List);
		/** What stands goes in so many steps, once it has stood for its time. */
		void Go(int32 InSteps)
		{
			bGoes = true;
			GoesIn = InSteps;
		}
		ETells Tells() const { return Told; }
		/** Neither the game is paused meanwhile nor a scene passed over; and nothing is left of it. */
		bool Holds() const { return Phase < EPhase::Stands; }
		bool IsGone() const { return Phase == EPhase::Gone; }

	private:
		enum class EPhase : uint8 { Begins, Rolls, Ends, Darkens, Stands, Goes, Gone };

		void Darken(Simulation::FClassicFade& Light);

		FClassicPen Pen, EndPen;
		std::string_view EndPlays;
		Simulation::FSprite Names, End;
		EPhase Phase = EPhase::Begins;
		ETells Told = ETells::Nothing;
		int32 Steps = 0, GoesIn = 0;
		bool bGoes = false;
	};
}
