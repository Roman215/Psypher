#include "Simulation/Player/VelvetDecoy.h"

#include "Simulation/Combat/AttachedEffects.h"
#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/PlayerMotion.h"

#include <algorithm>

namespace Psypher
{
	using namespace ObjectFlags;
	using namespace PlayerMotion;

	namespace
	{
		/** Its actions beside the common ones: readied after its entrance; her combo. */
		constexpr uint16 Ready = 1, Combo = 100;
		/** Her combo's lunges and how fast each slows: its first two hits', its third's, its finish's. */
		constexpr std::size_t FirstLunge = 0x5C3, FirstSlowing = 0x5C4, ThirdLunge = 0x5C6, ThirdSlowing = 0x5C7,
			FinishLunge = 0x5C9, FinishSlowing = 0x5CA;
		/** The frames it rests in the air, and the last frames it fades over. */
		constexpr int32 AirRest = 180, FadeFrames = 10;

		constexpr std::pair<int32, int32> FixedAnimations[] = {
			{10000, 0x03}, {10001, 0x9A}, {10002, 0x17}, {10003, 0x16}, {10004, 0x18}, {10017, 0x31}, {10018, 0x32},
			{10019, 0x3F}, {10021, 0x9B}, {10022, 0x9C}, {10023, 0x9D}, {10028, 0x9E}, {10029, 0xA0}, {10041, 0x12},
			{10050, 0xA7}, {10051, 0xA8}, {10058, 0xA2}, {10059, 0xA3}, {10060, 0xA5}, {10061, 0xA7}, {20000, 0x51},
			{20001, 0x52}, {20002, 0x53}, {20003, 0x54}, {20004, 0x58},
		};
	}

	FVelvetDecoy::FVelvetDecoy(const FSpriteAnimationSet& InBody, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom)
		: FRefinedObject(InBody, InParameters, InRandom)
	{
		ObjectType = Type;
		Variant = 0;
	}

	void FVelvetDecoy::Enter(const FRefinedObject& From, std::array<float, 2> Place, int32 Level, int32 Frames)
	{
		Caller = &From;
		FramesLeft = Frames;
		Group = From.Group;
		EnterLevel(std::max(0, Level), Settings().Difficulty);
		Body.Motion.Position = Place;
		Body.Motion.Previous = Place;
		FacingX = From.Facing();
		Sequence.SetStep(0, ObjectAction::Entrance);
	}

	void FVelvetDecoy::Forget(const FRefinedObject& Gone)
	{
		FRefinedObject::Forget(Gone);
		if (Caller == &Gone)
		{
			Caller = nullptr;
		}
	}

