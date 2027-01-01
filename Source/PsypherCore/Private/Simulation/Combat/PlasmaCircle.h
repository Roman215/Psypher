#pragma once

#include "Simulation/Combat/AttachedEffects.h"
#include "Simulation/TaskSequence.h"

#include <array>

namespace Psypher
{
	/**
	 * A circle of sparks (Cornelius's plasma circle, and two potions'): sparks loosed into three places of a ring above
	 * its owner, which turns about it as it lasts; a place left empty by a spark that struck is filled anew while its
	 * count of sparks lasts. Once the count and its sparks are spent, its time is out or a newer circle supersedes it,
	 * every spark strikes out, and it ends with the last of them.
	 */
	class FPlasmaCircle final : public FAttachedEffect
	{
	public:
		FPlasmaCircle(FRefinedObject& Owner, int32 Kind);

		/**
		 * Its sparks and its time by its kind: Cornelius's its first value's count (none below 0) for its time as given;
		 * the potions' at their first value's share of power, three for its second value's seconds, or its second
		 * value's count (none below 0) for as long as they last.
		 */
		void Begin() override;
		/** A store: its sparks left of those it was made with. */
		float ShareLeft() const override;
		/** The sparks it still has, those about its owner among them; and those it may still loose set. */
		int32 SparksLeft() const;
		void SetSparksLeft(int32 Left) { Count = Left; }
		/** Those that stand about its owner are gone, with no strike. */
		void LetSparksGo();
		void Forget(const FRefinedObject& Gone) override;
		void Supersede() override { bSuperseded = true; }
		/**
		 * A store of sparks takes a strike on its owner that hurts, unless the attack goes through shields or it took one
		 * within its last ten frames: its first spark lands and is let go, answering an enemy striker (a shot's owner near
		 * the spark in its shot's place) with its own freezing strike.
		 */
		void Shield(FHitRecord& Hit) override;

	protected:
		/** Its sequence: its sparks loosed and kept in their places, then struck out. */
		void Step() override;
		/** Its sparks kept in their places, fading. */
		void Hold() override;
		/** Its sparks end with it, at once. */
		void Ending() override;

	private:
		/** One run of its sequence's body; false once it has ended. */
		bool Run();
		/** Each place's spark loosed when the place is empty (one less of its count), each kept one turned its owner's way;
		 * then, with none left to loose or keep, out of time or superseded, its sparks struck out. */
		void Loose();
		/** Each spark set in its place of the ring about its owner, turned with its age, facing its owner's way. */
		void Orbit();
		/** Each spark's alpha moved by a step, held within its range. */
		void Fade(int32 Step);
		/** Each spark made to strike out and let go. */
		void StrikeOut();

		FTaskSequence Sequence;
		/** The kind of shot it looses. */
		int32 SparkKind = 0x57;
		/** The sparks it may still loose. */
		int32 Count = 0;
		/** A store: the sparks it was made with. */
		int32 Stored = 1;
		/** The power its sparks strike at in place of their attack's (none: their attack's). */
		float SparkPower = 0.0f;
		/** A store's frames before it shields again. */
		int32 ShieldWait = 0;
		/** A newer circle has superseded it. */
		bool bSuperseded = false;
		/** Its three places' sparks. */
		std::array<FRefinedShot*, 3> Sparks{};
	};
}
