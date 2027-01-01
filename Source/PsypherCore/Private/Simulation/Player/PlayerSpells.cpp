#include "Simulation/Player/RefinedPlayer.h"

#include "Simulation/Math/TableSine.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "PlayerFlags.h"
#include "Text/GameTables.h"

namespace Psypher
{
	using namespace PlayerFlags;

	namespace
	{
		/** While a spell or a blessing is held still, the stage's objects are paused and she runs through the pause. */
		constexpr uint32 RunsThroughPauseFlag = 1u << 6;
		/** The boxes her pose shows a spell's point by, and a blessing's. */
		constexpr uint32 SpellPoint = 3, OtherSpellPoint = 0x10, BlessingPoint = 5;
		/** The blessing's pose, by its request. */
		constexpr int32 BlessingPose = 20048;
	}

	int32 FRefinedPlayer::CastSpell(uint32 Level, int32 HoldFrames, int32 WindUp, int32 Release, int32 FollowThrough,
		int32 LeastHold)
	{
		ObjectFlags[0] |= Object::OwnMotion;
		const auto HoldStill = [this]
		{
			if (Objects != nullptr)
			{
				Objects->Pause().Objects.Request(1);
			}
			ObjectFlags[1] |= RunsThroughPauseFlag;
		};
		const auto Next = [this, Level]
		{
			Sequence.SetStep(Level, static_cast<uint16>(Sequence.Steps()[Level] + 1));
		};
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// The wind-up, held still (none: straight to the release).
			if (Sequence.OnEntry(Level, true))
			{
				CastHeld = 0;
				if (WindUp == -1)
				{
					Sequence.SetStep(Level, 2);
				}
				else
				{
					SetAnimation(WindUp);
				}
			}
			DampSpeed(0.95f, 0.0f);
			Gravity = 0.0f;
			HoldStill();
			if (9 < Sequence.Ages()[Level] || BodySprite.MainTrackTurnedBack() || AnimationEnded())
			{
				Sequence.SetStep(Level, 1);
			}
			return 0;
		case 1:
		{
			DampSpeed(0.95f, 0.0f);
			Gravity = 0.0f;
			const uint32 Age = Sequence.Ages()[Level];
			if (HoldFrames == -1)
			{
				// Held at least its least hold, longer until square is pressed.
				CastHeld = static_cast<int32>(Age);
				if (LeastHold <= CastHeld || Current->Inputs->Pressed(ELogicalInput::Square))
				{
					Next();
				}
				return 2;
			}
			HoldStill();
			if (static_cast<uint32>(HoldFrames) <= Age)
			{
				Next();
			}
			return 0;
		}
		case 2:
		{
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(Release);
			}
			float Way = DirectionOverride;
			if (Way == 0.0f)
			{
				Way = FacingX;
				if (Current->Inputs->Held(ELogicalInput::Left))
				{
					Way = -1.0f;
				}
				if (Current->Inputs->Held(ELogicalInput::Right))
				{
					Way = 1.0f;
				}
			}
			FacingX = Way;
			// Held still until her pose shows the spell's point, or the release has played.
			if (!BoxCorner(SpellPoint, 0) && !BoxCorner(OtherSpellPoint, 0) && !AnimationEnded())
			{
				HoldStill();
				return 1;
			}
			Sequence.SetStep(Level, FollowThrough == -1 ? 4 : 3);
			return 3;
		}
		case 3:
			if (AnimationEnded())
			{
				Next();
			}
			return 4;
		case 4:
			if (Sequence.OnEntry(Level, true) && FollowThrough != -1)
			{
				SetAnimation(FollowThrough);
			}
			if (AnimationEnded())
			{
				Next();
			}
			return 5;
		case 5:
			FinishSkill();
			return 6;
		default:
			return 0;
		}
	}

	int32 FRefinedPlayer::PoseBlessing(uint32 Level, int32 Animation, bool bEnds)
	{
		ObjectFlags[0] |= Object::OwnMotion;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = 0.0f;
				Gravity = 0.0f;
				SetAnimation(Animation);
			}
			if (BoxCorner(BlessingPoint, 0))
			{
				Sequence.SetStep(Level, 1);
				return 1;
			}
			if (Objects != nullptr)
			{
				Objects->Pause().Objects.Request(1);
			}
			ObjectFlags[1] |= RunsThroughPauseFlag;
			return 0;
		case 1:
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, static_cast<uint16>(Sequence.Steps()[Level] + 1));
			}
			return 2;
		case 2:
			FinishSkill();
			if (bEnds)
			{
				EndAction(0);
			}
			return 3;
		default:
			return 0;
		}
	}

	int32 FRefinedPlayer::Bless(uint32 Level, int32 Kind)
	{
		const int32 Step = PoseBlessing(Level, BlessingPose, true);
		if (Step != 1 || UsedSkill < 0)
		{
			return Step;
		}
		const FLearnedSkill* Learned = Gauge.Find(UsedSkill);
		if (Learned == nullptr || Learned->Record == nullptr)
		{
			return Step;
		}
		const int32 (&Values)[3] = Learned->Record->Values;
		const std::array<float, 3> Given{static_cast<float>(Values[0]), static_cast<float>(Values[1]),
			static_cast<float>(Values[2])};
		MakeEffect(Kind, static_cast<int32>(Given[0] * 60.0f), Given);
		return Step;
	}

	std::array<float, 2> FRefinedPlayer::WayAhead(float Degrees) const
	{
		const std::array<float, 2> Way = Simulation::TableWay(GameQuarterSine(), Degrees * 0.017453292f);
		return {Way[0] * FacingX, Way[1]};
	}
}
