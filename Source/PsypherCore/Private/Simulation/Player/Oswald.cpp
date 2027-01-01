#include "Simulation/Player/Oswald.h"

#include "Simulation/Combat/AttachedEffects.h"
#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/OswaldParameters.h"
#include "Simulation/Player/OswaldPoses.h"
#include "Simulation/Player/PlayerFlags.h"
#include "Simulation/Shots/OswaldShots.h"
#include "Simulation/Shots/OswaldSpellShots.h"

#include <algorithm>
#include <utility>

namespace Psypher
{
	using namespace PlayerFlags;
	namespace Parameter = OswaldParameter;

	namespace
	{
		/** The drain his eclipse's burst sends him. */
		constexpr int32 EclipseDrain = 6;
		/** His animations for the requests whose answer is fixed: request, animation. */
		constexpr std::pair<int32, int32> FixedAnimations[] = {
			{10000, 0x00}, {10002, 0x0B}, {10003, 0x0A}, {10004, 0x0C}, {10019, 0x1F}, {10020, 0x15}, {10022, 0x37},
			{10023, 0x38}, {10028, 0x3A}, {10029, 0x3C}, {10035, 0x24}, {10036, 0x25}, {10038, 0x24}, {10039, 0x25},
			{10050, 0xCF}, {10051, 0xD0}, {10058, 0xCA}, {10059, 0xCB}, {10060, 0xCD}, {10061, 0xCF}, {10064, 0xA5},
			{10065, 0xA6}, {10066, 0xA7}, {10067, 0xA2}, {10068, 0xA3}, {10069, 0xA4}, {10070, 0x45}, {10071, 0x46},
			{10072, 0x47}, {10073, 0x48}, {10074, 0x49}, {10075, 0x4A}, {10076, 0x4C}, {10077, 0x4D}, {10078, 0x4E},
			{10079, 0x4B}, {10080, 0x4F}, {10081, 0x44}, {10082, 0x50}, {20001, 0x16}, {20002, 0x20}, {20003, 0x02},
			{20004, 0x03}, {20005, 0x05}, {20006, 0xAA}, {20007, 0x2D}, {20009, 0x2F}, {20011, 0x31}, {20013, 0x33},
			{20014, 0x3B}, {20015, 0x06}, {20016, 0x07}, {20018, 0x08}, {20019, 0x09}, {20020, 0x6A}, {20025, 0x6B},
			{20026, 0x6C}, {20027, 0x6D}, {20028, 0x6E}, {20029, 0x54}, {20030, 0x55}, {20031, 0x56}, {20032, 0x57},
			{20033, 0x59}, {20034, 0x5E}, {20035, 0x5F}, {20036, 0x8A}, {20037, 0x8B}, {20038, 0x8C}, {20039, 0x8D},
			{20040, 0x8F}, {20042, 0x93}, {20043, 0x93}, {20044, 0x94}, {20045, 0x94}, {20046, 0xC8}, {20047, 0xC9},
			{20048, 0xAA}, {20049, 0xC6}, {20050, 0xC7}, {20051, 0x3E}, {20052, 0x3F}, {20053, 0x40}, {20054, 0x41},
			{20055, 0x42}, {20056, 0x43}, {20057, 0x1B8}, {20058, 0x1DA}, {20061, 0x1B8}, {20062, 0x1BA},
			{20063, 0x1BE}, {20064, 0x1C2}, {20065, 0x1C2}, {20066, 0x1B8}, {20067, 0x1BB}, {20068, 0x1BF},
			{20069, 0x1C3}, {20070, 0x1C3}, {20071, 0x1D9}, {20072, 0x1DB}, {20073, 0x01}, {20074, 0x1DC},
			{20075, 0x1DD}, {20076, 0x1DE}, {20077, 0x1D9}, {20078, 0x1DB}, {20079, 0x01}, {20080, 0x1DC},
			{20081, 0x1DD}, {20082, 0x1DE},
		};

