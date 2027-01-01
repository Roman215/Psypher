#pragma once

#include "Foundation/Types.h"

#include <vector>

namespace Psypher::Simulation
{
	class FClassicPad;
	class IClassicSounds;

	/** The spells of the psypher by their numbers (none: -1). */
	namespace ClassicSpell
	{
		constexpr int32 None = -1, HpFull = 0, CallPhozon = 1, CypherHeal = 2, PhozonBurst = 3, Cyclone = 4, Unseeable = 5, Overload = 6,
			ShadowArray = 7, RoundShot = 8, Protection = 9, Count = 10;
	}

	/** A spell: the messages of its name and of what it does, and what it costs in hundreds of the phozons stored. */
	struct FClassicSpellRecord
	{
		int16 Name = 0;
		int16 Tells = 0;
		int32 Cost = 0;
	};

	/** A spell's record (none of that number: null). */
	PSYPHERCORE_API const FClassicSpellRecord* FindClassicSpell(int32 Number);
	/** The spells one who is played has at a strength level, in the order the ring of spells shows them (none for a character that
	 * has no spells). */
	PSYPHERCORE_API std::vector<int32> ClassicSpellsOf(uint8 Character, int32 Level);
	/** The characters whose psypher is drawn with the first of the two looks the ring and the casting have. */
	PSYPHERCORE_API bool ClassicSpellsLookFirst(uint8 Character);

	/**
	 * The ring of the spells she may cast, which she opens with her stone held up: the spells come out on an arc as it opens; she
	 * goes from one to the next round them and takes one, if she can pay for it, or leaves it; and it closes.
	 */
	class FClassicSpellRing
	{
	public:
		enum class EState : uint8 { Shut, Opens, Chooses, Closes };
		/** The steps it opens and closes in, the step of its opening from which the spells are seen, and what it turns them by in
		 * each step that they are, until they stand where she chooses from. */
		static constexpr int32 OpensFor = 30, ShowsFrom = 10, ClosesFor = 30;
		static constexpr float FirstTurn = 0.959931016f, TurnsBy = 0.02617994f, LastTurn = 1.4835298f;

		/** What its drawing shows in a step: its state then, the step of that, and how far the spells are turned. */
		struct FDrawn
		{
			EState State = EState::Shut;
			int32 Step = 0;
			float Turn = FirstTurn;
		};

		struct FHers
		{
			const FClassicPad& Pad;
			/** The hundreds of phozons she has stored. */
			int32 CanPay;
			/** Who plays what is heard (nobody: null). */
			IClassicSounds* Sounds;
		};

		/** It opens with these spells, the first of them chosen. */
		PSYPHERCORE_API void Open(std::vector<int32> Spells, IClassicSounds* Sounds);
		PSYPHERCORE_API void Step(const FHers& Of);

		EState Now() const { return State; }
		bool IsShut() const { return State == EState::Shut; }
		const std::vector<int32>& Spells() const { return Shown; }
		/** The place chosen among the spells, and its spell (it was left: -1 both). */
		int32 Place() const { return At; }
		int32 Spell() const { return Chosen; }
		/** The step of its opening or closing; and whether the spells are seen, and how far they are turned. */
		int32 Steps() const { return Counted; }
		bool ShowsSpells() const { return State == EState::Chooses || (State == EState::Opens && ShowsFrom <= Counted); }
		float Turned() const { return Turn; }
		const FDrawn& Drawn() const { return Shows; }

	private:
		void Choose(const FHers& Of);

		EState State = EState::Shut;
		std::vector<int32> Shown;
		int32 At = -1;
		int32 Chosen = ClassicSpell::None;
		int32 Counted = 0;
		float Turn = FirstTurn;
		/** The arrows are read: the spells have stopped turning. */
		bool bListens = false;
		FDrawn Shows;
	};
}
