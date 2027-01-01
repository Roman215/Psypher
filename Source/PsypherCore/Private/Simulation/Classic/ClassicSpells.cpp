#include "Simulation/Classic/ClassicSpells.h"

#include "Simulation/Classic/ClassicPad.h"
#include "Simulation/Classic/ClassicWorld.h"

#include <algorithm>
#include <array>
#include <span>
#include <utility>

namespace Psypher::Simulation
{
	namespace
	{
		constexpr std::array<FClassicSpellRecord, ClassicSpell::Count> Spells{{
			{0x72F, 0x730, 0}, {0x731, 0x732, 1}, {0x733, 0x734, 1}, {0x735, 0x736, 2}, {0x737, 0x738, 1},
			{0x739, 0x73A, 1}, {0x73B, 0x73C, 2}, {0x73D, 0x73E, 3}, {0x741, 0x742, 1}, {0x743, 0x744, 1},
		}};

		/** A spell a character has from a strength level on. */
		struct FLearnt
		{
			int32 Spell;
			int32 From;
		};

		struct FSpellsOf
		{
			uint8 Character;
			std::array<FLearnt, 6> Learnt;
		};

		constexpr std::array<FSpellsOf, 5> Learning{{
			{0x06, {{{4, 1}, {5, 11}, {3, 16}, {6, 23}, {1, 29}, {7, 35}}}},
			{0x16, {{{4, 1}, {2, 6}, {1, 11}, {5, 17}, {3, 25}, {6, 30}}}},
			{0x1F, {{{8, 1}, {1, 10}, {5, 15}, {3, 19}, {2, 25}, {6, 30}}}},
			{0x37, {{{5, 1}, {3, 9}, {1, 13}, {2, 20}, {4, 27}, {6, 35}}}},
			{0x42, {{{4, 1}, {1, 12}, {3, 17}, {5, 22}, {2, 28}, {6, 35}}}},
		}};

		constexpr std::array<uint8, 4> LookingFirst{0x06, 0x16, 0x5B, 0x5F};

		/** What is heard as the ring opens, as a spell is taken, and as it is left. */
		constexpr int32 SoundOpens = 0x152, SoundTakes = 0x14E, SoundLeaves = 0x14F;
		/** The arrows go on to the next spell held from this step on, then every so many. */
		constexpr int32 RepeatsFrom = 15, RepeatsEvery = 4;

		void Play(IClassicSounds* Sounds, int32 Number)
		{
			if (Sounds != nullptr) { Sounds->Play(Number); }
		}
	}

	const FClassicSpellRecord* FindClassicSpell(int32 Number)
	{
		return 0 <= Number && Number < ClassicSpell::Count ? &Spells[static_cast<std::size_t>(Number)] : nullptr;
	}

	std::vector<int32> ClassicSpellsOf(uint8 Character, int32 Level)
	{
		std::vector<int32> Had;
		for (const FSpellsOf& Each : Learning)
		{
			if (Each.Character != Character) { continue; }
			for (const FLearnt& Spell : Each.Learnt)
			{
				if (Level + 1 < Spell.From) { break; }
				Had.push_back(Spell.Spell);
			}
		}
		return Had;
	}

	bool ClassicSpellsLookFirst(uint8 Character) { return std::ranges::find(LookingFirst, Character) != LookingFirst.end(); }

	void FClassicSpellRing::Open(std::vector<int32> Spells, IClassicSounds* Sounds)
	{
		Shown = std::move(Spells);
		At = 0;
		Chosen = Shown.empty() ? ClassicSpell::None : Shown.front();
		Counted = 0;
		Turn = FirstTurn;
		bListens = false;
		State = EState::Opens;
		Play(Sounds, SoundOpens);
	}

	void FClassicSpellRing::Step(const FHers& Of)
	{
		if (State == EState::Chooses) { Choose(Of); }
		Shows = {State, Counted, Turn};
		// The spells turn on in each step they are seen, from the opening's tenth, until they stand.
		const auto TurnOn = [this]
		{
			if (LastTurn <= Turn) { return; }
			Turn += TurnsBy;
			if (LastTurn < Turn)
			{
				Turn = LastTurn;
				bListens = true;
			}
		};
		switch (State)
		{
			case EState::Opens:
			{
				const int32 Was = Counted;
				if (Counted == OpensFor)
				{
					Counted = 0;
					State = EState::Chooses;
				}
				else { ++Counted; }
				if (ShowsFrom <= Was) { TurnOn(); }
				break;
			}
			case EState::Chooses: TurnOn(); break;
			case EState::Closes:
				if (Counted == ClosesFor)
				{
					Counted = 0;
					State = EState::Shut;
				}
				else { ++Counted; }
				break;
			default: break;
		}
	}

	void FClassicSpellRing::Choose(const FHers& Of)
	{
		const int32 Count = static_cast<int32>(Shown.size());
		if (bListens)
		{
			if (Of.Pad.Repeats(EClassicButton::Right, RepeatsFrom, RepeatsEvery) || Of.Pad.Repeats(EClassicButton::Down, RepeatsFrom, RepeatsEvery))
			{
				At = Count <= At + 1 ? 0 : At + 1;
			}
			else if (Of.Pad.Repeats(EClassicButton::Left, RepeatsFrom, RepeatsEvery) || Of.Pad.Repeats(EClassicButton::Up, RepeatsFrom, RepeatsEvery))
			{
				At = (0 < At ? At : Count) - 1;
			}
		}
		Chosen = 0 <= At && At < Count ? Shown[static_cast<std::size_t>(At)] : ClassicSpell::None;
		if (Of.Pad.Pressed(EClassicButton::Ring) || Of.Pad.Pressed(EClassicButton::Cancel))
		{
			Play(Of.Sounds, SoundLeaves);
			At = -1;
			Chosen = ClassicSpell::None;
			State = EState::Closes;
			return;
		}
		if (!Of.Pad.Pressed(EClassicButton::Take)) { return; }
		Play(Of.Sounds, SoundTakes);
		const FClassicSpellRecord* Spell = FindClassicSpell(Chosen);
		if (Spell == nullptr || Of.CanPay < Spell->Cost) { return; }
		State = EState::Closes;
	}
}
