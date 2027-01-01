#include "Simulation/Enemies/OswaldEnemy.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Combat/DownKinds.h"
#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Enemies/OswaldEnemyParameters.h"
#include "Simulation/Math/TableArctangent.h"
#include "Simulation/Math/TableSine.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Shots/OswaldShots.h"
#include "Text/GameTables.h"

#include <algorithm>
#include <bit>
#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;
	namespace Parameter = OswaldEnemyParameter;

	namespace
	{
		constexpr float Epsilon = 1.1920929e-07f;
		constexpr float Degree = 0.017453292f;
		/** His pose's events: its first, its window, its strike. */
		constexpr uint32 FirstEvent = 1u << 0, WindowEvent = 1u << 1, StrikeEvent = 1u << 5;
		/** The box his hand marks (his knife is thrown from it, his warp begins at it, his drain holds at it) and the box
		 * his berserk flares at. */
		constexpr uint32 HandBox = 0x10, FlareBox = 0xD;
		/** The third word's bit by which the body he holds is held at his own place. */
		constexpr uint32 Walls = Contact::WallLeft | Contact::WallRight;
		/** The colour of his slash dash's after-images. */
		constexpr uint32 ImageColour = 0xC0FF2020u;
		/** The gravities of his moves: his slash dash's start and end (and his rush's), his strikes in the air, his kick
		 * upper waiting aloft, his kick fall rising. */
		constexpr float DashStartGravity = std::bit_cast<float>(0x3D8F5C29u),
			DashEndGravity = std::bit_cast<float>(0x3E570A3Eu), AirStrikeGravity = std::bit_cast<float>(0x3CAC0831u),
			KickUpperGravity = std::bit_cast<float>(0x3E0F5C29u), KickFallGravity = std::bit_cast<float>(0x3D0F5C29u);
		/** His drain's and his throw's downs of the body he holds. */
		constexpr int32 DrainDown = 2, ThrowDown = 5;

		/** A speed kept by a rate while above a least, else made that least (its sign kept). */
		float Kept(float Speed, float Rate, float Least)
		{
			if (Least < std::fabs(Speed))
			{
				return Speed * Rate;
			}
			return Speed < 0.0f ? -Least : Least;
		}

		/** A vector's length made a given one (none: no vector). */
		std::array<float, 2> ScaledTo(std::array<float, 2> V, float To)
		{
			const float Of = std::sqrt(V[0] * V[0] + V[1] * V[1]);
			if (Of < Epsilon)
			{
				return {0.0f, 0.0f};
			}
			const float Inverse = 1.0f / Of;
			return {V[0] * Inverse * To, V[1] * Inverse * To};
		}

		/** The same, its length shared out the other way (the length over the vector's, times each part), as his kicks
		 * set their speeds; the two round differently. */
		std::array<float, 2> SharedTo(std::array<float, 2> V, float To)
		{
			const float Of = std::sqrt(V[0] * V[0] + V[1] * V[1]);
			if (Of < Epsilon)
			{
				return {0.0f, 0.0f};
			}
			const float Rate = To / Of;
			return {V[0] * Rate, V[1] * Rate};
		}
	}

	void FOswaldEnemy::ClassAction(uint16 Number)
	{
		using namespace OswaldEnemyAction;
		bool bDone = false;
		switch (Number)
		{
		case Appeal:
			ObjectFlags[1] |= Object1::Weightless;
			bDone = AttackSequence(1.0f, 0.0f, 0.5f, 1, -1, 0x1D0, 0x1D1, -1, Frames(Parameter::AppealFrames), false);
			break;
		case SecondAppeal:
			ObjectFlags[1] |= Object1::Weightless;
			bDone = AttackSequence(1.0f, 0.0f, 0.5f, 1, -1, 0x1D6, 0x1D7, -1, -1, false);
			break;
		case AbsorbHold:
			bDone = AbsorbHoldSteps(1, Point);
			break;
		case Nothing:
			bDone = true;
			break;
		case Slide:
			AttackId = 0x52F;
			bDone = SlideSteps(1);
			break;
		case Jumps:
		case OneJump:
		case TwoJumps:
		case WarpJumps:
			// Drawn, or (counted) one jump more each and the last warping.
			if (Sequence.OnEntry(0, true))
			{
				if (Number == Jumps)
				{
					SetUpJumps(-1, -1);
				}
				else
				{
					SetUpJumps(Number - OneJump, Number == WarpJumps ? 1 : 0);
				}
			}
			bDone = JumpSteps(1);
			break;
		case Strikes:
			StrikesAction(4);
			return;
		case OneStrike:
			StrikesAction(1);
			return;
		case TwoStrikes:
			StrikesAction(2);
			return;
		case ThreeStrikes:
			StrikesAction(3);
			return;
		case SlashUpper:
			// His slash upper; once it strikes (or its window opens), his kick up after it.
			if (Sequence.Steps()[1] == 0)
			{
				if (SlashUpperSteps(2))
				{
					bDone = true;
				}
				else if ((Body.Motion.ContactFlags & (Contact::Struck | Contact::CancelWindow)) != 0)
				{
					Sequence.NextStep(1);
				}
			}
			else if (Sequence.Steps()[1] == 1)
			{
				bDone = KickJumpSteps(2);
			}
			break;
		case SlashDash:
			bDone = SlashDashSteps(1);
			break;
		case Knife:
			KnifeAction(-1);
			return;
		case OneKnife:
			KnifeAction(1);
			return;
		case TwoKnives:
			KnifeAction(2);
			return;
		case ThreeKnives:
			KnifeAction(3);
			return;
		case ThrustFall:
			bDone = ThrustFallSteps(1, Point);
			break;
		case Rush:
			bDone = RushSteps(1);
			break;
		case KickUpper:
			bDone = KickUpperSteps(1);
			break;
		case KickFall:
			bDone = KickFallSteps(1);
			break;
		case DrawRise:
			bDone = CastSequence(0, 0xC2, -1, Frames(Parameter::DrawRiseStart), -1, 0xC3, 0xC4);
			break;
		case FireWave:
			bDone = CastSequence(0, 0xC6, -1, Frames(Parameter::FireWaveStart), -1, 199, -1);
			break;
		case ThrowHold:
			bDone = ThrowHoldSteps(1, Point);
			break;
		case FireBurst:
			bDone = FireBurstSteps(1);
			break;
		case Rocket:
			// Its first flight counted from none; it flies on until his time for it is out.
			if (Sequence.OnEntry(0, true))
			{
				RocketCount = 0;
			}
			bDone = RocketSteps(1, static_cast<uint32>(Frames(Parameter::RocketFrames)) < Sequence.Ages()[0]);
			break;
		case BerserkOn:
			bDone = BerserkOnSteps(1, 0);
			break;
		case BerserkOff:
			bDone = BerserkOffSteps(1, 0);
			break;
		default:
			return;
		}
		if (bDone)
		{
			EndAction(0);
		}
	}

	void FOswaldEnemy::SetUpJumps(int32 Count, int32 At)
	{
		// Drawn: up to two jumps more, and which of them warps.
		if (Count < 0)
		{
			Count = std::clamp(Combat::RandomInt(Random, 0, 3), 0, 2);
			At = std::clamp(Combat::RandomInt(Random, 0, 2), 0, 1);
		}
		const bool bB = bBerserk;
		const auto Wait = [this, bB]
		{
			const int32 Least = Frames(bB ? Parameter::BJumpFallLeast : Parameter::JumpFallLeast);
			const int32 Most = Frames(bB ? Parameter::BJumpFallMost : Parameter::JumpFallMost);
			return Combat::RandomInt(Random, Least, Most + 1);
		};
		const int32 First = Wait();
		const int32 Second = Wait();
		const float Across = Parameters.Float(bB ? Parameter::BJumpSpeedX : Parameter::JumpSpeedX);
		const bool bGrounded = Grounded();
		const std::size_t Up = bB ? (bGrounded ? Parameter::BJumpGroundSpeedY : Parameter::BJumpAirSpeedY)
			: (bGrounded ? Parameter::JumpGroundSpeedY : Parameter::JumpAirSpeedY);
		ExtraJumps = Count;
		WarpAt = At;
		FallWaits = {First, Second, 0};
		JumpSpeed = {Across, -Parameters.Float(Up)};
	}

	void FOswaldEnemy::StrikesAction(int32 Count)
	{
		bool bDone = false;
		switch (Sequence.Steps()[1])
		{
		case 0:
			Sequence.SetStep(1, Grounded() ? 1 : 2);
			return;
		case 1:
			bDone = GroundStrikes(2, Count);
			break;
		case 2:
			bDone = AirStrikes(2, Count);
			break;
		default:
			return;
		}
		if (bDone)
		{
			EndAction(0);
		}
	}

	void FOswaldEnemy::KnifeAction(int32 Count)
	{
		// As it begins, the repeats still to come (drawn, the draw's sign decides: none or two); his knife, or in
		// berserk his dash.
		if (Sequence.OnEntry(0, true))
		{
			if (Count < 0)
			{
				const int32 Drawn = static_cast<int32>(Random.Next());
				Count = Drawn < 0 ? 0 : std::min(Drawn, 2);
			}
			else
			{
				Count = std::min(Count, 2);
			}
			KnifeRepeats = Count;
			KnifeSpin = 0;
			Sequence.SetStep(1, bBerserk ? 1 : 0);
		}
		bool bDone = false;
		switch (Sequence.Steps()[1])
		{
		case 0:
			bDone = KnifeSteps(2);
			break;
		case 1:
			bDone = BerserkDashSteps(2);
			break;
		default:
			return;
		}
		if (!bDone)
		{
			return;
		}
		if (Grounded())
		{
			EndAction(0);
		}
		else
		{
			Request(ObjectAction::Fall);
		}
	}

	bool FOswaldEnemy::AbsorbHoldSteps(uint32 Level, std::array<float, 2> To)
	{
		// His dash to seize a body for his drain.
		ObjectFlags[1] |= Object1::Weightless;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x6A);
				HoldKind = 0;
			}
			if (static_cast<uint32>(Frames(Parameter::AbsorbHoldWait)) < Sequence.Ages()[Level])
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x73);
			}
			AttackId = 0x540;
			if ((BodyEvents.Flags & FirstEvent) != 0)
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				VelocityX = Parameters.Float(Parameter::AbsorbHoldSpeed) * FacingX;
			}
			AttackId = 0x540;
			Drag = 0.0f;
			if ((Body.Motion.ContactFlags & Walls) != 0 || WithinReach(To, (ObjectFlags[0] & Object::Floating) != 0))
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 3:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x85);
			}
			Drag = 0.0f;
			EaseSpeeds(Parameters.Float(Parameter::AbsorbHoldSlowing), 0.0f);
			if (AnimationEnded())
			{
				SetVelocity({0.0f, 0.0f});
				return true;
			}
			return false;
		default:
			return false;
		}
	}

	bool FOswaldEnemy::ThrowHoldSteps(uint32 Level, std::array<float, 2> To)
	{
		// His dash to seize a body for his throw: in berserk without its wind-up.
		ObjectFlags[1] |= Object1::Weightless;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				HoldKind = 1;
				if (bBerserk)
				{
					Sequence.NextStep(Level);
					return false;
				}
				SetAnimation(0xBD);
			}
			if (static_cast<uint32>(Frames(Parameter::ThrowHoldWait)) < Sequence.Ages()[Level])
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0xBE);
			}
			AttackId = 0x542;
			if ((BodyEvents.Flags & FirstEvent) != 0)
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				VelocityX = Parameters.Float(Parameter::ThrowHoldSpeed) * FacingX;
			}
			AttackId = 0x542;
			Drag = 0.0f;
			if ((Body.Motion.ContactFlags & Walls) != 0 || WithinReach(To, (ObjectFlags[0] & Object::Floating) != 0))
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 3:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0xC0);
			}
			Drag = 0.0f;
			EaseSpeeds(Parameters.Float(Parameter::ThrowHoldSlowing), 0.0f);
			if (AnimationEnded())
			{
				SetVelocity({0.0f, 0.0f});
				return true;
			}
			return false;
		default:
			return false;
		}
	}

	bool FOswaldEnemy::HoldStep(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			Sequence.SetStep(Level, HoldKind == 1 ? 2 : 1);
			return false;
		case 1:
			return DrainHoldSteps(Level + 1);
		case 2:
			return ThrowHoldPlay(Level + 1);
		default:
			return false;
		}
	}

	bool FOswaldEnemy::DrainHoldSteps(uint32 Level)
	{
		// The body he holds drained by fire every so often; then let go, downed (unless his hand still holds it).
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x74);
			}
			if (BodySprite.MainTrackTurnedBack())
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
		{
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x76);
			}
			const uint32 Age = Sequence.Ages()[Level];
			if (static_cast<uint32>(Frames(Parameter::AbsorbHoldFrames)) < Age)
			{
				Sequence.NextStep(Level);
			}
			else if (Age % static_cast<uint32>(Frames(Parameter::AbsorbHoldFireEvery)) == 0)
			{
				LaunchShot(OswaldEnemyShot::DrainFire, Body.Motion.Position, {FacingX, 0.0f});
			}
			return false;
		}
		case 2:
			if (60 < Sequence.Ages()[Level])
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 3:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x82);
			}
			if (!BoxCorner(HandBox, 0))
			{
				ReleaseHeld(0.0f, DownKinds::Launch(Parameters, DrainDown));
				Sequence.NextStep(Level);
			}
			return false;
		case 4:
			return AnimationEnded();
		default:
			return false;
		}
	}

	bool FOswaldEnemy::ThrowHoldPlay(uint32 Level)
	{
		// The body he holds held at his place, then thrown back over him.
		ObjectFlags[2] |= Object2::HoldsAtPlace;
		ObjectFlags[0] |= Object::NoPush;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetVelocity({0.0f, 0.0f});
				SetAnimation(0xBF);
			}
			PaceAnimation(Parameters.Float(Parameter::ThrowHoldPace));
			if ((BodyEvents.Flags & FirstEvent) != 0)
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				ReleaseHeld(-FacingX, DownKinds::Launch(Parameters, ThrowDown));
			}
			return AnimationEnded();
		default:
			return false;
		}
	}

	bool FOswaldEnemy::SlideSteps(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x6A);
			}
			PaceAnimation(Parameters.Float(Parameter::SlidePace));
			if (BodySprite.MainTrackTurnedBack())
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
			ObjectFlags[0] |= Object::NoPush;
			return AttackSequence(1.0f, Parameters.Float(Parameter::SlideSpeed), Parameters.Float(Parameter::SlideSlowing),
				Level + 1, -1, 0x6B, 0x6E, -1, -1, false);
		default:
			return false;
		}
	}

	bool FOswaldEnemy::JumpSteps(uint32 Level)
	{
		// His crouch, his jump, his fall; between them, while jumps are left, another (or his warp) once he has fallen
		// his wait.
		ObjectFlags[0] |= Object::OwnMotion;
		const bool bB = bBerserk;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				++JumpCount;
				VelocityX = 0.0f;
				SetAnimation(10016);
			}
			if (AnimationEnded())
			{
				SetVelocity({JumpSpeed[0] * FacingX, JumpSpeed[1]});
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(10017);
			}
			if (0.0f <= Body.Ground.VerticalVelocity)
			{
				Sequence.SetStep(Level, 2);
			}
			Gravity = Parameters.Float(bB ? Parameter::BJumpRiseGravity : Parameter::JumpRiseGravity);
			return false;
		case 2:
			// (His count never passes his jumps' but by a jump begun before he had landed from another; then he falls.)
			if (ExtraJumps <= JumpCount
				|| Sequence.Ages()[Level] <= static_cast<uint32>(FallWaits[static_cast<std::size_t>(JumpCount)]))
			{
				if (FallToLanding(Level + 1, MapAnimation(10018), MapAnimation(10020)))
				{
					JumpCount = -1;
					return true;
				}
				Gravity = Parameters.Float(bB ? Parameter::BJumpFallGravity : Parameter::JumpFallGravity);
				return false;
			}
			Sequence.SetStep(Level, JumpCount != WarpAt ? 0 : 3);
			return false;
		case 3:
			if (WarpSteps(Level + 1))
			{
				Sequence.SetStep(Level, JumpCount < ExtraJumps ? 0 : 2);
			}
			return false;
		default:
			return false;
		}
	}

	bool FOswaldEnemy::WarpSteps(uint32 Level)
	{
		// Gone at his hand, drifting unseen (now and then turned toward his target), and back a little ahead and
		// below.
		ObjectFlags[0] |= Object::OwnMotion | Object::Sixteen;
		ObjectFlags[1] |= Object1::AirAttacking;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				++JumpCount;
				SetVelocity({0.0f, 0.0f});
				SetAnimation(0x1B);
				WarpPoint = Body.Motion.Position;
			}
			Gravity = 0.0f;
			if (const std::optional<std::array<float, 2>> Hand = BoxCorner(HandBox, 0))
			{
				WarpPoint = *Hand;
			}
			if (AnimationEnded())
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
		{
			if (Sequence.OnEntry(Level, true))
			{
				Body.Motion.Position = WarpPoint;
				SetAnimation(0x1C);
				SetVelocity({0.0f, 0.0f});
			}
			const float Across = Parameters.Float(Parameter::WarpSpeedX);
			const float Down = Parameters.Float(Parameter::WarpSpeedY);
			if (Random.Next() % 30u == 0)
			{
				FacingX = Engaged != nullptr ? SideOf(Body.Motion.Position[0], Engaged->Body.Motion.Position[0])
					: FacingX;
			}
			VelocityX = Across * FacingX;
			Body.Ground.VerticalVelocity = Down;
			Gravity = 0.0f;
			const bool bGrounded = Grounded();
			if (static_cast<uint32>(Frames(Parameter::WarpFrames)) <= Sequence.Ages()[Level] || bGrounded)
			{
				Sequence.NextStep(Level);
			}
			return false;
		}
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				Body.Motion.Position[0] = FacingX * 90.0f + Body.Motion.Position[0];
				Body.Motion.Position[1] = Body.Motion.Position[1] + 100.0f;
				SetVelocity({0.0f, 0.0f});
				SetAnimation(0x1D);
			}
			Gravity = 0.0f;
			return AnimationEnded();
		default:
			return false;
		}
	}

	bool FOswaldEnemy::GroundStrikes(uint32 Level, int32 Count)
	{
		// Up to four strikes, each but the last cut short by its window while more are to come; the last held a while.
		const float Rate = BerserkRate();
		const auto Strike = [this, Level, Rate](int32 Index, int32 Attack, int32 Pose, bool bCancel)
		{
			AttackId = Attack;
			const std::size_t Speed = Parameter::StrikeSpeed + static_cast<std::size_t>(Index) * 2;
			return AttackSequence(1.0f, Parameters.Float(Speed) * Rate, Parameters.Float(Speed + 1), Level + 1, -1, Pose,
				-1, -1, -1, bCancel);
		};
		switch (Sequence.Steps()[Level])
		{
		case 0:
		case 1:
		case 2:
		{
			const int32 Index = Sequence.Steps()[Level];
			if (Strike(Index, 0x532 + Index, 0x54 + Index, Index + 1 < Count))
			{
				if (Count < Index + 2)
				{
					return true;
				}
				Sequence.NextStep(Level);
			}
			return false;
		}
		case 3:
			if (Strike(3, 0x535, 0x57, false))
			{
				return true;
			}
			if (BodySprite.Animation == 0x57 && 30.0f <= BodySprite.TimeUnlooped)
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 4:
			AttackId = 0x536;
			return AnimationEnded();
		default:
			return false;
		}
	}

	bool FOswaldEnemy::AirStrikes(uint32 Level, int32 Count)
	{
		// The same in the air, hanging; back on the ground, a fall.
		Gravity = AirStrikeGravity;
		ObjectFlags[0] |= Object::OwnMotion;
		PaceAnimation(Parameters.Float(Parameter::AirStrikePace));
		if (Grounded())
		{
			Request(ObjectAction::Fall);
			return false;
		}
		const float Rate = BerserkRate();
		const auto Strike = [this, Level, Rate](int32 Index, int32 Attack, int32 Pose, bool bCancel)
		{
			AttackId = Attack;
			const std::size_t Speed = Parameter::AirStrikeSpeed + static_cast<std::size_t>(Index) * 2;
			return AttackSequence(1.0f, Rate * Parameters.Float(Speed), Parameters.Float(Speed + 1), Level + 1, -1, Pose,
				-1, -1, -1, bCancel);
		};
		switch (Sequence.Steps()[Level])
		{
		case 0:
		case 1:
		case 2:
		{
			const int32 Index = Sequence.Steps()[Level];
			if (Index == 0 && Sequence.OnEntry(Level, true))
			{
				Body.Ground.VerticalVelocity = 0.0f;
			}
			const bool bPlayed = Strike(Index, 0x537 + Index, 0x8A + Index, Index + 1 < Count);
			if (Count < Index + 2)
			{
				return bPlayed;
			}
			if (bPlayed)
			{
				Sequence.NextStep(Level);
			}
			return false;
		}
		case 3:
			if (Strike(3, 0x53A, 0x8D, true))
			{
				return true;
			}
			if (BodySprite.Animation == 0x8D && 30.0f <= BodySprite.TimeUnlooped)
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 4:
			AttackId = 0x53B;
			if (!AnimationEnded())
			{
				return false;
			}
			VelocityX = 0.0f;
			Request(ObjectAction::Fall);
			return true;
		default:
			return false;
		}
	}

	bool FOswaldEnemy::SlashUpperSteps(uint32 Level)
	{
		AttackId = 0x53C;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x62);
			}
			PaceAnimation(Parameters.Float(Parameter::SlashUpperPace));
			if ((BodyEvents.Flags & FirstEvent) != 0)
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
			return AnimationEnded();
		default:
			return false;
		}
	}

	bool FOswaldEnemy::KickJumpSteps(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(99);
			}
			if ((BodyEvents.Flags & FirstEvent) != 0)
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				SetVelocity({Parameters.Float(Parameter::KickJumpSpeedX) * FacingX,
					-Parameters.Float(Parameter::KickJumpSpeedY)});
			}
			ObjectFlags[0] |= Object::OwnMotion;
			AttackId = 0x53F;
			return AnimationEnded();
		default:
			return false;
		}
	}

	bool FOswaldEnemy::SlashDashSteps(uint32 Level)
	{
		// His wind-up, hanging; his dash slowing, then braking (his after-images behind him); his end.
		ObjectFlags[0] |= Object::OwnMotion | Object::NoPush;
		const auto AfterImage = [this, Level]
		{
			RaiseAfterImage(Sequence.Ages()[Level], Frames(Parameter::SlashDashImageEvery),
				Frames(Parameter::SlashDashImageFrames), Frames(Parameter::SlashDashImageFade), ImageColour, false);
		};
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x93);
				SetVelocity({0.0f, 0.0f});
			}
			Gravity = DashStartGravity;
			PaceAnimation(Parameters.Float(Parameter::SlashDashPace));
			if ((BodyEvents.Flags & FirstEvent) != 0)
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				VelocityX = Parameters.Float(Parameter::SlashDashSpeed) * FacingX;
				Body.Ground.VerticalVelocity = 0.0f;
			}
			Gravity = 0.0f;
			Drag = 0.0f;
			AttackId = 0x543;
			VelocityX = Ease(VelocityX, Parameters.Float(Parameter::SlashDashSlowing));
			if (std::fabs(VelocityX) < Parameters.Float(Parameter::SlashDashBrakeFrom)
				|| (Body.Motion.ContactFlags & Walls) != 0)
			{
				Sequence.NextStep(Level);
			}
			AfterImage();
			return false;
		case 2:
			Gravity = 0.0f;
			Drag = 0.0f;
			AttackId = 0x544;
			VelocityX = Ease(VelocityX, Parameters.Float(Parameter::SlashDashBrake));
			if (std::fabs(VelocityX) < Parameters.Float(Parameter::SlashDashEndSpeed))
			{
				Sequence.NextStep(Level);
			}
			AfterImage();
			return false;
		case 3:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(Grounded() ? 0x6C : 0x94);
			}
			Gravity = DashEndGravity;
			Drag = 0.0f;
			VelocityX = Ease(VelocityX, Parameters.Float(Parameter::SlashDashEndSlowing));
			if (!AnimationEnded())
			{
				return false;
			}
			VelocityX = 0.0f;
			if (Grounded())
			{
				return true;
			}
			Request(ObjectAction::Fall);
			return false;
		default:
			return false;
		}
	}

	bool FOswaldEnemy::KnifeSteps(uint32 Level)
	{
		// His knife thrown from his hand as he steps back; once it has struck (or a while after), he flies to it; his
		// strike as he reaches it, which (its window open) may begin again while repeats are left; or, never reaching
		// it, his knife called back and caught.
		ObjectFlags[0] |= Object::OwnMotion | Object::NoPush;
		FOswaldKnife* const Thrown = ThrownKnife;
		const uint32 Age = Sequence.Ages()[Level];
		const uint32 Sub = Level + 1;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				KnifeSpin = Combat::RandomInt(Random, 0, Frames(Parameter::KnifeSpinWait) + 1);
				FacingX = Engaged != nullptr ? SideOf(Body.Motion.Position[0], Engaged->Body.Motion.Position[0])
					: FacingX;
				SetAnimation(0x97);
			}
			Drag = 0.0f;
			Gravity = 0.0f;
			DampSpeed(0.88f, 0.0f);
			switch (Sequence.Steps()[Sub])
			{
			case 0:
			{
				PaceAnimation(Parameters.Float(Parameter::KnifePace));
				const std::optional<std::array<float, 2>> Hand = BoxCorner(HandBox, 0);
				if (!Hand)
				{
					return false;
				}
				LaunchShot(OswaldEnemyShot::Knife, {(*Hand)[0], (*Hand)[1] + 20.0f}, {FacingX, 0.0f});
				Sequence.NextStep(Sub);
				return false;
			}
			case 1:
				if (Sequence.OnEntry(Sub, true))
				{
					VelocityX = Parameters.Float(Parameter::KnifeBack) * FacingX + VelocityX;
				}
				if (static_cast<uint32>(Frames(Parameter::KnifeWait)) < Age)
				{
					// Struck, it spins a while where it is; else he flies to it.
					const bool bStruck = Thrown != nullptr && (Thrown->Body.Motion.ContactFlags & Contact::Struck) != 0;
					Sequence.NextStep(bStruck ? Sub : Level);
				}
				return false;
			case 2:
			{
				const uint32 Spin = static_cast<uint32>(Frames(Parameter::KnifeSpinWait));
				if (Age < static_cast<uint32>(KnifeSpin) && Age < Spin)
				{
					return false;
				}
				if (static_cast<uint32>(Frames(Parameter::KnifeSecondWait)) < Age)
				{
					Sequence.NextStep(Level);
				}
				return false;
			}
			default:
				return false;
			}
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x98);
				if (Thrown != nullptr)
				{
					Thrown->StopStriking();
				}
			}
			Drag = 0.0f;
			Gravity = 0.0f;
			AttackId = 0x472;
			if (Thrown != nullptr)
			{
				// At the knife (a little above it), until he reaches or passes it.
				const std::array<float, 2> Its = Thrown->Body.Motion.Position;
				const std::array<float, 2> Goal{NearerX(Body.Motion.Position[0], Its[0]), Its[1] + 120.0f};
				const std::array<float, 2> Way = ScaledTo({Goal[0] - Body.Motion.Position[0],
					Goal[1] - Body.Motion.Position[1]}, Parameters.Float(Parameter::KnifeFlight));
				SetVelocity(Way);
				const float Next = Way[0] + Body.Motion.Position[0];
				if (std::fabs(Way[0]) < Epsilon || (FacingX <= 0.0f ? Next <= Goal[0] : Goal[0] <= Next))
				{
					Sequence.NextStep(Level);
				}
			}
			// (Reaching it as his time runs out, or at a wall, he passes his strike by.)
			if (0x3D <= Age || (Body.Motion.ContactFlags & Walls) != 0)
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				if ((Body.Motion.ContactFlags & Contact::Struck) != 0 && Objects != nullptr)
				{
					Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Horizontal, 1);
					Objects->RequestHitStop(15);
				}
				SetAnimation(0x99);
				if (Thrown != nullptr)
				{
					Thrown->EndTask();
				}
			}
			KeepSpeedAcross(0.88f, 0.0f);
			// His speed down set, then kept by no share: none at all.
			Body.Ground.VerticalVelocity = Kept(-5.0f, 0.0f, 0.0f);
			Drag = 0.0f;
			Gravity = -1.9f;
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, 4);
			}
			if ((BodyEvents.Flags & WindowEvent) != 0 && 0 < KnifeRepeats)
			{
				--KnifeRepeats;
				Body.Motion.ContactFlags |= Contact::SkipToMarker;
				Sequence.SetStep(Level, 0);
			}
			return false;
		case 3:
			Drag = 0.0f;
			Gravity = 0.0f;
			DampSpeed(0.88f, 0.0f);
			switch (Sequence.Steps()[Sub])
			{
			case 0:
				if (Sequence.OnEntry(Sub, true))
				{
					if (Thrown != nullptr)
					{
						Thrown->LetOwnerGo();
						return false;
					}
				}
				else if (Thrown != nullptr)
				{
					return false;
				}
				Sequence.NextStep(Sub);
				return false;
			case 1:
				if (Sequence.OnEntry(Sub, true))
				{
					SetAnimation(0x9A);
				}
				if (AnimationEnded())
				{
					Sequence.SetStep(Level, 4);
				}
				return false;
			default:
				return false;
			}
		case 4:
			ObjectFlags[0] &= ~(Object::Floating | Object::OwnMotion);
			return true;
		default:
			return false;
		}
	}

	bool FOswaldEnemy::BerserkDashSteps(uint32 Level)
	{
		// In berserk in place of his knife: thrown back and up, then off at his angle (turned along his flight), held
		// to a limit once he strikes; his end, which (its window open) may begin again while repeats are left.
		ObjectFlags[0] |= Object::OwnMotion | Object::Walking;
		const bool bStruck = (Body.Motion.ContactFlags & Contact::Struck) != 0;
		const float StruckLimit = Parameters.Float(Parameter::BDashStruckLimit);
		switch (Sequence.Steps()[Level])
		{
		case 2:
		{
			if (Sequence.OnEntry(Level, true))
			{
				if (bStruck)
				{
					LimitSpeed(StruckLimit);
				}
				SetAnimation(0x94);
				Body.Ground.VerticalVelocity = Parameters.Float(Parameter::BDashEndRise);
			}
			Gravity = Parameters.Float(Parameter::BDashEndGravity);
			const float Share = Parameters.Float(bStruck ? Parameter::BDashEndKeepStruck : Parameter::BDashEndKeep);
			KeepSpeedAcross(Share, 0.0f);
			Body.Ground.VerticalVelocity = Kept(Body.Ground.VerticalVelocity, Share, 0.0f);
			if (AnimationEnded())
			{
				return true;
			}
			break;
		}
		case 1:
		{
			if (Sequence.OnEntry(Level, true))
			{
				DrawTurn = 0.0f;
				const float Speed = Parameters.Float(Parameter::BDashSpeed);
				const uint16 Turn = Simulation::TableAngle(Parameters.Float(Parameter::BDashAngle) * Degree);
				const std::span<const float> Quarter = GameQuarterSine();
				VelocityX = Speed * FacingX * Simulation::TableSine(Quarter, static_cast<uint16>(Turn + 0x4000));
				Body.Ground.VerticalVelocity = Simulation::TableSine(Quarter, Turn) * Speed;
			}
			AttackId = 0x487;
			ObjectFlags[0] |= Object::OwnMotion;
			Gravity = Parameters.Float(Parameter::BDashGravity);
			Drag = 0.0f;
			DampSpeed(Parameters.Float(Parameter::BDashKeep), 0.0f);
			float Turn = static_cast<float>(Simulation::TableArctangent(Body.Ground.VerticalVelocity, VelocityX))
				* 9.58738e-05f;
			if (FacingX < 0.0f)
			{
				Turn = 3.1415927f - FacingX * Turn;
			}
			DrawTurn = Turn;
			if (bStruck)
			{
				LimitSpeed(StruckLimit);
			}
			if (static_cast<uint32>(static_cast<int32>(Parameters.Float(Parameter::BDashFrames)))
				<= Sequence.Ages()[Level])
			{
				if (bStruck && Objects != nullptr)
				{
					Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Horizontal, 2);
					Objects->RequestHitStop(20);
				}
				Sequence.SetStep(Level, 2);
				Sequence.StopRepeating = true;
			}
			break;
		}
		case 0:
			AttackId = 0x487;
			ObjectFlags[0] |= Object::OwnMotion;
			if (Sequence.OnEntry(Level, true))
			{
				FacingX = Engaged != nullptr ? SideOf(Body.Motion.Position[0], Engaged->Body.Motion.Position[0])
					: FacingX;
				SetAnimation(0x93);
				VelocityX = Parameters.Float(Parameter::BDashBackX) * FacingX;
				Body.Ground.VerticalVelocity = Parameters.Float(Parameter::BDashBackY);
			}
			Gravity = Parameters.Float(Parameter::BDashBeginGravity);
			KeepSpeedAcross(Parameters.Float(Parameter::BDashBeginSlowing), 0.0f);
			if (TakeLaunchEvent())
			{
				Sequence.SetStep(Level, 1);
			}
			break;
		default:
			break;
		}
		// Ten frames in, its window open, a repeat begins it again.
		if (9 < Sequence.Ages()[Level] && (BodyEvents.Flags & WindowEvent) != 0 && 0 < KnifeRepeats)
		{
			--KnifeRepeats;
			Body.Motion.ContactFlags |= Contact::SkipToMarker;
			Sequence.SetStep(Level, 0);
		}
		return false;
	}

	bool FOswaldEnemy::ThrustFallSteps(uint32 Level, std::array<float, 2> To)
	{
		// Up (across toward his point when it lies ahead beyond his short range), down hard, and a quake where he
		// lands.
		switch (Sequence.Steps()[Level])
		{
		case 0:
		{
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(200);
				float Across = 0.0f;
				if (LiesAhead(To[0]) && Ranges()[1] < DistanceAcrossTo(To[0]))
				{
					Across = Parameters.Float(Parameter::ThrustRiseX);
				}
				VelocityX = Across * FacingX;
				Body.Ground.VerticalVelocity = -Parameters.Float(Parameter::ThrustRiseY);
			}
			ObjectFlags[0] |= Object::OwnMotion | Object::NoPush;
			Gravity = Parameters.Float(Parameter::ThrustGravity);
			PaceAnimation(Parameters.Float(Parameter::ThrustPace));
			if ((BodyEvents.Flags & FirstEvent) != 0)
			{
				Sequence.NextStep(Level);
			}
			else if ((BodyEvents.Flags & StrikeEvent) != 0)
			{
				Sequence.NextStep(1);
			}
			return false;
		}
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				SetVelocity({0.0f, Parameters.Float(Parameter::ThrustSpeed)});
			}
			ObjectFlags[0] |= Object::OwnMotion | Object::NoPush;
			AttackId = 0x54C;
			if (Grounded())
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0xC9);
				LaunchGroundShot(OswaldEnemyShot::ThrustQuake, Body.Motion.Position, {FacingX, 0.0f}, 0, 1.0f, 100000.0f,
					320.0f);
			}
			ObjectFlags[1] |= Object1::Weightless;
			AttackId = 0x54D;
			return AnimationEnded();
		default:
			return false;
		}
	}

	bool FOswaldEnemy::RushSteps(uint32 Level)
	{
		// His wind-up (on the ground or hanging aloft); his rush at the berserk's speed, slowing to its least; his
		// finish; his end.
		ObjectFlags[0] |= Object::OwnMotion;
		ObjectFlags[1] |= Object1::Weightless;
		Drag = 0.0f;
		Gravity = 0.0f;
		const float Rate = Parameters.Float(Parameter::BerserkRate);
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				if (!Grounded())
				{
					Sequence.SetStep(Level, 1);
					return false;
				}
				SetAnimation(0xAB);
				SetVelocity({0.0f, 0.0f});
			}
			if (static_cast<uint32>(Frames(Parameter::RushWait)) < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 2);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0xB0);
				SetVelocity({0.0f, 0.0f});
			}
			Gravity = DashStartGravity;
			if (static_cast<uint32>(Frames(Parameter::RushAirWait)) < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 2);
			}
			return false;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(Grounded() ? 0xAC : 0xB1);
			}
			if ((BodyEvents.Flags & FirstEvent) != 0)
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 3:
			if (Sequence.OnEntry(Level, true))
			{
				VelocityX = Parameters.Float(Parameter::RushSpeed) * Rate * FacingX;
				Body.Ground.VerticalVelocity = 0.0f;
			}
			AttackId = Grounded() ? 0x546 : 0x547;
			VelocityX = Ease(VelocityX, Parameters.Float(Parameter::RushSlowing), Rate * Parameters.Float(Parameter::RushLeast));
			if (static_cast<uint32>(Frames(Parameter::RushFrames)) < Sequence.Ages()[Level])
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 4:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(Grounded() ? 0xAD : 0xB2);
			}
			if ((BodyEvents.Flags & FirstEvent) != 0)
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 5:
			if (Sequence.OnEntry(Level, true))
			{
				VelocityX = Parameters.Float(Parameter::RushFinishSpeed) * Rate * FacingX;
				Body.Ground.VerticalVelocity = 0.0f;
			}
			AttackId = 0x548;
			VelocityX = Ease(VelocityX, Parameters.Float(Parameter::RushFinishSlowing));
			if ((BodyEvents.Flags & WindowEvent) != 0)
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 6:
			Gravity = DashEndGravity;
			VelocityX = Ease(VelocityX, Parameters.Float(Parameter::RushFinishSlowing));
			if (!AnimationEnded())
			{
				return false;
			}
			SetVelocity({0.0f, 0.0f});
			if (Grounded())
			{
				return true;
			}
			Request(ObjectAction::Fall);
			return false;
		default:
			return false;
		}
	}

	bool FOswaldEnemy::KickUpperSteps(uint32 Level)
	{
		// His wind-up (on the ground or hanging aloft), his kick up and ahead, slowing; his end.
		ObjectFlags[0] |= Object::OwnMotion;
		ObjectFlags[1] |= Object1::Weightless;
		Drag = 0.0f;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				if (!Grounded())
				{
					Sequence.SetStep(Level, 1);
					return false;
				}
				SetAnimation(0xB5);
				SetVelocity({0.0f, 0.0f});
			}
			if (static_cast<uint32>(Frames(Parameter::KickUpperWait)) < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 2);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0xB7);
				SetVelocity({0.0f, 0.0f});
			}
			Gravity = KickUpperGravity;
			if (static_cast<uint32>(Frames(Parameter::KickUpperAirWait)) < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 2);
			}
			return false;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(Grounded() ? 0xB6 : 0xB8);
			}
			if ((BodyEvents.Flags & FirstEvent) != 0)
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 3:
			if (Sequence.OnEntry(Level, true))
			{
				SetVelocity(SharedTo({FacingX, -1.0f}, Parameters.Float(Parameter::KickUpperSpeed)));
			}
			Gravity = 0.0f;
			AttackId = 0x549;
			EaseSpeeds(Parameters.Float(Parameter::KickUpperSlowing), 0.0f);
			if ((BodyEvents.Flags & WindowEvent) != 0)
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 4:
			PaceAnimation(Parameters.Float(Parameter::KickUpperEndPace));
			VelocityX = Ease(VelocityX, Parameters.Float(Parameter::KickUpperBrake));
			if (AnimationEnded())
			{
				SetVelocity({0.0f, 0.0f});
				return true;
			}
			return false;
		default:
			return false;
		}
	}

	bool FOswaldEnemy::KickFallSteps(uint32 Level)
	{
		// Back and up, slowing; then down and ahead, gaining, until he lands; his landing.
		ObjectFlags[0] |= Object::OwnMotion;
		ObjectFlags[1] |= Object1::Weightless;
		switch (Sequence.Steps()[Level])
		{
		case 0:
		{
			const float Rise = Parameters.Float(Parameter::KickFallRise);
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0xB9);
				SetVelocity({-(Rise * FacingX), -Rise});
			}
			EaseSpeeds(Parameters.Float(Parameter::KickFallRiseSlowing), 0.0f);
			Gravity = KickFallGravity;
			if (static_cast<uint32>(Frames(Parameter::KickFallWait)) < Sequence.Ages()[Level])
			{
				SetVelocity({0.0f, 0.0f});
				Sequence.NextStep(Level);
			}
			return false;
		}
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0xBA);
			}
			Gravity = 0.0f;
			if ((BodyEvents.Flags & FirstEvent) != 0)
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				SetVelocity(SharedTo({FacingX, 0.8f}, Parameters.Float(Parameter::KickFallGain)));
			}
			Gravity = 0.0f;
			AttackId = 0x54A;
			GainSpeeds(Parameters.Float(Parameter::KickFallGain), Parameters.Float(Parameter::KickFallSpeed));
			if (Grounded())
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 3:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0xBB);
				SetVelocity({0.0f, 0.0f});
			}
			PaceAnimation(Parameters.Float(Parameter::KickFallEndPace));
			return AnimationEnded();
		default:
			return false;
		}
	}

	bool FOswaldEnemy::FireBurstSteps(uint32 Level)
	{
		// His cast; once it is far enough in, his fire burst where he stands and a wave each way along the ground, a
		// little later.
		const uint16 Step = Sequence.Steps()[Level];
		if (Step == 2)
		{
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0xC4);
			}
			return (BodyEvents.Flags & WindowEvent) != 0;
		}
		if (2 < Step)
		{
			return false;
		}
		if (Step == 0)
		{
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0xC3);
			}
			if (22.0f <= BodySprite.TimeUnlooped)
			{
				Sequence.NextStep(Level);
			}
		}
		// (Its first step runs on into the second.)
		if (Sequence.OnEntry(Level, true))
		{
			const std::array<float, 2> Place = Body.Motion.Position;
			LaunchShot(OswaldEnemyShot::FireBurst, Place, {FacingX, 0.0f});
			LaunchShot(OswaldEnemyShot::FireWave, {Place[0] + FacingX * 160.0f, Place[1]}, {FacingX, 0.0f}, 15);
			LaunchShot(OswaldEnemyShot::FireWave, {Place[0] - FacingX * 160.0f, Place[1]}, {-FacingX, 0.0f}, 15);
		}
		if (BodySprite.MainTrackTurnedBack())
		{
			Sequence.NextStep(Level);
		}
		return false;
	}

	bool FOswaldEnemy::RocketSteps(uint32 Level, bool bTimeUp)
	{
		// Thrown back and up (none while high above a target level with or below him); his rocket's flight ahead,
		// gaining, its flames behind him, until its time is out or his target has passed behind him; his slowing,
		// risen a little when low; again until his time is out; then his fall and landing.
		ObjectFlags[0] |= Object::OwnMotion;
		const auto Flames = [this](int32 Animation)
		{
			if (FStageEffect* Flame = RaiseOwnEffect(Animation))
			{
				Flame->Place = Body.Motion.Position;
				Flame->Direction = {FacingX, 0.0f};
			}
		};
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				float Up = 0.0f;
				if (Engaged != nullptr && Engaged->CanBeTargeted())
				{
					if (NotFacing(Engaged))
					{
						FacingX = -FacingX;
					}
					const bool bHigh = Parameters.Float(Parameter::BoundaryHeight) < HeightAboveFloor();
					const bool bTargetLevel = Body.Motion.Position[1] <= Engaged->Body.Motion.Position[1];
					if (!bHigh || !bTargetLevel)
					{
						const bool bFirst = RocketCount == 0;
						const float Most = Parameters.Float(bFirst ? Parameter::RocketFirstRiseMost
							: Parameter::RocketRiseMost);
						const float Least = Parameters.Float(bFirst ? Parameter::RocketFirstRiseLeast
							: Parameter::RocketRiseLeast);
						Up = Combat::RandomBetween(Random, -Most, -Least);
					}
				}
				SetVelocity({-(Parameters.Float(Parameter::RocketRiseX) * FacingX), Up});
				SetAnimation(Grounded() ? 0x2D : 0x31);
				++RocketCount;
			}
			ObjectFlags[0] |= Object::NoPush;
			if (AnimationEnded() || (0.0f < Body.Ground.VerticalVelocity && HeightAboveFloor() < 30.0f))
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
		{
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(299);
				VelocityX = Parameters.Float(Parameter::RocketGain) * FacingX;
				Body.Ground.VerticalVelocity = 0.0f;
			}
			ObjectFlags[0] |= Object::Floating | Object::Rising | Object::NoPush;
			VelocityX = Gain(VelocityX, Parameters.Float(Parameter::RocketGain), Parameters.Float(Parameter::RocketSpeed));
			AttackId = 0x554;
			if (static_cast<uint32>(Frames(Parameter::RocketMostFrames)) < Sequence.Ages()[Level])
			{
				Sequence.NextStep(Level);
			}
			else if (static_cast<uint32>(Frames(Parameter::RocketLeastFrames)) < Sequence.Ages()[Level]
				&& (Engaged == nullptr || !Engaged->CanBeTargeted() || NotFacing(Engaged)))
			{
				Sequence.NextStep(Level);
			}
			if (Sequence.Ages()[Level] % 3 == 0)
			{
				constexpr int32 Looks[] = {0x12F, 0x130, 0x131};
				constexpr int32 Weights[] = {0x4CCC, 0x4CCC, 0x4CCC};
				Flames(Combat::WeightedPick(Random, Looks, Weights, 0xE664u));
			}
			return false;
		}
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(300);
				if (HeightAboveFloor() <= Parameters.Float(Parameter::LimitHeight))
				{
					Body.Ground.VerticalVelocity = -10.0f;
				}
				Flames(0x133);
			}
			ObjectFlags[0] |= Object::NoPush | Object::Rising;
			VelocityX = Ease(VelocityX, Parameters.Float(Parameter::RocketSlowing));
			if (std::fabs(VelocityX) < 3.0f || Grounded())
			{
				Sequence.SetStep(Level, bTimeUp ? 3 : 0);
			}
			return false;
		case 3:
			ObjectFlags[0] |= Object::NoPush;
			if (Grounded())
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 4:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x15);
			}
			return AnimationEnded();
		default:
			return false;
		}
	}

	bool FOswaldEnemy::BerserkOnSteps(uint32 Level, uint32 Wait)
	{
		// His call; a flare at his hand; berserk once played.
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0xD2);
			}
			if ((BodyEvents.Flags & WindowEvent) != 0)
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
			if (Wait < Sequence.Ages()[Level])
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0xD3);
			}
			if (const std::optional<std::array<float, 2>> Flare = BoxCorner(FlareBox, 0))
			{
				if (FStageEffect* Effect = RaiseCommonEffect(0x1A1))
				{
					Effect->Place = *Flare;
				}
				Sequence.NextStep(Level);
			}
			return false;
		case 3:
			if (!AnimationEnded())
			{
				return false;
			}
			bBerserk = true;
			return true;
		default:
			return false;
		}
	}

	bool FOswaldEnemy::BerserkOffSteps(uint32 Level, uint32 Wait)
	{
		ObjectFlags[1] |= Object1::Weightless;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				bBerserk = false;
				SetAnimation(0x17E);
			}
			if ((BodyEvents.Flags & WindowEvent) != 0)
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
			if (Wait < Sequence.Ages()[Level])
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x17F);
			}
			return AnimationEnded();
		default:
			return false;
		}
	}

	bool FOswaldEnemy::CastSpell(uint32 Level, int32)
	{
		switch (Action())
		{
		case OswaldEnemyAction::FireWave:
			return FireWaveSpell(Level);
		case OswaldEnemyAction::DrawRise:
			return DrawRiseSpell(Level);
		default:
			return true;
		}
	}

	bool FOswaldEnemy::DrawRiseSpell(uint32 Level)
	{
		// Its pillar as it begins; a while into it, bodies about him drawn in toward him.
		const uint32 Age = Sequence.Ages()[Level];
		if (static_cast<uint32>(Frames(Parameter::DrawRiseFrames)) < Age)
		{
			return true;
		}
		if (Sequence.OnEntry(Level, true))
		{
			LaunchShot(OswaldEnemyShot::DrawRise, Body.Motion.Position, {FacingX, 0.0f});
		}
		if (static_cast<uint32>(Frames(Parameter::DrawRisePullFrom)) < Sequence.Ages()[Level]
			&& Sequence.Ages()[Level] < static_cast<uint32>(Frames(Parameter::DrawRisePullUntil)) && Objects != nullptr)
		{
			FForceZone Pull;
			Pull.Point = Body.Motion.Position;
			Pull.Power = Parameters.Float(Parameter::DrawRisePull);
			const std::optional<FStrikeBox> Area = PlacedZone(2);
			Pull.Area = Area ? *Area : FStrikeBox{100000.0f, 100000.0f, -100000.0f, -100000.0f, 0.0f};
			Pull.Owner = this;
			Objects->AddForceZone(Pull);
		}
		return false;
	}

	bool FOswaldEnemy::FireWaveSpell(uint32 Level)
	{
		// His fire wave's first wave, ahead of him as his pose looses it.
		if (AnimationEnded())
		{
			return true;
		}
		AttackId = 0x54F;
		if (Sequence.Steps()[Level] == 0 && (BodyEvents.Flags & FirstEvent) != 0)
		{
			const std::array<float, 2> Place = Body.Motion.Position;
			LaunchShot(OswaldEnemyShot::FireWave, {Place[0] + FacingX * 160.0f, Place[1]}, {FacingX, 0.0f});
			Sequence.NextStep(Level);
		}
		return false;
	}

	bool FOswaldEnemy::CounterStep(uint32 Level)
	{
		Gravity = 0.0f;
		ObjectFlags[1] |= Object1::Weightless;
		ObjectFlags[0] |= Object::OwnMotion;
		switch (Sequence.Steps()[Level])
		{
		case 0:
		{
			uint16 Next = 1;
			if (Engaged != nullptr && Engaged->CanBeTargeted() && LiesAhead(Engaged->Body.Motion.Position[0])
				&& Ranges()[1] < DistanceAcross(*Engaged, false)
				&& DistanceDown(*Engaged, false) <= Parameters.Float(Parameter::BoundaryHeight))
			{
				Next = 4;
			}
			Sequence.SetStep(Level, Next);
			return false;
		}
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = 0.0f;
			}
			if (PlayToEnd(Level + 1, Grounded() ? 0x59 : 0x8F))
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(Grounded() ? 0x5A : 0x90);
			}
			AttackId = 0x530;
			if (12.0f <= BodySprite.TimeUnlooped)
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 3:
			AttackId = 0x531;
			return AnimationEnded();
		case 4:
			if (Sequence.OnEntry(Level, true))
			{
				const FRefinedObject& Across = Engaged != nullptr ? *Engaged : *this;
				Point = {Across.Body.Motion.Position[0], Body.Motion.Position[1]};
			}
			return AbsorbHoldSteps(Level + 1, Point);
		default:
			return false;
		}
	}
}
