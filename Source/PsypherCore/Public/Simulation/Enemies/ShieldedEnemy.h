#pragma once

#include "Simulation/Enemies/RefinedEnemy.h"

namespace Psypher
{
	/**
	 * An enemy behind a shield: made with it raised, and while it is raised no strike lands on it but one made to pass
	 * or break it, bodies do not push it and the force zones leave it where it is. It lowers the shield by its pose
	 * (20011, its action 134) and raises it again by another (20010, its action 133) once the shield's rest is over; a
	 * strike that breaks the shield lowers it at once and starts that rest, and so does a light (a penitent's candle, the
	 * glow a burst leaves), in which the shield stays down.
	 */
	class FShieldedEnemy : public FRefinedEnemy
	{
	public:
		using FRefinedEnemy::FRefinedEnemy;

		bool CarriesShield() const override { return true; }
		bool ShieldRaised() const override { return bShieldRaised; }
		void ShieldBroken() override;
		void LightMet() override;

	protected:
		void ClassBeforeStep() override;
		void RaiseShieldAction() override;
		void LowerShieldAction() override;
		void Think() override;

		/** Its shield may be raised again: its rest is over (a class may hold it down besides). */
		virtual bool ShieldMayRise() const { return !bInLight && ShieldRest < 1; }
		/** A light has met its raised shield: what it was about stops. */
		bool ShieldInLight() const { return bShieldRaised && bInLight; }
		/** Its shield lowered at a level of an action: its pose played out, then lowered. True once lowered. */
		bool LowerShieldSteps(uint32 Level);
		/** Its shield raised at a level of an action, when it may be: its pose played out, then raised. True once
		 * raised, or at once when it may not be. */
		bool RaiseShieldSteps(uint32 Level);

	private:
		bool bShieldRaised = true;
		/** Frames before its shield may be raised again (-1: never lowered). */
		int32 ShieldRest = -1;
		/** The shield's rest begun anew. */
		void RestShield();
		/** It has met a light since it last thought; and the glow about it while its shield rests from one. */
		bool bInLight = false;
		std::weak_ptr<FStageEffect> LightGlow;
	};
}