		/** In berserk each pose is its twin: pose, twin (one has none: -1). */
		constexpr std::pair<int32, int32> BerserkPoses[] = {
			{0x00, 0xD7}, {0x01, 0xD8}, {0x02, 0xDD}, {0x03, 0xDE}, {0x04, 0xDF}, {0x05, 0xE0}, {0x06, 0xD9},
			{0x07, 0xDA}, {0x08, 0xDB}, {0x09, 0xDC}, {0x0A, 0xE1}, {0x0B, 0xE2}, {0x0C, 0xE3}, {0x0D, 0xE4},
			{0x0E, 0xE5}, {0x0F, 0xE6}, {0x10, 0xE7}, {0x11, 0xE8}, {0x13, 0xEA}, {0x14, 0xEB}, {0x15, 0xEC},
			{0x16, 0xED}, {0x17, 0xEE}, {0x18, 0xEF}, {0x19, 0xF0}, {0x1B, 0xF1}, {0x1C, 0xF2}, {0x1D, 0xF3},
			{0x1E, 0xF4}, {0x1F, 0xF5}, {0x20, 0xF6}, {0x21, 0xF7}, {0x22, 0xF8}, {0x23, 0xF9}, {0x24, 0xFA},
			{0x25, 0xFB}, {0x26, 0xFC}, {0x27, 0xFD}, {0x28, 0xFE}, {0x29, 0xFF}, {0x2A, 0x100}, {0x2B, 0x101},
			{0x2C, 0x102}, {0x2D, 0x103}, {0x2E, 0x104}, {0x2F, 0x105}, {0x30, 0x106}, {0x31, 0x107}, {0x32, 0x108},
			{0x33, 0x109}, {0x34, 0x10A}, {0x35, 0x10B}, {0x36, 0x10C}, {0x37, 0x10D}, {0x38, 0x10E}, {0x3A, 0x10F},
			{0x3B, 0x110}, {0x3C, 0x112}, {0x54, 0x115}, {0x55, 0x116}, {0x56, 0x117}, {0x57, 0x118}, {0x58, 0x119},
			{0x59, 0x11A}, {0x5A, 0x11B}, {0x62, 0x11C}, {0x63, 0x11D}, {0x64, 0x11E}, {0x65, 0x11F}, {0x66, 0x120},
			{0x67, 0x121}, {0x69, 0x11E}, {0x6A, 0x122}, {0x6B, 0x123}, {0x6C, 0x124}, {0x6D, 0x125}, {0x6E, 0x126},
			{0x6F, 0x127}, {0x70, 0x128}, {0x71, 0x129}, {0x72, 0x12A}, {0x8A, 0x136}, {0x8B, 0x137}, {0x8C, 0x138},
			{0x8D, 0x139}, {0x8E, 0x13A}, {0x8F, 0x13B}, {0x90, 0x13C}, {0x93, 0x13D}, {0x94, 0x13E}, {0xA2, 0x141},
			{0xA3, 0x142}, {0xA4, 0x143}, {0xA5, 0x144}, {0xA6, 0x145}, {0xA7, 0x146}, {0xAA, 0x147}, {0xAB, 0x148},
			{0xAC, 0x149}, {0xAD, 0x14A}, {0xAE, 0x14B}, {0xAF, 0x14C}, {0xB0, 0x14D}, {0xB1, 0x14E}, {0xB2, 0x14F},
			{0xB3, 0x150}, {0xB4, 0x151}, {0xB5, 0x152}, {0xB6, 0x153}, {0xB7, 0x154}, {0xB8, 0x155}, {0xB9, 0x156},
			{0xBA, 0x157}, {0xBB, 0x158}, {0xBD, -1}, {0xBE, 0x15B}, {0xBF, 0x15C}, {0xC0, 0x15E}, {0xC2, 0x160},
			{0xC3, 0x161}, {0xC4, 0x162}, {0xC6, 0x163}, {0xC7, 0x164}, {0xC8, 0x165}, {0xC9, 0x166}, {0xCA, 0x175},
			{0xCB, 0x176}, {0xCC, 0x177}, {0xCD, 0x178}, {0xCE, 0x179}, {0xCF, 0x17A}, {0xD0, 0x17B}, {0xD1, 0x17C},
		};

		/** His attacks 0x455-0x46E and their berserk twins. */
		constexpr int32 FirstBerserkAttack = 0x455;
		constexpr int32 BerserkAttacks[] = {0x477, 0x478, 0x479, 0x47A, 0x47A, 0x47B, 0x47B, 0x47C, 0x47D, 0x47E, 0x47F,
			0x47F, 0x480, 0x480, 0x481, 0x482, 0x483, 0x484, 0x485, 0x468, 0x469, 0x46A, 0x46B, 0x46C, 0x46D, 0x46E};

		/** The berserk's slot: its call, asked by the logical input 0x2D (or R1 held over cross). */
		constexpr int32 BerserkSlot = 21;
		constexpr ELogicalInput BerserkInput = ELogicalInput::Berserk;
		/** Slot 8 is Gwendolyn's glide dive: never his. */
		constexpr int32 GlideDiveSlot = 8;
		/** The actions in which a spent berserk is let go at once: idle, walking, jumping, falling, crouching, turning,
		 * a landing, and his attacks. */
		bool LetsSpentBerserkGo(uint16 Action)
		{
			if (Action < 100)
			{
				return Action < 22 && ((0x310780u >> Action) & 1u) != 0;
			}
			return Action - 100u < 8u;
		}

