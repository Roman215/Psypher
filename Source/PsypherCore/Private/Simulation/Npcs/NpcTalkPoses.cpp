#include "Simulation/Npcs/RefinedNpc.h"

#include "NpcPoses.h"

namespace Psypher
{
	void FRefinedNpc::UpdateTalk()
	{
		if (Action() != NpcAction::InScene || Talking.Request == 0)
		{
			return;
		}
		const bool bBegins = Talking.Request == 1;
		const bool bPosed = 0 <= HeadSlot && HeadSlot < NpcPose::Slots;
		const int32 Pose = (bBegins ? NpcPose::Speaking : NpcPose::FallingSilent) + HeadSlot;
		switch (Poses->TalkMode())
		{
		case ENpcTalkMode::KeepTime:
		case ENpcTalkMode::Restart:
			if (bPosed)
			{
				PlayAnimation(Pose, Poses->TalkMode() == ENpcTalkMode::KeepTime ? BodySprite.Time : 0.0f, true);
			}
			Talking.Request = 0;
			return;
		case ENpcTalkMode::Transition:
			UpdateTransitionTalk(Pose);
			return;
		default:
			return;
		}
	}

	void FRefinedNpc::UpdateTransitionTalk(int32 Pose)
	{
		const auto PlaysOneOf = [this](int32 First)
		{
			for (int32 Slot = 0; Slot < NpcPose::Slots; ++Slot)
			{
				if (Plays(First + Slot))
				{
					return true;
				}
			}
			return false;
		};
		const bool bPosed = 0 <= HeadSlot && HeadSlot < NpcPose::Slots;
		if (Talking.Request == 2)
		{
			// It falls silent only from a speaking pose.
			if (bPosed && PlaysOneOf(NpcPose::Speaking))
			{
				ChangeAnimation(Pose);
			}
			Talking.Request = 0;
			return;
		}
		// It begins to speak through a pose of its own, which takes over at the key its body was at, and speaks once that
		// has played.
		if (Talking.Phase == 0)
		{
			if (!PlaysOneOf(NpcPose::FallingSilent) && !PlaysOneOf(NpcPose::Speaking))
			{
				const int32 Key = BodySprite.Tracks.empty() ? 0
					: BodySprite.Tracks.front().Key + BodySprite.Tracks.front().Start;
				if (bPosed)
				{
					ChangeAnimation(NpcPose::BeginningToSpeak + HeadSlot);
				}
				BodySprite.RestoreTrackKey(Key);
				Talking.Phase = 1;
				return;
			}
			Talking.Phase = 2;
		}
		else if (Talking.Phase == 1)
		{
			if (!AnimationEnded())
			{
				return;
			}
			Talking.Phase = 2;
		}
		if (bPosed)
		{
			ChangeAnimation(Pose);
		}
		Talking.Request = 0;
	}

	void FRefinedNpc::UpdateMouth()
	{
		using namespace Simulation::SpriteFlags;
		Simulation::FSprite& Mouth = *SpriteAt(1);
		Mouth.Flags |= Hidden;
		if (Action() != NpcAction::InScene || Poses->TalkMode() != ENpcTalkMode::Mouth || Talking.Request != 1
			|| HeadSlot < 0 || NpcPose::Slots <= HeadSlot)
		{
			return;
		}
		if (const int32 Pose = RemapPose(NpcPose::MouthSpeaking + HeadSlot); Mouth.Animation != Pose)
		{
			SetRefinedSpritePose(Mouth, Pose, 0.0f, &ExtraEvents[0]);
		}
		Mouth.Flags |= BodySprite.Flags & ReverseX;
		Mouth.Flags &= ~Hidden;
	}
}
