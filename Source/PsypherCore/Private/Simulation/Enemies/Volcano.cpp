#include "Simulation/Enemies/Volcano.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Objects/ObjectFlags.h"

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		/** VOLCANE.*: its burst's wait, its hop and bound, its roll and the wait before it, its ranges. */
		namespace Parameter
		{
			constexpr std::size_t BurstWait = 0x124D;
			constexpr std::size_t HopSpeedX = 0x124E, HopSpeedY = 0x124F, BoundSpeedX = 0x1250, BoundSpeedY = 0x1251;
			constexpr std::size_t RollSpeed = 0x1252, RollWait = 0x1253;
			constexpr std::size_t RangeNearest = 0x1254, RangeShort = 0x1255, RangeMiddle = 0x1256, RangeLong = 0x1257;
			constexpr std::size_t LeapInBack = 0x125A, BounceAcross = 0x125B, BounceUp = 0x125C, BounceGravity = 0x125D;
		}

		/** Its attacks: its hops and roll, its burst. */
		constexpr int32 BodyAttack = 0x6F1, BurstAttack = 0x6F2;
		/** The frames its burst fades over. */
		constexpr int16 BurstFade = 45;

		/** Its animations by request (-1: none). */
		struct FPose
		{
			int32 Request, Animation;
		};
		constexpr FPose Poses[] = {
			{10000, 2}, {10001, 0xF}, {10016, 7}, {10017, 8}, {10018, 8}, {10019, 8}, {10020, 9}, {10021, 0x11},
			{10022, 0x12}, {10023, 0x15}, {10028, 0x16}, {10029, 0x17}, {10030, 10}, {10050, 0xD}, {10058, 0x19},
			{10059, 0x1A}, {10060, 0x1B}, {10061, 0xD}, {10062, 0xC},
		};

		/** Its hops' poses: crouched, bounding, landed, hopping, last landed; its landing's dust. */
		constexpr int32 HopCrouch = 7, HopBound = 8, HopLanded = 5, HopRise = 6, HopEnd = 9, LandingDust = 4;
		/** Its roll's poses: curled, setting off, rolling; its burst's waiting pose and the burst. */
		constexpr int32 RollCurl = 0x20, RollStart = 0x21, Rolling = 0x22, BurstWaiting = 10, Burst = 0xB;
	}

	FVolcano::FVolcano(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FRefinedEnemy(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		Variant = InVariant;
		// The factory's set-up: its height within a spread of none.
		Height = 100.0f + Combat::RandomBetween(Random, -0.0f, 0.0f);
	}

	int32 FVolcano::MapAnimation(int32 Request)
	{
		for (const FPose& Pose : Poses)
		{
			if (Pose.Request == Request)
			{
				return Pose.Animation;
			}
		}
		return -1;
	}

	std::array<float, 4> FVolcano::Ranges() const
	{
		return {Parameters.Float(Parameter::RangeNearest), Parameters.Float(Parameter::RangeShort),
			Parameters.Float(Parameter::RangeMiddle), Parameters.Float(Parameter::RangeLong)};
	}

	int32 FVolcano::Choose(const FTargetMeasure& Of)
	{
		using namespace VolcanoAction;
		constexpr int32 Actions[] = {Hop, Roll};
		constexpr int32 Even[] = {0x7FFF, 0x7FFF};
		constexpr int32 MostlyHops[] = {0xB332, 0x4CCC};
		if (Of.bBehind)
		{
			return ObjectAction::Turn;
		}
		// Between its middle and long ranges it mostly hops; else either, evenly.
		const auto Bounds = Ranges();
		const bool bBetween = Bounds[2] <= Of.Gap && Of.Gap < Bounds[3];
		return Combat::WeightedPick(Random, Actions, bBetween ? MostlyHops : Even, 0xFFFE);
	}

	bool FVolcano::ChooseAttacking()
	{
		if (Target == nullptr || !Target->CanBeTargeted())
		{
			return false;
		}
		const FTargetMeasure Measure = MeasureTarget(*Target);
		const int32 Chosen = Choose(Measure);
		if (Chosen == VolcanoAction::Hop || Chosen == VolcanoAction::Roll)
		{
			// Its long range on, or past its target by its middle range from within its short range on.
			const auto Bounds = Ranges();
			const float Distance = Bounds[1] <= Measure.Gap ? Measure.Gap + Bounds[2] : Bounds[3];
			Point = {Body.Motion.Position[0] + Distance * Measure.Side, Body.Motion.Position[1]};
		}
		Request(static_cast<uint16>(Chosen));
		return true;
	}

	bool FVolcano::PlayHops(uint32 Level)
	{
		const uint16 Step = Sequence.Steps()[Level];
		const auto Stop = [this]
		{
			VelocityX = 0.0f;
			Body.Ground.VerticalVelocity = 0.0f;
		};
		const auto Next = [this, Level, Step] { Sequence.SetStep(Level, static_cast<uint16>(Step + 1)); };
		ObjectFlags[0] |= Object::OwnMotion | Object::NoPush;
		if (Step <= 2)
		{
			ObjectFlags[0] |= Object::Seventeen;
		}
		switch (Step)
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				Stop();
			}
			if (PlayToEnd(Level + 1, HopCrouch))
			{
				Next();
			}
			return false;
		case 1:
			// A bound off, landing.
			if (Sequence.OnEntry(Level, true))
			{
				VelocityX = Parameters.Float(Parameter::BoundSpeedX) * FacingX;
				Body.Ground.VerticalVelocity = -Parameters.Float(Parameter::BoundSpeedY);
				SetAnimation(HopBound);
				return false;
			}
			if (Grounded())
			{
				Next();
			}
			return false;
		case 2:
			// Landed in a cloud of its own dust.
			if (Sequence.OnEntry(Level, true))
			{
				if (FStageEffect* Dust = RaiseOwnEffect(LandingDust))
				{
					Dust->Place = {Body.Motion.Position[0], Body.Ground.Contact.Position[1]};
				}
			}
			if (PlayToEnd(Level + 1, HopLanded))
			{
				Next();
			}
			return false;
		case 3:
			// A hop; landed, again while its point lies ahead and no wall stops it.
			if (Sequence.OnEntry(Level, true))
			{
				VelocityX = Parameters.Float(Parameter::HopSpeedX) * FacingX;
				Body.Ground.VerticalVelocity = -Parameters.Float(Parameter::HopSpeedY);
				SetAnimation(HopRise);
				return false;
			}
			if (!Grounded())
			{
				return false;
			}
			if (LiesAhead(Point[0]) && (Body.Motion.ContactFlags & (Contact::WallLeft | Contact::WallRight)) == 0)
			{
				Sequence.SetStep(Level, 0);
				return false;
			}
			Next();
			return false;
		case 4:
			if (Sequence.OnEntry(Level, true))
			{
				Stop();
			}
			return PlayToEnd(Level + 1, HopEnd);
		default:
			return false;
		}
	}

	bool FVolcano::PlayRoll(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Curled until its curl has looped and its frames are out.
			ChangeAnimation(RollCurl);
			if ((Body.Motion.ContactFlags & Contact::CancelWindow) != 0 && BodySprite.MainTrackTurnedBack()
				&& static_cast<uint32>(static_cast<int64>(Parameters.Float(Parameter::RollWait))) <= Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
		{
			// Charged to its point at its own height, pushed on over the length of its rolling pose.
			const float Speed = Parameters.Float(Parameter::RollSpeed);
			const float Push = Speed / static_cast<float>(BodySprite.SequenceDuration(Rolling));
			return Charge(Speed, Push, Speed, 0.5f, 1.0f, Level + 1, RollCurl, RollStart, Rolling,
				{Point[0], Body.Motion.Position[1]}, -1, BodyAttack, -1, false, false);
		}
		default:
			return false;
		}
	}

	void FVolcano::ClassAction(uint16 Number)
	{
		constexpr uint32 Level = 1;
		switch (Number)
		{
		case VolcanoAction::Hop:
			AttackId = BodyAttack;
			if (PlayHops(Level))
			{
				EndAction(0);
			}
			return;
		case VolcanoAction::Roll:
			if (PlayRoll(Level))
			{
				EndAction(0);
			}
			return;
		default:
			return;
		}
	}

	void FVolcano::LeapInAction()
	{
		constexpr uint32 Level = 1;
		constexpr uint32 Frames = 15;
		constexpr float Pull = 0.7f;
		constexpr int32 Falling = 1, Bouncing = 7, BounceDust = 3;
		ObjectFlags[0] |= Object::OwnMotion | Object::Sixteen;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Leapt in fifteen frames to a little short of its destination, falling and landing.
			if (Sequence.OnEntry(Level, true))
			{
				const float Short = Entrance.Destination[0] - Parameters.Float(Parameter::LeapInBack) * FacingX;
				SetVelocity(LeapSpeedInFrames(Pull, Body.Motion.Position,
					{NearerX(Body.Motion.Position[0], Short), Entrance.Destination[1]}, Frames));
			}
			if (FallToLanding(Level + 1, Falling, MapAnimation(10020)))
			{
				Sequence.SetStep(Level, 1);
			}
			return;
		case 1:
			// It bounces once, by a share of the speed it landed at, and comes in where it lands again, in its dust.
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(Bouncing);
				Body.Ground.VerticalVelocity = -(Parameters.Float(Parameter::BounceUp) * Body.Ground.LandingSpeed);
				VelocityX = Parameters.Float(Parameter::BounceAcross) * VelocityX;
				return;
			}
			Gravity = Parameters.Float(Parameter::BounceGravity);
			if (Grounded())
			{
				RaiseFloorEffect(BounceDust, 0.0f);
				EndEntrance();
			}
			return;
		default:
			return;
		}
	}

	bool FVolcano::DeathSequence(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Got up first if it fell; else at once to its wait.
			if (Sequence.OnEntry(Level, true))
			{
				if (BodySprite.Animation != MapAnimation(10028))
				{
					Sequence.SetStep(Level, 1);
					return false;
				}
				SetAnimation(10029);
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(BurstWaiting);
			}
			if (static_cast<uint32>(static_cast<int64>(Parameters.Float(Parameter::BurstWait))) < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 2);
			}
			return false;
		case 2:
			// It bursts, striking what is near, and fades out.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(Burst);
				const FSpriteColour Colour = BodySprite.Colours[0];
				BodySprite.ColourTargets[0] = {Colour.R, Colour.G, Colour.B, 0};
				BodySprite.ColourFades[0] = BurstFade;
			}
			AttackId = BurstAttack;
			return AnimationEnded();
		default:
			return false;
		}
	}
}