		/** The effect his call ends as it begins; the skill that keeps him out of play through it and looses its
		 * flash. */
		constexpr int32 CallEndsEffect = 0x16, OutOfPlaySkill = 0x56;
		/** The skills that slow the drain, and the second berserk's (whose value is its drain). */
		constexpr int32 SlowerDrainSkill = 0x57, SecondBerserkSkill = 0x4F;
		/** The effect his call's rise raises at his centre. */
		constexpr int32 CallRiseEffect = 0x19F;
		/** The flash his call looses with its skill learned. */
		constexpr int32 CallFlashShot = 0x1A9;
		/** The status that marks him (its flags). */
		constexpr int32 MarkedStatus = 0x3A;
	}

	int32 OswaldBerserkPose(int32 Pose)
	{
		for (const auto& [Plain, Twin] : BerserkPoses)
		{
			if (Plain == Pose)
			{
				return Twin;
			}
		}
		return Pose;
	}

	FOswald::FOswald(const FSpriteAnimationSet& Body, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom)
		: FRefinedPlayer(PlayerCharacter::Oswald, Body, InParameters, InRandom)
	{
		// His attack upward has a second blow.
		Commands[CommandSlot::UpAttack].Window = 2;
	}

	bool FOswald::RunCharacterAction(uint16 Number)
	{
		switch (Number)
		{
		case PlayerAction::GroundAttack:
			ObjectFlags[0] |= Object::OwnMotion;
			if (PoweredUp())
			{
				BerserkGroundAttack();
			}
			else
			{
				GroundAttack();
			}
			return true;
		case PlayerAction::AirAttack: AirAttack(); return true;
		case OswaldAction::ChargedSlash:
			if (PoweredUp())
			{
				BerserkChargedSlash();
			}
			else
			{
				ChargedSlash();
			}
			return true;
		case OswaldAction::UpAttack: UpAttack(); return true;
		case OswaldAction::SideAttack:
			if (PoweredUp())
			{
				BerserkDash();
			}
			else
			{
				KnifeAttack();
			}
			return true;
		case OswaldAction::Dive: Dive(); return true;
		case OswaldAction::Warp: Warp(); return true;
		case OswaldAction::Berserk: BerserkAction(); return true;
		default: return false;
		}
	}

	bool FOswald::RunCharacterSkill(int32 Skill, bool bEntered)
	{
		if (bEntered)
		{
			StartSkillFlash();
		}
		switch (Skill)
		{
		case OswaldSkill::VerticalDive: VerticalDive(); return true;
		case OswaldSkill::PhantomKiller: PhantomKiller(); return true;
		case OswaldSkill::FatalSlash: FatalSlash(); return true;
		case OswaldSkill::EvilRush: EvilRush(); return true;
		case OswaldSkill::CrazyGrip: CrazyGrip(); return true;
		case OswaldSkill::GroundWave: GroundWave(); return true;
		case OswaldSkill::RisingVoid: RisingVoid(); return true;
		case OswaldSkill::BoundGrief: BoundGrief(); return true;
		case OswaldSkill::Eclipse: Eclipse(); return true;
		case OswaldSkill::Shade: Shade(); return true;
		case OswaldSkill::PulserShade: PulserShade(); return true;
		case OswaldSkill::GouacheBane: GouacheBane(); return true;
		case OswaldSkill::SecondBerserk:
			// The skill's berserk, called as his own is, at the action's second level.
			if (Sequence.Steps()[1] == 0 && CallBerserk(2, true))
			{
				EndAction(0);
			}
			return true;
		case OswaldSkill::Mark: MarkBlessing(); return true;
		case OswaldSkill::Dainsleif: Dainsleif(); return true;
		default:
			EndAction(0);
			return false;
		}
	}

	int32 FOswald::FirstChargeTime() const { return static_cast<int32>(Parameters.Float(Parameter::ChargeFirstTime)); }

	int32 FOswald::CharacterChargeLevel() const
	{
		if (ChargeTicks < static_cast<int32>(Parameters.Float(Parameter::ChargeFirstTime)))
		{
			return -1;
		}
		return static_cast<int32>(Parameters.Float(Parameter::ChargeSecondTime)) <= ChargeTicks ? 1 : 0;
	}

	int32 FOswald::FallAnimation()
	{
		if (bFrogForm)
		{
			return FrogFallAnimation();
		}
		return BodySprite.Animation == 0x13 ? 0x14 : 0x1F;
	}

	bool FOswald::IsCrouchPoseOwn() const
	{
		const int32 Playing = BodySprite.Animation;
		return Playing == 0x6D || Playing == 0x71 || Playing == 0x83 || Playing == 0x86;
	}

	float FOswald::Pick(std::size_t Plain, std::size_t Berserk) const
	{
		return Parameters.Float(PoweredUp() ? Berserk : Plain);
	}

