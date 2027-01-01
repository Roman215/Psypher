#include "Presentation/RefinedSpritePlacement.h"

#include "Simulation/Math/SingleFloat.h"
#include "Simulation/Sprites/Sprite.h"

namespace Psypher::Presentation
{
	Simulation::FMatrix44 RefinedSpriteMatrix(const FRefinedSpritePlacement& Placement, uint32 Flags)
	{
		using namespace Simulation;
		auto Scale = Placement.Scale;
		if (((Flags & SpriteFlags::MirrorX) != 0) != ((Flags & SpriteFlags::ReverseX) != 0))
		{
			Scale[0] = -Scale[0];
		}
		if ((Flags & SpriteFlags::MirrorY) != 0)
		{
			Scale[1] = -Scale[1];
		}
		FMatrix44 Matrix = ScaleRotateZXY(Scale, Placement.Rotation);
		if (Placement.Shear[0] != 1.0f || Placement.Shear[1] != 1.0f)
		{
			FMatrix44 Shear = FMatrix44::Identity();
			Shear.Rows[1][2] = Placement.Shear[0];
			Shear.Rows[2][1] = Placement.Shear[1];
			Matrix = Multiply(Shear, Matrix);
		}
		Matrix.Rows[3][0] = Placement.Position[0] + Placement.Offset[0];
		Matrix.Rows[3][1] = Placement.Position[1] + Placement.Offset[1];
		Matrix.Rows[3][2] = 0.0f;
		return Matrix;
	}

	Simulation::FMatrix44 ShadowViewMatrix(const Simulation::FMatrix44& StageView, float RenderScale)
	{
		Simulation::FMatrix44 TargetScale = Simulation::FMatrix44::Identity();
		TargetScale.Rows[0][0] = RenderScale;
		TargetScale.Rows[1][1] = RenderScale;
		return Multiply(StageView, TargetScale);
	}

	Simulation::FMatrix44 RefinedSpriteShadowMatrix(FRefinedSpritePlacement Placement, uint32 Flags,
		const Simulation::FMatrix44& StageView, float RenderScale, std::optional<FShadowHeightLimit> Limit)
	{
		if (Limit)
		{
			const float Fraction = (Limit->GroundY - Placement.Position[1]) / Limit->HeightRange;
			Placement.Position[1] = Limit->GroundY - Simulation::MinimumOf(1.0f, Fraction) * Limit->MaximumDisplacement;
		}
		return Multiply(RefinedSpriteMatrix(Placement, Flags), ShadowViewMatrix(StageView, RenderScale));
	}
}
