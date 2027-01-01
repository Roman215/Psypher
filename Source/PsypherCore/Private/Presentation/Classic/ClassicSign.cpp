#include "Presentation/Classic/ClassicSign.h"

#include "Presentation/Classic/ClassicShow.h"
#include "Presentation/SpriteSubmission.h"

namespace Psypher::Presentation
{
	using namespace Simulation;

	FClassicSign::FClassicSign(const FSpriteSheet& InArt) : Art(InArt)
	{
		Sprite.Set = Art.Sprites;
		Sprite.Flags |= SpriteFlags::Playing;
		Sprite.DisplayList = static_cast<uint16>(ClassicViews::Sign);
		Sprite.SetAnimation(Sprite.FindAnimation("LOGO"), 0.0f, nullptr);
	}

	void FClassicSign::Step()
	{
		if (bGone || (Sprite.Flags & SpriteFlags::Marked) == 0) { return; }
		if (bLeaves)
		{
			bGone = true;
			return;
		}
		bLeaves = true;
		Sprite.SetAnimation(Sprite.FindAnimation("LOGO_2"), 0.0f, nullptr);
	}

	void FClassicSign::Draw(FDisplayList& List)
	{
		if (bGone) { return; }
		Sprite.Pose();
		QueueSpriteDraws(List, Sprite, {}, Art.Picture);
		Sprite.Step(nullptr);
	}
}