	int32 FVelvetDecoy::MapAnimation(int32 Request)
	{
		const int16 Playing = BodySprite.Animation;
		const bool bOnGround = Grounded();
		const bool bFromAirGuard = Playing == 0x46 || Playing == 0x47 || Playing == 0x48;
		switch (Request)
		{
		case 10005:
			if ((static_cast<uint16>(Playing) & 0xFFFEu) == 0x16)
			{
				return 0x19;
			}
			return BodySprite.Time <= 24.0f ? 0x1A : 0x1B;
		case 10016: return bOnGround ? 0x2E : 0x35;
		case 10020:
			if (Playing == 0x20)
			{
				return 0x21;
			}
			return Playing == 0x24 ? 0x25 : 0x33;
		case 10031:
			if (!bOnGround)
			{
				return 0x46;
			}
			if (Playing == 0x10 || Playing == 0x11 || Playing == 0x13)
			{
				return 0x12;
			}
			return bFromAirGuard ? 0x4C : 0x10;
		case 10032:
			if (bOnGround && (Playing == 0x46 || Playing == 0x48))
			{
				return 0x4C;
			}
			return bOnGround ? 0x11 : 0x47;
		case 10033: return bOnGround ? 0x13 : 0x48;
		case 10034:
			if (!bOnGround)
			{
				return 0x49;
			}
			return bFromAirGuard ? 0x4A : 0x14;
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

	void FVelvetDecoy::EndAction(int32)
	{
		if (Grounded())
		{
			Request(Combo);
			return;
		}
		Request(ObjectAction::Idle);
		IdleFrames = AirRest;
	}

	void FVelvetDecoy::RunActions()
	{
		Sequence.Update([this](ESequencePhase Phase)
		{
			if (Phase == ESequencePhase::Step)
			{
				Step();
			}
			return true;
		});
	}

	void FVelvetDecoy::Step()
	{
		// Every frame of every action: out of play and off the push, and no strike moves it.
		constexpr uint32 Twenty = 1u << 20, RunsThroughPause = 1u << 6;
		ObjectFlags[0] |= Object::NoPush | Object::Walking | Object::Sixteen | Twenty;
		ObjectFlags[1] |= Object1::RefusesStagger | Object1::RefusesDown;
		ObjectFlags[2] |= Object2::Rippleless;
		switch (Action())
		{
		case ObjectAction::Entrance:
			// Its look is hers, in memory already: it appears at once and is readied. Its entrance runs through the
			// stage's pause, and so does the frame after it.
			ObjectFlags[1] |= RunsThroughPause;
			if (Sequence.Steps()[1] == 0)
			{
				Sequence.SetStep(1, 1);
				return;
			}
			Appear();
			Request(Ready);
			return;
		case Ready:
			ObjectFlags[1] |= Object1::Weightless;
			Request(ObjectAction::Idle);
			return;
		case ObjectAction::Idle:
			IdleAction();
			return;
		case ObjectAction::Fall:
			if (FallToLanding(1))
			{
				EndAction(0);
			}
			return;
		case Combo:
			ComboAction();
			return;
		default:
			return;
		}
	}

	void FVelvetDecoy::ComboAction()
	{
		const uint16 Hit = Sequence.Steps()[1];
		if (Hit <= 4 && Sequence.OnEntry(1, true))
		{
			SetAnimation(20000 + Hit);
		}
		if (Hit < 3)
		{
			VelocityX = TowardZero(VelocityX, Parameters.Float(Hit < 2 ? FirstSlowing : ThirdSlowing));
			if (CommandWindowOpen())
			{
				if (Hit < 2)
				{
					Sequence.SetStep(1, static_cast<uint16>(Hit + 1));
				}
				else
				{
					// The finish is one of her two, by chance.
					Sequence.SetStep(1, static_cast<uint16>(3 + Combat::RandomInt(Random, 0, 2)));
				}
			}
		}
		else if (Hit <= 4)
		{
			VelocityX = TowardZero(VelocityX, Parameters.Float(FinishSlowing));
		}
		// The pose's lunge, once a hit.
		constexpr uint32 LungeEvent = 1u << 0;
		if (Sequence.Steps()[2] == 0 && (BodyEvents.Flags & LungeEvent) != 0)
		{
			BodyEvents.Flags &= ~LungeEvent;
			const uint16 Now = Sequence.Steps()[1];
			float Lunge = 0.0f;
			if (Now == 3)
			{
				Lunge = Parameters.Float(FinishLunge);
			}
			else if (Now == 2)
			{
				Lunge = Parameters.Float(ThirdLunge);
			}
			else if (Now < 2)
			{
				Lunge = Parameters.Float(FirstLunge);
			}
			VelocityX = Lunge * FacingX;
			Sequence.SetStep(2, 1);
		}
		if (AnimationEnded())
		{
			EndAction(0);
		}
	}

	void FVelvetDecoy::AfterSpriteStep()
	{
		FramesLeft = std::max(0, FramesLeft - 1);
		if (Caller != nullptr && !Caller->HasEffect(EffectKind::Decoy))
		{
			FramesLeft = 0;
		}
		if (FadeFrames < FramesLeft)
		{
			return;
		}
		if (FadeSprite(-16))
		{
			bTaskEnded = true;
		}
	}
}
