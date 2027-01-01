#include "Simulation/Enemies/Myconid.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Enemies/MyconidParameters.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"

#include <algorithm>

namespace Psypher
{
	using namespace ObjectFlags;
	namespace Parameter = MyconidParameter;

	namespace
	{
		/** Its poses by the request each answers, in its plain, floating and giant forms (-1 none). */
		struct FPose
		{
			int32 Request;
			std::array<int32, 3> Animation;
		};
		constexpr FPose Poses[] = {
			{10000, {1, 46, 118}}, {10001, {26, 57, 152}}, {10002, {4, 49, 126}}, {10003, {3, 48, 125}},
			{10004, {5, 50, 127}}, {10005, {6, 51, 128}}, {10007, {8, 53, 130}}, {10008, {7, 52, 129}},
			{10009, {9, 54, 131}}, {10010, {10, 55, 132}}, {10012, {-1, 49, -1}}, {10013, {-1, 48, -1}},
			{10014, {-1, 50, -1}}, {10015, {-1, 51, -1}}, {10016, {12, -1, 134}}, {10017, {13, -1, 135}},
			{10018, {14, -1, 136}}, {10019, {17, -1, 139}}, {10020, {15, -1, 137}}, {10021, {30, 61, 159}},
			{10022, {31, 62, 161}}, {10023, {32, 63, 162}}, {10028, {33, 64, 163}}, {10029, {34, 65, 164}},
			{10031, {21, 66, 146}}, {10032, {22, 67, 147}}, {10033, {23, 72, 148}}, {10034, {24, 73, 149}},
			{10042, {-1, 66, -1}}, {10043, {-1, 67, -1}}, {10044, {-1, 72, -1}}, {10045, {-1, 73, -1}},
			{10047, {26, 57, 152}}, {10050, {25, 56, 150}}, {10052, {18, 74, -1}}, {10053, {19, 75, -1}},
			{10054, {20, 76, -1}}, {10055, {18, 74, -1}}, {10056, {19, 75, -1}}, {10057, {20, 76, -1}},
			{10058, {27, 58, 154}}, {10059, {28, 59, 155}}, {10060, {29, 60, 156}}, {10061, {25, 56, 150}},
			{10062, {2, 47, 120}}, {20002, {-1, -1, 141}}, {20003, {-1, -1, 142}}, {20004, {-1, -1, 143}},
			{20005, {-1, -1, 144}}, {20006, {-1, -1, 141}}, {20007, {-1, -1, 142}}, {20008, {-1, -1, 143}},
			{20009, {-1, -1, 144}},
		};

		/** The giant's pose thrown down, which it plays rising fast and which slows across as it falls. */
		constexpr int32 ThrownRising = 0x9F, ThrownFalling = 0xA0;
		/** How fast it must rise to keep its rising pose. */
		constexpr float RisingFast = -8.0f;

		template <std::size_t Count>
		constexpr int32 Total(const int32 (&Weights)[Count])
		{
			int32 Sum = 0;
			for (const int32 Weight : Weights)
			{
				Sum += Weight;
			}
			return Sum;
		}

		/** One draw among choices by their weights, over their total, as its tables draw. */
		template <std::size_t Count>
		int32 Pick(Simulation::FMersenneTwister& Random, const int32 (&Choices)[Count], const int32 (&Weights)[Count])
		{
			return Combat::WeightedPick(Random, Choices, Weights, static_cast<uint32>(Total(Weights)));
		}
	}

