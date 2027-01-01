#include "Simulation/Player/Cornelius.h"

#include "Simulation/Player/PlayerFlags.h"
#include "Simulation/Shots/CorneliusShots.h"

#include <algorithm>
#include <utility>

namespace Psypher
{
	using namespace PlayerFlags;

	namespace
	{
		namespace Parameter
		{
			/** The charged leap's charge: the frames down and square are held for its three levels. */
			constexpr std::size_t ChargeTimes[] = {654, 655, 656};
			/** His movement, and with his lightning sword drawn: the walk's acceleration and top speed, the jump's speed
			 * across, its lift on the ground and in the air, its gravity rising and falling, the slide's launch and
			 * friction. */
			constexpr std::size_t MoveAcceleration[] = {748, 763}, MoveTopSpeed[] = {749, 764},
				JumpCarry[] = {751, 758}, JumpLift[] = {752, 759}, AirJumpLift[] = {753, 760},
				JumpRiseGravity[] = {754, 761}, JumpFallGravity[] = {755, 762}, SlideLaunch[] = {756, 765},
				SlideFriction[] = {757, 766};
		}

		/** The guard's counter: his ability that allows it. */
		constexpr int32 CounterSkill = 0x85;
		/** The slots his own recognizer reads: the counter, and the hop. */
		constexpr int32 CounterSlot = 9, HopSlot = 10;

		/** His animations for the requests whose answer is fixed: request, animation (20057-20067 as without the hold
		 * that changes them, which nothing raises yet). */
		constexpr std::pair<int32, int32> FixedAnimations[] = {
			{10000, 1}, {10001, 197}, {10002, 21}, {10003, 20}, {10004, 22}, {10019, 48}, {10020, 42}, {10021, 198},
			{10022, 199}, {10023, 200}, {10028, 201}, {10029, 203}, {10035, 17}, {10036, 18}, {10038, 17}, {10039, 18},
			{10041, 12}, {10050, 209}, {10051, 210}, {10058, 204}, {10059, 205}, {10060, 207}, {10061, 209},
			{10064, 115}, {10065, 116}, {10066, 117}, {10067, 112}, {10068, 113}, {10069, 114}, {10070, 223},
			{10071, 224}, {10072, 225}, {10073, 226}, {10074, 227}, {10075, 228}, {10076, 229}, {10077, 230},
			{10078, 231}, {10079, 221}, {10080, 222}, {10081, 219}, {10082, 220}, {20001, 43}, {20002, 41},
			{20003, 2}, {20004, 3}, {20005, 5}, {20006, 118}, {20007, 26}, {20011, 31}, {20014, 202}, {20015, 6},
			{20016, 7}, {20018, 8}, {20019, 9}, {20025, 76}, {20026, 77}, {20027, 78}, {20028, 79}, {20029, 57},
			{20030, 58}, {20031, 59}, {20032, 60}, {20033, 61}, {20036, 67}, {20037, 68}, {20038, 69}, {20039, 70},
			{20040, 71}, {20042, 73}, {20043, 73}, {20044, 74}, {20045, 74}, {20046, 91}, {20047, 92}, {20048, 118},
			{20051, 213}, {20052, 214}, {20053, 215}, {20054, 216}, {20055, 217}, {20056, 218}, {20057, 254}, {20058, 253},
			{20059, 234}, {20060, 232}, {20061, 254}, {20062, 256}, {20066, 254}, {20067, 257}, {20071, 331}, {20072, 332}, {20073, 270}, {20074, 341}, {20075, 333}, {20076, 334},
			{20077, 331}, {20078, 332}, {20079, 270}, {20080, 341}, {20081, 333}, {20082, 334}, {20083, 335},
			{20084, 336}, {20085, 337}, {20086, 338}, {20087, 339}, {20088, 340}, {20089, 342}, {20090, 343},
			{20091, 344}, {20092, 345}, {20093, 346}, {20094, 347},
		};

		/** The charged leap's lunge for its charge level (none: the first). */
		constexpr int32 ChargeAnimations[] = {75, 80, 81};
	}

	FCornelius::FCornelius(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
		Simulation::FMersenneTwister& Random)
		: FRefinedPlayer(PlayerCharacter::Cornelius, Body, Parameters, Random)
	{
		// His push box as made, which his first logic pass sets as every character's.
		PushShape = {-32.0f, -100.0f, 32.0f, 0.0f, 0.0f};
	}

