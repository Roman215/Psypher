#include "Simulation/Player/Velvet.h"

#include "Simulation/Player/VelvetDecoy.h"

#include "Simulation/Combat/AttachedEffects.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/PlayerFlags.h"
#include "Simulation/Player/VelvetParameters.h"
#include "Simulation/Shots/VelvetChainShots.h"
#include "Simulation/Shots/VelvetShots.h"

#include <cmath>
#include <utility>

namespace Psypher
{
	using namespace PlayerFlags;
	namespace Parameter = VelvetParameter;

	namespace
	{
		/** Her animations for the requests whose answer is fixed: request, animation. */
		constexpr std::pair<int32, int32> FixedAnimations[] = {
			{10000, 0x03}, {10001, 0x9A}, {10002, 0x17}, {10003, 0x16}, {10004, 0x18}, {10017, 0x31}, {10018, 0x32},
			{10019, 0x3F}, {10021, 0x9B}, {10022, 0x9C}, {10023, 0x9D}, {10028, 0x9E}, {10029, 0xA0}, {10041, 0x12},
			{10050, 0xA7}, {10051, 0xA8}, {10058, 0xA2}, {10059, 0xA3}, {10060, 0xA5}, {10061, 0xA7}, {10064, 0xC5},
			{10065, 0xC6}, {10066, 0xC7}, {10067, 0xC2}, {10068, 0xC3}, {10069, 0xC4}, {10070, 0xB6}, {10071, 0xB7},
			{10072, 0xB8}, {10073, 0xB9}, {10074, 0xBA}, {10075, 0xBB}, {10076, 0xBC}, {10077, 0xBD}, {10078, 0xBE},
			{10079, 0xB4}, {10080, 0xB5}, {10081, 0xB3}, {10082, 0xBF}, {20001, 0x34}, {20002, 0x40}, {20003, 0x08},
			{20004, 0x09}, {20005, 0x0B}, {20006, 0xCE}, {20007, 0x20}, {20008, 0x21}, {20009, 0x22}, {20011, 0x24},
			{20012, 0x25}, {20013, 0x26}, {20014, 0x9F}, {20015, 0x0C}, {20016, 0x0D}, {20018, 0x0E}, {20019, 0x0F},
			{20020, 0x75}, {20025, 0x76}, {20026, 0x77}, {20027, 0x78}, {20028, 0x79}, {20029, 0x51}, {20030, 0x52},
			{20031, 0x53}, {20036, 0x6C}, {20037, 0x6D}, {20038, 0x6E}, {20039, 0x6F}, {20040, 0x71}, {20042, 0x68},
			{20043, 0x69}, {20051, 0xAD}, {20052, 0xAE}, {20053, 0xAF}, {20054, 0xB0}, {20055, 0xB1}, {20056, 0xB2},
			{20057, 0x173}, {20058, 0x172}, {20061, 0x173}, {20062, 0x177}, {20063, 0x17B}, {20064, 0x173},
			{20065, 0x173}, {20066, 0x173}, {20067, 0x175}, {20068, 0x179}, {20069, 0x173}, {20070, 0x173},
			{20071, 0x183}, {20072, 0x184}, {20073, 0x185}, {20074, 0x186}, {20075, 0x187}, {20076, 0x188},
			{20077, 0x17E}, {20078, 0x17F}, {20079, 0x180}, {20080, 0x181}, {20081, 0x187}, {20082, 0x182},
			{20083, 0x189}, {20084, 0x18A}, {20085, 0x18B}, {20086, 0x18F}, {20087, 0x190}, {20088, 0x191},
			{20089, 0x192}, {20090, 0x193}, {20091, 0x194}, {20092, 0x195}, {20093, 0x196}, {20094, 0x197},
		};
	}

	FVelvet::FVelvet(const FSpriteAnimationSet& Body, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom)
		: FRefinedPlayer(PlayerCharacter::Velvet, Body, InParameters, InRandom)
	{
		// Three pulls on her chain before she lands.
		Commands[CommandSlot::Glide].Window = 3;
	}

	bool FVelvet::RunCharacterAction(uint16 Number)
	{
		switch (Number)
		{
		case PlayerAction::GroundAttack: GroundAttack(); return true;
		case PlayerAction::AirAttack: AirAttack(); return true;
		case VelvetAction::ChargedSwing: ChargedSwing(); return true;
		case VelvetAction::UpAttack: UpAttack(); return true;
		case VelvetAction::SideAttack: SideAttack(); return true;
		case VelvetAction::Dive: Dive(); return true;
		case VelvetAction::ChainPull: ChainPull(); return true;
		default: return false;
		}
	}

	int32 FVelvet::FirstChargeTime() const { return static_cast<int32>(Parameters.Float(Parameter::ChargeFirstTime)); }

