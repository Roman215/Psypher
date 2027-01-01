#include "Simulation/Player/Velvet.h"

#include "Simulation/ActorStageMotion.h"
#include "Simulation/Combat/WhipSlam.h"
#include "Simulation/Math/EasedProgress.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/PlayerFlags.h"
#include "Simulation/Player/PlayerMotion.h"
#include "Simulation/Player/VelvetParameters.h"

#include <cmath>

namespace Psypher
{
	using namespace PlayerFlags;
	using namespace PlayerMotion;
	namespace Parameter = VelvetParameter;

	namespace
	{
		/** Her whip's strikes that catch a body, the chains she swings and the slams that rise where the body comes
		 * down: the whip's and the slam's, each slam's first the one a further swing follows. */
		constexpr int32 WhipAttack = 0x600, SlamAttack = 0x614;
		constexpr int32 WhipChain = 0x1FA, SlamChain = 0x1FD;
		constexpr int32 WhipSlams[] = {0x1F8, 0x1F9}, SlamSlams[] = {0x1FB, 0x1FC};
		/** How far either way the stage must be clear for her long swing, how near the floor her slam in the air is
		 * the short one, how far above the floor a body still comes down on it, and the frames a slam waits for a
		 * body thrown higher. */
		constexpr float SwingReach = 470.0f, LowAir = 130.0f, SlamHeight = 50.0f;
		constexpr int32 SlamWait = 180;
		/** Her holding flags: the body gripped at her box's last corner, its facing left alone. */
		constexpr uint32 GripsLastCorner = 1u << 29, LeavesFacing = 1u << 30;

		/** The arc her camera's lead swings over with the body: from ahead, over her, to behind. */
		struct FLeadArc
		{
			std::array<float, 2> From, FromWay, To, ToWay;

			float Length() const
			{
				const float Across = To[0] - From[0], Down = To[1] - From[1];
				return 0.0f + std::sqrt(Across * Across + Down * Down);
			}

			std::array<float, 2> Point(float Along) const
			{
				const float Square = Along * Along;
				const float Cube = Square * Along;
				const float AtFrom = ((Cube + Cube) - Square * 3.0f) + 1.0f;
				const float AtTo = Square * 3.0f - (Cube + Cube);
				const float AlongFrom = (Cube - (Square + Square)) + Along;
				const float AlongTo = Cube - Square;
				return {AlongTo * ToWay[0] + AlongFrom * FromWay[0] + AtFrom * From[0] + AtTo * To[0],
					AlongTo * ToWay[1] + AlongFrom * FromWay[1] + AtFrom * From[1] + AtTo * To[1]};
			}
		};
		constexpr FLeadArc LongArc{{125.0f, 0.0f}, {0.0f, -50.0f}, {-125.0f, 0.0f}, {0.0f, 50.0f}};
		constexpr FLeadArc ShortArc{{125.0f, 0.0f}, {0.0f, -50.0f}, {-80.0f, 0.0f}, {0.0f, 50.0f}};

		/** The swing's pose out of a throw's (its first swing), by the throw and whether it swings the long way. */
		int32 FirstSwing(int32 Throw, bool bLong)
		{
			const int32 Far = bLong ? 2 : 0;
			switch (Throw)
			{
			case 0xF8: return 0xFA + Far;
			case 0x104: return 0x106 + Far;
			case 0x10B: return 0x10D + Far;
			case 0x112: return 0x114 + Far;
			case 0x119: return 0x11B + Far;
			case 0x120: return 0x122 + Far;
			case 0x127: return 0x129 + Far;
			default: return 0xF3 + Far;
			}
		}

		/** A further swing's pose out of the last one's: back the way it came. */
		int32 NextSwing(int32 Swing, bool bLong)
		{
			const int32 Far = bLong ? 2 : 0;
			switch (Swing)
			{
			case 0xF3: case 0xFA: case 0x106: case 0x10D: return 0xF3 + Far;
			case 0xF5: case 0xFC: case 0x108: case 0x10F: return 0xFA + Far;
			default: return -1;
			}
		}

		/** The pose she lets the chain go with after a swing. */
		int32 SwingEnd(int32 Swing)
		{
			switch (Swing)
			{
			case 0xF3: case 0xFA: case 0x106: case 0x10D: return 0xF7;
			case 0xF5: case 0xFC: case 0x108: case 0x10F: return 0xFE;
			case 0x114: case 0x11B: return 0x118;
			case 0x116: case 0x11D: return 0x11F;
			case 0x122: case 0x129: return 0x126;
			case 0x124: case 0x12B: return 0x12D;
			default: return -1;
			}
		}

		/** The pose she draws the chain back with after a throw. */
		int32 ThrowEnd(int32 Throw)
		{
			switch (Throw)
			{
			case 0xF1: case 0xF8: case 0x104: case 0x10B: case 0x112: case 0x119: case 0x120: case 0x127:
				return Throw + 1;
			default: return -1;
			}
		}
	}