	float FOswald::SlideLaunch() const { return Pick(Parameter::SlideLaunch, Parameter::BSlideLaunch); }
	float FOswald::SlideFriction() const { return Pick(Parameter::SlideFriction, Parameter::BSlideFriction); }
	float FOswald::MoveAcceleration() const { return Pick(Parameter::MoveAcceleration, Parameter::BMoveAcceleration); }
	float FOswald::MoveTopSpeed() const { return Pick(Parameter::MoveTopSpeed, Parameter::BMoveTopSpeed); }
	float FOswald::JumpCarry() const { return Pick(Parameter::JumpCarry, Parameter::BJumpCarry); }
	float FOswald::JumpRiseGravity() const { return Pick(Parameter::JumpRiseGravity, Parameter::BJumpRiseGravity); }
	float FOswald::JumpFallGravity() const { return Pick(Parameter::JumpFallGravity, Parameter::BJumpFallGravity); }

	float FOswald::JumpLift() const
	{
		return Grounded() ? Pick(Parameter::JumpLift, Parameter::BJumpLift)
			: Pick(Parameter::JumpLiftAir, Parameter::BJumpLiftAir);
	}

	bool FOswald::RecognizeOwnCommand(int32 Slot)
	{
		if (Slot == GlideDiveSlot)
		{
			return true;
		}
		if (Slot != BerserkSlot)
		{
			return false;
		}
		// Called outside the call itself, on the ground: by its input, or by its power spent.
		if (Action() == OswaldAction::Berserk || !Grounded())
		{
			return true;
		}
		bool bCalled = false;
		if (!bSecondBerserk)
		{
			const FLogicalInputs& Inputs = *Current->Inputs;
			if (Parameters.Float(Parameter::BerserkInputR1) != 0.0f)
			{
				const int32 R1 = Inputs.HeldTicks(BerserkInput), Cross = Inputs.HeldTicks(ELogicalInput::Jump);
				bCalled = Cross < R1 && 10 < R1 && 10 < Cross;
			}
			else
			{
				bCalled = Inputs.Held(BerserkInput);
			}
			if (bBerserk && Power == 0.0f)
			{
				bCalled = true;
			}
			if (!bCalled)
			{
				return true;
			}
		}
		else if (!bCalled && Power2 != 0.0f)
		{
			return true;
		}
		Commands[BerserkSlot].State |= Command::Triggered;
		return true;
	}

	int32 FOswald::MapAnimation(int32 Request)
	{
		// A frog, every character takes the frog's poses.
		if (bFrogForm)
		{
			return FrogAnimation(Request);
		}
		const int16 Playing = BodySprite.Animation;
		const int32 JumpRepeats = Commands[CommandSlot::Jump].Repeats;
		switch (Request)
		{
		case 10001: return Knife != nullptr ? 0x9B : 0x35;
		case 10005:
			// Stopping: out of setting off or moving, by its keyframe window.
			if ((static_cast<uint16>(Playing) & 0xFFFEu) == 10)
			{
				return (Body.Motion.ContactFlags & Contact::CancelWindow) != 0 ? 0xE : 0xD;
			}
			return 0xF;
		case 10016:
			if (IsCrouchAnimation())
			{
				return 0x11;
			}
			return JumpRepeats != 0 ? 0x17 : 0x10;
		case 10017: return JumpRepeats != 0 ? 0x18 : 0x13;
		case 10018: return JumpRepeats != 0 ? 0x19 : 0x13;
		case 10021: return Knife != nullptr ? 0x9C : 0x36;
		case 10031:
			if (!Grounded())
			{
				return 0x28;
			}
			return (Playing >= 0x28 && Playing <= 0x2A) || (Playing >= 0xFE && Playing <= 0x100) ? 0x2C : 0x21;
		case 10032:
			if (Grounded() && (Playing == 0x28 || Playing == 0x2A || Playing == 0xFE || Playing == 0x100))
			{
				return 0x2C;
			}
			return Grounded() ? 0x22 : 0x29;
		case 10033: return Grounded() ? 0x26 : 0x2A;
		case 10034: return Grounded() ? 0x27 : 0x2B;
		case 10041: return Grounded() ? 0x23 : 0x28;
		case 20008: return Grounded() ? 0x2E : 0x30;
		case 20012: return Grounded() ? 0x32 : 0x34;
		default: break;
		}
		if (20083 <= Request && Request <= 20094)
		{
			return 0x1DF + (Request - 20083);
		}
		for (const auto& [Asked, Animation] : FixedAnimations)
		{
			if (Asked == Request)
			{
				return Animation;
			}
		}
		return -1;
	}

	int32 FOswald::RemapPose(int32 Index) const
	{
		if (bFrogForm || !PoweredUp())
		{
			return Index;
		}
		return OswaldBerserkPose(Index);
	}

	int32 FOswald::CharacterAttack(int32 Attack) const
	{
		const int32 Offset = Attack - FirstBerserkAttack;
		if (PoweredUp() && 0 <= Offset && Offset < static_cast<int32>(std::size(BerserkAttacks)))
		{
			return BerserkAttacks[Offset];
		}
		return Attack;
	}

