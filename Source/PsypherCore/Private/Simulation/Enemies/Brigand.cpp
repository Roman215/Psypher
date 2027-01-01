#include "Simulation/Enemies/Brigand.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Combat/CombatTables.h"
#include "Simulation/Combat/HitRecord.h"
#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Enemies/BrigandParameters.h"
#include "Simulation/Enemies/ValkyrieCarrier.h"
#include "Simulation/Objects/ActorQuery.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Objects/StagePlaces.h"
#include "Simulation/Shots/RefinedShot.h"

#include <algorithm>

namespace Psypher
{
	using namespace ObjectFlags;
	namespace Parameter = BrigandParameter;

	namespace
	{
		/** Its zones (boxes about its body, turned with it): close ahead, close behind, and further ahead and
		 * higher. */
		constexpr std::array<float, 4> Zones[] = {
			{50.0f, -200.0f, 500.0f, 0.0f},
			{-500.0f, -200.0f, -50.0f, 0.0f},
			{200.0f, -290.0f, 500.0f, 0.0f},
		};

		/** No strike shakes it this frame (its shields held). */
		constexpr uint32 Unshaken = 1u << 8;
		/** Its tracks drawing its shields: the first's mark, the rest following it. */
		constexpr uint8 ShieldTrackMark = 4;
		/** The box marking a shield's place on its body. */
		constexpr uint32 ShieldBox = 5;
		/** The spark raised at each shield it holds as a strike lands. */
		constexpr int32 ShieldSpark = 0x95;
		/** The way a knocked-off shield flies: back from its facing and up. */
		constexpr float ShieldFlightUp = -1.0f;
		/** The share of its most liqueur under which it calls for a pot and would take one. */
		constexpr float PotBelowShare = 0.8f;
		/** How far behind it the pot is handed over, and how far a carrier is made beyond the view's reach. */
		constexpr float PotBehind = 230.0f;
		constexpr float CarrierSpread = 100.0f;
		/** A strike's spark that does not ring on its shields. */
		constexpr int32 UnringingSpark = 2;
	}