	int32 FVelvet::CharacterChargeLevel() const
	{
		if (ChargeTicks < static_cast<int32>(Parameters.Float(Parameter::ChargeFirstTime)))
		{
			return -1;
		}
		return static_cast<int32>(Parameters.Float(Parameter::ChargeSecondTime)) <= ChargeTicks ? 1 : 0;
	}

	int32 FVelvet::ChargeGlowAnimation(int32 Level) const
	{
		// At its second level alone, and not while her chain pulls.
		constexpr int32 Glow = 0x84;
		return Level == 1 && Action() != VelvetAction::ChainPull ? Glow : -1;
	}

	int32 FVelvet::FallAnimation()
	{
		// After her jump's second rise its own fall, else the plain one.
		return BodySprite.Animation == MapAnimation(10017) ? MapAnimation(10018) : MapAnimation(10019);
	}

	bool FVelvet::IsCrouchPoseOwn() const
	{
		const int32 Playing = BodySprite.Animation;
		return Playing == 0x7E || Playing == 0x81;
	}

	void FVelvet::LogicPass()
	{
		if (HasEffect(EffectKind::Decoy))
		{
			ObjectFlags[0] |= Object::OutOfSight | Object::NoPush;
		}
		FRefinedPlayer::LogicPass();
	}

	void FVelvet::Request(uint16 Next)
	{
		WhirlRate = 1.0f;
		FRefinedPlayer::Request(Next);
	}

	void FVelvet::Forget(const FRefinedObject& Gone)
	{
		FRefinedPlayer::Forget(Gone);
		if (DiveChain == &Gone)
		{
			DiveChain = nullptr;
		}
		if (Lasso == &Gone)
		{
			Lasso = nullptr;
		}
		if (static_cast<const FRefinedObject*>(Decoy) == &Gone)
		{
			Decoy = nullptr;
		}
	}

	int32 FVelvet::MapAnimation(int32 Request)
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
			// Stopping: out of setting off, or by how far her stride has come.
			if ((static_cast<uint16>(Playing) & 0xFFFEu) == 0x16)
			{
				return 0x19;
			}
			return BodySprite.Time <= 24.0f ? 0x1A : 0x1B;
		case 10016:
			if (IsCrouchAnimation())
			{
				return 0x2F;
			}
			return Commands[CommandSlot::Jump].Repeats < 1 && Grounded() ? 0x2E : 0x35;
		case 10020:
			if (Playing == 0x20)
			{
				return 0x21;
			}
			return Playing == 0x24 ? 0x25 : 0x33;
		case 10031:
			if (!Grounded())
			{
				return 0x46;
			}
			if (Playing == 0x10 || Playing == 0x11 || Playing == 0x13)
			{
				return 0x12;
			}
			return Playing == 0x46 || Playing == 0x47 || Playing == 0x48 ? 0x4C : 0x10;
		case 10032:
			if (Grounded() && (Playing == 0x46 || Playing == 0x48))
			{
				return 0x4C;
			}
			return Grounded() ? 0x11 : 0x47;
		case 10033: return Grounded() ? 0x13 : 0x48;
		case 10034:
			if (!Grounded())
			{
				return 0x49;
			}
			return Playing == 0x46 || Playing == 0x47 || Playing == 0x48 ? 0x4A : 0x14;
		case 20032: return Sector() == (FacingX < 0.0f ? EInputSector::Left : EInputSector::Right) ? 0x54 : 0x58;
		case 20033: return Sector() == (FacingX < 0.0f ? EInputSector::Left : EInputSector::Right) ? 0x56 : 0x5A;
		case 20041: return Grounded() ? 0x64 : 0x65;
		default: break;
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

	bool FVelvet::SnareExempt() const
	{
		return Action() == VelvetAction::ChainPull || FRefinedPlayer::SnareExempt();
	}

	void FVelvet::ShotLoosed(FRefinedShot& Shot)
	{
		switch (Shot.Kind())
		{
		case VelvetShot::DiveChain:
			DiveChain = &static_cast<FVelvetChain&>(Shot);
			DiveChain->SetLinksToGo(4);
			return;
		case VelvetShot::DecoyTrap:
		{
			// Its burst strikes harder with her skill's level, and is larger by its share.
			constexpr int32 TrapAttack = 0x6AF;
			float Scale = 1.0f;
			if (const FSkillRecord* Record = AbilityRecord(VelvetSkill::DecoyTrap))
			{
				Scale = static_cast<float>(Record->Values[0]) * 0.01f + 1.0f;
			}
			static_cast<FDecoyTrap&>(Shot).SetBurst(TrapAttack, Scale);
			return;
		}
		case 0x1F1:
			// The lasso's chain begins where it is thrown from.
			Lasso = &static_cast<FLassoChain&>(Shot);
			Lasso->Anchor();
			return;
		case 0x1F7:
			// The air's tornado sets off faster by her own speed along its way.
			if (0.0f < VelocityX * Shot.Way()[0])
			{
				Shot.SetStartSpeed(Shot.Speeds()[0] + std::fabs(VelocityX) * 3.2f);
			}
			return;
		default:
			return;
		}
	}