	void FOswald::Request(uint16 Next)
	{
		DrawTurn = 0.0f;
		FRefinedPlayer::Request(Next);
		if (Knife != nullptr)
		{
			Knife->LetOwnerGo();
		}
		Release({Parameters.Float(Parameter::CutThrowX), Parameters.Float(Parameter::CutThrowY)});
	}

	void FOswald::Forget(const FRefinedObject& Gone)
	{
		FRefinedPlayer::Forget(Gone);
		if (Knife == &Gone)
		{
			Knife = nullptr;
		}
		if (Darkness == &Gone)
		{
			Darkness = nullptr;
		}
	}

	bool FOswald::StepAction()
	{
		if (Action() == PlayerAction::Dash)
		{
			ObjectFlags[0] |= Object::Walking | Object::Sixteen | Object::OwnMotion;
			if (PoweredUp())
			{
				SetAttack(0x454);
				ObjectFlags[0] |= Object::NoPush;
			}
		}
		RunAction(Action());
		DrainBerserk();
		BurstAsPowerFills();
		if (HasEffect(MarkedStatus))
		{
			ObjectFlags[0] |= 1u << 15;
			ObjectFlags[1] |= 1u << 7;
		}
		return true;
	}

	void FOswald::SetBerserkPower(float Value)
	{
		Power = Value < 0.0f ? 0.0f : std::min(PowerMost, Value);
	}

	void FOswald::SetSecondPower(float Value)
	{
		Power2 = Value < 0.0f ? 0.0f : std::min(Power2Most, Value);
	}

	void FOswald::SetBerserk(bool bOn)
	{
		bBerserk = bOn;
	}

	void FOswald::SetSecondBerserk(bool bOn)
	{
		bSecondBerserk = bOn;
	}

	void FOswald::BecameFrog()
	{
		SetBerserk(false);
		SetSecondBerserk(false);
	}

	void FOswald::ComeToRound(int32 Number, bool bAtHome)
	{
		FRefinedPlayer::ComeToRound(Number, bAtHome);
		SetBerserk(false);
		SetSecondBerserk(false);
		EndAction(0);
	}

	void FOswald::SetPowerUps(const FPowerUps& Stood)
	{
		SetBerserkPower(Stood.First);
		SetBerserk(Stood.bFirst);
		SetSecondPower(Stood.Second);
		SetSecondBerserk(Stood.bSecond);
	}

	void FOswald::DrainBerserk()
	{
		// The power drains a second's measure over sixty frames (slower with his skill), but not in a finishing art.
		if (InFinishingArt())
		{
			return;
		}
		const auto Slowed = [this](float Drain)
		{
			if (const FSkillRecord* Record = AbilityRecord(SlowerDrainSkill))
			{
				const float Share = static_cast<float>(Record->Values[0]) * 0.01f + 1.0f;
				if (1.1920929e-07f <= std::fabs(Share))
				{
					Drain = Drain / Share;
				}
			}
			return Drain;
		};
		if (bBerserk)
		{
			float Drain = Slowed(-Parameters.Float(Parameter::PowerDrain));
			if (Objects != nullptr && Objects->InLesson()
				&& Settings().Options.Port.LessonBerserk.value_or(Settings().OwnWays.LessonBerserk) == ELessonBerserk::Slowed)
			{
				Drain = static_cast<float>(static_cast<double>(Drain) * 0.45);
			}
			SetBerserkPower(Power + Drain / 60.0f);
		}
		else if (bSecondBerserk)
		{
			float Drain = -Parameters.Float(Parameter::PowerDrain);
			if (const FSkillRecord* Record = AbilityRecord(SecondBerserkSkill))
			{
				Drain = -static_cast<float>(Record->Values[0]);
			}
			Drain = Slowed(Drain);
			SetSecondPower(Power2 + Drain / 60.0f);
		}
		// Spent, it is let go as soon as he stands or moves about.
		const bool bSpent = (bBerserk && Power == 0.0f) || (bSecondBerserk && Power2 == 0.0f);
		if (bSpent && HitPoints != 0 && Grounded() && LetsSpentBerserkGo(Action()))
		{
			AskCommands(true, 1u << BerserkSlot, 0);
		}
	}

	void FOswald::BurstAsPowerFills()
	{
		if (bBerserk)
		{
			return;
		}
		if (Power < PowerMost)
		{
			bPowerToFill = true;
			return;
		}
		const FSpriteAnimationSet* Interface = Objects != nullptr ? Objects->Screens.InterfaceAnimations() : nullptr;
		if (!bPowerToFill || Interface == nullptr)
		{
			return;
		}
		constexpr int32 FilledBurst = 0xF6;
		FStageEffect& Burst = Objects->Effects().Make(StageEffectKind::Plain);
		Burst.SetAnimation(*Interface, FilledBurst);
		Burst.AttachAtCentre(*this, false, -1);
		bPowerToFill = false;
	}

