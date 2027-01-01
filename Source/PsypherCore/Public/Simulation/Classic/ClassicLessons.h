#pragma once

#include "Simulation/Classic/ClassicItems.h"

#include <array>
#include <bitset>

namespace Psypher::Simulation
{
	class FClassicActor;

	/** What the lessons teach, by the numbers she passes them with. */
	namespace ClassicLesson
	{
		constexpr int32 FirstLeap = 0x00, SecondLeap = 0x01, TakesUp = 0x02, Strikes = 0x03, StrikesUp = 0x04, LifeGrows = 0x05,
			StrikesLow = 0x06, StrengthGrows = 0x08, Mixes = 0x09, OpensRing = 0x0A, LastBlow = 0x0C, Guards = 0x0D, TakesWing = 0x0E, Soars = 0x0F,
			Dives = 0x10, WhirlsDown = 0x11, Flies = 0x12, ShootsFive = 0x13, Reloads = 0x14, LandsFromFlight = 0x15, Shoots = 0x16,
			ShootsDown = 0x18, Rages = 0x19, Swings = 0x1A, StrikesOnward = 0x1B, StrikesStanding = 0x1C,
			LetsChainOut = 0x1D, TakesThing = 0x2B, Casts = 0x33, Plants = 0x34, DigsOut = 0x3B, StrikesDugOut = 0x3C;
	}

	/** What may be held back, by the numbers the lessons and the scripts hold it back with. */
	namespace ClassicHeld
	{
		constexpr int32 Leap = 0x00, Pause = 0x01, Doors = 0x05, Radar = 0x09, Clock = 0x0C, ZoneMap = 0x0E, DrawsIn = 0x0F, Mandragora = 0x11, Strike = 0x12;
	}

	/** How often each thing is held back: every hold is let go by one of its own. */
	class FClassicHolds
	{
	public:
		/** One hold more, or one less. */
		PSYPHERCORE_API void HoldBack(int32 Number);
		PSYPHERCORE_API void LetGo(int32 Number);
		bool IsHeldBack(int32 Number) const { return 0 <= Number && static_cast<std::size_t>(Number) < Count && Held[static_cast<std::size_t>(Number)] != 0; }

	private:
		static constexpr std::size_t Count = 0x14;

		std::array<uint8, Count> Held{};
	};

	/** The parts of the interface that may be barred, by their numbers. */
	namespace ClassicPiece
	{
		constexpr int32 Lessons = 0x00, Pause = 0x03, Stats = 0x14, Bag = 0x17, Board = 0x18, Tips = 0x1C;
	}

	/**
	 * The lessons a script gives her: the one it waits for until she has done it, and what they bar her from meanwhile. What is
	 * held back and the interface's parts are counted, so that each hold is let go by one of its own; the things in her ring and
	 * the phials are barred all but one, and the ways of using things one by one.
	 */
	class FClassicLessons
	{
	public:
		/** The lessons are given: no blow fells her, nothing ails anyone more than it did, no hint is new, the phozons do not fade
		 * and the easy game lets no more go. */
		bool bOn = false;

		/** A lesson waited for from now on; and whether she has done it. */
		void Wait(int32 Number)
		{
			Waited = Number;
			State = EState::Waits;
		}
		bool IsDone() const { return State == EState::Done; }
		bool Waits(int32 Number) const { return State == EState::Waits && Waited == Number; }
		/** She has done what a lesson teaches: the one waited for is over. */
		void Pass(int32 Number)
		{
			if (Waits(Number)) { State = EState::Done; }
		}
		/** She has taken something up: what a lesson let fall before her, or anything while none lies there. */
		PSYPHERCORE_API void Took(const FClassicActor& Thing);

		/** The thing a lesson let fall before her, until she takes it (none: null). */
		const FClassicActor* Dropped = nullptr;

		/** One hold more, or one less. */
		void HoldBack(int32 Number) { Held.HoldBack(Number); }
		void LetGo(int32 Number) { Held.LetGo(Number); }
		bool IsHeldBack(int32 Number) const { return Held.IsHeldBack(Number); }
		PSYPHERCORE_API void BarPiece(int32 Number);
		PSYPHERCORE_API void FreePiece(int32 Number);
		bool IsPieceBarred(int32 Number) const { return Counted(Pieces, Number); }
		bool BarsPause() const { return IsHeldBack(ClassicHeld::Pause) || IsPieceBarred(ClassicPiece::Pause); }

		/** Of the phials, only those of one number are free; and whether those of one are barred. */
		PSYPHERCORE_API void FreeOnlyPhials(int32 Number);
		bool IsPhialBarred(int32 Number) const { return 0 <= Number && static_cast<std::size_t>(Number) < Phials.size() && Phials[static_cast<std::size_t>(Number)]; }
		bool BarsPhials() const { return Phials.any(); }
		/** Of the things in her ring, only one kind is free; or all are. */
		PSYPHERCORE_API void FreeOnly(uint16 Item);
		void FreeAll() { Things.reset(); }
		bool BarsThings() const { return Things.any(); }
		/** A thing barred: a phial by its number, else by its kind. */
		PSYPHERCORE_API bool IsBarred(const FClassicCarried& What) const;
		/** A way of using things the ring refuses, or no longer. */
		void BarUse(EClassicUse How, bool bBarred) { Uses.set(static_cast<std::size_t>(How), bBarred); }
		bool IsUseBarred(EClassicUse How) const { return Uses[static_cast<std::size_t>(How)]; }

	private:
		enum class EState : uint8 { Idle, Waits, Done };
		static constexpr std::size_t PieceCount = 0x20;

		template <std::size_t Count>
		static bool Counted(const std::array<uint8, Count>& Of, int32 Number)
		{
			return 0 <= Number && static_cast<std::size_t>(Number) < Count && Of[static_cast<std::size_t>(Number)] != 0;
		}

		int32 Waited = -1;
		EState State = EState::Idle;
		FClassicHolds Held;
		std::array<uint8, PieceCount> Pieces{};
		std::bitset<128> Phials;
		std::bitset<256> Things;
		std::bitset<16> Uses;
	};
}
