#include "Simulation/Enemies/SteelArmor.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Shots/RefinedShot.h"
#include "Simulation/StageCamera.h"

#include <algorithm>

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		/** STEELARMOR.*: each of the three's idle, paces and ranges in turn (the first's given), the third's idle alone,
		 * its dash back, its guarded step, its attacks' speeds and timings, its after-images, its heights. */
		namespace Parameter
		{
			constexpr std::size_t IdleTime = 0xE46, AloneIdleTime = 0xE49;
			constexpr std::size_t MoveSpeed = 0xE4A, MoveAcceleration = 0xE4D, MoveDeceleration = 0xE4E;
			constexpr std::size_t DashSpeed = 0xE4F, DashAcceleration = 0xE52, DashDeceleration = 0xE53;
			constexpr std::size_t DashFrom = 0xE54;
			constexpr std::size_t AvoidSpeed = 0xE57, AvoidDeceleration = 0xE58;
			constexpr std::size_t GuardMoveSpeed = 0xE59;
			constexpr std::size_t ThrustSpeed = 0xE5A, SwingSpeed = 0xE5D, SwingDeceleration = 0xE60;
			constexpr std::size_t StampSpeed = 0xE61, StampDeceleration = 0xE62;
			constexpr std::size_t BashRate = 0xE63, BashSpeed = 0xE64, BashDeceleration = 0xE65;
			constexpr std::size_t ComboStart = 0xE66, ComboRate = 0xE67, ComboCount = 0xE68;
			constexpr std::size_t RushStart = 0xE69, RushStartRate = 0xE6A, RushRate = 0xE6B, RushSpeed = 0xE6C;
			constexpr std::size_t RushCount = 0xE6D, RushImageEvery = 0xE6E, RushImageFrames = 0xE6F;
			constexpr std::size_t RushImageFade = 0xE70;
			constexpr std::size_t WaveStart = 0xE71, WaveKickBack = 0xE72, WaveKickBackDeceleration = 0xE73;
			constexpr std::size_t WaveScale = 0xE74;
			constexpr std::size_t SonicStart = 0xE75, SonicSpeed = 0xE76, SonicDeceleration = 0xE77;
			constexpr std::size_t SonicImageEvery = 0xE78, SonicImageFrames = 0xE79, SonicImageFade = 0xE7A;
			constexpr std::size_t UpperWaveStart = 0xE7B, PowerStampStart = 0xE7C;
			constexpr std::size_t RangeNearest = 0xE7D, RangeShort = 0xE7E, RangeMiddle = 0xE81, RangeLong = 0xE82;
			constexpr std::size_t FarHeight = 0xE83, LimitHeight = 0xE84;
		}

		/** Its attacks: the thrust (and its wave's), the run of thrusts' two, the rush's two, the swing, the upward swing
		 * (and its wave's), the sonic swing, the stamp, the power stamp, the shield bash. */
		constexpr int32 ThrustAttack = 0x5A0, ComboAttacks[] = {0x5A1, 0x5A2}, RushAttacks[] = {0x5A3, 0x5A4};
		constexpr int32 SwingAttack = 0x5A6, UpperAttack = 0x5A7, SonicAttack = 0x5A8, StampAttack = 0x5AA;
		constexpr int32 PowerStampAttack = 0x5AB, BashAttack = 0x5AD;
		/** Its readying pose and the pose it holds readied; its thrusts' three poses from the first; the thrust's
		 * strike and end; the sonic swing's and its end. */
		constexpr int32 ReadyPose = 0x52, ReadyHeld = 0x53, FirstThrust = 0x35, ThrustEnd = 0x38;
		constexpr int32 SonicPose = 0x3B, SonicEnd = 0x3C;
		/** The keyframe event a readied pose raises as it may strike (kind 9). */
		constexpr uint32 StrikeEvent = 1u << 5;
		/** The boxes its weapon's tip and its foot carry. */
		constexpr uint32 TipBox = 3, FootBox = 6;
		/** The common effects: the charge about its stamp, the light about the third alone. */
		constexpr int32 ChargeEffect = 0x1A2, LightEffect = 0x1E1;
		/** The after-image's colour. */
		constexpr uint32 ImageColour = 0xC0FF2020u;
		/** The sonic swing's quickening, its frames sent ahead. */
		constexpr float SonicRate = 0.3f;
		constexpr uint32 SonicFrames = 6;
		/** The frames the third's light plays on once it is felled. */
		constexpr int32 LightLingers = 15;

		/** Its animations by request (-1: none). */
		constexpr int32 Poses[][2] = {
			{10000, 1}, {10001, 0x1B}, {10002, 4}, {10003, 3}, {10004, 5}, {10005, 6}, {10007, 8}, {10008, 7},
			{10009, 9}, {10010, 0xA}, {10012, 0xE}, {10013, 0xD}, {10014, 0xF}, {10015, 0x10}, {10016, 0x28},
			{10017, 0x29}, {10018, 0x2A}, {10019, 0x2D}, {10020, 0x2B}, {10021, 0x1E}, {10022, 0x1F}, {10024, 0x20},
			{10025, 0x21}, {10026, 0x22}, {10028, 0x23}, {10029, 0x24}, {10031, 0x13}, {10032, 0x14}, {10033, 0x16},
			{10034, 0x15}, {10035, 0x17}, {10036, 0x18}, {10038, 0x19}, {10039, 0x1A}, {10046, 0x3A}, {10047, 0x3B},
			{10048, 0x3C}, {10050, 0x1C}, {10052, 0x2E}, {10053, 0x2F}, {10054, 0x30}, {10055, 0x2E}, {10056, 0x2F},
			{10057, 0x30}, {10058, 0x25}, {10059, 0x26}, {10060, 0x27}, {10061, 0x1C}, {10062, 2},
		};
	}

	FSteelArmor::FSteelArmor(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FRefinedEnemy(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		Variant = InVariant;
		// The factory's set-up: its height within a spread of none.
		Height = 100.0f + Combat::RandomBetween(Random, -0.0f, 0.0f);
	}

	int32 FSteelArmor::MapAnimation(int32 Request)
	{
		for (const auto& [Number, Animation] : Poses)
		{
			if (Number == Request)
			{
				return Animation;
			}
		}
		return -1;
	}

	uint16 FSteelArmor::HiddenParts() const
	{
		// The first draws its first part group alone, the others their second.
		return Variant == 0 ? 0xFFFE : (Variant < 3 ? 0xFFFD : 0);
	}

	float FSteelArmor::ByVariant(std::size_t First) const
	{
		return Parameters.Float(First + static_cast<std::size_t>(0 <= Variant && Variant <= 2 ? Variant : 0));
	}

	std::array<float, 4> FSteelArmor::Ranges() const
	{
		return {Parameters.Float(Parameter::RangeNearest), ByVariant(Parameter::RangeShort),
			Parameters.Float(Parameter::RangeMiddle), Parameters.Float(Parameter::RangeLong)};
	}

	FMoveSpeeds FSteelArmor::WalkSpeeds() const
	{
		return {ByVariant(Parameter::MoveSpeed), Parameters.Float(Parameter::MoveAcceleration),
			Parameters.Float(Parameter::MoveDeceleration)};
	}

	FMoveSpeeds FSteelArmor::RunSpeeds() const
	{
		return {ByVariant(Parameter::DashSpeed), Parameters.Float(Parameter::DashAcceleration),
			Parameters.Float(Parameter::DashDeceleration)};
	}

	float FSteelArmor::RunFrom() const
	{
		// The third alone runs from its nearest range on.
		return bAlone ? Ranges()[0] : ByVariant(Parameter::DashFrom);
	}

	int32 FSteelArmor::IdleChoiceFrames(uint16 /*Ended*/) const
	{
		return static_cast<int32>(bAlone ? Parameters.Float(Parameter::AloneIdleTime) : ByVariant(Parameter::IdleTime));
	}

	std::array<float, 2> FSteelArmor::DashSpeed() const
	{
		return {Parameters.Float(Parameter::AvoidSpeed), 0.0f};
	}

	std::array<float, 2> FSteelArmor::DashSlowing() const
	{
		return {Parameters.Float(Parameter::AvoidDeceleration), 0.0f};
	}

	bool FSteelArmor::MayChooseAfter(uint16 Number) const
	{
		return FRefinedEnemy::MayChooseAfter(Number) || Number == SteelArmorAction::GuardMove
			|| Number == SteelArmorAction::ShieldBash;
	}

	void FSteelArmor::DressShot(int32 Kind, FShotLook& Look)
	{
		const auto Common = [&]
		{
			Look = FShotLook{};
			Look.Animations = Objects != nullptr ? Objects->EffectAnimations() : nullptr;
		};
		switch (Kind)
		{
		case SteelArmorShot::PowerStamp:
			// One of two shocks, drawn.
			Common();
			Look.Poses[3] = static_cast<int32>(Random.Next() & 1u) + 0x2D;
			return;
		case SteelArmorShot::UpperSwingWave:
			// Its wave, its fading one of three, drawn.
			Common();
			Look.Poses[3] = 0x91;
			Look.Poses[4] = static_cast<int32>(Random.Next() % 3u) + 0x92;
			return;
		case SteelArmorShot::ThrustWave:
			Common();
			Look.Poses[2] = 0x8B;
			Look.Poses[3] = 0x8C;
			Look.Poses[4] = 0x8D;
			Look.Scale = {Parameters.Float(Parameter::WaveScale), Parameters.Float(Parameter::WaveScale)};
			return;
		default:
			return;
		}
	}

	void FSteelArmor::ClassSetUp()
	{
		FRefinedEnemy::ClassSetUp();
		// The third, on a looping stage, comes with four about it: the second's two its short range either side, the
		// first's two twice as far, all facing its way.
		if (Variant != 2 || Objects == nullptr)
		{
			return;
		}
		const FStageCameraLayout* Stage = StageLayout();
		if (Stage == nullptr || !Stage->Loop)
		{
			return;
		}
		bLeads = true;
		const float Short = Ranges()[1];
		const auto& Own = Body.Motion.Position;
		const std::array<float, 2> Places[] = {
			{Short * FacingX + Own[0], Own[1]},
			{Own[0] - Short * FacingX, Own[1]},
			{(Short + Short) * FacingX + Own[0], Own[1]},
			{Own[0] - FacingX * (Short + Short), Own[1]},
		};
		constexpr int32 Variants[] = {1, 1, 0, 0};
		for (std::size_t Index = 0; Index < std::size(Places); ++Index)
		{
			FRefinedEnemy* Companion = Objects->MakeActor(Type, Variants[Index], *this, Places[Index], FacingX);
			if (Companion != nullptr && std::find(Companions.begin(), Companions.end(), Companion) == Companions.end())
			{
				Companions.push_back(Companion);
			}
		}
	}

	void FSteelArmor::RunOwnTasks()
	{
		FRefinedEnemy::RunOwnTasks();
		// After its scripted mode, the four it came with that are left without hit points are struck off.
		if (bTasksHeld)
		{
			return;
		}
		std::erase_if(Companions, [](const FRefinedObject* Companion) { return Companion->HitPoints == 0; });
	}

	void FSteelArmor::Forget(const FRefinedObject& Gone)
	{
		FRefinedEnemy::Forget(Gone);
		std::erase(Companions, &Gone);
	}

	void FSteelArmor::Felled()
	{
		// The light about the third plays on a few frames, then fades.
		if (const std::shared_ptr<FStageEffect> Shown = Light.lock())
		{
			Shown->PlayFrames = LightLingers;
		}
	}

	int32 FSteelArmor::Choose(const FTargetMeasure& Of)
	{
		switch (Variant)
		{
		case 1:
			return ChooseSecond(Of);
		case 2:
			return ChooseThird(Of);
		default:
			return ChooseFirst(Of);
		}
	}

	int32 FSteelArmor::ChooseFirst(const FTargetMeasure& Of)
	{
		using namespace SteelArmorAction;
		if (Of.bBehind)
		{
			return ObjectAction::Turn;
		}
		if (Ranges()[1] < Of.Gap)
		{
			return ObjectAction::Walk;
		}
		// Within its short range: its thrust level with its target, its upward swing a little above; too high, nothing
		// or its guard.
		Combat::FWeightedChoices Choices;
		if (Of.Height <= Parameters.Float(Parameter::FarHeight))
		{
			Choices.Add(Thrust, 0xCCCC);
			Choices.Add(ObjectAction::Guard, 0x1999);
			Choices.Add(GuardMove, 0x1999);
		}
		else if (Of.Height <= Parameters.Float(Parameter::LimitHeight))
		{
			Choices.Add(UpperSwing, 0xB332);
			Choices.Add(ObjectAction::Guard, 0x1999);
			Choices.Add(GuardMove, 0x1999);
		}
		else
		{
			Choices.Add(-1, 0x6666);
			Choices.Add(ObjectAction::Guard, 0x4CCC);
			Choices.Add(GuardMove, 0x4CCC);
		}
		return Choices.Pick(Random);
	}

	int32 FSteelArmor::ChooseSecond(const FTargetMeasure& Of)
	{
		using namespace SteelArmorAction;
		const auto Bounds = Ranges();
		const float Far = Parameters.Float(Parameter::FarHeight), Limit = Parameters.Float(Parameter::LimitHeight);
		Combat::FWeightedChoices Choices;
		if (Of.bBehind)
		{
			// Close behind it and not far above, it may dash back or swing round; else it turns.
			if (!(Of.Gap <= Bounds[0] && Of.Height <= Far))
			{
				return ObjectAction::Turn;
			}
			Choices.Add(ObjectAction::Turn, 0x7FFF);
			Choices.Add(ObjectAction::Dash, 0x4CCC);
			Choices.Add(Swing, 0x3333);
			return Choices.Pick(Random);
		}
		if (Bounds[1] < Of.Gap)
		{
			return ObjectAction::Walk;
		}
		if (Of.Height <= Far)
		{
			Choices.Add(Thrust, 0x7FFF);
			Choices.Add(Swing, 0x7FFF);
			Choices.Add(Stamp, 0x7FFF);
			Choices.Add(ShieldBash, 0x3333);
			Choices.Add(ObjectAction::Guard, 0x1999);
		}
		else if (Of.Height <= Limit)
		{
			Choices.Add(UpperSwing, 0xB332);
			Choices.Add(ObjectAction::Guard, 0x1999);
			Choices.Add(ObjectAction::Dash, 0x1999);
		}
		else
		{
			Choices.Add(ObjectAction::Walk, 0xB332);
			Choices.Add(ObjectAction::Guard, 0x3333);
			Choices.Add(ObjectAction::Dash, 0x1999);
		}
		return Choices.Pick(Random);
	}

	int32 FSteelArmor::ChooseThird(const FTargetMeasure& Of)
	{
		using namespace SteelArmorAction;
		// The four it came with all felled (on a looping stage still), it fights on alone, the light about it.
		if (!bAlone)
		{
			const FStageCameraLayout* Stage = StageLayout();
			if (Stage != nullptr && Stage->Loop && bLeads && Companions.empty())
			{
				bAlone = true;
				Light.reset();
				if (FStageEffect* Raised = RaiseCommonEffect(LightEffect))
				{
					for (const std::shared_ptr<FStageEffect>& Made : Objects->Effects().All())
					{
						if (Made.get() == Raised)
						{
							Light = Made;
						}
					}
					Raised->AttachAtCentre(*this, true, -1);
				}
			}
		}
		if (bAlone)
		{
			return ChooseAlone(Of);
		}
		const auto Bounds = Ranges();
		const float Far = Parameters.Float(Parameter::FarHeight), Limit = Parameters.Float(Parameter::LimitHeight);
		Combat::FWeightedChoices Choices;
		if (Of.bBehind)
		{
			if (!(Of.Gap <= Bounds[0] && Of.Height <= Far))
			{
				return ObjectAction::Turn;
			}
			Choices.Add(ObjectAction::Turn, 0x7FFF);
			Choices.Add(ObjectAction::Dash, 0x3333);
			Choices.Add(Swing, 0x4CCC);
			return Choices.Pick(Random);
		}
		if (Of.Gap <= Bounds[1])
		{
			if (Of.Height <= Far)
			{
				Choices.Add(ThrustCombo, 0x7FFF);
				Choices.Add(Swing, 0x7FFF);
				Choices.Add(PowerStamp, 0x7FFF);
				Choices.Add(ShieldBash, 0x3333);
				Choices.Add(ObjectAction::Dash, 0x1999);
			}
			else if (Of.Height <= Limit)
			{
				Choices.Add(UpperSwing, 0xB332);
				Choices.Add(UpperSwingWave, 0x4CCC);
				Choices.Add(ObjectAction::Dash, 0x3333);
			}
			else
			{
				Choices.Add(ObjectAction::Walk, 0xB332);
				Choices.Add(ObjectAction::Guard, 0x3333);
				Choices.Add(ObjectAction::Dash, 0x1999);
			}
		}
		else if (Of.Gap <= Bounds[2])
		{
			if (Of.Height <= Far)
			{
				Choices.Add(ThrustWave, 0xCCCC);
				Choices.Add(Swing, 0x3333);
				Choices.Add(ObjectAction::Walk, 0x3333);
			}
			else if (Of.Height <= Limit)
			{
				Choices.Add(UpperSwingWave, 0xB332);
				Choices.Add(ObjectAction::Walk, 0x4CCC);
				Choices.Add(ObjectAction::Dash, 0x1999);
			}
			else
			{
				Choices.Add(ObjectAction::Walk, 0xB332);
				Choices.Add(ObjectAction::Guard, 0x3333);
				Choices.Add(GuardMove, 0x1999);
			}
		}
		else
		{
			if (!(Of.Gap <= Bounds[3] && Of.Height <= Far))
			{
				return ObjectAction::Walk;
			}
			Choices.Add(ThrustWave, 0xCCCC);
			Choices.Add(ObjectAction::Walk, 0x3333);
		}
		return Choices.Pick(Random);
	}

	int32 FSteelArmor::ChooseAlone(const FTargetMeasure& Of)
	{
		using namespace SteelArmorAction;
		const auto Bounds = Ranges();
		const float Far = Parameters.Float(Parameter::FarHeight), Limit = Parameters.Float(Parameter::LimitHeight);
		Combat::FWeightedChoices Choices;
		if (Of.bBehind)
		{
			if (!(Of.Gap <= Bounds[0] && Of.Height <= Far))
			{
				return ObjectAction::Turn;
			}
			Choices.Add(ObjectAction::Turn, 0x4CCC);
			Choices.Add(ObjectAction::Dash, 0x4CCC);
			Choices.Add(Swing, 0x4CCC);
			return Choices.Pick(Random);
		}
		if (Of.Gap <= Bounds[1])
		{
			if (Of.Height <= Far)
			{
				Choices.Add(ThrustCombo, 0x7FFF);
				Choices.Add(ThrustRush, 0x7FFF);
				Choices.Add(PowerStamp, 0x7FFF);
				Choices.Add(ShieldBash, 0x3333);
				Choices.Add(ObjectAction::Dash, 0x1999);
			}
			else if (Of.Height <= Limit)
			{
				Choices.Add(UpperSwing, 0x6666);
				Choices.Add(UpperSwingWave, 0x6666);
				Choices.Add(ObjectAction::Dash, 0x3333);
			}
			else
			{
				Choices.Add(ObjectAction::Walk, 0xB332);
				Choices.Add(ObjectAction::Dash, 0x4CCC);
			}
		}
		else if (Of.Gap <= Bounds[2])
		{
			if (Of.Height <= Far)
			{
				Choices.Add(ThrustWave, 0x7FFF);
				Choices.Add(SonicSwing, 0x7FFF);
				Choices.Add(ObjectAction::Walk, 0x3333);
			}
			else if (Of.Height <= Limit)
			{
				Choices.Add(UpperSwingWave, 0xB332);
				Choices.Add(ObjectAction::Walk, 0x4CCC);
				Choices.Add(ObjectAction::Dash, 0x1999);
			}
			else
			{
				Choices.Add(ObjectAction::Walk, 0xB332);
				Choices.Add(ObjectAction::Guard, 0x3333);
				Choices.Add(GuardMove, 0x1999);
			}
		}
		else
		{
			if (!(Of.Gap <= Bounds[3] && Of.Height <= Far))
			{
				return ObjectAction::Walk;
			}
			Choices.Add(ThrustWave, 0xB332);
			Choices.Add(SonicSwing, 0x4CCC);
			Choices.Add(ObjectAction::Walk, 0x3333);
		}
		return Choices.Pick(Random);
	}

	bool FSteelArmor::ChooseAttacking()
	{
		if (Target == nullptr || !Target->CanBeTargeted())
		{
			return false;
		}
		const FTargetMeasure Measure = MeasureTarget(*Target);
		const int32 Chosen = Choose(Measure);
		const auto Bounds = Ranges();
		const float Nearest = Bounds[0], Short = Bounds[1], Middle = Bounds[2], Long = Bounds[3];
		switch (Chosen)
		{
		case -1:
			return false;
		case ObjectAction::Walk:
		{
			// The third walks to between its short and middle ranges. The others, beyond their short range, walk right
			// up (a draw within their nearest range made and dropped); within it, out to beyond the range the gap lies
			// in (which a gap within the short range never is).
			float Distance = 0.0f;
			if (Variant == 2)
			{
				Distance = Combat::RandomBetween(Random, Short, Middle);
			}
			else if (Short < Measure.Gap)
			{
				static_cast<void>(Combat::RandomBetween(Random, 0.0f, Nearest));
			}
			else if (Middle < Measure.Gap)
			{
				Distance = Combat::RandomBetween(Random, Short, Middle);
			}
			else if (Long < Measure.Gap)
			{
				Distance = Combat::RandomBetween(Random, Middle, Long);
			}
			return OrderWalk(Distance, *Target, false);
		}
		case SteelArmorAction::GuardMove:
		{
			// Facing its target, a step on its guard: its middle range on beyond that, its short range on beyond that,
			// else its short range back.
			FacingX = Measure.Side;
			const auto& Own = Body.Motion.Position;
			Point = Own;
			if (Middle < Measure.Gap)
			{
				Point[0] = Middle * FacingX + Own[0];
			}
			else
			{
				Point[0] = Short < Measure.Gap ? Short * FacingX + Own[0] : Own[0] - Short * FacingX;
			}
			break;
		}
		case SteelArmorAction::Swing:
			Point = Measure.Place;
			break;
		default:
			break;
		}
		Request(static_cast<uint16>(Chosen));
		return true;
	}

	void FSteelArmor::ClassAction(uint16 Number)
	{
		using namespace SteelArmorAction;
		constexpr uint32 Level = 1;
		bool bDone = false;
		switch (Number)
		{
		case GuardMove:
			// Its step on its guard is cut short at once: while its guarded step has a speed, the guard is asked for
			// on the step's first frame.
			GuardedMoveTo({1.0f, 1.0f, 1.0f}, Level, Point);
			if (Parameters.Float(Parameter::GuardMoveSpeed) != 0.0f)
			{
				Request(ObjectAction::Guard);
			}
			return;
		case Thrust:
			AttackId = ThrustAttack;
			bDone = AttackSequence(1.0f, ByVariant(Parameter::ThrustSpeed), 0.5f, Level, 0x33, 0x34, ThrustEnd, -1, -1,
				false);
			break;
		case Swing:
			// Sent on only toward a point ahead of it.
			bCutting = true;
			AttackId = SwingAttack;
			bDone = AttackSequence(1.0f, LiesAhead(Point[0]) ? ByVariant(Parameter::SwingSpeed) : 0.0f,
				Parameters.Float(Parameter::SwingDeceleration), Level, 0x3A, 0x3B, 0x3C, -1, -1, false);
			break;
		case UpperSwing:
			AttackId = UpperAttack;
			bDone = AttackSequence(1.0f, 0.0f, 0.5f, Level, 0x3E, 0x3F, 0x40, -1, -1, false);
			break;
		case Stamp:
			AttackId = StampAttack;
			bDone = AttackSequence(1.0f, Parameters.Float(Parameter::StampSpeed),
				Parameters.Float(Parameter::StampDeceleration), Level, 0x42, 0x43, 0x44, -1, -1, false);
			break;
		case ShieldBash:
			AttackId = BashAttack;
			bDone = AttackSequence(Parameters.Float(Parameter::BashRate), Parameters.Float(Parameter::BashSpeed),
				Parameters.Float(Parameter::BashDeceleration), Level, 0x46, 0x47, 0x48, -1, -1, false);
			break;
		case ThrustCombo:
			bDone = PlayThrustCombo();
			break;
		case ThrustRush:
			bDone = PlayThrustRush();
			break;
		case ThrustWave:
			AttackId = ThrustAttack;
			bDone = PlayThrustWave();
			break;
		case SonicSwing:
			bCutting = true;
			bDone = PlaySonicSwing(Level, false);
			break;
		case UpperSwingWave:
			AttackId = UpperAttack;
			bDone = PlayUpperSwingWave();
			break;
		case PowerStamp:
			AttackId = PowerStampAttack;
			bDone = PlayPowerStamp();
			break;
		default:
			return;
		}
		if (bDone)
		{
			EndAction(0);
		}
	}

	bool FSteelArmor::Ready(uint32 Level, int32 Frames)
	{
		ObjectFlags[1] |= Object1::Weightless;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(ReadyPose);
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(ReadyHeld);
			}
			return static_cast<uint32>(Frames) <= Sequence.Ages()[Level] && (BodyEvents.Flags & StrikeEvent) != 0;
		default:
			return false;
		}
	}

	bool FSteelArmor::Thrusts(uint32 Level, int32 Count, int32 FirstAttack, int32 SecondAttack)
	{
		const uint16 Step = Sequence.Steps()[Level];
		if (Sequence.OnEntry(Level, true))
		{
			SetAnimation(FirstThrust + Step % 3);
		}
		AttackId = (Step & 1u) == 0 ? FirstAttack : SecondAttack;
		if (AnimationEnded())
		{
			if (Count <= Step + 1)
			{
				return true;
			}
			Sequence.SetStep(Level, static_cast<uint16>(Step + 1));
		}
		return false;
	}

	bool FSteelArmor::PlayThrustCombo()
	{
		constexpr uint32 Level = 1;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Ready(Level + 1, static_cast<int32>(Parameters.Float(Parameter::ComboStart))))
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			AnimationRate = Parameters.Float(Parameter::ComboRate);
			if (Thrusts(Level + 2, static_cast<int32>(Parameters.Float(Parameter::ComboCount)), ComboAttacks[0],
					ComboAttacks[1]))
			{
				Sequence.SetStep(Level, 2);
			}
			return false;
		case 2:
			return PlayToEnd(Level + 1, ThrustEnd);
		default:
			return false;
		}
	}

	bool FSteelArmor::PlayThrustRush()
	{
		constexpr uint32 Level = 1;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			AnimationRate = Parameters.Float(Parameter::RushStartRate);
			if (Ready(Level + 1, static_cast<int32>(Parameters.Float(Parameter::RushStart))))
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			// Pushing on as it thrusts, weightless, after-images behind it.
			if (Sequence.OnEntry(Level, true))
			{
				VelocityX = Parameters.Float(Parameter::RushSpeed) * FacingX;
			}
			Drag = 0.0f;
			AnimationRate = Parameters.Float(Parameter::RushRate);
			ObjectFlags[1] |= Object1::Weightless;
			if (Thrusts(Level + 2, static_cast<int32>(Parameters.Float(Parameter::RushCount)), RushAttacks[0],
					RushAttacks[1]))
			{
				Sequence.SetStep(Level, 2);
			}
			LeaveAfterImage(Parameter::RushImageEvery, Parameter::RushImageFrames, Parameter::RushImageFade);
			return false;
		case 2:
			return PlaySonicSwing(Level + 1, true);
		default:
			return false;
		}
	}

	bool FSteelArmor::PlaySonicSwing(uint32 Level, bool bUnready)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true) && bUnready)
			{
				Sequence.SetStep(Level, 1);
				return false;
			}
			if (Ready(Level + 1, static_cast<int32>(Parameters.Float(Parameter::SonicStart))))
			{
				Sequence.SetStep(Level, 1);
			}
			break;
		case 1:
			// Sent ahead, slowed in its pose, weightless, some frames.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(SonicPose);
				VelocityX = Parameters.Float(Parameter::SonicSpeed) * FacingX;
			}
			AnimationRate = SonicRate;
			Drag = 0.0f;
			ObjectFlags[1] |= Object1::Weightless;
			if (SonicFrames <= Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 2);
			}
			break;
		case 2:
			// The swing as it slows.
			Drag = 0.0f;
			AttackId = SonicAttack;
			VelocityX = Ease(VelocityX, Parameters.Float(Parameter::SonicDeceleration));
			ObjectFlags[1] |= Object1::Weightless;
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, 3);
			}
			break;
		case 3:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(SonicEnd);
			}
			if (!AnimationEnded())
			{
				return false;
			}
			VelocityX = 0.0f;
			Body.Ground.VerticalVelocity = 0.0f;
			return true;
		default:
			break;
		}
		LeaveAfterImage(Parameter::SonicImageEvery, Parameter::SonicImageFrames, Parameter::SonicImageFade);
		return false;
	}

	bool FSteelArmor::PlayThrustWave()
	{
		constexpr uint32 Level = 1;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Ready(Level + 1, static_cast<int32>(Parameters.Float(Parameter::WaveStart))))
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			// Kicked back as it strikes; as its tip is posed, the wave loosed ahead.
			if (AttackSequence(1.0f, -Parameters.Float(Parameter::WaveKickBack),
					Parameters.Float(Parameter::WaveKickBackDeceleration), Level + 1, -1, 0x34, ThrustEnd, -1, -1, false))
			{
				return true;
			}
			if (ShotPointPosed())
			{
				if (const std::optional<std::array<float, 2>> Tip = BoxCorner(TipBox, 0))
				{
					LaunchShot(SteelArmorShot::ThrustWave, *Tip, {FacingX, 0.0f}, 0);
				}
			}
			return false;
		default:
			return false;
		}
	}

	bool FSteelArmor::PlayUpperSwingWave()
	{
		constexpr uint32 Level = 1;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Ready(Level + 1, static_cast<int32>(Parameters.Float(Parameter::UpperWaveStart))))
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			// As its tip is posed, the wave loosed ahead and upward.
			if (AttackSequence(1.0f, 0.0f, 0.5f, Level + 1, -1, 0x3F, 0x40, -1, -1, false))
			{
				return true;
			}
			if (ShotPointPosed())
			{
				if (const std::optional<std::array<float, 2>> Tip = BoxCorner(TipBox, 0))
				{
					LaunchShot(SteelArmorShot::UpperSwingWave, *Tip, {FacingX, -0.8f}, 0);
				}
			}
			return false;
		default:
			return false;
		}
	}

	bool FSteelArmor::PlayPowerStamp()
	{
		constexpr uint32 Level = 1;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Ready(Level + 1, 0))
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			// Held readied, a charge at its foot (else its centre), until past its frames as the pose may strike.
			if (Sequence.OnEntry(Level, true))
			{
				std::array<float, 2> Place = DamageCentre();
				if (const std::optional<std::array<float, 2>> Foot = BoxCorner(FootBox, 0))
				{
					Place = *Foot;
				}
				if (FStageEffect* Charge = RaiseCommonEffect(ChargeEffect))
				{
					Charge->Layer = 4;
					Charge->Place = Place;
				}
			}
			if (Sequence.Ages()[Level] <= static_cast<uint32>(Parameters.Float(Parameter::PowerStampStart))
				|| (BodyEvents.Flags & StrikeEvent) == 0)
			{
				return false;
			}
			Sequence.SetStep(Level, 2);
			return false;
		case 2:
			// As its tip is posed, the shock sent along the ground ahead.
			if (AttackSequence(1.0f, 0.0f, 0.5f, Level + 1, -1, 0x43, 0x44, -1, -1, false))
			{
				return true;
			}
			if (ShotPointPosed())
			{
				if (const std::optional<std::array<float, 2>> Tip = BoxCorner(TipBox, 0))
				{
					LaunchGroundShot(SteelArmorShot::PowerStamp, *Tip, {FacingX, 0.0f}, 0, 1.0f);
				}
			}
			return false;
		default:
			return false;
		}
	}

	void FSteelArmor::LeaveAfterImage(std::size_t Every, std::size_t Frames, std::size_t Fade)
	{
		RaiseAfterImage(Sequence.Ages()[0], static_cast<int32>(Parameters.Float(Every)),
			static_cast<int32>(Parameters.Float(Frames)), static_cast<int32>(Parameters.Float(Fade)), ImageColour);
	}

	bool FSteelArmor::CounterStep(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
		{
			int32 Next = 1;
			if (Engaged != nullptr && Engaged->CanBeTargeted())
			{
				if (NotFacing(Engaged))
				{
					Next = 2;
				}
				else if (Variant == 1 || Variant == 2)
				{
					constexpr int32 Choices[] = {1, 2, 3, 4};
					constexpr int32 Weights[] = {0x3333, 0x3333, 0x3333, 0x3333};
					Next = Combat::WeightedPick(Random, Choices, Weights, 0xCCCC);
				}
			}
			Sequence.SetStep(Level, static_cast<uint16>(Next));
			return false;
		}
		case 1:
			AttackId = ThrustAttack;
			return AttackSequence(1.0f, ByVariant(Parameter::ThrustSpeed), 0.5f, Level + 1, 0x33, 0x34, ThrustEnd, -1, -1,
				false);
		case 2:
			// It swings where it stands: its swing's speeds are not given to it here.
			AttackId = SwingAttack;
			return AttackSequence(1.0f, 0.0f, Parameters.Float(Parameter::SwingDeceleration), Level + 1, 0x3A, 0x3B, 0x3C,
				-1, -1, false);
		case 3:
			AttackId = StampAttack;
			return AttackSequence(1.0f, Parameters.Float(Parameter::StampSpeed),
				Parameters.Float(Parameter::StampDeceleration), Level + 1, 0x42, 0x43, 0x44, -1, -1, false);
		case 4:
			AttackId = BashAttack;
			return AttackSequence(Parameters.Float(Parameter::BashRate), Parameters.Float(Parameter::BashSpeed),
				Parameters.Float(Parameter::BashDeceleration), Level + 1, 0x46, 0x47, 0x48, -1, -1, false);
		default:
			return false;
		}
	}
}
