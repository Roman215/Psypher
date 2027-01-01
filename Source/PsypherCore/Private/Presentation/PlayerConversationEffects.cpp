#include "Presentation/PlayerConversationEffects.h"

#include "Presentation/PlayerConversationEntry.h"

namespace Psypher::Presentation
{
	namespace
	{
		constexpr uint32 FrogCurse = 5, Miniature = 6, DecoyTrap = 52, BatchEating = 64;
	}

	void FPlayerConversationEffectPass::Prepare(const FSceneDialogueActor& Actor, EConversationPlayer Character) const
	{
		if (Form.Effects.Present(FrogCurse))
		{
			Form.Effects.EndFirst(FrogCurse, Tree, Stage);
			Stage.BindNormalAppearance();
			if (Stage.ResetFoodPalette()) { Form.Effects.EndFirst(BatchEating, Tree, Stage); }
			if (!SuppressSmoke)
			{
				Stage.SpawnFormSmoke({Actor.Motion.Position, {Actor.Facing, Form.VerticalFacing}, Form.SpriteScale, Actor.Layer});
			}
			Form.FrogAppearance = false;
		}
		Form.Effects.EndFirst(Miniature, Tree, Stage);
		Form.Effects.EndFirst(DecoyTrap, Tree, Stage);
		if (Character == EConversationPlayer::Velvet)
		{
			if (auto* Ticks = Stage.VelvetDecoyTicks()) { *Ticks = 0; }
		}
	}
}