	bool FVelvet::SwingWhip(bool bSlam)
	{
		ObjectFlags[0] |= Object::Sixteen | Object::OwnMotion;
		ObjectFlags[1] |= LeavesFacing | GripsLastCorner;
		// The swings she may add to the first, by her skill's level.
		int32 MoreSwings = 0;
		if (const FSkillRecord* Record = AbilityRecord(UsedSkill))
		{
			MoreSwings = Record->Values[0] - 1;
		}
		const bool bWhip = UsedSkill == VelvetSkill::SwingWhip;
		const uint16 Step = Sequence.Steps()[1];
		std::array<float, 2>& Offset = CameraTracking.Offset;
		float& Rise = Body.Ground.VerticalVelocity;
		const auto BackHeld = [this]
		{
			return Sector() == (FacingX <= 0.0f ? EInputSector::Right : EInputSector::Left);
		};
		const auto Frames = [this](std::size_t Index)
		{
			return static_cast<uint32>(static_cast<int64>(Parameters.Float(Index)));
		};
		// Still in the air she hangs; letting go, she sinks.
		bool bSinks = false;
		switch (Step)
		{
		case 0:
		{
			// The throw: the short one where the stage is not clear ahead (or her slam begins low in the air).
			if (Sequence.OnEntry(1, true))
			{
				bWhipAgain = false;
				WhipFacing = 0.0f;
				WhipSwings = 0;
				const FStageCameraLayout* Stage = StageLayout();
				const auto Blocked = [this, Stage](float Across)
				{
					const std::array<float, 2> Centre = DamageCentre();
					return Stage != nullptr
						&& ActorPathBlocked(*Stage, Body.Motion.Position, {Centre[0] + Across, Centre[1] + 0.0f}, Group);
				};
				const bool bRight = Blocked(SwingReach), bLeft = Blocked(-SwingReach);
				bWhipAheadBlocked = FacingX <= 0.0f ? bLeft : bRight;
				bWhipBehindBlocked = FacingX <= 0.0f ? bRight : bLeft;
				if (bSlam && bSkillInAir
					&& std::fabs(Body.Motion.Position[1] - Body.Ground.Contact.Position[1]) < LowAir)
				{
					bWhipAheadBlocked = true;
				}
				int32 Short = 0xF1, Long = 0xF8;
				if (bSkillInAir)
				{
					Short = bSlam ? 0x120 : 0x112;
					Long = bSlam ? 0x127 : 0x119;
				}
				else if (bSlam)
				{
					Short = 0x104;
					Long = 0x10B;
				}
				SetAnimation(bWhipAheadBlocked ? Short : Long);
				CameraLead = {FacingX * 125.0f, 0.0f};
				PullStart = {VelocityX, Rise};
			}
			SetAttack(bWhip ? WhipAttack : SlamAttack);
			// Her camera eases out ahead after the throw.
			const uint32 Age = Sequence.Ages()[1], Timing = Frames(Parameter::WhipCameraTiming);
			if (Timing < Age)
			{
				Offset[0] = Simulation::EasedProgress(
					static_cast<float>(static_cast<int32>(Age) - static_cast<int32>(Timing)), 0.0f,
					Parameters.Float(Parameter::WhipCameraOutFrames), Parameters.Float(Parameter::WhipCameraOutEaseIn),
					Parameters.Float(Parameter::WhipCameraOutEaseOut)) * CameraLead[0];
			}
			if (HeldBody() == nullptr)
			{
				// Nothing caught: she draws the chain back.
				if (AnimationEnded())
				{
					Sequence.SetStep(1, 4);
				}
			}
			else if (Sequence.Steps()[2] == 1)
			{
				if (AnimationEnded() || Frames(Parameter::WhipHoldWait) < Sequence.Ages()[2])
				{
					Sequence.SetStep(1, bSkillInAir ? 2 : 1);
				}
			}
			else if (Sequence.Steps()[2] == 0)
			{
				Sequence.SetStep(2, 1);
			}
			break;
		}
		case 1:
		{
			// On the ground she holds the body a moment: back or up swings it at once, circle draws it in, and with
			// neither she swings it when the wait is out.
			const bool bBack = BackHeld();
			const bool bUp = Sector() == EInputSector::Up;
			if (!bBack && !bUp && Sequence.Ages()[1] <= static_cast<uint32>(Parameters.Int(Parameter::WhipCatchWait)))
			{
				if (Current->Inputs->Held(ELogicalInput::Talk))
				{
					Sequence.SetStep(1, 6);
				}
			}
			else
			{
				Sequence.SetStep(1, 2);
			}
			break;
		}
		case 2:
		case 5:
		{
			// A swing: she turns about and brings the body over her to the other side.
			ObjectFlags[1] |= GripsLastCorner;
			FRefinedObject* const Caught = HeldBody();
			if (Sequence.OnEntry(1, true))
			{
				constexpr uint32 Two = 1u << 2;
				ObjectFlags[2] |= Two;
				bWhipAgain = false;
				WhipFacing = FacingX;
				const bool bLong = BackHeld() && !bWhipBehindBlocked;
				FacingX = -FacingX;
				const int32 Playing = BodySprite.Animation;
				SetAnimation(Step == 2 ? FirstSwing(Playing, bLong) : NextSwing(Playing, bLong));
				LaunchShot(bWhip ? WhipChain : SlamChain, Body.Motion.Position, {FacingX, 0.0f});
			}
			else if (!bWhipAgain)
			{
				// Back held through it asks for another.
				bWhipAgain = BackHeld();
			}
			if (Caught == nullptr)
			{
				bSinks = true;
			}
			else if (static_cast<int32>(Sequence.Ages()[1]) == static_cast<int32>(Parameters.Float(Parameter::WhipThrowFrame)))
			{
				// The body comes down: on the floor her slam rises under it; higher, the slam waits for it to land.
				const bool bMore = bWhipAgain && WhipSwings < MoreSwings;
				const int32 Slam = (bWhip ? WhipSlams : SlamSlams)[bMore ? 0 : 1];
				const std::array<float, 2> At = Caught->Body.Motion.Position;
				const float Floor = FloorHeightAt(At);
				const std::array<float, 2> Throw{Parameters.Float(Parameter::WhipThrowAcross),
					Parameters.Float(Parameter::WhipThrowUp)};
				if (Floor - At[1] < SlamHeight)
				{
					Caught->BurstMarkFor(this);
					LaunchGroundShot(Slam, {At[0], Floor}, {Caught->Facing(), 0.0f}, 0, 1.0f);
					if (!bWhipAgain || bSkillInAir)
					{
						ReleaseHeld(0.0f, Throw);
					}
				}
				else
				{
					static_cast<FWhipSlamWatch&>(Caught->MakeEffect(EffectKind::WhipSlam, SlamWait)).Watch(*this, Slam);
					ReleaseHeld(0.0f, Throw);
				}
			}
			// Her camera's lead follows the swing over, along its arc.
			const FLeadArc& Arc = BodySprite.Animation == 0xFC ? LongArc : ShortArc;
			const float Eased = Simulation::EasedProgress(static_cast<float>(Sequence.Ages()[1]), 0.0f,
				Parameters.Float(Parameter::WhipCameraFrames), Parameters.Float(Parameter::WhipCameraEaseIn),
				Parameters.Float(Parameter::WhipCameraEaseOut));
			float Along = 0.0f;
			if (0.0f <= Eased)
			{
				Along = 1.0f < Eased ? 1.0f : Eased;
			}
			const float Length = Arc.Length();
			Along *= Length;
			if (Along < Length)
			{
				const std::array<float, 2> Point = Arc.Point(Along / Length);
				CameraLead[0] = Point[0] * WhipFacing;
				Offset[1] = Point[1];
			}
			Offset[0] = Offset[0] + (CameraLead[0] - Offset[0]) * 0.6f;
			if (Sequence.Steps()[2] == 1)
			{
				if (AnimationEnded())
				{
					ReleaseHeld(0.0f, {0.0f, 0.0f});
					Sequence.SetStep(1, 3);
				}
			}
			else if (Sequence.Steps()[2] == 0 && CommandWindowOpen())
			{
				if (!bWhipAgain || Caught == nullptr || MoreSwings <= WhipSwings || bSkillInAir)
				{
					if (bSkillInAir)
					{
						Sequence.SetStep(2, 1);
						break;
					}
					ReleaseHeld(0.0f, {0.0f, 0.0f});
					Sequence.SetStep(1, 3);
				}
				else
				{
					++WhipSwings;
					Sequence.SetStep(1, 5);
				}
			}
			break;
		}
		case 3:
		case 4:
		case 6:
			// The end: after a swing she lets the chain go; with nothing caught, or the body drawn in, she draws it back.
			if (Sequence.OnEntry(1, true))
			{
				const int32 Playing = BodySprite.Animation;
				if (Step == 3)
				{
					SetAnimation(SwingEnd(Playing));
				}
				else
				{
					SetAnimation(ThrowEnd(Playing));
					if (HeldBody() != nullptr)
					{
						ReleaseHeld(0.0f, {Parameters.Float(Parameter::WhipPullAcross), Parameters.Float(Parameter::WhipPullUp)});
					}
				}
			}
			Offset[0] = Offset[0] - Offset[0] * 0.08f;
			Offset[1] = Offset[1] - Offset[1] * 0.08f;
			if (AnimationEnded())
			{
				return true;
			}
			FinishSkill();
			bSinks = true;
			break;
		default:
			break;
		}
		if (bSkillInAir)
		{
			if (bSinks)
			{
				Rise = Keep(Rise, 0.975f);
				Gravity = 0.15f;
			}
			else
			{
				VelocityX = Keep(VelocityX, 0.9f);
				Rise = Keep(Rise, 0.92f);
				Drag = 0.0f;
				Gravity = 0.0f;
			}
		}
		return false;
	}
}