	void FVelvet::DressShot(int32 Kind, FShotLook& Look)
	{
		switch (Kind)
		{
		case VelvetShot::DiveChain:
			Look.Animations = &Animations;
			Look.Poses[3] = 0x95;
			Look.Poses[8] = 0x96;
			Look.DrawRank = 3;
			Look.bSharesOwnersShade = true;
			return;
		case VelvetShot::GrandChain:
			Look.Animations = &Animations;
			Look.Poses[3] = 0x83;
			Look.bSharesOwnersShade = true;
			return;
		case VelvetShot::ArtGround:
		case VelvetShot::Art:
		{
			Look.Animations = &Animations;
			if (Kind == VelvetShot::Art)
			{
				Look.Poses[3] = 0x15D;
				Look.DrawLayer = 4;
				return;
			}
			Look.Poses[3] = 0x15C;
			Look.DrawLayer = 2;
			const float Zoom = Objects != nullptr ? Objects->Camera().Pose().Zoom : 0.0f;
			const float Scale = Zoom != 0.0f ? 1.0f / Zoom : 1.0f;
			Look.Scale = std::array<float, 2>{Scale, Scale};
			return;
		}
		case VelvetShot::DecoyTrap:
			Look.Animations = &Animations;
			Look.Poses[3] = 0x153;
			Look.Poses[4] = 0x154;
			Look.Gravity *= 0.5f;
			return;
		case 0x1F4:
		case 0x1F5:
		case 0x1F6:
		case 0x1F7:
			// Her tornados, the air's falling at half the rate, all at four fifths of her size.
			Look.Animations = &Animations;
			Look.Poses[3] = Kind == 0x1F4 || Kind == 0x1F6 ? 0xDB : 0xDC;
			if (Kind == 0x1F6 || Kind == 0x1F7)
			{
				Look.Gravity *= 0.5f;
			}
			Look.Scale = std::array<float, 2>{0.8f, 0.8f};
			return;
		case 0x1F1:
			Look.Animations = &Animations;
			Look.Poses[3] = 0xEC;
			Look.bSharesOwnersShade = true;
			return;
		case 0x1F3:
		{
			// A homing chain keeps its size on the screen whatever the camera's zoom.
			Look.Animations = &Animations;
			Look.Poses[3] = 0xEC;
			const float Scale = Objects != nullptr ? 1.0f / Objects->Camera().Pose().Zoom : 1.0f;
			Look.Scale = std::array<float, 2>{Scale, Scale};
			Look.bSharesOwnersShade = true;
			return;
		}
		case 0x1F8:
		case 0x1F9:
		case 0x1FB:
		case 0x1FC:
			// The whip's slam, in the common effects' look: on a held body's floor of one kind, one of two others.
			if (Objects != nullptr)
			{
				Look.Animations = Objects->EffectAnimations();
			}
			Look.Poses[3] = 0x28;
			if (const FRefinedObject* Caught = HeldBody(); Caught != nullptr && Caught->Body.Ground.Contact.Material == 8)
			{
				Look.Poses[3] = 0x32 - static_cast<int32>(Random.Next() & 1u);
			}
			return;
		case 0x1FA:
		case 0x1FD:
		{
			// The swung chain: the pose that goes with her swing's.
			Look.Animations = &Animations;
			const int32 Playing = BodySprite.Animation;
			switch (Playing)
			{
			case 0xF3: case 0xFA: case 0xFC: case 0x106: case 0x108: case 0x10D: case 0x10F: case 0x114: case 0x116:
			case 0x11B: case 0x11D: case 0x122: case 0x124: case 0x129: case 0x12B:
				Look.Poses[3] = Playing + 1;
				break;
			default:
				Look.Poses[3] = 0xF6;
				break;
			}
			return;
		}
		case 0x1FE:
			Look.Animations = &Animations;
			Look.Poses[3] = 0xD6;
			Look.Poses[8] = 0xD7;
			Look.Scale = std::array<float, 2>{1.2f, 1.2f};
			return;
		case 0x1FF:
		{
			// The flame road's fire: larger by her skill's share (which the ground it rises from sets back, unless the
			// port's fix keeps it).
			Look.Animations = &Animations;
			Look.Poses[3] = 0xDE;
			if (const std::optional<float> Scale = RoadFireScale())
			{
				Look.Scale = std::array<float, 2>{*Scale, *Scale};
			}
			return;
		}
		case 0x200:
			Look.Animations = &Animations;
			Look.Poses[3] = 0xE5;
			return;
		case 0x201:
			Look.Animations = &Animations;
			Look.Poses[3] = 0xE8;
			return;
		case 0x205:
		case 0x206:
			Look.Animations = &Animations;
			Look.Poses[3] = 0x151;
			return;
		default:
			return;
		}
	}
}
