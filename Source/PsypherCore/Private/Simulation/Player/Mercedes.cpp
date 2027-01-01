#include "Simulation/Player/Mercedes.h"

#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/MercedesParameters.h"
#include "Simulation/Player/PlayerFlags.h"
#include "Simulation/Player/PlayerMotion.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace Psypher
{
	using namespace PlayerFlags;
	using namespace PlayerMotion;
	namespace Parameter = MercedesParameter;

	namespace
	{
		/** Her animations for the requests whose answer is fixed: request, animation. */
		constexpr std::pair<int32, int32> FixedAnimations[] = {
			{10001, 0xAC}, {10018, 0x44}, {10019, 0x57}, {10020, 0x45}, {10021, 0xAD}, {10022, 0xAE}, {10023, 0xAF},
			{10028, 0xB0}, {10029, 0xB1}, {10050, 0xAB}, {10058, 0x0D}, {10059, 0x0E}, {10060, 0x10}, {10061, 0xAB},
			{10064, 0x19}, {10065, 0x1A}, {10066, 0x1B}, {10067, 0x16}, {10068, 0x17}, {10069, 0x18}, {10070, 0xC1},
			{10071, 0xC2}, {10072, 0xC3}, {10073, 0xBE}, {10074, 0xBF}, {10075, 0xC0}, {10076, 0xC4}, {10077, 0xC5},
			{10078, 0xC6}, {10079, 0xC9}, {10080, 0xC7}, {10081, 0xC8}, {10082, 0xCA}, {20001, 0x46}, {20002, 0x58},
			{20003, 0x08}, {20004, 0x09}, {20005, 0x0B}, {20007, 0x85}, {20008, 0x86}, {20009, 0x87}, {20011, 0x88},
			{20012, 0x89}, {20013, 0x8A}, {20014, 0xB2}, {20015, 0x21}, {20016, 0x22}, {20017, 0x23}, {20018, 0x24},
			{20019, 0x25}, {20020, 0x31}, {20025, 0x32}, {20026, 0x33}, {20027, 0x34}, {20028, 0x35}, {20051, 0xB8},
			{20052, 0xB9}, {20053, 0xBA}, {20054, 0xBB}, {20055, 0xBC}, {20056, 0xBD}, {20057, 0xE8}, {20058, 0xE7},
			{20061, 0xE8}, {20062, 0xEE}, {20063, 0xF2}, {20064, 0xE8}, {20065, 0xE8}, {20066, 0xE8}, {20067, 0xEF},
			{20068, 0xF3}, {20069, 0xE8}, {20070, 0xE8}, {20071, 0xFB}, {20072, 0xFC}, {20073, 0xFA}, {20074, 0xFD},
			{20075, 0xFE}, {20076, 0xF8}, {20077, 0xFB}, {20078, 0xFC}, {20079, 0x07}, {20080, 0xF7}, {20081, 0xFE},
			{20082, 0xF8}, {20083, 0x100}, {20084, 0x101}, {20085, 0x102}, {20086, 0x103}, {20087, 0x104},
			{20088, 0x105}, {20089, 0x106}, {20090, 0x107}, {20091, 0x108}, {20092, 0x109}, {20093, 0x10A},
			{20094, 0x10B},
		};

		/** In flight her poses are these many numbers on from the ground's. */
		constexpr int32 FlightPoses = 0x3C;

		/** Her slots her own recognizer reads beside the common ones: the guard, the dash, the stand-up. */
		constexpr int32 GuardSlot = CommandSlot::Guard, ItemSlot = 24;
	}

	FMercedes::FMercedes(const FSpriteAnimationSet& Body, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom)
		: FRefinedPlayer(PlayerCharacter::Mercedes, Body, InParameters, InRandom)
	{
		Magazine = Parameters.Int(Parameter::MagazineSize);
		Bolts = Magazine;
		// Her shots, her combos' slots and her charge's count with no limit to their repeats.
		for (const int32 Slot : {CommandSlot::GroundAttack, CommandSlot::AirAttack, CommandSlot::ChargedCrouchAttack,
			CommandSlot::UpAttack, CommandSlot::SideAttack, CommandSlot::Glide})
		{
			Commands[Slot].Window = 999;
		}
	}

	bool FMercedes::RunCharacterAction(uint16 Number)
	{
		switch (Number)
		{
		case PlayerAction::GroundAttack: GroundShot(); return true;
		case PlayerAction::AirAttack: AirShot(); return true;
		case MercedesAction::ChargedShot: ChargedShot(); return true;
		case MercedesAction::UpAttack:
			// She has no up attack: it ends at once, not repeating its step.
			EndAction(0);
			Sequence.StopRepeating = true;
			return true;
		case MercedesAction::SideAttack: SideAttack(); return true;
		case MercedesAction::Fly: FlyAction(); return true;
		case MercedesAction::Reload: ReloadAction(); return true;
		case MercedesAction::RideIn: RideInAction(); return true;
		case MercedesAction::FlyOut: FlyOutAction(); return true;
		case MercedesAction::Land: LandAction(); return true;
		default: return false;
		}
	}

	FSpriteSoundOwner FMercedes::SoundsAs() const
	{
		FSpriteSoundOwner Owner = FRefinedPlayer::SoundsAs();
		Owner.Kind = ESpriteSoundOwner::Mercedes;
		Owner.SelectedEntry = SkillInUse();
		return Owner;
	}

	int32 FMercedes::FirstChargeTime() const { return Parameters.Int(Parameter::ChargeSecondTime); }

	int32 FMercedes::CharacterChargeLevel() const
	{
		const int32 Second = Parameters.Int(Parameter::ChargeSecondTime);
		if (ChargeTicks < Second)
		{
			return -1;
		}
		return Parameters.Int(Parameter::ChargeThirdTime) <= ChargeTicks ? 1 : 0;
	}

	int32 FMercedes::FallAnimation()
	{
		if (bFrogForm)
		{
			return FrogFallAnimation();
		}
		return BodySprite.Animation == 0x43 ? 0x44 : 0x57;
	}

	float FMercedes::SlideLaunch() const
	{
		return Parameters.Float(Parameter::SlideLaunch);
	}

	float FMercedes::SlideFriction() const
	{
		return Parameters.Float(Parameter::SlideFriction);
	}

	void FMercedes::Request(uint16 Next)
	{
		if (CommandWindowOpen())
		{
			RapidCount = 0;
		}
		// Encased (frozen solid or bound), her flight is let go.
		if (Next == ObjectAction::Frozen)
		{
			FlightFlags &= ~Flight::Flying;
		}
		FRefinedPlayer::Request(Next);
	}

	void FMercedes::EndAction(int32 Reason)
	{
		// Flying a stage flown through, the battle won (here, or before) ends it in her landing or her ride off.
		if (OnShootingStage() && AskStageEnd())
		{
			return;
		}
		FRefinedPlayer::EndAction(Flying() ? 3 : Reason);
	}

	bool FMercedes::DashEvade(uint32 Level)
	{
		ObjectFlags[0] |= Object::OwnMotion;
		return Flying() ? FlightEvade(Level) : FRefinedPlayer::DashEvade(Level);
	}

	int32 FMercedes::MapAnimation(int32 Request)
	{
		// A frog, every character takes the frog's poses.
		if (bFrogForm)
		{
			return FrogAnimation(Request);
		}
		// The frame's held inputs, as the game's input holds them whatever pass asks (a strike's reaction asks from the
		// hit pass, outside her own logic).
		using enum ELogicalInput;
		const auto Held = [this](ELogicalInput Input) { return Pending.Inputs != nullptr && Pending.Inputs->Held(Input); };
		const int16 Playing = BodySprite.Animation;
		const bool bUp = Held(Up), bDown = Held(Down);
		const bool bAcross = Held(Left) || Held(Right);
		const int32 InFlight = Flying() ? FlightPoses : 0;
		switch (Request)
		{
		case 10000:
			return Flying() ? 0x5C : 3;
		case 10002:
			return 0x2C + InFlight;
		case 10003:
			// Setting off; in flight, by the stick's way.
			if (!Flying())
			{
				return 0x2B;
			}
			if (bUp && !bAcross)
			{
				return Playing == 0x69 ? 0x61 : 0x5D;
			}
			if (bDown && !bAcross)
			{
				return Playing == 0x69 ? 0x66 : 0x62;
			}
			if (Playing == 0x5E)
			{
				return 0x60;
			}
			return Playing == 99 ? 0x65 : 0x67;
		case 10004:
			// Moving; in flight up or down when that alone is held (flying a stage flown through, one pose whatever).
			if (Flying() && !OnShootingStage() && bUp && !bAcross)
			{
				return 0x5E;
			}
			if (Flying() && !OnShootingStage() && bDown && !bAcross)
			{
				return 99;
			}
			return 0x2D + InFlight;
		case 10005:
			// Stopping: in flight, out of a climb or a dive, its own stop.
			switch (Playing)
			{
			case 0x5D: case 0x5E: return 95;
			case 0x62: case 0x63: return 100;
			default: return 0x2E + InFlight;
			}
		case 10016:
			if (IsCrouchAnimation())
			{
				return 0x41;
			}
			return Commands[CommandSlot::Jump].Repeats != 0 ? 0x47 : 0x40;
		case 10017:
			return Commands[CommandSlot::Jump].Repeats != 0 ? 0x48 : 0x43;
		case 10031:
			return Grounded() ? 0x11 : 0x49;
		case 10032:
			return Grounded() ? 0x12 : 0x4A;
		case 10033:
			return Grounded() ? 0x13 : 0x4B;
		case 10034:
			return Grounded() ? 0x15 : 0x4C;
		case 10041:
			return Grounded() ? 0x14 : 0x49;
		case 20006:
		case 20048:
			return Grounded() ? 0xCC : 0xCD;
		default:
			break;
		}
		const auto Found = std::lower_bound(std::begin(FixedAnimations), std::end(FixedAnimations), Request,
			[](const std::pair<int32, int32>& Entry, int32 Value) { return Entry.first < Value; });
		return Found != std::end(FixedAnimations) && Found->first == Request ? Found->second : -1;
	}

	bool FMercedes::RecognizeOwnCommand(int32 Slot)
	{
		const FLogicalInputs& Inputs = *Current->Inputs;
		using enum ELogicalInput;
		FPlayerCommand& Command = Commands[Slot];
		const float Cost = Parameters.Float(Parameter::RapidCost);
		const bool bTapShot = Parameters.Float(Parameter::SquareShot) == 0.0f;
		switch (Slot)
		{
		case CommandSlot::GroundAttack:
		case CommandSlot::AirAttack:
		{
			// A bolt: tapped (square's tap held longer than down), on the ground or in the air, POW enough; flying a
			// stage flown through, square's whatever her data says, and no POW asked here.
			const bool bGround = Slot == CommandSlot::GroundAttack;
			if (!OnShootingStage() && !HasEffect(EffectKind::UnlimitedAmmo) && Gauge.Power < Cost)
			{
				// A tap short of POW is refused, on the ground with its mark.
				if (bGround && Inputs.HeldTicks(Tap) != 0)
				{
					Refuse(PowerMark, LacksPower);
				}
				return true;
			}
			if (!CanShoot() || Grounded() != bGround)
			{
				return true;
			}
			if (bTapShot && !OnShootingStage())
			{
				if ((bGround && Inputs.HeldTicks(Tap) <= Inputs.HeldTicks(Down)) || !Inputs.Held(Tap))
				{
					return true;
				}
			}
			else
			{
				if (bGround && Inputs.HeldTicks(Square) <= Inputs.HeldTicks(Down))
				{
					return true;
				}
				if (!Inputs.Held(Square) && RapidGrace < 1)
				{
					return true;
				}
				if (Inputs.Pressed(Square))
				{
					RapidGrace = 20;
				}
			}
			NextBolt = ReadBoltKind(false);
			Command.State |= Command::Triggered;
			return true;
		}
		case CommandSlot::CrouchAttack:
			// The slide: down and square let go with down held longer than their repeat.
			if (Inputs.HeldTicks(Down) <= Inputs.HeldTicks(DownSquareAfter) || !Grounded()
				|| Sector() != EInputSector::Down || ChargeLevel() != -1)
			{
				return true;
			}
			if (Inputs.Released(DownSquare))
			{
				Command.State |= Command::Triggered;
			}
			return true;
		case CommandSlot::ChargedCrouchAttack:
			// The charged shot, refused for want of POW (none asked flying a stage flown through).
			RecognizeCommon(Slot);
			if ((Command.State & (Command::Held | Command::Triggered)) != Command::Triggered
				|| HasEffect(EffectKind::UnlimitedAmmo) || Parameters.Float(Parameter::CrawlerCost) <= Gauge.Power
				|| OnShootingStage())
			{
				return true;
			}
			Command.State &= ~Command::Triggered;
			Refuse(PowerMark, LacksPower);
			return true;
		case CommandSlot::UpAttack:
		case CommandSlot::DiveAttack:
		case 9:
			// No up attack, dive or counter.
			return true;
		case CommandSlot::SideAttack:
		{
			// In the air, moving the way she faces: the stick across held longer than square (or R1), that held at
			// least 11 frames.
			const float Speed = VelocityX;
			if (std::fabs(Speed) < 1.1920929e-07f || Speed * FacingX <= 0.0f || Grounded())
			{
				return true;
			}
			int32 Across = Inputs.HeldTicks(Left);
			if (Across < 1)
			{
				Across = std::max(0, Inputs.HeldTicks(Right));
			}
			const int32 Button = std::max(Inputs.HeldTicks(Square), Inputs.HeldTicks(Dash));
			if (Across <= Button || Across < 1 || Button < 11)
			{
				return true;
			}
			Command.State |= Command::Triggered;
			return true;
		}
		case CommandSlot::Glide:
		case ItemSlot:
		case CommandSlot::Jump:
			// Flying, she takes no flight, jump or item ring.
			return Flying();
		case CommandSlot::Dash:
			// In the air her dash is R1's tap.
			if (Grounded())
			{
				return false;
			}
			if (Inputs.Held(DashTap))
			{
				Command.State |= Command::Triggered;
			}
			return true;
		case GuardSlot:
			// While her data has square loose her shots (or she flies a stage flown through), her guard is its own input.
			if (bTapShot && !OnShootingStage())
			{
				return false;
			}
			if (Grounded() && Inputs.Held(ShotGuard))
			{
				Command.State |= Command::Triggered;
			}
			return true;
		case CommandSlot::Crouch:
		{
			// Down held (in a crouch), or longer than square's tap.
			if (Flying() || !Grounded())
			{
				return true;
			}
			const int32 Downward = Inputs.HeldTicks(Down);
			const int32 Tapping = Action() == PlayerAction::Crouch ? 0 : Inputs.HeldTicks(Tap);
			if (Downward < 1 || (Tapping != 0 && Downward <= Tapping))
			{
				return true;
			}
			Command.State |= Command::Triggered;
			return true;
		}
		case CommandSlot::Walk:
			// Flying, any way held moves her; on the ground the common walk.
			if (Flying())
			{
				if (Inputs.Held(Left) || Inputs.Held(Right) || Inputs.Held(Up) || Inputs.Held(Down))
				{
					Command.State |= Command::Triggered;
				}
				return true;
			}
			return !Grounded();
		case CommandSlot::Turn:
			// Her rapid fire holds her facing, as does a stage flown through.
			return OnShootingStage() || (FlightFlags & Flight::RapidAim) != 0;
		default:
			return false;
		}
	}
}
