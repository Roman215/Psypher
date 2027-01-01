#include "Simulation/Classic/ClassicSwing.h"

#include <utility>

namespace Psypher::Simulation
{
	void FClassicSwing::Begin(const FClassicActor& Whom, int32 Animation)
	{
		bOn = bJustBegun = bNew = true;
		bHangsAcross = bHangsDown = false;
		During = Whom.Animation();
		Hook = Whom.Place;
		Was.reset();
		Picture.Set(Animation);
	}

	void FClassicSwing::Carry(FClassicActor& Whom)
	{
		if (!bOn || std::exchange(bJustBegun, false)) { return; }
		if ((Picture.Sprite.Flags & SpriteFlags::Marked) != 0 || Whom.Animation() != During || Picture.Sprite.Tracks.empty())
		{
			bOn = false;
			return;
		}
		const std::array<float, 4>& End = Picture.Sprite.Tracks.front().World.Rows[3];
		const FClassicActor::FPoint Before = Was.value_or(FClassicActor::FPoint{End[0], End[1]});
		Whom.Place[0] = bHangsAcross ? End[0] : Whom.Place[0] + (End[0] - Before[0]);
		Whom.Place[1] = bHangsDown ? End[1] : Whom.Place[1] + (End[1] - Before[1]);
		Was = {End[0], End[1]};
	}

	FClassicPicture& FClassicSwing::Ready()
	{
		if (Picture.bDue && std::exchange(bNew, false)) { Picture.Sprite.Step(nullptr); }
		return Picture;
	}
}