	void FCornelius::Request(uint16 Next)
	{
		if (Next != CorneliusAction::DashAttack)
		{
			RollChain = 0;
			TeleportStreak = nullptr;
			TeleportTrail = nullptr;
			if (Next == PlayerAction::Jump)
			{
				Commands[HopSlot].State |= Command::Held;
			}
		}
		DrawTurn = 0.0f;
		FRefinedPlayer::Request(Next);
		EndHeldShot();
		EndRayFlash();
	}

	void FCornelius::Forget(const FRefinedObject& Gone)
	{
		FRefinedPlayer::Forget(Gone);
		if (PlungeTarget == &Gone)
		{
			PlungeTarget = nullptr;
		}
		for (FRefinedShot** Kept : {&TeleportStreak, &TeleportTrail, &HeldShot})
		{
			if (*Kept == &Gone)
			{
				*Kept = nullptr;
			}
		}
	}

	bool FCornelius::StepAction()
	{
		ShowSaber();
		const bool bRan = RunAction(Action());
		AimTeleportShots();
		return bRan;
	}

	bool FCornelius::CharacterAllowsSkill(int32 Skill) const
	{
		return Skill != CorneliusSkill::LightningSaber || Action() != PlayerAction::Skill;
	}

	void FCornelius::DressShot(int32 Kind, FShotLook& Look)
	{
		// Each of his poses, its strike's and its landings' alike.
		const auto Own = [this, &Look](int32 Flight, int32 After)
		{
			Look.Animations = &Animations;
			Look.Poses[3] = Flight;
			Look.Poses[4] = Look.Poses[6] = Look.Poses[7] = After;
		};
		// The common effects' spark ball, turned at random.
		const auto Spark = [this, &Look]
		{
			Look.Poses[2] = 0x23D;
			Look.Poses[3] = 0x23E;
			Look.Poses[4] = Look.Poses[6] = Look.Poses[7] = 0x23F;
			Look.Turn = static_cast<float>(Random.Next() & 0x7FFFu) * 9.58738e-05f;
		};
		switch (Kind)
		{
		case CorneliusShot::StrikeRay:
			Look.Animations = &Animations;
			Look.Poses[3] = 0x8B;
			return;
		case CorneliusShot::Whirlwind:
			Look.Animations = &Animations;
			Look.Poses[3] = 0x94;
			return;
		case CorneliusShot::Tempest:
			// A draw its look does not use.
			Random.Next();
			Look.Poses[3] = 0x16;
			return;
		case CorneliusShot::SparkBolt:
		case CorneliusShot::MegaSpark:
		case CorneliusShot::PlasmaSpark:
			Spark();
			return;
		case CorneliusShot::SaberSpark:
		{
			Spark();
			constexpr std::size_t SaberSparkScale = 685;
			const float Scale = Parameters.Float(SaberSparkScale);
			Look.Scale = std::array<float, 2>{Scale, Scale};
			return;
		}
		case CorneliusShot::Thundercloud:
			Own(0x82, 0x83);
			return;
		case CorneliusShot::BraveHurl:
			Own(0x6D, 0x6E);
			return;
		case CorneliusShot::TeleportStreak:
			Own(0xAD, 0xAE);
			Look.Poses[8] = 0xAE;
			return;
		case CorneliusShot::TeleportTrail:
			Look.Animations = &Animations;
			Look.Poses[3] = 0xAF;
			return;
		case CorneliusShot::CrossSlash:
			// One of three slashes in turn.
			Look.Animations = &Animations;
			Look.Poses[3] = 0xA5 + CrossSlashLook;
			CrossSlashLook = (CrossSlashLook + 1) % 3;
			return;
		default:
			return;
		}
	}

	bool FCornelius::RunCharacterAction(uint16 Number)
	{
		switch (Number)
		{
		case PlayerAction::GroundAttack: GroundAttack(); return true;
		case PlayerAction::AirAttack: AirAttack(); return true;
		case CorneliusAction::ChargedLeap: ChargedLeap(); return true;
		case CorneliusAction::UpperSlash: UpperSlash(); return true;
		case CorneliusAction::DashAttack: DashAttack(); return true;
		case CorneliusAction::Plunge: Plunge(); return true;
		case CorneliusAction::Helicopter: Helicopter(); return true;
		case CorneliusAction::StreakSaber: StreakSaber(); return true;
		case CorneliusAction::Hop: Hop(); return true;
		default: return false;
		}
	}

