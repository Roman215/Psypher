#include "Simulation/Enemies/Mage.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Enemies/MageParameters.h"

namespace Psypher
{
	namespace
	{
		namespace Parameter = MageParameter;

		/** The chant's frames of a spell its class gives none. */
		constexpr int32 OtherChantFrames = 60;

		/** Its choice tables: ahead, the mage's and the sorsal's; behind, both's. Every weight 100, every share 100. */
		using FChoiceRow = FEnemyChoiceRow;
		constexpr std::array<std::array<int8, 4>, 3> Whole{{{100, 100, 100, 100}, {100, 100, 100, 100},
			{100, 100, 100, 100}}};
		constexpr FChoiceRow MageAhead[] = {{MageAction::Teleport, 100, Whole}, {MageAction::Firebolts, 100, Whole}};
		constexpr FChoiceRow SorsalAhead[] = {{MageAction::Teleport, 100, Whole}, {MageAction::Firebolts, 100, Whole},
			{MageAction::Icebolts, 100, Whole}, {MageAction::Swords, 100, Whole}, {MageAction::SwordsAhead, 100, Whole}};
		constexpr FChoiceRow Behind[] = {{ObjectAction::Turn, 100, Whole}, {MageAction::Teleport, 100, Whole}};
	}

	FMage::FMage(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FMageBase(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		Variant = InVariant;
		// The factory's set-up: its height within its spread.
		const float Spread = Parameters.Float(Parameter::FlyHeightSpread);
		Height = Parameters.Float(Parameter::FlyHeight) + Combat::RandomBetween(Random, -Spread, Spread);
	}

	int32 FMage::IdleChoiceFrames(uint16 /*Ended*/) const
	{
		return Parameters.Int(Variant == Sorsal ? Parameter::SorsalIdle : Parameter::MageIdle);
	}

	int32 FMage::ChooseOnGround(const FTargetMeasure& Of, uint16 /*Ended*/)
	{
		const int32 Chosen = Variant == Sorsal ? ChooseByTable(SorsalAhead, Behind, Of.bBehind, {0, 0, 0})
			: ChooseByTable(MageAhead, Behind, Of.bBehind, {0, Of.Range, 0});
		if (Chosen == MageAction::Teleport)
		{
			Point = TeleportPoint(Of.Place, false);
		}
		return Chosen;
	}

	int32 FMage::ChantFrames(int32 Number) const
	{
		if (Variant != Sorsal)
		{
			return Number == MageSpell::Firebolts ? Parameters.Int(Parameter::MageFireChant) : OtherChantFrames;
		}
		switch (Number)
		{
		case MageSpell::Firebolts:
			return Parameters.Int(Parameter::SorsalFireChant);
		case MageSpell::Icebolts:
			return Parameters.Int(Parameter::SorsalIceChant);
		case MageSpell::Swords:
		case MageSpell::SwordsAhead:
			return Parameters.Int(Parameter::SwordChant);
		default:
			return OtherChantFrames;
		}
	}

	bool FMage::CastSpell(uint32 Level, int32 Number)
	{
		// The sorsal's bolts are its own; the rest are the family's.
		if (Variant == Sorsal && Number == MageSpell::Firebolts)
		{
			return Bolts(Level, MageShot::Firebolt, Parameters.Int(Parameter::SorsalFireFrames),
				Parameters.Int(Parameter::SorsalFirePairs), Parameters.Int(Parameter::SorsalFireAngle));
		}
		if (Variant == Sorsal && Number == MageSpell::Icebolts)
		{
			return Bolts(Level, MageShot::Icebolt, Parameters.Int(Parameter::SorsalIceFrames),
				Parameters.Int(Parameter::SorsalIcePairs), Parameters.Int(Parameter::SorsalIceAngle));
		}
		return FMageBase::CastSpell(Level, Number);
	}
}
