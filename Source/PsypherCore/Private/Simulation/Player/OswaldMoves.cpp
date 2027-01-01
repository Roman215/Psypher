#include "Simulation/Player/Oswald.h"

#include "Simulation/Math/TableArctangent.h"
#include "Simulation/Math/TableSine.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/OswaldParameters.h"
#include "Simulation/Player/PlayerFlags.h"
#include "Simulation/Player/PlayerMotion.h"
#include "Simulation/Shots/OswaldShots.h"
#include "Text/GameTables.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	using namespace PlayerFlags;
	using namespace PlayerMotion;
	namespace Parameter = OswaldParameter;

	namespace
	{
		constexpr float Epsilon = 1.1920929e-07f;
		constexpr float Degree = 0.017453292f;

		/** The box his hand marks: the knife is thrown from it, the warp begins at it, a held body is held at it. */
		constexpr uint32 HandBox = 0x10;
		/** The skill that gives his warp its second, steered form. */
		constexpr int32 SecondWarpSkill = 0xA4;

		/** A vector's length, and the vector scaled to a length (none when it has none). */
		float Length(std::array<float, 2> V)
		{
			return std::sqrt(V[0] * V[0] + V[1] * V[1]);
		}

		std::array<float, 2> ScaledTo(std::array<float, 2> V, float To)
		{
			// Made a unit vector by its length's inverse, then lengthened.
			const float Of = Length(V);
			if (Of < Epsilon)
			{
				return {0.0f, 0.0f};
			}
			const float Inverse = 1.0f / Of;
			return {V[0] * Inverse * To, V[1] * Inverse * To};
		}

		/** A vector turned by an angle in radians, by the quarter wave. */
		std::array<float, 2> Turned(float Radians, std::array<float, 2> V)
		{
			Simulation::TurnPoint(GameQuarterSine(), Radians, V[0], V[1]);
			return V;
		}

		/** The turn from one way to another, in radians between -pi and pi: each way's angle measured the game's way
		 * (clockwise from right, as the table's arctangent gives it, in 0 to 2 pi), their difference wrapped. */
		float TurnBetween(std::array<float, 2> From, std::array<float, 2> To)
		{
			const auto Measured = [](std::array<float, 2> V)
			{
				const float Angle = static_cast<float>(Simulation::TableArctangent(-V[1], V[0])) * 9.58738e-05f;
				return 0.0f < Angle ? 6.2831855f - Angle : -0.0f - Angle;
			};
			float Turn = Measured(To) - Measured(From);
			if (3.1415927f < Turn)
			{
				Turn += -6.2831855f;
			}
			if (Turn < -3.1415927f)
			{
				Turn += 6.2831855f;
			}
			return Turn;
		}
	}

	void FOswald::Release(std::array<float, 2> Launch)
	{
		ReleaseHeld(0.0f, Launch);
	}

	int32 FOswald::FrontMark() const
	{
		// His arm comes before a body run through by his charged slash.
		constexpr int32 Arm = 3, FirstPose = 0x74, Poses = 3;
		return static_cast<uint32>(BodySprite.Animation - FirstPose) < static_cast<uint32>(Poses) ? Arm : -1;
	}

	void FOswald::ChargedSlash()
	{
		ObjectFlags[0] |= Object::OwnMotion;
		ObjectFlags[1] |= 1u << 28;
		if (Sequence.OnEntry(0, true))
		{
			Commands[CommandSlot::DiveAttack].State |= Command::Held;
		}
		const uint32 Age = Sequence.Ages()[1];
		const auto Ease = [this](std::size_t Slowing)
		{
			VelocityX = TowardZero(VelocityX, Parameters.Float(Slowing));
		};
		const auto EndWithPose = [this]
		{
			if (AnimationEnded())
			{
				EndAction(0);
			}
		};
		const uint16 Step = Sequence.Steps()[1];
		switch (Step)
		{
		case 0:
			// The second level thrusts; the first slashes.
			Sequence.SetStep(1, ThrustLevel == 1 ? 3 : 1);
			break;
		case 1:
			SetAttack(Age < static_cast<uint32>(static_cast<int32>(Parameters.Float(Parameter::SlashSwitch))) ? 0x464
				: 0x465);
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(0x6F);
			}
			Drag = Parameters.Float(Parameter::SlashSlowing);
			if (Sequence.Steps()[2] == 0 && (Body.Motion.ContactFlags & Contact::SecondWindow) != 0)
			{
				VelocityX = Parameters.Float(Parameter::SlashLunge) * FacingX;
				Sequence.SetStep(2, Sequence.Steps()[2] + 1);
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(1, Step + 1);
			}
			break;
		case 2:
			SetAttack(0x465);
			Drag = Parameters.Float(Parameter::SlashSlowing);
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(CommandReady(CommandSlot::Crouch, 0) ? 0x71 : 0x72);
			}
			EndWithPose();
			break;
		case 3:
			// The thrust, out of play: it seizes what it strikes, else it runs out.
			ObjectFlags[0] |= Object::Sixteen;
			Drag = 0.0f;
			SetAttack(0x473);
			if (Sequence.OnEntry(1, true))
			{
				FacingX = HeldDirection(FacingX);
				SetAnimation(0x73);
				VelocityX = Parameters.Float(Parameter::ThrustLunge) * FacingX;
			}
			else
			{
				Ease(Parameter::ThrustSlowing);
			}
			if (HeldBody() != nullptr)
			{
				Sequence.SetStep(1, 4);
			}
			else if (static_cast<uint32>(static_cast<int64>(Parameters.Float(Parameter::ThrustTime))) <= Age)
			{
				Sequence.SetStep(1, 8);
			}
			break;
		case 4:
			Drag = 0.0f;
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(0x74);
			}
			else
			{
				Ease(Parameter::SeizedSlowing);
			}
			if ((Body.Motion.ContactFlags & Contact::CancelWindow) != 0)
			{
				Sequence.SetStep(1, 5);
			}
			break;
		case 5:
		{
			// He draws on the body he holds, loosing the draw's shots (quicker while square is mashed), each filling his
			// berserk's power, until its time is out or the body is nearly spent.
			Drag = 0.0f;
			if (Sequence.OnEntry(1, true))
			{
				AbsorbLook = 0;
				SetAnimation(0x76);
			}
			else
			{
				Ease(Parameter::SeizedSlowing);
			}
			const uint32 Time = static_cast<uint32>(static_cast<int32>(Parameters.Float(Parameter::DrawTime)));
			const bool bMashed = Current->Inputs->Held(ELogicalInput::Tap);
			const uint32 Interval = static_cast<uint32>(static_cast<int32>(Parameters.Float(bMashed
				? Parameter::DrawIntervalMashed : Parameter::DrawInterval)));
			const uint32 ShotTime = static_cast<uint32>(static_cast<int32>(Parameters.Float(Parameter::DrawShotTime)));
			if (Age < ShotTime && Age % Interval == 0)
			{
				LaunchShot(OswaldShot::Absorb, Body.Motion.Position, {FacingX, 0.0f});
				SetBerserkPower(Power + Parameters.Float(Parameter::DrawPower) * PowerMost * 0.01f);
			}
			const FRefinedObject* Held = HeldBody();
			if (Time <= Age || (Held != nullptr && Held->HitPoints <= 1) || Held == nullptr)
			{
				Sequence.SetStep(1, 6);
			}
			break;
		}
		case 6:
			Drag = 0.0f;
			SetAttack(0x474);
			if (Sequence.OnEntry(1, true))
			{
				if (FRefinedObject* Held = HeldBody())
				{
					Held->TakeStatusHurt(1, 0x474);
				}
				Release({Parameters.Float(Parameter::ThrowX), Parameters.Float(Parameter::ThrowY)});
				SetAnimation(0x82);
			}
			else
			{
				Ease(Parameter::SeizedSlowing);
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(1, 7);
			}
			break;
		case 7:
			Drag = 0.0f;
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(CommandReady(CommandSlot::Crouch, 0) ? 0x83 : 0x84);
			}
			else
			{
				Ease(Parameter::SeizedSlowing);
			}
			EndWithPose();
			break;
		case 8:
			Drag = 0.0f;
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(0x85);
			}
			Ease(Parameter::MissedSlowing);
			if (AnimationEnded())
			{
				Sequence.SetStep(1, 9);
			}
			break;
		case 9:
			if (Sequence.OnEntry(1, true))
			{
				if (!Grounded())
				{
					EndAction(4);
					break;
				}
				SetAnimation(CommandReady(CommandSlot::Crouch, 0) ? 0x86 : 0x87);
			}
			else
			{
				Ease(Parameter::SeizedSlowing);
			}
			EndWithPose();
			break;
		default:
			break;
		}
		// Struck in its later poses, any command in its window cuts it short and throws the body off.
		const uint16 Now = Sequence.Steps()[1];
		constexpr uint32 CutSteps = (1u << 5) | (1u << 6) | (1u << 7) | (1u << 9);
		if (Now < 10 && ((CutSteps >> Now) & 1u) != 0 && (Body.Motion.ContactFlags & Contact::Struck) != 0
			&& AskCommands(true, 0xE000000u, 0))
		{
			Release({Parameters.Float(Parameter::ThrowX), Parameters.Float(Parameter::ThrowY)});
		}
	}

	void FOswald::BerserkChargedSlash()
	{
		ObjectFlags[0] |= Object::OwnMotion | Object::Sixteen | Object::Rising;
		ObjectFlags[1] |= 1u << 28;
		const float StartSpeed = Parameters.Float(Parameter::BDashStart);
		const float StartSlowing = Parameters.Float(Parameter::BDashStartSlowing);
		const float DashTime = Parameters.Float(Parameter::BChargeDashTime);
		const float Held = Parameters.Float(Parameter::BDashHeld);
		const float EndKeep = Parameters.Float(Parameter::BChargeEndKeep);
		SetAttack(0x476);
		bool bLanded = Grounded();
		const uint16 Step = Sequence.Steps()[1];
		// In its dash, near the floor, it keeps just above it.
		if (Step - 3u < 2u)
		{
			const float Floor = Body.Ground.Contact.Position[1];
			if (Floor - Body.Motion.Position[1] < 50.0f)
			{
				Body.Motion.Position[1] = Floor + -51.0f;
				bLanded = true;
			}
		}
		switch (Step)
		{
		case 0:
			Sequence.SetStep(1, ThrustLevel == 1 ? 3 : 1);
			break;
		case 1:
			SetAttack(Sequence.Ages()[1] < static_cast<uint32>(static_cast<int32>(Parameters.Float(
				Parameter::BSlashSwitch))) ? 0x482 : 0x483);
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(0x6F);
			}
			VelocityX = Keep(VelocityX, Parameters.Float(Parameter::BSlashSlowing));
			if (Sequence.Steps()[2] == 0 && (Body.Motion.ContactFlags & Contact::SecondWindow) != 0)
			{
				VelocityX = Parameters.Float(Parameter::BSlashLunge) * FacingX;
				Sequence.SetStep(2, Sequence.Steps()[2] + 1);
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(1, Step + 1);
			}
			break;
		case 2:
			SetAttack(0x465);
			VelocityX = Keep(VelocityX, Parameters.Float(Parameter::BSlashSlowing));
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(CommandReady(CommandSlot::Crouch, 0) ? 0x71 : 0x72);
			}
			if (AnimationEnded())
			{
				EndAction(0);
			}
			break;
		case 3:
			BerserkChargeDash(StartSpeed, StartSlowing, Held, DashTime, bLanded);
			break;
		case 4:
			if (Sequence.OnEntry(1, true))
			{
				DrawTurn = 0.0f;
				SetAnimation(bLanded ? 0x12D : 300);
				if (FStageEffect* Effect = RaiseOwnEffect(0x133))
				{
					Effect->Place = DamageCentre();
					Effect->Direction = {FacingX, 0.0f};
					Effect->Turn = DrawTurn;
				}
			}
			Drag = 0.0f;
			Gravity = 0.0f;
			DampSpeed(EndKeep, 0.0f);
			if (AnimationEnded())
			{
				EndAction(0);
			}
			break;
		default:
			break;
		}
	}

	void FOswald::BerserkChargeDash(float StartSpeed, float StartSlowing, float HeldSpeed, float DashTime, bool bLanded)
	{
		ObjectFlags[0] |= Object::Floating | Object::Rising | Object::NoPush;
		if (Sequence.Steps()[2] == 1)
		{
			// Its speed held, along its way.
			const std::array<float, 2> Way = ScaledTo({VelocityX, Body.Ground.VerticalVelocity}, HeldSpeed);
			VelocityX = Way[0];
			Body.Ground.VerticalVelocity = Way[1];
		}
		else if (Sequence.Steps()[2] == 0)
		{
			float Down = Body.Ground.VerticalVelocity;
			if (Sequence.OnEntry(2, true))
			{
				SetAnimation(299);
				VelocityX = StartSpeed * FacingX;
				Down = 0.0f;
				Body.Ground.VerticalVelocity = 0.0f;
			}
			else
			{
				VelocityX = TowardZero(VelocityX, StartSlowing);
				Body.Ground.VerticalVelocity = TowardZero(Body.Ground.VerticalVelocity, StartSlowing);
				Down = Body.Ground.VerticalVelocity;
			}
			// Slowed to its held speed, it holds it from then on.
			if (Length({VelocityX, Down}) <= HeldSpeed)
			{
				const std::array<float, 2> Way = ScaledTo({VelocityX, Down}, HeldSpeed);
				VelocityX = Way[0];
				Body.Ground.VerticalVelocity = Way[1];
				Sequence.SetStep(2, Sequence.Steps()[2] + 1);
			}
		}
		// On the floor it runs along it.
		if (bLanded)
		{
			const float Speed = Length({VelocityX, Body.Ground.VerticalVelocity});
			if (VelocityX == 0.0f)
			{
				VelocityX = FacingX;
			}
			const std::array<float, 2> Way = ScaledTo({VelocityX, 0.0f}, Speed);
			VelocityX = Way[0];
			Body.Ground.VerticalVelocity = Way[1];
			DrawTurn = Simulation::VectorAngle({VelocityX, Body.Ground.VerticalVelocity}, FacingX, DrawTurn);
		}
		// The stick steers it, at most its turn a frame; turned against its way, the way is turned a quarter first.
		std::array<float, 2> Way{VelocityX, Body.Ground.VerticalVelocity};
		const std::array<float, 2> Stick = Current->Inputs->Direction();
		if (0.3f <= Length(Stick))
		{
			const float Limit = Parameters.Float(Parameter::BChargeTurn);
			const std::array<float, 2> Along = ScaledTo(Way, 1.0f);
			std::array<float, 2> Wanted = Stick;
			if (Along[0] * Stick[0] + Along[1] * Stick[1] < 0.0f)
			{
				// Held against its way, it turns twenty degrees from its way instead, up or down by the stick.
				const bool bAcross = std::fabs(Stick[1]) <= std::fabs(Stick[0]);
				const float Degrees = bAcross ? (Way[0] < 0.0f ? 20.0f : -20.0f) : (Way[0] < 0.0f ? -20.0f : 20.0f);
				Wanted = Turned(Degrees * Degree, ScaledTo(Way, 1.0f));
			}
			float Turn = static_cast<float>(Simulation::TableArctangent(Along[0] * Wanted[1] - Along[1] * Wanted[0],
				Wanted[1] * Along[1] + Along[0] * Wanted[0])) * 9.58738e-05f * 57.295776f;
			Turn = Turn < -Limit ? -Limit : std::min(Limit, Turn);
			const float Speed = Length(Way);
			const std::array<float, 2> Steered = ScaledTo(Turned(Turn * Degree, Along), Speed);
			VelocityX = Steered[0];
			Body.Ground.VerticalVelocity = Steered[1];
			if (0.0f < Length(Steered))
			{
				DashWay = Steered;
			}
		}
		// Against a wall or the floor it turns along it.
		Way = DashWay;
		const float Speed = Length(Way);
		if ((Way[1] < 0.0f && (Body.Motion.ContactFlags & 8u) != 0) || (0.0f < Way[1] && bLanded))
		{
			Way = ScaledTo({Speed * FacingX, 0.0f}, Speed);
		}
		if ((Way[0] < 0.0f && (Body.Motion.ContactFlags & Contact::WallLeft) != 0)
			|| (0.0f < Way[0] && (Body.Motion.ContactFlags & Contact::WallRight) != 0))
		{
			const float Height = std::fabs(Body.Ground.Contact.Position[1] - Body.Motion.Position[1]);
			Way = ScaledTo({0.0f, Height < 200.0f ? -Speed : Speed}, Speed);
		}
		DashWay = Way;
		VelocityX = Way[0];
		Body.Ground.VerticalVelocity = Way[1];
		// Its own trail every fourth frame, one of three looks.
		if ((Sequence.Ages()[1] & 3u) == 0)
		{
			const uint32 Look = Random.Next();
			++Draws;
			if (FStageEffect* Effect = RaiseOwnEffect(static_cast<int32>(Look % 3u) + 0x12F))
			{
				Effect->Place = DamageCentre();
				Effect->Direction = {FacingX, 0.0f};
				Effect->Turn = DrawTurn;
			}
		}
		Drag = 0.0f;
		Gravity = 0.0f;
		DrawTurn = Simulation::VectorAngle({VelocityX, Body.Ground.VerticalVelocity}, FacingX, DrawTurn);
		if (static_cast<uint32>(static_cast<int32>(DashTime)) <= Sequence.Ages()[1])
		{
			Sequence.SetStep(1, 4);
		}
		if (AskCommands(true, 0x73u, 0))
		{
			Body.Motion.ContactFlags |= Contact::SkipToMarker;
		}
		else if (AskCommands(false, 0xC000073u, 4))
		{
			Sequence.SetStep(1, 4);
		}
	}

	void FOswald::KnifeAttack()
	{
		// His camera's sample snaps across through it, its offset eased toward a lead ahead of him.
		CameraTracking.SnapHorizontal = true;
		ObjectFlags[0] |= Object::OwnMotion | Object::NoPush;
		const auto EaseCamera = [this]
		{
			std::array<float, 2>& Offset = CameraTracking.Offset;
			Offset[0] = (CameraLead[0] - Offset[0]) * 0.15f + Offset[0];
			Offset[1] = (CameraLead[1] - Offset[1]) * 0.15f + Offset[1];
		};
		const uint32 Age = Sequence.Ages()[1];
		const auto Cut = [this]
		{
			if (Current->Inputs->Held(ELogicalInput::DashTap) || Current->Inputs->Held(ELogicalInput::Jump))
			{
				Sequence.SetStep(1, 3);
			}
		};
		const auto NextOrFollow = [this]
		{
			// The side attack again, turned, or any command in its window.
			if (CommandReady(CommandSlot::SideAttack, 0) && TurnAsked(0))
			{
				RestartAction(OswaldAction::SideAttack, -1, -1, -1);
				Body.Motion.ContactFlags |= Contact::SkipToMarker;
			}
			else if (AskCommands(true, 0xBFFFFFFFu, 2))
			{
				Body.Motion.ContactFlags |= Contact::SkipToMarker;
			}
		};
		switch (Sequence.Steps()[1])
		{
		case 0:
			if (Sequence.OnEntry(1, true))
			{
				FacingX = HeldDirection(FacingX);
				SetAnimation(0x97);
				CameraLead = {FacingX * 120.0f, 0.0f};
			}
			Drag = 0.0f;
			Gravity = 0.0f;
			DampSpeed(0.88f, 0.0f);
			switch (Sequence.Steps()[2])
			{
			case 0:
				// The knife thrown from his hand, a little lower, along his facing.
				if (const std::optional<std::array<float, 2>> Hand = BoxCorner(HandBox, 0))
				{
					LaunchShot(OswaldShot::Knife, {(*Hand)[0], (*Hand)[1] + 20.0f}, {FacingX, 0.0f});
					Sequence.SetStep(2, Sequence.Steps()[2] + 1);
				}
				break;
			case 1:
				if (Sequence.OnEntry(2, true))
				{
					VelocityX = Parameters.Float(Parameter::KnifeBack) * FacingX + VelocityX;
				}
				EaseCamera();
				// Once it has struck, he flies to it; unstruck, he stands.
				if (static_cast<uint32>(Parameters.Int(Parameter::KnifeWait)) < Age)
				{
					if (Knife == nullptr || (Knife->Body.Motion.ContactFlags & Contact::Struck) == 0)
					{
						Sequence.SetStep(1, 1);
						break;
					}
					Sequence.SetStep(2, Sequence.Steps()[2] + 1);
				}
				if (static_cast<uint32>(Parameters.Int(Parameter::KnifeCutWait)) <= Age)
				{
					Cut();
				}
				break;
			case 2:
				EaseCamera();
				if (!Current->Inputs->Held(ELogicalInput::Square)
					|| static_cast<uint32>(Parameters.Int(Parameter::KnifeSpinWait)) <= Age)
				{
					if (static_cast<uint32>(Parameters.Int(Parameter::KnifeFollowWait)) < Age)
					{
						Sequence.SetStep(1, 1);
						break;
					}
					Cut();
				}
				break;
			default:
				break;
			}
			break;
		case 1:
		{
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(0x98);
				if (Knife != nullptr)
				{
					Knife->StopStriking();
				}
			}
			Drag = 0.0f;
			Gravity = 0.0f;
			SetAttack(0x472);
			if (Knife == nullptr)
			{
				Sequence.SetStep(1, 2);
				break;
			}
			// His camera's lead falls away as he flies.
			{
				float& Lead = CameraTracking.Offset[0];
				Lead = Epsilon <= std::fabs(Lead) ? Lead + Lead * -0.12f : 0.0f;
			}
			// He flies at the knife (a little above it, by his height), until he reaches or passes it.
			const std::array<float, 2> Its = Knife->Body.Motion.Position;
			const std::array<float, 2> Target{NearerX(Body.Motion.Position[0], Its[0]), DrawScale[1] * 120.0f + Its[1]};
			const std::array<float, 2> Way = ScaledTo({Target[0] - Body.Motion.Position[0],
				Target[1] - Body.Motion.Position[1]}, Parameters.Float(Parameter::KnifeFlight));
			VelocityX = Way[0];
			Body.Ground.VerticalVelocity = Way[1];
			const float Next = VelocityX + Body.Motion.Position[0];
			if (std::fabs(VelocityX) < Epsilon || (FacingX <= 0.0f ? Next <= Target[0] : Target[0] <= Next))
			{
				Sequence.SetStep(1, 2);
			}
			if ((Body.Motion.ContactFlags & Contact::Struck) != 0 && (ContactHistory & Contact::Struck) == 0)
			{
				RaiseChargeTrail(DrawTurn * Degree, PoweredUp() ? 0x98 : 0x96);
			}
			if (30 < Age || (Body.Motion.ContactFlags & (Contact::WallLeft | Contact::WallRight)) != 0)
			{
				Sequence.SetStep(1, 2);
			}
			break;
		}
		case 2:
			if (Sequence.OnEntry(1, true))
			{
				if ((Body.Motion.ContactFlags & Contact::Struck) != 0 && Objects != nullptr)
				{
					Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Horizontal, 1);
					Objects->RequestHitStop(15);
				}
				SetAnimation(0x99);
				if (Knife != nullptr)
				{
					Knife->EndTask();
				}
			}
			VelocityX = Keep(VelocityX, 0.88f);
			Body.Ground.VerticalVelocity = Keep(-5.0f, 0.0f);
			Drag = 0.0f;
			Gravity = -1.9f;
			if (AnimationEnded())
			{
				ObjectFlags[0] &= ~(Object::Floating | Object::OwnMotion);
				EndAction(0);
				break;
			}
			NextOrFollow();
			break;
		case 3:
			Drag = 0.0f;
			Gravity = 0.0f;
			DampSpeed(0.88f, 0.0f);
			if (Sequence.Steps()[2] == 1)
			{
				if (Sequence.OnEntry(2, true))
				{
					SetAnimation(0x9A);
				}
				if (AnimationEnded())
				{
					ObjectFlags[0] &= ~(Object::Floating | Object::OwnMotion);
					EndAction(0);
				}
				else if (CommandReady(CommandSlot::SideAttack, 0))
				{
					RestartAction(OswaldAction::SideAttack, -1, -1, -1);
					Body.Motion.ContactFlags |= Contact::SkipToMarker;
				}
				else if (AskCommands(true, 0xBFFFFFFFu, 2))
				{
					Body.Motion.ContactFlags |= Contact::SkipToMarker;
				}
			}
			else if (Sequence.Steps()[2] == 0)
			{
				// The knife called back; once it has come, his catch.
				if (Sequence.OnEntry(2, true) && Knife != nullptr)
				{
					Knife->LetOwnerGo();
				}
				else if (Knife == nullptr)
				{
					Sequence.SetStep(2, Sequence.Steps()[2] + 1);
				}
			}
			break;
		default:
			break;
		}
	}

	void FOswald::BerserkDash()
	{
		ObjectFlags[0] |= Object::OwnMotion | Object::Walking;
		const bool bStruck = (Body.Motion.ContactFlags & Contact::Struck) != 0;
		const float StruckLimit = Parameters.Float(Parameter::BDashStruckLimit);
		switch (Sequence.Steps()[1])
		{
		case 2:
		{
			if (Sequence.OnEntry(1, true))
			{
				if (bStruck)
				{
					LimitSpeed(StruckLimit);
				}
				SetAnimation(BodySprite.Animation == MapAnimation(20042) ? 20044 : 20045);
				Body.Ground.VerticalVelocity = Parameters.Float(Parameter::BDashEndRise);
			}
			Gravity = Parameters.Float(Parameter::BDashEndGravity);
			VelocityX = Parameters.Float(Parameter::BDashEndDrift) * HeldDirection(0.0f) + VelocityX;
			VelocityX = ClampMagnitude(VelocityX, 12.0f);
			const float Share = Parameters.Float(bStruck ? Parameter::BDashEndKeepStruck : Parameter::BDashEndKeep);
			VelocityX = Keep(VelocityX, Share);
			Body.Ground.VerticalVelocity = Keep(Body.Ground.VerticalVelocity, Share);
			if (AnimationEnded())
			{
				EndAction(BodySprite.Animation == MapAnimation(20023) ? 1 : 0);
			}
			break;
		}
		case 1:
		{
			if (Sequence.OnEntry(1, true))
			{
				// Off at its angle, from the height of the enemy it chases.
				if (const FRefinedObject* Chased = ChargeTarget())
				{
					Body.Motion.Position[1] = Chased->Body.Motion.Position[1] + -50.0f;
				}
				DrawTurn = 0.0f;
				const float Speed = Parameters.Float(Parameter::BDashSpeed);
				const uint16 Turn = Simulation::TableAngle(Parameters.Float(Parameter::BDashAngle) * Degree);
				const std::span<const float> Quarter = GameQuarterSine();
				VelocityX = Speed * FacingX * Simulation::TableSine(Quarter, static_cast<uint16>(Turn + 0x4000));
				Body.Ground.VerticalVelocity = Speed * Simulation::TableSine(Quarter, Turn);
			}
			SetAttack(0x487);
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
			if (static_cast<uint32>(static_cast<int32>(Parameters.Float(Parameter::BDashTime))) <= Sequence.Ages()[2])
			{
				if (bStruck && Objects != nullptr)
				{
					Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Horizontal, 2);
					Objects->RequestHitStop(20);
				}
				Sequence.SetStep(1, 2);
				Sequence.StopRepeating = true;
			}
			break;
		}
		case 0:
			switch (Commands[CommandSlot::SideAttack].Repeats % 3)
			{
			case 0: SetAttack(0x487); break;
			case 1: SetAttack(0x488); break;
			case 2: SetAttack(0x489); break;
			default: break;
			}
			if (Sequence.OnEntry(1, true))
			{
				Commands[CommandSlot::SideAttack].State &= ~Command::Triggered;
				FacingX = HeldDirection(FacingX);
				SetAnimation(Grounded() ? 20042 : 20043);
				VelocityX = Parameters.Float(Parameter::BDashBackX) * FacingX;
				Body.Ground.VerticalVelocity = Parameters.Float(Parameter::BDashBackY);
			}
			Gravity = Parameters.Float(Parameter::BDashBeginGravity);
			VelocityX = Keep(VelocityX, Parameters.Float(Parameter::BDashBeginSlowing));
			if (TakeLaunchEvent())
			{
				Sequence.SetStep(1, 1);
			}
			break;
		default:
			break;
		}
		// Ten frames in, past its start, it may give way to another command.
		if (Sequence.Ages()[1] < 10 || Sequence.Steps()[1] == 0)
		{
			return;
		}
		const uint32 Mode = bStruck ? 0 : 2;
		bool bFollowed = false;
		if (Sequence.Steps()[1] == 1)
		{
			bFollowed = (bStruck && AskCommands(true, 3u, 0)) || AskCommands(true, 0x50u, Mode)
				|| AskCommands(true, 0x8000000u, 2);
		}
		else if (CommandReady(CommandSlot::SideAttack, 2) && TurnAsked(2))
		{
			RestartAction(OswaldAction::SideAttack, -1, -1, -1);
			bFollowed = true;
		}
		else
		{
			bFollowed = AskCommands(true, 0x53u, Mode) || AskCommands(true, 0xC000000u, 2);
		}
		if (bFollowed)
		{
			DrawTurn = 0.0f;
			Body.Motion.ContactFlags |= Contact::SkipToMarker;
		}
	}

	void FOswald::Warp()
	{
		ActionFlags |= Action::Quiet;
		ObjectFlags[0] |= Object::OwnMotion | Object::Sixteen;
		ObjectFlags[1] |= Object1::AirAttacking | (1u << 14);
		const bool bCrossHeld = Current->Inputs->Held(ELogicalInput::Cross);
		switch (Sequence.Steps()[1])
		{
		case 0:
			if (Sequence.OnEntry(1, true))
			{
				Current->Inputs->Suppress(ELogicalInput::Glide);
				Commands[CommandSlot::Glide].State |= Command::Held;
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = 0.0f;
				SetAnimation(0x1B);
				WarpStart = Body.Motion.Position;
			}
			Gravity = 0.0f;
			if (const std::optional<std::array<float, 2>> Hand = BoxCorner(HandBox, 0))
			{
				WarpStart = *Hand;
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(1, HasSkill(SecondWarpSkill) ? 2 : 1);
			}
			break;
		case 1:
			if (Sequence.OnEntry(1, true))
			{
				WarpOffset = {Body.Motion.Position[0] - WarpStart[0], Body.Motion.Position[1] - WarpStart[1]};
				Body.Motion.Position = WarpStart;
				SetAnimation(0x1C);
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = 0.0f;
			}
			ObjectFlags[2] |= Object2::Away;
			FacingX = HeldDirection(FacingX);
			VelocityX = Parameters.Float(Parameter::WarpAcross) * FacingX;
			Body.Ground.VerticalVelocity = Parameters.Float(Parameter::WarpDown);
			Gravity = 0.0f;
			if (Grounded() || static_cast<uint32>(static_cast<int64>(Parameters.Float(Parameter::WarpTime)))
				<= Sequence.Ages()[1] || !bCrossHeld)
			{
				Sequence.SetStep(1, 3);
			}
			break;
		case 2:
		{
			if (Sequence.OnEntry(1, true))
			{
				Body.Motion.Position = WarpStart;
				SetAnimation(0x1C);
				VelocityX = FacingX;
				Body.Ground.VerticalVelocity = 0.0f;
			}
			ObjectFlags[2] |= Object2::Away;
			ActionFlags |= 1u << 10;
			// Steered by the stick: turned toward it at most its turn a frame and quickened; let go, slowing.
			const float Top = Parameters.Float(Parameter::Warp2Top), Least = Parameters.Float(Parameter::Warp2Least);
			const float Gain = Parameters.Float(Parameter::Warp2Gain), Loss = Parameters.Float(Parameter::Warp2Loss);
			const float Across = HeldDirection(0.0f);
			const FLogicalInputs& Inputs = *Current->Inputs;
			const float Down = Inputs.Held(ELogicalInput::Up) ? -1.0f : (Inputs.Held(ELogicalInput::Down) ? 1.0f : 0.0f);
			const std::array<float, 2> Was{VelocityX, Body.Ground.VerticalVelocity};
			std::array<float, 2> Now{};
			if (Epsilon <= std::fabs(Across) || Epsilon <= std::fabs(Down))
			{
				const std::array<float, 2> Wanted = ScaledTo({Across, Down}, 1.0f);
				const float Limit = Parameters.Float(Parameter::Warp2Turn) * Degree;
				const float Turn = std::clamp(TurnBetween(Was, Wanted), -Limit, Limit);
				Now = Turned(Turn, Was);
				Now = ScaledTo(Now, std::min(Top, Length(Was) + Gain));
				if (Epsilon <= std::fabs(Across) && Across * Now[0] < 0.0f)
				{
					Now[0] = -Now[0];
				}
			}
			else
			{
				Now = ScaledTo(Was, std::max(Least, Length(Was) - Loss));
			}
			VelocityX = Now[0];
			Body.Ground.VerticalVelocity = Now[1];
			Gravity = 0.0f;
			if (Grounded() || static_cast<uint32>(Parameters.Int(Parameter::Warp2Time)) <= Sequence.Ages()[1]
				|| !bCrossHeld)
			{
				FacingX = HeldDirection(FacingX);
				Sequence.SetStep(1, 3);
			}
			break;
		}
		case 3:
			if (Sequence.OnEntry(1, true))
			{
				Body.Motion.Position[0] = FacingX * 90.0f + Body.Motion.Position[0];
				Body.Motion.Position[1] = Body.Motion.Position[1] + 100.0f;
				WarpOffset = {};
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = 0.0f;
				SetAnimation(0x1D);
			}
			Gravity = 0.0f;
			AskCommands(true, 0xE000072u, 2);
			if (AnimationEnded())
			{
				if (Grounded())
				{
					ObjectFlags[1] &= ~Object1::AirAttacking;
					RaiseFloorEffect(3, 0.0f);
				}
				EndAction(4);
			}
			break;
		default:
			break;
		}
	}
}
