#pragma once

#include "Simulation/Enemies/MageBase.h"

namespace Psypher
{
	/**
	 * The mages (type 79): the mage (variant 0) and the sorsal (variant 1), each in a body of its own. A mage keeps to
	 * the ground and to its distance: it teleports beside its target or away from it, guards, and casts its spells
	 * through the enemies' cast sequence; the mage its firebolts, the sorsal its firebolts, icebolts and swords. After
	 * a guard the sorsal teleports beside its target, and up from a down away from where it lay.
	 */
	class FMage final : public FMageBase
	{
	public:
		PSYPHERCORE_API FMage(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant = 0);

		/** The game's files of its body's animations: the mage's, the sorsal's (variant 1). */
		static constexpr std::string_view BodyFile = "Character/REHD_Mage.mbs";
		static constexpr std::string_view SorsalBodyFile = "Character/REHD_Sorsal.mbs";
		static constexpr int32 Sorsal = 1;
		static constexpr int32 Type = 79;

	protected:
		bool CastSpell(uint32 Level, int32 Spell) override;
		int32 IdleChoiceFrames(uint16 Ended) const override;
		/** Only the sorsal teleports after it is struck. */
		bool TeleportsAfterStruck() const override { return Variant == Sorsal; }
		int32 ChooseOnGround(const FTargetMeasure& Of, uint16 Ended) override;
		int32 ChantFrames(int32 Spell) const override;
	};
}
