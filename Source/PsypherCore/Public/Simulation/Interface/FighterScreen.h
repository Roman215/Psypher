#pragma once

#include "Simulation/Interface/InterfaceScreen.h"
#include "Simulation/Story/LastBattles.h"

#include <array>
#include <optional>

namespace Psypher
{
	/** Who is sent to the next of the last battles, chosen among the five by their books. Those sent to another before are not
	 * to be had; the way back leads to the attic. */
	class PSYPHERCORE_API FFighterScreen final : public FInterfaceScreen
	{
	public:
		static constexpr int32 Characters = FLastBattles::Count;
		/** How far apart two books stand, and two of the characters' marks under one another. */
		static constexpr float BooksApart = 190.0f;
		static constexpr float MarksApart = 30.0f;

		explicit FFighterScreen(const FLastBattles& InBattles);

		/** The battle, from 1, and whether a character has been sent to another. */
		int32 Battle() const { return Battles.Battle; }
		bool WasSent(int32 Character) const { return Battles.HasSent(Character); }
		int32 Choice() const { return Cursor; }
		/** The two books shown, the first at the slide and the second to its right; until another is chosen both are one. */
		const std::array<int32, 2>& Books() const { return Shown; }
		float Slide() const { return SlideAt; }
		bool Moved() const { return bMoved; }
		/** Where the cursor over the marks stands. */
		float CursorDown() const { return CursorAt; }
		/** Its buttons are read. */
		bool Choosing() const { return Running() && Sequence.Steps()[1] == Chooses; }
		/** The one chosen goes. */
		bool Sends() const { return bSends; }
		/** The saved games are up in its stead. */
		bool Hidden() const { return bHidden; }

		/** Back to the attic. */
		static constexpr int32 ToAttic = -1;
		/** The character sent, or ToAttic, once the screen has gone dark. */
		std::optional<int32> Answered() const { return bAnswered && Closed() ? std::optional(Cursor) : std::nullopt; }

	protected:
		void WhileOpening(FScreenFrame& Frame) override;
		void WhileRunning(FScreenFrame& Frame) override;

	private:
		enum EStep : uint16 { Begins = 0, Chooses = 1, Shelf = 2, Saves = 3, AsksWho = 4, AsksWay = 5, Goes = 6, Darkens = 7 };

		void Choose(FScreenFrame& Frame);
		void Turn(int32 Way);
		/** A question's answer once it has been given. */
		std::optional<bool> Asked(FScreenFrame& Frame, int32 Message, int32 Name);

		FLastBattles Battles;
		int32 Cursor = 0;
		std::array<int32, 2> Shown{};
		float SlideAt = 0.0f, SlideTo = 0.0f, CursorAt = 0.0f;
		bool bMoved = false, bSends = false, bHidden = false, bAnswered = false;
	};
}
