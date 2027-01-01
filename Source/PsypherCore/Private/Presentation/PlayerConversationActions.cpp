#include "Presentation/PlayerConversationEntry.h"

#include <algorithm>

namespace Psypher::Presentation
{
	namespace
	{
		struct FSpeechPoses
		{
			std::array<int16, 4> Listening;
			std::array<int16, 4> Leaving;
			bool DefaultStart = false;
		};

		// Each speaking loop immediately follows its listening loop in the body resource.
		constexpr FSpeechPoses ByVariant[] = {
			{{266,269,273,277}, {-1,271,275,279}},
			{{254,257,261,265}, {-1,-1,-1,-1}, true},
			{{232,235,239,243}, {-1,-1,241,245}},
			{{440,443,447,451}, {-1,445,449,453}, true},
			{{371,373,377,525}, {-1,376,380,-1}},
			{{}, {}},
			{{60,63,67,71}, {-1,65,69,73}},
			{{38,41,45,49}, {-1,43,47,51}, true},
			{{371,373,377,525}, {-1,376,380,-1}}
		};

		const FSpeechPoses* SpeakingPoses(int32 Variant)
		{
			return Variant >= 0 && static_cast<std::size_t>(Variant) < std::size(ByVariant) && Variant != 5
				? &ByVariant[Variant] : nullptr;
		}

		void Talk(FPlayerConversationActor& Player, const FSpeechPoses& Poses, bool Start)
		{
			auto* Body = Player.PrimarySprite();
			if (!Body) { return; }
			const int32 Rest = static_cast<int32>(Body->Animation) - (Start ? 0 : 1);
			const bool Matches = std::ranges::find(Poses.Listening, Rest) != Poses.Listening.end();
			if (Matches || (Start && Poses.DefaultStart))
			{
				const int32 Request = (Matches ? Rest : Poses.Listening.front()) + (Start ? 1 : 0);
				Player.PlayAnimation(Request, Body->Time, ESceneAnimationMethod::ChangeIfDifferent);
			}
			Player.RequestAction(90);
		}

		bool CorneliusReady(FTaskSequence& Sequence, FPlayerConversationActor& Player, Simulation::FSprite& Body,
			FPlayerConversationExitInput Input)
		{
			const auto Marked = [&] { return (Body.Flags & Simulation::SpriteFlags::Marked) != 0; };
			switch (Sequence.Steps()[2])
			{
			case 0:
				if (Body.Animation == 257) { Player.PlayAnimation(259, 0, ESceneAnimationMethod::ChangeIfDifferent); }
				else { Sequence.SetStep(2, 1); }
				if (Marked() || Body.MainTrackTurnedBack()) { Sequence.SetStep(2, 1); }
				return false;
			case 1:
				if (Input.SkipOpening || Input.FrogAppearance) { return true; }
				Player.PlayAnimation(232, 0, ESceneAnimationMethod::ChangeIfDifferent);
				return Marked();
			default: return false;
			}
		}

		bool ReadyToLeave(FTaskSequence& Sequence, FPlayerConversationActor& Player,
			const FConversationPlayerAppearance& Appearance, FPlayerConversationExitInput Input)
		{
			const auto* Poses = SpeakingPoses(Appearance.Variant);
			if (!Poses) { return true; }
			auto* Body = Player.PrimarySprite();
			if (!Body) { return false; }
			if (Appearance.Variant == 1) { return CorneliusReady(Sequence, Player, *Body, Input); }
			const auto It = std::ranges::find(Poses->Listening, Body->Animation);
			if (It == Poses->Listening.end()) { return true; }
			const int32 Outgoing = Poses->Leaving[It - Poses->Listening.begin()];
			if (Outgoing < 0) { return true; }
			Player.PlayAnimation(Outgoing, 0, ESceneAnimationMethod::ChangeIfDifferent);
			return false;
		}
	}

	void FPlayerConversationActor::DispatchTalk(const FConversationPlayerAppearance& Appearance)
	{
		if (CurrentAction != 93 && CurrentAction != 94) { return; }
		if (const auto* Poses = SpeakingPoses(Appearance.Variant)) { Talk(*this, *Poses, CurrentAction == 93); }
	}

	void StepPlayerConversationExit(FTaskSequence& Sequence, FPlayerConversationActor& Player,
		const FConversationPlayerAppearance& Appearance, FPlayerConversationExitInput Input,
		IPlayerConversationExitStage& Stage)
	{
		if (Player.CurrentAction != 92) { return; }
		if (Input.Interaction.PlayerExitRequested)
		{
			Input.Interaction.PlayerExitRequested = false;
			if (const auto* Poses = SpeakingPoses(Appearance.Variant)) { Talk(Player, *Poses, false); }
			return;
		}
		if (!ReadyToLeave(Sequence, Player, Appearance, Input)) { return; }
		Input.SkipOpening = false;
		Stage.ReleaseConversationFocus();
		Input.Interaction.PlayerExitRequested = false;
		Stage.SuppressControllerInput(53);
		Stage.SuppressControllerInput(42);
		Player.RequestAction(7);
	}
}