	FBrigand::FBrigand(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FRefinedEnemy(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		Variant = InVariant;
		// Its liqueur full, sober, a while before it may drink; its four shields held, theirs not yet to be called
		// back.
		Liqueur = Parameters.Float(Parameter::MostLiqueur);
		DrinkWait = Parameters.Int(Parameter::DrinkWait);
		Flags = ~(DrunkBit | CallsShieldsBit);
		Body.Motion.ContactFlags |= Contact::MovesByPose;
		// The factory's set-up: its height within a spread of none.
		Height = 100.0f + Combat::RandomBetween(Random, -0.0f, 0.0f);
	}

	int32 FBrigand::ShieldsHeld() const
	{
		int32 Count = 0;
		for (int32 Index = 0; Index < ShieldCount; ++Index)
		{
			Count += HoldsShield(Index) ? 1 : 0;
		}
		return Count;
	}

	bool FBrigand::Wants(int32 CarrierVariant) const
	{
		if (Drunk() || Action() == BrigandAction::SoberUp)
		{
			return false;
		}
		if (CarrierVariant == FValkyrieCarrier::ShieldVariant)
		{
			return ShieldsHeld() <= 3;
		}
		if (CarrierVariant == FValkyrieCarrier::PotVariant)
		{
			return Liqueur / Parameters.Float(Parameter::MostLiqueur) < PotBelowShare;
		}
		return true;
	}

	bool FBrigand::ReadyFor(int32 CarrierVariant) const
	{
		if (Drunk() || !Grounded() || 0.0f < std::fabs(VelocityX))
		{
			return false;
		}
		if (CarrierVariant == FValkyrieCarrier::ShieldVariant)
		{
			return Action() == BrigandAction::AwaitShield && FreezeLevel() < 2;
		}
		if (CarrierVariant == FValkyrieCarrier::PotVariant)
		{
			return Action() == BrigandAction::AwaitPot;
		}
		return true;
	}

	std::array<float, 2> FBrigand::HandOverPoint(int32 CarrierVariant, int32 ShieldIndex) const
	{
		const auto& Own = Body.Motion.Position;
		if (CarrierVariant == FValkyrieCarrier::ShieldVariant)
		{
			// Across, the shield's place on its body; its own height.
			const std::array<float, 2> Place = BoxCorner(ShieldBox, 0, static_cast<uint32>(ShieldIndex)).value_or(
				std::array<float, 2>{});
			return {Place[0], Own[1]};
		}
		if (CarrierVariant == FValkyrieCarrier::PotVariant)
		{
			return {Own[0] - FacingX * PotBehind, Own[1]};
		}
		return Own;
	}

	void FBrigand::TakePot()
	{
		const float Most = Parameters.Float(Parameter::MostLiqueur);
		Liqueur = std::clamp(Liqueur + Parameters.Float(Parameter::PotShare) * Most, 0.0f, Most);
		PotWait = Parameters.Int(Parameter::PotWait);
	}

	bool FBrigand::TakeShield(int32 Index)
	{
		if (Index < 0 || ShieldCount <= Index || HoldsShield(Index))
		{
			return false;
		}
		Flags |= 1u << (Index + 1);
		return true;
	}

	void FBrigand::DropShield(std::array<float, 2> Place)
	{
		// The shield a felled carrier brought, falling where it was.
		constexpr std::array<float, 2> Way{std::bit_cast<float>(0x408AF4BCu), std::bit_cast<float>(0xC1C4F41Fu)};
		LaunchShot(BrigandShot::Shield, Place, Way);
	}

	void FBrigand::HoldStillForHandOver()
	{
		constexpr uint32 Unholdable = 1u << 0;
		ObjectFlags[1] |= Unholdable | Object1::Weightless | Object1::RefusesStagger | Object1::RefusesDown;
	}

	int32 FBrigand::MapAnimation(int32 Request)
	{
		const bool bDrunk = Drunk();
		switch (Request)
		{
		case 10000: return bDrunk ? 0x3C : 0;
		case 10001: return bDrunk ? -1 : 0x6B;
		case 10002: return 3;
		case 10003: return 2;
		case 10004: return 4;
		case 10005: return 5;
		case 10006: return 6;
		case 10016: return bDrunk ? 0x3E : 0x26;
		case 10017: return bDrunk ? 0x3F : 0x27;
		case 10018: return bDrunk ? 0x40 : 0x28;
		case 10019: return bDrunk ? 0x44 : 0x2B;
		case 10020: return bDrunk ? 0x42 : 0x29;
		case 10021: return 0x6F;
		case 10028: return 0x70;
		case 10029: return 0x71;
		case 10030: return BodySprite.Animation == 0x70 ? 0x73 : 0x72;
		case 10049: return 0x6A;
		case 10052:
		case 10055: return 0x2C;
		case 10053:
		case 10056: return 0x2D;
		case 10054:
		case 10057: return 0x2E;
		case 10058: return 0x6C;
		case 10059: return 0x6D;
		case 10060: return 0x6E;
		case 10061: return 0x74;
		case 10062: return bDrunk ? 0x3D : 1;
		default: return -1;
		}
	}

	std::array<float, 4> FBrigand::Ranges() const
	{
		return {Parameters.Float(Parameter::RangeNearest), Parameters.Float(Parameter::RangeShort),
			Parameters.Float(Parameter::RangeMiddle), Parameters.Float(Parameter::RangeLong)};
	}

	const std::array<float, 4>* FBrigand::Zone(int32 Index) const
	{
		return 0 <= Index && Index < 3 ? &Zones[Index] : nullptr;
	}

	int32 FBrigand::IdleChoiceFrames(uint16 /*Ended*/) const
	{
		return Parameters.Int(Drunk() ? Parameter::DrunkIdleFrames : Parameter::IdleFrames);
	}

	bool FBrigand::MayChooseAfter(uint16 Number) const
	{
		using namespace BrigandAction;
		return FRefinedEnemy::MayChooseAfter(Number) || Number == BrigandAction::JumpAttack || Number == Drink
			|| Number == SoberUp || Number == AwaitPot || Number == AwaitShield;
	}

	void FBrigand::ClassBeforeStep()
	{
		// The force zones leave it where it is; its waits run down (its hammer's not while it throws it); while it
		// holds a shield no strike shakes or stops it; its carriers called every so often.
		ObjectFlags[1] |= Object1::Anchored;
		if (Action() != BrigandAction::ThrowHammer && 0 < HammerWait)
		{
			--HammerWait;
		}
		if (0 < DrunkFrames)
		{
			--DrunkFrames;
		}
		if (0 < DrinkWait)
		{
			--DrinkWait;
		}
		if (0 < ShieldsHeld())
		{
			ObjectFlags[1] |= Unshaken | Object1::Unstoppable;
		}
		if (0 < CallWait)
		{
			--CallWait;
		}
		if (0 < PotWait)
		{
			--PotWait;
		}
		if (0 < ShieldWait)
		{
			--ShieldWait;
		}
		if (CallWait == 0)
		{
			CallPot();
			CallShields();
			CallWait = Parameters.Int(Parameter::CallWait);
		}
	}

	float FBrigand::ClassDamage(float Value, const FHitRecord& /*Hit*/)
	{
		// Each shield it holds cuts a share of the damage (all of it, by the game's own share).
		const int32 Held = ShieldsHeld();
		if (Held <= 0)
		{
			return Value;
		}
		const float Cut = static_cast<float>(Held) * Parameters.Float(Parameter::ShieldCut);
		return (1.0f - (Cut < 0.0f ? 0.0f : std::min(1.0f, Cut))) * Value;
	}

	void FBrigand::HitFlashColour(FFlashColour& Colour) const
	{
		if (0 < ShieldsHeld())
		{
			Colour = FlashColour::Armoured;
		}
	}

	void FBrigand::AfterHit(FHitRecord& Hit)
	{
		FRefinedEnemy::AfterHit(Hit);
		if (Hit.Record == nullptr || Hit.Record->Spark() == UnringingSpark)
		{
			return;
		}
		// A spark at each shield it holds; what the strike's second gauge takes is counted toward knocking one off,
		// the first it holds once enough has struck.
		for (int32 Index = 0; Index < ShieldCount; ++Index)
		{
			const std::optional<std::array<float, 2>> Place = BoxCorner(ShieldBox, 0, static_cast<uint32>(Index));
			if (HoldsShield(Index) && Place)
			{
				if (FStageEffect* Spark = RaiseOwnEffect(ShieldSpark))
				{
					Spark->Place = *Place;
				}
			}
		}
		ShieldDamage += static_cast<int32>(static_cast<float>(Hit.Record->SecondStagger()));
		if (Parameters.Int(Parameter::ShieldBreak) < ShieldDamage)
		{
			for (int32 Index = 0; Index < ShieldCount; ++Index)
			{
				if (HoldsShield(Index))
				{
					LoseShield(Index);
					break;
				}
			}
			ShieldDamage = 0;
		}
	}

	bool FBrigand::LoseShield(int32 Index)
	{
		if (Index < 0 || ShieldCount <= Index || !HoldsShield(Index))
		{
			return false;
		}
		if (const std::optional<std::array<float, 2>> Place = BoxCorner(ShieldBox, 0, static_cast<uint32>(Index)))
		{
			LaunchShot(BrigandShot::Shield, *Place, {-FacingX, ShieldFlightUp});
		}
		Flags &= ~(1u << (Index + 1));
		// Its last gone, its carriers may bring them back after a first wait.
		if ((Flags & CallsShieldsBit) == 0 && ShieldsHeld() <= 0)
		{
			ShieldWait = Parameters.Int(Parameter::FirstShieldWait);
			Flags |= CallsShieldsBit;
		}
		return true;
	}

	bool FBrigand::CallPot()
	{
		if (PotWait != 0 || Drunk() || Action() == BrigandAction::SoberUp
			|| PotBelowShare <= Liqueur / Parameters.Float(Parameter::MostLiqueur) || Objects == nullptr)
		{
			return false;
		}
		const int32 Most = Parameters.Int(Parameter::MostPots);
		if (Objects->Count(FValkyrie::Type, FValkyrieCarrier::PotVariant)
				+ Objects->Count(FValkyrie::Type, FValkyrie::Leader)
			>= Most)
		{
			return false;
		}
		MakeCarrier(FValkyrieCarrier::PotVariant, 0);
		return true;
	}

	bool FBrigand::CallShields()
	{
		if ((Flags & CallsShieldsBit) == 0 || ShieldWait != 0 || Drunk() || Action() == BrigandAction::SoberUp
			|| ShieldCount <= ShieldsHeld() || Objects == nullptr)
		{
			return false;
		}
		// Only while no valkyrie of the plain form or the shields' is about (its most of them is read by nothing).
		if (0 < Objects->Count(FValkyrie::Type, FValkyrieCarrier::ShieldVariant) + Objects->Count(FValkyrie::Type, 0))
		{
			return false;
		}
		ShieldWait = Parameters.Int(Parameter::ShieldWait);
		for (int32 Index = 0; Index < ShieldCount; ++Index)
		{
			if (!HoldsShield(Index))
			{
				MakeCarrier(FValkyrieCarrier::ShieldVariant, Index);
			}
		}
		return true;
	}

	FValkyrieCarrier* FBrigand::MakeCarrier(int32 CarrierVariant, int32 ShieldIndex)
	{
		// Beyond the view's reach from it, within a spread across, at its height and facing its way.
		const FStageCameraLayout* Layout = StageLayout();
		const float Reach = Layout != nullptr ? Layout->StageReach : 0.0f;
		const float Spread = Combat::RandomBetween(Random, -CarrierSpread, CarrierSpread);
		const std::array<float, 2> Place{Spread + Body.Motion.Position[0] + Reach, Body.Motion.Position[1]};
		FRefinedEnemy* Made = Objects->MakeActor(FValkyrie::Type, CarrierVariant, *this, Place, FacingX);
		if (Made == nullptr)
		{
			return nullptr;
		}
		auto* Carrier = static_cast<FValkyrieCarrier*>(Made);
		Carrier->Serve(*this, ShieldIndex);
		return Carrier;
	}

	bool FBrigand::CarrierNear(int32 CarrierVariant) const
	{
		// A carrier of a kind near it on its side (one off the ground or beyond the view counts too).
		if (Objects == nullptr)
		{
			return false;
		}
		FActorQuery Query;
		Query.Source = this;
		Query.Radius = Parameters.Float(Parameter::SupportRange);
		Query.Side = EQuerySide::Friendly;
		Query.Type = FValkyrie::Type;
		Query.Variant = CarrierVariant;
		Query.Admits = FActorQuery::Airborne | FActorQuery::OffView;
		return Objects->Query(Query) != nullptr;
	}

	int32 FBrigand::CarrierAbout() const
	{
		if (CarrierNear(FValkyrieCarrier::PotVariant))
		{
			return BrigandAction::AwaitPot;
		}
		return CarrierNear(FValkyrieCarrier::ShieldVariant) ? BrigandAction::AwaitShield : -1;
	}

	bool FBrigand::ChooseAttacking()
	{
		if (Target == nullptr || !Target->CanBeTargeted())
		{
			return false;
		}
		const FTargetMeasure Measure = MeasureTarget(*Target);
		const auto Bounds = Ranges();
		const int32 Chosen = Drunk() ? ChooseDrunk(Measure) : ChooseSober(Measure);
		switch (Chosen)
		{
		case -1:
			return false;
		case ObjectAction::Walk:
		{
			// In to its short range from its nearest, to its middle range from its short one, else right up.
			const float Distance = Measure.Gap <= Bounds[0] ? Bounds[1] : (Measure.Gap <= Bounds[1] ? Bounds[2] : 0.0f);
			return OrderWalk(Distance, *Target, false);
		}
		case BrigandAction::Tackle:
			// To its short range beyond its target.
			Point = {Measure.Place[0] + Bounds[1] * Measure.Side, Measure.Place[1]};
			break;
		case BrigandAction::JumpAttack:
			if (Drunk())
			{
				Point = Measure.Place;
			}
			else if (Measure.Gap <= Bounds[2])
			{
				// Close: turned to it, it leaps back from it by its long range.
				FacingX = Measure.Side;
				Point = {Body.Motion.Position[0] - Bounds[3] * Measure.Side, Body.Motion.Position[1]};
			}
			else
			{
				Point = {Body.Motion.Position[0] + DistanceAcrossTo(Measure.Place[0]) * Measure.Side, Measure.Place[1]};
			}
			break;
		default:
			break;
		}
		Request(static_cast<uint16>(Chosen));
		return true;
	}

	int32 FBrigand::ChooseSober(const FTargetMeasure& Of)
	{
		using namespace BrigandAction;
		// A carrier by it first: it waits for what it brings.
		const int32 Carrier = CarrierAbout();
		if (0 <= Carrier)
		{
			return Carrier;
		}
		const auto Bounds = Ranges();
		const float Short = Bounds[1], Middle = Bounds[2], Long = Bounds[3];
		const float Far = Parameters.Float(Parameter::FarHeight), Limit = Parameters.Float(Parameter::LimitHeight);
		const float Most = Parameters.Float(Parameter::MostLiqueur);
		const auto Chance = [this](uint32 Percent)
		{
			return Random.Next() % 100u < Percent;
		};
		if (Of.bBehind)
		{
			if (Of.Gap < Short)
			{
				constexpr int32 Choices[] = {ObjectAction::Turn, CupSwing, Stamp, BrigandAction::JumpAttack};
				constexpr int32 Weights[] = {0x9999, 0x1999, 0x1999, 0x3333};
				return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
			}
			return ObjectAction::Turn;
		}
		// Its hammer, the more likely the more shields it holds; a drink; its liqueur thrown or breathed as fire.
		if (HammerWait == 0 && Of.Gap <= Long && Of.Height <= Limit
			&& Chance(static_cast<uint32>(ShieldsHeld() * 10 + 10)))
		{
			return ThrowHammer;
		}
		if (DrinkWait == 0 && Parameters.Float(Parameter::DrinkFromShare) <= Liqueur / Most && Chance(40))
		{
			return BrigandAction::Drink;
		}
		if (Part != 1 && Parameters.Float(Parameter::ThrowFromShare) * Most <= Liqueur && Of.Gap <= Middle
			&& Of.Height <= Far && Chance(30))
		{
			return ThrowLiqueur;
		}
		if (Parameters.Float(Parameter::FireFromShare) * Most <= Liqueur && Of.Gap <= Middle && Of.Height <= Far
			&& Chance(30))
		{
			return BrigandAction::FireBreath;
		}
		if (Of.Gap <= Short)
		{
			if (Of.Height <= Far)
			{
				constexpr int32 Choices[] = {Blow, Smash, Stamp, Catch, BrigandAction::JumpAttack};
				constexpr int32 Weights[] = {0x7FFF, 0x3333, 0x3333, 0x1999, 0x1999};
				return Combat::WeightedPick(Random, Choices, Weights, 0x11997);
			}
			if (Of.Height <= Limit)
			{
				constexpr int32 Choices[] = {BrigandAction::JumpAttack, ObjectAction::Dash};
				constexpr int32 Weights[] = {0xB332, 0x4CCC};
				return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
			}
			return -1;
		}
		if (Of.Gap <= Middle)
		{
			if (Of.Height <= Far)
			{
				constexpr int32 Choices[] = {Smash, Tackle, Stamp};
				constexpr int32 Weights[] = {0x6666, 0x7FFF, 0x1999};
				return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
			}
			return -1;
		}
		if (Of.Gap <= Long && Of.Height <= Far)
		{
			constexpr int32 Choices[] = {Tackle, BrigandAction::JumpAttack, ObjectAction::Walk};
			constexpr int32 Weights[] = {0x7FFF, 0x4CCC, 0x1999};
			return Combat::WeightedPick(Random, Choices, Weights, 0xE664);
		}
		return ObjectAction::Walk;
	}

	int32 FBrigand::ChooseDrunk(const FTargetMeasure& Of)
	{
		using namespace BrigandAction;
		// Its drunkenness worn off, it sits down sober.
		if (DrunkFrames == 0)
		{
			return SoberUp;
		}
		const auto Bounds = Ranges();
		const float Short = Bounds[1], Middle = Bounds[2];
		if (Of.bBehind)
		{
			if (Of.Gap < Short)
			{
				constexpr int32 Choices[] = {ObjectAction::Turn, BrigandAction::JumpAttack};
				constexpr int32 Weights[] = {0x6666, 0x9999};
				return Combat::WeightedPick(Random, Choices, Weights, 0xFFFF);
			}
			return ObjectAction::Turn;
		}
		if (Of.Gap < Short)
		{
			constexpr int32 Choices[] = {Stamp, Catch, BrigandAction::JumpAttack};
			constexpr int32 Weights[] = {0x7FFF, 0x4CCC, 0x3333};
			return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
		}
		if (Of.Gap < Middle)
		{
			constexpr int32 Choices[] = {Stamp, Tackle, BrigandAction::JumpAttack};
			constexpr int32 Weights[] = {0x1999, 0x4CCC, 0x9999};
			return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
		}
		constexpr int32 Choices[] = {BrigandAction::JumpAttack, Tackle};
		constexpr int32 Weights[] = {0x6666, 0x9999};
		return Combat::WeightedPick(Random, Choices, Weights, 0xFFFF);
	}

	void FBrigand::DressShot(int32 Kind, FShotLook& Look)
	{
		using namespace BrigandShot;
		// Its fire's look is drawn before it is dressed.
		const uint32 FireDraw = Kind == Fire ? Random.Next() : 0u;
		int32 Pose = -1;
		switch (Kind)
		{
		case SmashWave:
			// The common effects' wave, one of two by a draw.
			Look = FShotLook{};
			Look.Animations = Objects != nullptr ? Objects->EffectAnimations() : nullptr;
			Look.Poses[3] = static_cast<int32>(Random.Next() & 1u) + 0x35;
			return;
		case StampWave:
		case DrunkStampWave:
		case PressRowWave:
			Pose = 0x77;
			break;
		case Hammer:
			Look = FShotLook{};
			Look.Animations = &Animations;
			Look.Poses[3] = 0x75;
			Look.ReflectKind = TurnedHammer;
			Look.Bounce.Bounces = Parameters.Int(Parameter::HammerBounces);
			Look.Bounce.Across = Parameters.Float(Parameter::HammerBounceAcross);
			Look.Bounce.Up = Parameters.Float(Parameter::HammerBounceUp);
			return;
		case TurnedHammer:
			Pose = 0x75;
			break;
		case Fire:
			Pose = 0x79 + static_cast<int32>(FireDraw % 7u);
			break;
		case BrigandShot::Liqueur:
			Pose = 0x8D;
			break;
		case OtherLiqueur:
			Pose = 0x92;
			break;
		case Shield:
		{
			// A shield bounces twice, ringing as it does.
			constexpr int32 ShieldRing = 0x7ACE5;
			Look = FShotLook{};
			Look.Animations = &Animations;
			Look.Poses[3] = 0x76;
			Look.Bounce.Bounces = 2;
			Look.Bounce.Sound = ShieldRing;
			Look.Bounce.SoundLevel = 0x46;
			return;
		}
		case PressWave:
			Pose = 0x78;
			break;
		default:
			return;
		}
		Look = FShotLook{};
		Look.Animations = &Animations;
		Look.Poses[3] = Pose;
	}

	void FBrigand::DrawPass()
	{
		// The tracks of the shields it has lost hidden: the four from the first marked as a shield's (with none so
		// marked, the three after none).
		int32 First = -1;
		if (BodySprite.Set != nullptr)
		{
			for (std::size_t Track = 0; Track < BodySprite.Tracks.size(); ++Track)
			{
				const std::size_t Path = BodySprite.Tracks[Track].Sequence;
				if (Path < BodySprite.Set->Sequences.size() && BodySprite.Set->Sequences[Path].Mark == ShieldTrackMark)
				{
					First = static_cast<int32>(Track);
					break;
				}
			}
		}
		for (int32 Index = 0; Index < ShieldCount; ++Index)
		{
			const int32 Track = First + Index;
			if (0 <= Track && static_cast<std::size_t>(Track) < BodySprite.Tracks.size())
			{
				uint16& TrackFlags = BodySprite.Tracks[static_cast<std::size_t>(Track)].Flags;
				TrackFlags = static_cast<uint16>(HoldsShield(Index) ? TrackFlags & ~Simulation::SpriteTrackFlags::Hidden
					: TrackFlags | Simulation::SpriteTrackFlags::Hidden);
			}
		}
		FRefinedEnemy::DrawPass();
	}
}