	FMyconid::FMyconid(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FRefinedEnemy(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		Variant = InVariant;
		ChangeWait = static_cast<int32>(Parameters.Float(Parameter::ChangeWaitN) * 60.0f);
		// The factory's set-up: its height within a spread of none, asked before its variant is given, so the
		// plain form's (the floating form's own is never read).
		Height = 100.0f + Combat::RandomBetween(Random, -0.0f, 0.0f);
	}

	int32 FMyconid::MapAnimation(int32 Request)
	{
		const std::size_t Form = static_cast<std::size_t>(Variant == Floating ? 1 : (Variant == Giant ? 2 : 0));
		for (const FPose& Pose : Poses)
		{
			if (Pose.Request == Request)
			{
				return Pose.Animation[Form];
			}
		}
		return -1;
	}

	int32 FMyconid::RemapPose(int32 Index) const
	{
		return Index == ThrownRising && RisingFast < Body.Ground.VerticalVelocity ? ThrownFalling : Index;
	}

	float FMyconid::FormParameter(std::size_t PlainIndex) const
	{
		const std::size_t Form = Variant == Floating ? 1 : (Variant == Giant ? 2 : 0);
		return Parameters.Float(PlainIndex + Form * Parameter::FormStride);
	}

	std::array<float, 4> FMyconid::Ranges() const
	{
		return {FormParameter(Parameter::RangesN), FormParameter(Parameter::RangesN + 1),
			FormParameter(Parameter::RangesN + 2), FormParameter(Parameter::RangesN + 3)};
	}

	FMoveSpeeds FMyconid::WalkSpeeds() const
	{
		if (Variant == Floating)
		{
			return {Parameters.Float(Parameter::MoveSpeedL), Parameters.Float(Parameter::MoveGainL),
				Parameters.Float(Parameter::MoveSlowingL)};
		}
		return {Parameters.Float(Parameter::MoveSpeedN), Parameters.Float(Parameter::MoveGainN),
			Parameters.Float(Parameter::MoveSlowingN)};
	}

	FMoveSpeeds FMyconid::RunSpeeds() const
	{
		// Floating, its dash's pace and gain, slowing as it walks.
		if (Variant == Floating)
		{
			return {Parameters.Float(Parameter::DashSpeedL), Parameters.Float(Parameter::DashGainL),
				Parameters.Float(Parameter::MoveSlowingL)};
		}
		return FRefinedEnemy::RunSpeeds();
	}

	std::array<float, 2> FMyconid::HopBackSpeed() const
	{
		if (Variant == Giant)
		{
			return {Parameters.Float(Parameter::BackstepAcrossG), -Parameters.Float(Parameter::BackstepUpG)};
		}
		return FRefinedEnemy::HopBackSpeed();
	}

	int32 FMyconid::IdleChoiceFrames(uint16) const
	{
		const std::size_t Index = Variant == Floating ? Parameter::IdleFramesL
			: (Variant == Giant ? Parameter::IdleFramesG : Parameter::IdleFramesN);
		return static_cast<int32>(Parameters.Float(Index));
	}

	void FMyconid::Forget(const FRefinedObject& Gone)
	{
		FRefinedEnemy::Forget(Gone);
		for (FRefinedShot*& Mushroom : Sown)
		{
			if (Mushroom == &Gone)
			{
				Mushroom = nullptr;
			}
		}
	}

	void FMyconid::ClassBeforeStep()
	{
		// Its waits run down but while it changes form (the giant's mushroom wait but in its mushroom punch).
		const uint16 Number = Action();
		if (Number != MyconidAction::Change && 0 < ChangeWait)
		{
			--ChangeWait;
		}
		if (Variant == Giant)
		{
			if (Number != MyconidAction::MushroomPunch && 0 < MushroomWait)
			{
				--MushroomWait;
			}
		}
		else if (Number != MyconidAction::Change && 0 < GiantWait)
		{
			--GiantWait;
		}
	}

	void FMyconid::DressShot(int32 Kind, FShotLook& Look)
	{
		// In its own body, or in the common effects; by its flight's pose, its setting off and its going.
		const auto Dress = [this, &Look](bool bOwn, int32 SettingOff, int32 Flying, int32 Striking, int32 Going)
		{
			Look = FShotLook{};
			Look.Animations = bOwn ? &Animations : (Objects != nullptr ? Objects->EffectAnimations() : nullptr);
			Look.Poses[1] = SettingOff;
			Look.Poses[3] = Flying;
			for (std::size_t Pose = 4; Pose < 8; ++Pose)
			{
				Look.Poses[Pose] = Striking;
			}
			Look.Poses[8] = Going;
		};
		switch (Kind)
		{
		case MyconidShot::PoisonSpore:
		{
			Dress(false, -1, 0x75, 0x76, -1);
			Look.Gravity = 0.07f;
			const float Scale = Parameters.Float(Parameter::SporeScale);
			Look.Scale = std::array<float, 2>{Scale, Scale};
			return;
		}
		case MyconidShot::Spit:
			Dress(true, -1, 0x51, -1, -1);
			return;
		case MyconidShot::Mushroom:
			Dress(true, 0x6E, 0x70, 0x72, 0x71);
			Look.ReflectKind = MyconidShot::StruckMushroom;
			return;
		case MyconidShot::StruckMushroom:
			Dress(true, -1, 0x70, 0x72, 0x71);
			return;
		case MyconidShot::Heart:
		case MyconidShot::ManHeart:
		{
			// In the common effects, homing on its target after a while.
			Dress(false, -1, 0xA2, 0xA3, -1);
			Look.Homing.Target = Engaged;
			Look.Homing.Wait = static_cast<int32>(Parameters.Float(Parameter::HeartHomingWait));
			Look.Homing.Turn = Parameters.Float(Parameter::HeartHomingTurn);
			const float Scale = Parameters.Float(Parameter::HeartScale);
			Look.Scale = std::array<float, 2>{Scale, Scale};
			return;
		}
		// The unloosed and the loosed rows stand each at its depth: before the bodies, among them and behind them.
		case MyconidShot::UnloosedMushroom:
			Dress(true, -1, 0xB7, -1, -1);
			return;
		case MyconidShot::UnloosedMushroom + 1:
			Dress(true, -1, 0xB8, -1, -1);
			Look.DrawRank = 3;
			return;
		case MyconidShot::UnloosedMushroom + 2:
			Dress(true, -1, 0xB7, -1, -1);
			Look.DrawRank = 1;
			return;
		case MyconidShot::RowMushroom:
			Dress(true, 0xBB, 0xBC, -1, 0xBD);
			return;
		case MyconidShot::RowMushroom + 1:
			Dress(true, 0xBE, 0xBF, -1, 0xC0);
			Look.DrawRank = 3;
			return;
		case MyconidShot::RowMushroom + 2:
			Dress(true, 0xC1, 0xC2, -1, 0xC3);
			Look.DrawRank = 1;
			return;
		case MyconidShot::StampWave:
			// One of the common effects' pair, by a draw, larger.
			Dress(false, -1, static_cast<int32>(Random.Next() & 1u) + 0x2B, -1, -1);
			Look.Scale = std::array<float, 2>{2.5f, 2.5f};
			return;
		case MyconidShot::LandWave:
			Dress(false, -1, static_cast<int32>(Random.Next() & 1u) + 0x37, -1, -1);
			return;
		case MyconidShot::RollLanding:
			Dress(false, -1, static_cast<int32>(Random.Next() & 1u) + 0x2D, -1, -1);
			return;
		case MyconidShot::StampMushroom:
			Dress(true, 0xCE, 0xCF, -1, 0xD0);
			Look.DrawRank = 3;
			return;
		default:
			return;
		}
	}

	bool FMyconid::DownFlight(uint32 Level)
	{
		const bool bDone = FRefinedEnemy::DownFlight(Level);
		// Thrown down as a giant, it slows across as it falls.
		if (BodySprite.Animation == ThrownFalling)
		{
			VelocityX = Parameters.Float(Parameter::BlownSlowingG) * VelocityX;
		}
		return bDone;
	}

	bool FMyconid::ChooseAttacking()
	{
		if (Engaged == nullptr || !Engaged->CanBeTargeted())
		{
			return false;
		}
		const FTargetMeasure Of = MeasureTarget(*Engaged);
		const auto Bounds = Ranges();
		int32 Chosen = -1;
		// Worn enough and its wait out, it changes its form (turning first to a target behind it).
		if (Parameters.Float(Parameter::ChangeShare) < HitPointShare() || ChangeWait != 0)
		{
			Chosen = Variant == Floating ? ChooseFloating(Of) : (Variant == Giant ? ChooseGiant(Of) : ChoosePlain(Of));
		}
		else
		{
			Chosen = Of.bBehind ? ObjectAction::Turn : MyconidAction::Change;
		}
		switch (Chosen)
		{
		case -1:
			return false;
		case ObjectAction::Walk:
		{
			// To somewhere between its middle and long ranges; a giant between its short and long ranges walks up to
			// its short.
			float Distance = Bounds[1];
			if (Variant == Plain || Variant == Floating || !(Bounds[1] < Of.Gap) || Bounds[3] < Of.Gap)
			{
				Distance = Combat::RandomBetween(Random, Bounds[2], Bounds[3]);
			}
			return OrderWalk(Distance, *Engaged, false);
		}
		case ObjectAction::Jump:
			return OrderLeap(Of);
		case MyconidAction::WalkClose:
			return OrderWalk(Bounds[1], *Engaged, false);
		case MyconidAction::RocketDive:
			// At its target's centre, or above itself when the target stands level with it or below.
			Point = Of.Centre;
			if (0.0f < Of.Below)
			{
				Point[1] = Body.Motion.Position[1] - Parameters.Float(Parameter::RangesN + Parameter::FarHeightOffset);
			}
			break;
		default:
			break;
		}
		Request(static_cast<uint16>(Chosen));
		return true;
	}

	bool FMyconid::OrderLeap(const FTargetMeasure& Of)
	{
		// Close, over its target to as far beyond it as its middle range (or the gap); else back from it that far; at
		// its jumping pace across, in a second at least.
		const auto Bounds = Ranges();
		const float Pace = Parameters.Float(Parameter::JumpSpeed);
		constexpr float Pull = 0.7f;
		constexpr int32 LeastFrames = 60;
		const std::array<float, 2> From = Body.Motion.Position;
		float Distance = Bounds[2];
		if (Of.Gap <= Bounds[1])
		{
			Distance = std::max(Bounds[2], Of.Gap);
			Point = {Distance * Of.Side + Of.Place[0], From[1]};
		}
		else
		{
			Point = {From[0] - Bounds[2] * Of.Side, From[1]};
		}
		const int32 Frames = std::max(LeastFrames, static_cast<int32>(Distance / Pace));
		return OrderJump(LeapSpeedInFrames(Pull, From, Point, static_cast<uint32>(Frames)));
	}

	int32 FMyconid::ChoosePlain(const FTargetMeasure& Of)
	{
		using namespace MyconidAction;
		const auto Bounds = Ranges();
		const float Far = FormParameter(Parameter::RangesN + Parameter::FarHeightOffset);
		const float Limit = FormParameter(Parameter::RangesN + Parameter::LimitHeightOffset);
		constexpr int32 Walk = ObjectAction::Walk, Jump = ObjectAction::Jump, Guard = ObjectAction::Guard,
			Dash = ObjectAction::Dash, Turn = ObjectAction::Turn;
		if (Of.bBehind)
		{
			if (Of.Gap <= Bounds[0])
			{
				constexpr int32 Choices[] = {Walk, Turn, Dash, PoisonSpores};
				constexpr int32 Weights[] = {0x4CCC, 0xB332, 0x3333, 0x1999};
				static_assert(Total(Weights) == 0x14CCA);
				return Pick(Random, Choices, Weights);
			}
			return Turn;
		}
		if (Of.Gap <= Bounds[1])
		{
			if (Of.Height <= Far)
			{
				constexpr int32 Choices[] = {Walk, PoisonSpores, RocketDive, Jump, Guard, Dash};
				constexpr int32 Weights[] = {0x4CCC, 0x4CCC, 0x7FFF, 0x3333, 0x1999, 0x1999};
				static_assert(Total(Weights) == 0x17FFC);
				return Pick(Random, Choices, Weights);
			}
			if (Of.Height <= Limit)
			{
				constexpr int32 Choices[] = {Walk, RocketDive, PoisonSpores, Guard, Dash};
				constexpr int32 Weights[] = {0x4CCC, 0x9999, 0x3333, 0x1999, 0x4CCC};
				static_assert(Total(Weights) == 0x17FFD);
				return Pick(Random, Choices, Weights);
			}
			constexpr int32 Choices[] = {Walk, Guard, Dash};
			constexpr int32 Weights[] = {0x4CCC, 0x3333, 0x4CCC};
			static_assert(Total(Weights) == 0xCCCB);
			return Pick(Random, Choices, Weights);
		}
		if (Of.Gap <= Bounds[2])
		{
			if (Of.Height <= Far)
			{
				constexpr int32 Choices[] = {Walk, PoisonSpores, RocketDive, Dash};
				constexpr int32 Weights[] = {0x3333, 0x3333, 0x6666, 0x1999};
				static_assert(Total(Weights) == 0xE665);
				return Pick(Random, Choices, Weights);
			}
			if (Of.Height <= Limit)
			{
				constexpr int32 Choices[] = {Walk, RocketDive, PoisonSpores, Guard, Dash};
				constexpr int32 Weights[] = {0x3333, 0x6666, 0x3333, 0x3333, 0x1999};
				static_assert(Total(Weights) == 0x11998);
				return Pick(Random, Choices, Weights);
			}
			constexpr int32 Choices[] = {Walk, Guard, -1};
			constexpr int32 Weights[] = {0xB332, 0x1999, 0x3333};
			static_assert(Total(Weights) == 0xFFFE);
			return Pick(Random, Choices, Weights);
		}
		constexpr int32 Choices[] = {Walk, RocketDive, WalkClose};
		constexpr int32 Weights[] = {0xCCC, 0x28F, 0x7AE};
		static_assert(Total(Weights) == 0x1709);
		return Pick(Random, Choices, Weights);
	}

	int32 FMyconid::ChooseFloating(const FTargetMeasure& Of)
	{
		using namespace MyconidAction;
		// Ahead and level with it or below, it first comes down to its height when above it.
		if (0.0f < Of.Below && !Of.bBehind && Height < HeightAboveFloor())
		{
			return EnemyAction::FloatToHeight;
		}
		const auto Bounds = Ranges();
		const float Far = FormParameter(Parameter::RangesN + Parameter::FarHeightOffset);
		const float Limit = FormParameter(Parameter::RangesN + Parameter::LimitHeightOffset);
		constexpr int32 Walk = ObjectAction::Walk, Dash = ObjectAction::Dash, Turn = ObjectAction::Turn;
		int32 Chosen = Turn;
		if (Of.bBehind)
		{
			if (Of.Gap <= Bounds[0])
			{
				constexpr int32 Choices[] = {Turn, Dash};
				constexpr int32 Weights[] = {0xB332, 0x3333};
				static_assert(Total(Weights) == 0xE665);
				Chosen = Pick(Random, Choices, Weights);
			}
		}
		else if (Of.Gap <= Bounds[1])
		{
			if (Of.Height <= Far)
			{
				if (0.0f <= Of.Below)
				{
					constexpr int32 Choices[] = {HeelDrop, Kick, Spit, Mushrooms, Whips, Walk, Dash};
					constexpr int32 Weights[] = {0x7FFF, 0x4CCC, 0x1999, 0x3333, 0x4CCC, 0x3333, 0x1999};
					static_assert(Total(Weights) == 0x1B32F);
					Chosen = Pick(Random, Choices, Weights);
				}
				else
				{
					constexpr int32 Choices[] = {Somersault, Spit, Mushrooms, Whips, Walk, Dash};
					constexpr int32 Weights[] = {0x7FFF, 0x1999, 0x4CCC, 0x4CCC, 0x3333, 0x1999};
					static_assert(Total(Weights) == 0x17FFC);
					Chosen = Pick(Random, Choices, Weights);
				}
			}
			else if (Of.Height <= Limit)
			{
				const int32 Choices[] = {0.0f <= Of.Below ? Kick : Somersault, Spit, Walk, Dash};
				constexpr int32 Weights[] = {0x7FFF, 0x4CCC, 0x4CCC, 0x3333};
				static_assert(Total(Weights) == 0x14CCA);
				Chosen = Pick(Random, Choices, Weights);
			}
			else
			{
				constexpr int32 Choices[] = {Walk, Dash};
				constexpr int32 Weights[] = {0x4CCC, 0x3333};
				static_assert(Total(Weights) == 0x7FFF);
				Chosen = Pick(Random, Choices, Weights);
			}
		}
		else if (Of.Gap <= Bounds[2])
		{
			if (Of.Height <= Far)
			{
				constexpr int32 Choices[] = {Spit, Mushrooms, Hearts, Whips};
				constexpr int32 Weights[] = {0x4CCC, 0x6666, 0x4CCC, 0x4CCC};
				static_assert(Total(Weights) == 0x14CCA);
				Chosen = Pick(Random, Choices, Weights);
			}
			else if (Of.Height <= Limit)
			{
				constexpr int32 Choices[] = {Spit, Hearts, Walk, Dash};
				constexpr int32 Weights[] = {0x7FFF, 0x4CCC, 0x3333, 0x3333};
				static_assert(Total(Weights) == 0x13331);
				Chosen = Pick(Random, Choices, Weights);
			}
			else
			{
				constexpr int32 Choices[] = {Walk, Dash};
				constexpr int32 Weights[] = {0x4CCC, 0x3333};
				Chosen = Pick(Random, Choices, Weights);
			}
		}
		else if (Of.Gap <= Bounds[3])
		{
			if (Of.Height <= Far)
			{
				constexpr int32 Choices[] = {Spit, Mushrooms, Hearts, Walk};
				constexpr int32 Weights[] = {0x3333, 0x6666, 0x4CCC, 0x3333};
				static_assert(Total(Weights) == 0x11998);
				Chosen = Pick(Random, Choices, Weights);
			}
			else if (Of.Height <= Limit)
			{
				constexpr int32 Choices[] = {Spit, Mushrooms, Hearts, Walk};
				constexpr int32 Weights[] = {0x6666, 0x4CCC, 0x6666, 0x3333};
				static_assert(Total(Weights) == 0x14CCB);
				Chosen = Pick(Random, Choices, Weights);
			}
			else
			{
				constexpr int32 Choices[] = {Walk, Dash};
				constexpr int32 Weights[] = {0x4CCC, 0x3333};
				Chosen = Pick(Random, Choices, Weights);
			}
		}
		else
		{
			constexpr int32 Choices[] = {Walk, Spit, Mushrooms, Hearts, WalkClose};
			constexpr int32 Weights[] = {0xCCC, 0x28F, 0x28F, 0x28F, 0x7AE};
			static_assert(Total(Weights) == 0x1C27);
			Chosen = Pick(Random, Choices, Weights);
		}
		// Choosing nothing, an idle or a walk, it first evens its height when it has strayed from it.
		if (Chosen < 0 || Chosen == ObjectAction::Idle || Chosen == Walk)
		{
			const float Above = HeightAboveFloor();
			float Strayed = HeightAboveFloor() - Height;
			if (Above - Height < 0.0f)
			{
				Strayed = -Strayed;
			}
			if (30.0f < Strayed)
			{
				Chosen = EnemyAction::FloatToHeight;
			}
		}
		return Chosen;
	}

	int32 FMyconid::ChooseGiant(const FTargetMeasure& Of)
	{
		using namespace MyconidAction;
		const auto Bounds = Ranges();
		const float Far = FormParameter(Parameter::RangesN + Parameter::FarHeightOffset);
		const float Limit = FormParameter(Parameter::RangesN + Parameter::LimitHeightOffset);
		constexpr int32 Walk = ObjectAction::Walk, Guard = ObjectAction::Guard, Turn = ObjectAction::Turn,
			HopBack = EnemyAction::HopBack;
		if (Of.bBehind)
		{
			if (Of.Gap <= Bounds[1])
			{
				constexpr int32 Choices[] = {Turn, HopBack, Stamps};
				constexpr int32 Weights[] = {0xB332, 0x3333, 0x1999};
				static_assert(Total(Weights) == 0xFFFE);
				return Pick(Random, Choices, Weights);
			}
			return Turn;
		}
		// Its mushroom wait out, a mushroom punch or stamp, the stamp only for a target high above it.
		if (MushroomWait == 0)
		{
			constexpr int32 Light = 0x51E, Heavy = 0xA3D;
			const bool bHigh = Far < Of.Height;
			if (bHigh && (Bounds[2] < Of.Gap || Of.Height <= Limit))
			{
				constexpr int32 Choices[] = {MushroomPunch, MushroomStamp};
				constexpr int32 Weights[] = {Light, Heavy};
				return Pick(Random, Choices, Weights);
			}
			const int32 Choices[] = {bHigh ? MushroomStamp : MushroomPunch};
			constexpr int32 Weights[] = {Light};
			return Pick(Random, Choices, Weights);
		}
		if (Of.Gap <= Bounds[1])
		{
			if (Of.Height <= Far)
			{
				constexpr int32 Choices[] = {Punches, ChargedPunch, Upper, ChargedUpper, Stamps, Roll, HopBack};
				constexpr int32 Weights[] = {0x9999, 0x4CCC, 0x3333, 0x1999, 0x1999, 0x1999, 0x1999};
				static_assert(Total(Weights) == 0x17FFC);
				return Pick(Random, Choices, Weights);
			}
			if (Of.Height <= Limit)
			{
				constexpr int32 Choices[] = {Upper, ChargedUpper, Roll, HopBack};
				constexpr int32 Weights[] = {0x7FFF, 0x4CCC, 0x3333, 0x1999};
				static_assert(Total(Weights) == 0x11997);
				return Pick(Random, Choices, Weights);
			}
			constexpr int32 Choices[] = {-1, Guard, HopBack};
			constexpr int32 Weights[] = {0x4CCC, 0x3333, 0x6666};
			static_assert(Total(Weights) == 0xE665);
			return Pick(Random, Choices, Weights);
		}
		if (Bounds[2] < Of.Gap)
		{
			return Walk;
		}
		if (Of.Height <= Far)
		{
			constexpr int32 Choices[] = {Stamps, Roll, Walk};
			constexpr int32 Weights[] = {0x4CCC, 0x7FFF, 0x3333};
			static_assert(Total(Weights) == 0xFFFE);
			return Pick(Random, Choices, Weights);
		}
		if (Of.Height <= Limit)
		{
			constexpr int32 Choices[] = {Roll, Walk};
			constexpr int32 Weights[] = {0xB332, 0x4CCC};
			static_assert(Total(Weights) == 0xFFFE);
			return Pick(Random, Choices, Weights);
		}
		constexpr int32 Choices[] = {Walk, Guard, HopBack};
		constexpr int32 Weights[] = {0x7FFF, 0x3333, 0x4CCC};
		static_assert(Total(Weights) == 0xFFFE);
		return Pick(Random, Choices, Weights);
	}

	int32 FMyconid::NextForm()
	{
		const float Share = HitPointShare();
		if (Variant == Giant)
		{
			// Back to either other form, more often floating when worn.
			if (Share <= 0.5f)
			{
				constexpr int32 Choices[] = {Plain, Floating};
				constexpr int32 Weights[] = {0x4CCC, 0xB332};
				return Pick(Random, Choices, Weights);
			}
			constexpr int32 Choices[] = {Plain, Floating};
			constexpr int32 Weights[] = {0x9999, 0x6666};
			return Pick(Random, Choices, Weights);
		}
		if (HitPointShare() <= Parameters.Float(Parameter::GiantShare) && GiantWait == 0)
		{
			return Giant;
		}
		return Variant == Plain ? Floating : (Variant == Floating ? Plain : Variant);
	}
}