	bool FCornelius::RunCharacterSkill(int32 Skill, bool bEntered)
	{
		if (bEntered)
		{
			StartSkillFlash();
		}
		switch (Skill)
		{
		case CorneliusSkill::SpiralClaw: SpiralClaw(); return true;
		case CorneliusSkill::ReverseClaw: ReverseClaw(); return true;
		case CorneliusSkill::SpiralFall: SpiralFall(); return true;
		case CorneliusSkill::ArcWheel: ArcWheel(); return true;
		case CorneliusSkill::StreakSlash: StreakSlash(); return true;
		case CorneliusSkill::WhirlingBlade: WhirlingBlade(); return true;
		case CorneliusSkill::SparkBolt: SparkBolt(); return true;
		case CorneliusSkill::Tempest: Tempest(); return true;
		case CorneliusSkill::PlasmaCircle: PlasmaCircle(); return true;
		case CorneliusSkill::BraveHurl: BraveHurl(); return true;
		case CorneliusSkill::StrikeRay: StrikeRay(); return true;
		case CorneliusSkill::Thundercloud: Thundercloud(); return true;
		case CorneliusSkill::MegaSpark: MegaSpark(); return true;
		case CorneliusSkill::LightningSaber: LightningSaber(); return true;
		case CorneliusSkill::Caladbolg: Caladbolg(); return true;
		default:
			EndAction(0);
			return false;
		}
	}

	float FCornelius::SlideLaunch() const
	{
		return Parameters.Float(Parameter::SlideLaunch[PoweredUp() ? 1 : 0]);
	}

	float FCornelius::SlideFriction() const
	{
		return Parameters.Float(Parameter::SlideFriction[PoweredUp() ? 1 : 0]);
	}

	float FCornelius::MoveAcceleration() const
	{
		return Parameters.Float(Parameter::MoveAcceleration[PoweredUp() ? 1 : 0]);
	}

	float FCornelius::MoveTopSpeed() const
	{
		return Parameters.Float(Parameter::MoveTopSpeed[PoweredUp() ? 1 : 0]);
	}

	float FCornelius::JumpCarry() const
	{
		return Parameters.Float(Parameter::JumpCarry[PoweredUp() ? 1 : 0]);
	}

	float FCornelius::JumpLift() const
	{
		const std::size_t Index = PoweredUp() ? 1 : 0;
		return Parameters.Float(Grounded() ? Parameter::JumpLift[Index] : Parameter::AirJumpLift[Index]);
	}

	float FCornelius::JumpRiseGravity() const
	{
		return Parameters.Float(Parameter::JumpRiseGravity[PoweredUp() ? 1 : 0]);
	}

	float FCornelius::JumpFallGravity() const
	{
		return Parameters.Float(Parameter::JumpFallGravity[PoweredUp() ? 1 : 0]);
	}

	int32 FCornelius::FirstChargeTime() const { return Parameters.Int(Parameter::ChargeTimes[0]); }

	int32 FCornelius::CharacterChargeLevel() const
	{
		if (ChargeTicks < Parameters.Int(Parameter::ChargeTimes[0]))
		{
			return -1;
		}
		if (ChargeTicks < Parameters.Int(Parameter::ChargeTimes[1]))
		{
			return 0;
		}
		return ChargeTicks < Parameters.Int(Parameter::ChargeTimes[2]) ? 1 : 2;
	}

	int32 FCornelius::FallAnimation()
	{
		if (bFrogForm)
		{
			return FrogFallAnimation();
		}
		// His landing begins with his fall's end unless he plays his double jump's fall.
		return BodySprite.Animation != 39 ? 48 : 40;
	}

