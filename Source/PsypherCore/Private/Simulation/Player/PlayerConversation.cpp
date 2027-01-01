#include "Simulation/Player/RefinedPlayer.h"

#include "Presentation/StageConversations.h"
#include "Simulation/Objects/RefinedObjects.h"

namespace Psypher
{
	void FRefinedPlayer::ConversationAction(uint16 Number)
	{
		if (Objects == nullptr || Objects->Conversations == nullptr)
		{
			return;
		}
		Presentation::FStageConversations& Talks = *Objects->Conversations;
		switch (Number)
		{
		case PlayerAction::TalkOpening:
			Talks.StepPlayerOpening(*this, Sequence);
			return;
		case PlayerAction::SceneLeaving:
			Talks.StepPlayerLeaving(*this, Sequence);
			return;
		default:
			Talks.StepPlayerTalk(*this);
			return;
		}
	}

	void FRefinedPlayer::LayAsideForTalk()
	{
		if (FAttachedEffect* Curse = FindEffect(EffectKind::Curse))
		{
			Curse->End();
			if (bFrogForm)
			{
				SetFrogForm(false);
			}
		}
		for (const int32 Kind : {EffectKind::Small, EffectKind::Decoy})
		{
			if (FAttachedEffect* Effect = FindEffect(Kind))
			{
				Effect->End();
			}
		}
		DismissDecoy();
	}
}