	void FOswald::BerserkAction()
	{
		if (Sequence.OnEntry(0, true))
		{
			if (FAttachedEffect* Effect = FindEffect(CallEndsEffect))
			{
				Effect->End();
			}
		}
		if (CallBerserk(1, bSecondBerserk))
		{
			EndAction(0);
		}
	}

	bool FOswald::CallBerserk(uint32 Level, bool bSecond)
	{
		if (HasSkill(OutOfPlaySkill))
		{
			ObjectFlags[0] |= Object::Sixteen;
		}
		// The stage stands still about him while he calls it.
		if (Objects != nullptr)
		{
			Objects->Pause().Objects.Request(1);
		}
		ObjectFlags[1] |= 1u << 6;
		ObjectFlags[0] |= Object::TwentyFour;
		bGaugeHalted = true;
		FLogicalInputs& Inputs = *Current->Inputs;
		bool bEnded = false;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			for (const ELogicalInput Input : {ELogicalInput::Guard, ELogicalInput::DashTap, ELogicalInput::Dash,
				ELogicalInput::Absorb})
			{
				Inputs.Suppress(Input);
			}
			Commands[BerserkSlot].State |= Command::Held;
			Sequence.SetStep(Level, PoweredUp() ? 3 : 1);
			break;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0xD2);
			}
			// Gathered, it rises with its power full (the second always), else it fails.
			if ((Body.Motion.ContactFlags & Contact::CancelWindow) != 0
				&& static_cast<uint32>(static_cast<int32>(Parameters.Float(Parameter::BerserkChargeTime)))
					<= Sequence.Ages()[1])
			{
				Sequence.SetStep(Level, bSecond || Power == PowerMost ? 2 : 3);
			}
			break;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				Inputs.Suppress(BerserkInput);
				if (bSecond)
				{
					SetSecondBerserk(true);
					SetSecondPower(Power2Most);
				}
				else
				{
					SetBerserk(true);
				}
				SetAnimation(0xD3);
			}
			if (Sequence.Steps()[Level + 1] == 0 && (BodyEvents.Flags & (1u << 5)) != 0)
			{
				if (Objects != nullptr)
				{
					Objects->Camera().Sequence.Shake.Queue(ECameraShakeAxis::Vertical, {4.0f, 4.0f, 4.0f, 0.95f, 120});
				}
				// With its skill learned the call flashes across the view: a shot of his where the camera looks.
				if (Objects != nullptr && HasSkill(OutOfPlaySkill))
				{
					const FStageCameraPose View = Objects->Camera().Pose();
					LaunchShot(CallFlashShot, {View.X, View.Y}, {1.0f, 0.0f});
				}
				// It rises while the stage stands still.
				if (FStageEffect* Effect = RaiseCommonEffect(CallRiseEffect, true))
				{
					Effect->Place = DamageCentre();
				}
				Sequence.SetStep(Level + 1, Sequence.Steps()[Level + 1] + 1);
			}
			if (AnimationEnded())
			{
				EndAction(0);
			}
			break;
		case 3:
			if (Sequence.OnEntry(Level, true))
			{
				if (bSecond)
				{
					SetSecondBerserk(false);
				}
				else
				{
					SetBerserk(false);
				}
				SetAnimation(0xD4);
			}
			bEnded = AnimationEnded();
			break;
		default:
			break;
		}
		if (bEnded)
		{
			return true;
		}
		// The camera takes a frame of its own each frame of the call.
		if (Objects != nullptr)
		{
			Objects->TickCameraAgain();
		}
		return false;
	}

	void FOswald::BeginHoldingUp() { bBerserkLaidAside = PoweredUp(); }

	bool FOswald::ReadyToHoldUp()
	{
		if (!bBerserkLaidAside)
		{
			return true;
		}
		if (Sequence.Steps()[2] != 0)
		{
			return false;
		}
		if (Sequence.OnEntry(2, true))
		{
			if (!PoweredUp())
			{
				return true;
			}
			SetBerserk(false);
			SetAnimation(0xD4);
		}
		return AnimationEnded();
	}

	bool FOswald::DoneHoldingUp() { return !bBerserkLaidAside || CallBerserkBack(); }

	bool FOswald::CallBerserkBack()
	{
		if (HasSkill(OutOfPlaySkill))
		{
			ObjectFlags[0] |= Object::Sixteen;
		}
		FStageCameraShake& Shake = Objects->Camera().Sequence.Shake;
		const float Gathers = Parameters.Float(Parameter::BerserkChargeTime);
		enum : uint16 { Gathering, Risen };
		switch (Sequence.Steps()[2])
		{
		case Gathering:
			if (Sequence.OnEntry(2, true))
			{
				if (PoweredUp())
				{
					return true;
				}
				SetAnimation(0xD2);
				Shake.Queue(ECameraShakeAxis::Vertical, {0.0f, 8.0f, 1.0f, 1.01f, static_cast<int32>(Gathers)});
			}
			if ((Body.Motion.ContactFlags & Contact::CancelWindow) != 0
				&& static_cast<uint32>(static_cast<int32>(Gathers)) <= Sequence.Ages()[2])
			{
				Sequence.SetStep(2, Risen);
			}
			return false;
		case Risen:
			if (Sequence.OnEntry(2, true))
			{
				SetBerserk(true);
				Shake.Queue(ECameraShakeAxis::Vertical, {8.0f, 8.0f, 8.0f, 0.92f, 16});
				SetAnimation(0xD3);
			}
			if (Sequence.Steps()[3] == 0 && (BodyEvents.Flags & (1u << 5)) != 0)
			{
				if (FStageEffect* Effect = RaiseCommonEffect(CallRiseEffect, true))
				{
					Effect->Place = DamageCentre();
				}
				Sequence.NextStep(3);
			}
			return AnimationEnded();
		default:
			return false;
		}
	}

	void FOswald::AfterStrike(FHitRecord& Hit)
	{
		FRefinedPlayer::AfterStrike(Hit);
		// Outside the berserk each strike that hurts an enemy fills its power (more in a lesson).
		if (!bBerserk && 0 <= Hit.Damage && Hit.Target != nullptr && Hit.Target->AsEnemy() != nullptr)
		{
			float Gain = Parameters.Float(Parameter::PowerPerStrike);
			if (Objects != nullptr && Objects->InLesson())
			{
				Gain = Gain * 2.5f;
			}
			SetBerserkPower(Power + Gain);
		}
	}

	void FOswald::DressShot(int32 Kind, FShotLook& Look)
	{
		switch (Kind)
		{
		case CallFlashShot:
		{
			// The call's flash, in the common effects' look, kept its size on the screen whatever the camera's zoom.
			Look.Poses[3] = 0x23B;
			const float Zoom = Objects != nullptr ? Objects->Camera().Pose().Zoom : 0.0f;
			const float Scale = Zoom != 0.0f ? 1.0f / Zoom : 1.0f;
			Look.Scale = std::array<float, 2>{Scale, Scale};
			Look.DrawLayer = 6;
			Look.DrawRank = UnrankedDrawing;
			return;
		}
		case OswaldShot::Knife:
			Look.Animations = &Animations;
			Look.Poses[3] = 0x9D;
			return;
		case OswaldShot::Darkness:
		case OswaldShot::Dainsleif:
		case OswaldShot::DainsleifLast:
		{
			Look.Animations = &Animations;
			Look.Poses[3] = 0x1A3;
			const float Zoom = Objects != nullptr ? Objects->Camera().Pose().Zoom : 0.0f;
			const float Scale = Zoom != 0.0f ? 1.0f / Zoom : 1.0f;
			Look.Scale = std::array<float, 2>{Scale, Scale};
			if (Kind == OswaldShot::Darkness)
			{
				Look.DrawLayer = 2;
				Look.DrawRank = UnrankedDrawing;
			}
			return;
		}
		case OswaldShot::VoidPillar:
		case OswaldShot::BVoidPillar:
			// The void's pillars, front and back, in his own body's looks; the berserk's stand the plain void's frames
			// (their own with the port's fix).
			Look.Animations = &Animations;
			Look.Poses[3] = 0x194;
			Look.Poses[8] = 0x195;
			if (Kind == OswaldShot::BVoidPillar)
			{
				Look.Frames = BerserkPillarFrames();
			}
			return;
		case OswaldShot::VoidPillarBack:
		case OswaldShot::BVoidPillarBack:
			Look.Animations = &Animations;
			Look.Poses[3] = 0x196;
			Look.Poses[8] = 0x197;
			Look.DrawRank = 4;
			if (Kind == OswaldShot::BVoidPillarBack)
			{
				Look.Frames = BerserkPillarFrames();
			}
			return;
		case OswaldShot::Grief:
			Look.Animations = &Animations;
			Look.Poses[3] = 0x183;
			return;
		case OswaldShot::PulserShade:
		case OswaldShot::Shade:
			// The shades home a little faster than the plain homing, a little larger than he is.
			Look.Animations = &Animations;
			Look.Poses[3] = 0x199;
			Look.Poses[8] = 0x19B;
			Look.Homing.Turn = 4.0f;
			Look.Scale = {1.1f, 1.1f};
			return;
		case OswaldShot::Bane:
		{
			Look.Animations = &Animations;
			Look.Poses[3] = 0x19C;
			const FSkillRecord* Record = AbilityRecord(OswaldSkill::GouacheBane);
			Look.Frames = Record != nullptr ? Record->Values[0]
				: static_cast<int32>(Parameters.Float(Parameter::BaneFrames));
			return;
		}
		case OswaldShot::EclipseShot:
			Look.Animations = &Animations;
			Look.Poses[2] = 0x1B4;
			Look.Poses[3] = 0x1B5;
			Look.Poses[8] = 0x1B6;
			Look.Gravity = Parameters.Float(Parameter::EclipseGravity);
			Look.Frames = static_cast<int32>(Parameters.Float(Parameter::EclipseFrames));
			return;
		case OswaldShot::EclipseBurst:
			// The common effects' burst, larger and longer by the skill's values.
			Look.Poses[1] = 0xF1;
			Look.Poses[3] = 0xE7;
			if (const FSkillRecord* Record = AbilityRecord(OswaldSkill::Eclipse))
			{
				const float Growth = static_cast<float>(Record->Values[0]) * 0.01f + 1.0f;
				Look.Scale = {Growth * DrawScale[0], Growth * DrawScale[1]};
				Look.Frames = Record->Values[1];
			}
			return;
		case OswaldShot::GroundWave:
			Look.Animations = &Animations;
			Look.Poses[3] = 0x19E;
			Look.Poses[8] = 0x19F;
			return;
		case OswaldShot::Eruption:
			Look.Animations = &Animations;
			Look.Poses[3] = 0x199;
			Look.Poses[8] = 0x19A;
			return;
		case OswaldShot::Absorb:
			// Five looks in turn.
			Look.Animations = &Animations;
			Look.Poses[3] = AbsorbLook + 0x7B;
			AbsorbLook = (AbsorbLook + 1) % 5;
			return;
		default:
			return;
		}
	}

	void FOswald::ShotLoosed(FRefinedShot& Shot)
	{
		switch (Shot.Kind())
		{
		case OswaldShot::Knife:
		{
			auto& Thrown = static_cast<FOswaldKnife&>(Shot);
			Thrown.Follow(OswaldAction::SideAttack);
			Knife = &Thrown;
			return;
		}
		case OswaldShot::PulserShade:
			static_cast<FPulserShade&>(Shot).Lead(
				Parameters.Int(PoweredUp() ? Parameter::BPulserChildren : Parameter::PulserChildren), PoweredUp());
			return;
		case OswaldShot::Shade:
		{
			// Four behind it, and it comes back to him.
			auto& Made = static_cast<FShade&>(Shot);
			Made.Lead(4, PoweredUp());
			Made.ReturnTo(*this);
			return;
		}
		default:
			return;
		}
	}

	void FOswald::DrainReturned(int32 Kind, int32 Value)
	{
		if (Kind != EclipseDrain)
		{
			FRefinedPlayer::DrainReturned(Kind, Value);
			return;
		}
		Flash(50, FlashColour::Struck);
		SetBerserkPower(BerserkPower() + Parameters.Float(Parameter::PowerPerEclipse));
		if (HitPoints != 0)
		{
			const float Share = Parameters.Float(Parameter::EclipseHeal);
			const int32 Amount = static_cast<int32>(static_cast<float>(MostHitPoints()) * Share * 0.01f);
			Heal(Amount < 1 ? 1 : Amount);
		}
	}

	void FOswald::ShotEnded(FRefinedShot& Shot, bool bLanded)
	{
		if (bLanded)
		{
			return;
		}
		if (Shot.Kind() != OswaldShot::EclipseShot)
		{
			FRefinedPlayer::ShotEnded(Shot, bLanded);
			return;
		}
		if (LaunchShot(OswaldShot::EclipseBurst, Shot.Body.Motion.Position, {FacingX, 0.0f}) != nullptr
			&& Objects != nullptr)
		{
			Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Vertical, 1);
		}
	}

	int32 FOswald::BerserkPillarFrames() const
	{
		const bool bStronger = CombatSettings().BerserkVoid == EBerserkVoid::Stronger;
		return Parameters.Int(bStronger ? Parameter::BVoidShotStay : Parameter::VoidShotStay);
	}

	void FOswald::AfterHit(FHitRecord& Hit)
	{
		FRefinedPlayer::AfterHit(Hit);
		if ((Hit.Flags & HitFlag::Killed) != 0)
		{
			SetBerserk(false);
		}
		if (bBerserk)
		{
			return;
		}
		float Gain = 0.0f;
		if ((Hit.Flags & HitFlag::Guarded) != 0)
		{
			Gain = Parameters.Float(Parameter::PowerPerGuard);
		}
		else
		{
			if (Hit.Damage < 1)
			{
				return;
			}
			const float Share = static_cast<float>(Hit.Damage) / static_cast<float>(MostHitPoints());
			Gain = Parameters.Float(Parameter::PowerPerDamage) * (1.0f < Share ? 1.0f : Share);
		}
		SetBerserkPower(Power + Gain);
	}
}
