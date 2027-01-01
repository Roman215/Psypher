#pragma once

#include "Presentation/Classic/ClassicPanels.h"

#include <array>
#include <optional>

namespace Psypher::Simulation
{
	class FClassicFade;
	class FClassicPad;
}

namespace Psypher::Presentation
{
	/** Before each of the last battles: who of the five goes, chosen by the books that are theirs. */
	class FClassicSendOff
	{
	public:
		static constexpr std::size_t Count = 5;
		static constexpr std::string_view AnimationFile = "ALICE.MBS", PictureFile = "ALICE.FTX";

		/** Pens with the interface's art and with the books'; and who may be sent. */
		PSYPHERCORE_API FClassicSendOff(const FClassicPen& InPen, const FClassicPen& InBooks, const std::array<bool, Count>& InMaySend);

		/** The number of the sound to be heard (none: 0). */
		PSYPHERCORE_API int32 Step(const Simulation::FClassicPad& Pad, Simulation::FClassicFade& Light);
		PSYPHERCORE_API void Draw(FDisplayList& List);

		bool CanChoose() const { return Phase == EPhase::Chooses; }
		int32 StandsOn() const { return Who; }
		/** Whether they are to go is asked (else: null). */
		const FClassicYesNo* Question() const { return Asked ? &*Asked : nullptr; }
		/** Who goes, once their book is open and all is dark (none yet). */
		std::optional<int32> Sent() const { return Phase == EPhase::Over ? std::optional(Who) : std::nullopt; }

	private:
		enum class EPhase : uint8 { Begins, Chooses, Asks, Opens, Stays, Darkens, Over };
		static constexpr float Across = 190.0f;

		void Turn(int32 By);
		int32 At(int32 By) const { return (Who + By + static_cast<int32>(Count)) % static_cast<int32>(Count); }
		/** The one of the two books that is before her, or comes there. */
		Simulation::FSprite& Book() { return Books[0.0f < Goal ? 0 : 1]; }

		FClassicPen Pen, BooksPen;
		std::array<bool, Count> MaySend;
		Simulation::FSprite Base, Ground, Glow, Frame, Mark;
		/** The book that is gone from or come to at the left, and the one beside it. */
		std::array<Simulation::FSprite, 2> Books;
		std::array<int32, 2> Shown{};
		std::array<Simulation::FSprite, Count> Names;
		std::optional<FClassicYesNo> Asked;
		EPhase Phase = EPhase::Begins;
		int32 Who = 0, Steps = 0;
		/** How far across the books are, and to where they go; and how far down the mark is. */
		float Off = 0.0f, Goal = 0.0f, MarkY = 0.0f;
	};
}
