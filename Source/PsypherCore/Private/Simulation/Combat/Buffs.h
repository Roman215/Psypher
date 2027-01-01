#pragma once

#include "Simulation/Combat/AttachedEffects.h"

namespace Psypher
{
	/**
	 * A blessing on the player that holds through her next attack's sequence (the guards' and a meal's, by kind): it
	 * waits for her to strike, then lasts while she stays in that action and her combos' counts do not fall back; its
	 * time runs out first otherwise, but stands still while food is laid out for her to eat in turn (and, with the port's
	 * fix, during any meal). Its strength is its first value, which the damage reads.
	 */
	class FStrikeBuff final : public FAttachedEffect
	{
	public:
		FStrikeBuff(FRefinedObject& Owner, int32 Kind) : FAttachedEffect(Owner, Kind) {}

		/** A shot she looses carries it on: it holds through this action, unless it holds already. */
		void Carried();

	protected:
		void Step() override;
		void CountDown() override;

	private:
		/** 0 waiting for her strike, 1 holding through its action. */
		int32 Phase = 0;
		uint16 HeldAction = 0;
		/** Her ground and air combos' counts, as last seen. */
		int32 GroundRepeats = -1, AirRepeats = -1;
	};

	/**
	 * A blessing of an item's or a skill's that runs as many seconds as one of its values gives (which one by its kind),
	 * whatever time it is made with.
	 */
	class FTimedBlessing final : public FAttachedEffect
	{
	public:
		/** The value that gives a kind's seconds, or -1 for a kind made with its time. */
		static int32 SecondsValue(int32 Kind);

		FTimedBlessing(FRefinedObject& Owner, int32 Kind) : FAttachedEffect(Owner, Kind), Seconds(SecondsValue(Kind)) {}

		void Begin() override
		{
			Remaining = static_cast<float>(static_cast<int32>(Values[static_cast<std::size_t>(Seconds)] * 60.0f));
		}

	private:
		int32 Seconds;
	};

	/** The accessories' rise from a fall: how many of their bonuses may still raise her (the player's rule uses it). */
	class FReviveEffect final : public FAttachedEffect
	{
	public:
		explicit FReviveEffect(FRefinedObject& Owner) : FAttachedEffect(Owner, EffectKind::Revive) {}

		int32 Count = 0;
	};
}
