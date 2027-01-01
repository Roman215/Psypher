#pragma once

#include "Simulation/Classic/ClassicCharacter.h"
#include "Simulation/Classic/ClassicItems.h"

#include <array>

namespace Psypher::Simulation
{
	class FClassicFruit;

	/** What grows of a seed. It draws phozons in, as many as each of its stages asks for, and goes from one to the next until it bears. */
	class PSYPHERCORE_API FClassicTree final : public FClassicCharacter
	{
	public:
		/** The seven there are, as their seeds are numbered. */
		enum ESort : uint8 { Napple, Barometz, Muggle, Grape, Mulberry, Rosemile, Ruewort };
		/** No more than this many at once. */
		static constexpr std::ptrdiff_t Most = 8;

		static FClassicTree& Plant(FClassicWorld& World, const FClassicFlags& Flags, ESort Sort, const FPoint& At);
		/** Whether there is room for what would grow of a seed. */
		static bool MayPlant(const FClassicWorld& World, const FClassicCarried& Seed);
		static ESort SortOf(const FClassicCarried& Seed) { return static_cast<ESort>(Seed.Number - FClassicCarried::FirstSeed); }

		FClassicTree(FClassicWorld& InWorld, const FClassicFlags& InFlags, ESort InSort);

		bool IsTree() const override { return true; }
		void TakePhozon(const FPoint& At) override;
		/** A blow met one of its fruits. */
		void LosesFruit(const FClassicFruit& Which);
		/** A mist feeds it: it has as many phozons as all it does now asks for, and a napple tree those of both napples besides. */
		void IsFed();

	private:
		static constexpr std::size_t Places = 2;
		/** What hangs at each of its two places. */
		enum class EHangs : uint8 { Nothing, Bud, Ripe };
		/** What falls off it: a fruit, a lamb, or what has hung there too long. */
		enum class EFalls : uint8 { Nothing, Napple, Lamb, Muggle, Grape, Mulberry, Ruewort, WitheredNapple, RottenMuggle, BadGrape, OverripeMulberry };

		void Do() override;
		void Prepare(bool bHeld) override;

		std::size_t Stage() const { return Beat() / 2u; }
		bool GrowsOn() const { return (Beat() & 1) != 0; }
		bool IsLastStage() const;
		/** It shows a stage until that has lasted long enough and the phozons for it are there; then how the next comes of it. */
		void Waits();
		void Grows();
		/** Nothing hangs on it any more for which it would stay as it is. */
		bool IsPicked() const;
		using FClassicCharacter::Bears;
		void Bears();
		/** All that still hangs falls, spoilt. */
		void ShedsAll();
		void TendsNapples();
		void DropsNapples();
		void LetsPhozonsGo();
		/** The phozons asked for by its first stages, so many; by all that it does now; and by a number of its napples. */
		int32 AskedBy(std::size_t Stages) const;
		int32 AskedNow() const;
		static int32 AskedByNapples(int32 Count);
		/** Where what hangs at one of its places is, if its drawing has it. */
		std::optional<FPoint> PlaceOf(std::size_t Which) const;
		void ShowsFruits();
		void LetsFall();

		ESort Sort;
		std::array<FClassicFruit*, Places> Fruits{};
		std::array<EHangs, Places> Hanging{};
		std::array<EFalls, Places> Falling{};
		int32 Taken = 0;
		/** The napples it has borne, and the steps until it looks after the next. */
		int32 Ripened = 0;
		int32 UntilNext = 0;
		/** The phozons a rosemile has let go. */
		int32 Given = 0;
	};
}