	bool FCornelius::RecognizeOwnCommand(int32 Slot)
	{
		const FLogicalInputs& Inputs = *Current->Inputs;
		using enum ELogicalInput;
		if (PoweredUp())
		{
			// His lightning saber drawn, the upper slash and the plunge are not asked, and the side attack is his
			// teleport, read from square held with a direction.
			if (Slot == CommandSlot::UpAttack || Slot == CommandSlot::DiveAttack)
			{
				Commands[Slot].State &= ~Command::Triggered;
				return true;
			}
			if (Slot == CommandSlot::SideAttack)
			{
				ReadTeleportDirection();
				return true;
			}
		}
		if (Slot == CounterSlot)
		{
			// The streak saber: his ability learned, a guarded strike just taken, guard held longer than a direction,
			// and the stick pointing the way he faces (not away from it).
			if (!HasSkill(CounterSkill) || CounterWindow < 1)
			{
				return false;
			}
			const int32 Guarding = Inputs.HeldTicks(Guard);
			const int32 Toward = Inputs.HeldTicks(Inputs.LongerHeld(Left, Right));
			Commands[Slot].State &= ~Command::Triggered;
			if (!Grounded())
			{
				return false;
			}
			if (1 < static_cast<uint16>(Action() - ObjectAction::Guard) || Guarding <= Toward || !Inputs.Held(Guard)
				|| Sector() != (FacingX < 0.0f ? EInputSector::Left : EInputSector::Right))
			{
				return true;
			}
			if ((FacingX < 0.0f && Inputs.Held(Right)) || (0.0f < FacingX && Inputs.Held(Left)))
			{
				return false;
			}
			Commands[Slot].State |= Command::Triggered;
			return true;
		}
		if (Slot == HopSlot)
		{
			// The hop: cross and down held in a jump, a fall, the spin or a hop.
			const uint16 Number = Action();
			if (0 < DropFrames)
			{
				return false;
			}
			if (static_cast<uint16>(Number - PlayerAction::Jump) >= 2 && Number != CorneliusAction::Helicopter
				&& Number != CorneliusAction::Hop)
			{
				return false;
			}
			if (Inputs.Held(Cross) && Inputs.Held(Down))
			{
				Commands[Slot].State |= Command::Triggered;
			}
			return true;
		}
		return false;
	}

	int32 FCornelius::MapAnimation(int32 Request)
	{
		// A frog, every character takes the frog's poses.
		if (bFrogForm)
		{
			return FrogAnimation(Request);
		}
		const int16 Playing = BodySprite.Animation;
		switch (Request)
		{
		case 10005:
			if ((static_cast<uint16>(Playing) & 0xFFFE) == 20)
			{
				return (Body.Motion.ContactFlags & Contact::CancelWindow) == 0 ? 23 : 24;
			}
			return 25;
		case 10016:
			if (IsCrouchAnimation())
			{
				return 37;
			}
			return Commands[CommandSlot::Jump].Repeats != 0 ? 44 : 36;
		case 10017:
			return Commands[CommandSlot::Jump].Repeats != 0 ? 45 : 39;
		case 10018:
			return Commands[CommandSlot::Jump].Repeats != 0 ? 46 : 39;
		case 10031:
			return !Grounded() ? 49 : (static_cast<uint32>(Playing - 49) < 3 ? 55 : 10);
		case 10032:
			return Grounded() && (static_cast<uint16>(Playing) | 2) == 51 ? 55 : (Grounded() ? 11 : 50);
		case 10033:
			return Grounded() ? 13 : 51;
		case 10034:
			return Grounded() ? 14 : 52;
		case 20008:
			return Grounded() ? 28 : 30;
		case 20009:
			return Grounded() ? 29 : 30;
		case 20012:
			return Grounded() ? 32 : 34;
		case 20013:
			return Grounded() ? 33 : 34;
		case 20020:
		{
			const uint32 Level = static_cast<uint32>(ChargeLevel());
			return Level < 3 ? ChargeAnimations[Level] : 75;
		}
		case 20049:
			return Grounded() ? 119 : 120;
		case 20050:
			return Grounded() ? 121 : 122;
		default:
			break;
		}
		const auto Found = std::lower_bound(std::begin(FixedAnimations), std::end(FixedAnimations), Request,
			[](const std::pair<int32, int32>& Entry, int32 Value) { return Entry.first < Value; });
		return Found != std::end(FixedAnimations) && Found->first == Request ? Found->second : -1;
	}
}
