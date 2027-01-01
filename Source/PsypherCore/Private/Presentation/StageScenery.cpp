#include "Presentation/StageScenery.h"

#include "Presentation/RefinedSpritePlacement.h"
#include "Simulation/Math/SingleFloat.h"
#include "Simulation/StageItems.h"

#include <cmath>
#include <limits>

namespace Psypher::Presentation
{
	namespace
	{
		std::array<float, 4> WorldBounds(const std::array<float, 4>& Rectangle, const Simulation::FMatrix44& Matrix)
		{
			using Simulation::MaximumOf;
			using Simulation::MinimumOf;
			const float X0 = MinimumOf(Rectangle[0], Rectangle[2]), X1 = MaximumOf(Rectangle[0], Rectangle[2]);
			const float Y0 = MinimumOf(Rectangle[1], Rectangle[3]), Y1 = MaximumOf(Rectangle[1], Rectangle[3]);
			const auto& M = Matrix.Rows;
			std::array<float, 4> Bounds{100000, 100000, -100000, -100000};
			for (const auto& Point : {std::array{X0,Y0}, std::array{X1,Y0}, std::array{X1,Y1}, std::array{X0,Y1}})
			{
				for (std::size_t Axis = 0; Axis < 2; ++Axis)
				{
					const float At = M[3][Axis] + (Point[0]*M[0][Axis] + Point[1]*M[1][Axis]);
					Bounds[Axis] = MinimumOf(At, Bounds[Axis]);
					Bounds[Axis+2] = MaximumOf(At, Bounds[Axis+2]);
				}
			}
			return Bounds;
		}
	}

	std::vector<FStageSceneryItem> StageSceneryItems(const FItemTree& Stage)
	{
		std::vector<FStageSceneryItem> Items;
		if (Stage.Root.Kind != EItemKind::StageTree) { return Items; }
		VisitStageItems(Stage, [&](const FItem& Node, FStageItemAssignment Assignment) {
			if (const auto* Sprite = std::get_if<FSpriteFields>(&Node.Fields))
			{
				Items.push_back({*Sprite, Assignment.Index, Assignment.View});
			}
		});
		return Items;
	}

	bool FStageScenerySprite::Prepare(const FStageSceneryItem& Definition, bool StartAtEnd)
	{
		using namespace Simulation;
		const auto& Fields = Definition.Fields.Sprite;
		if (!Sprite.Set || Fields.Anime < 0 || static_cast<std::size_t>(Fields.Anime) >= Sprite.Set->Animations.size()) { return false; }
		const auto& Animation = Sprite.Set->Animations[Fields.Anime];
		if (!Animation.Tracks || (Animation.Flags & 1)) { return false; }

		Sprite.DisplayList = Definition.View;
		Sprite.Flags &= ~(SpriteFlags::MirrorX | SpriteFlags::MirrorY);
		if (Fields.ReverseX) { Sprite.Flags |= SpriteFlags::MirrorX; }
		if (Fields.ReverseY) { Sprite.Flags |= SpriteFlags::MirrorY; }
		const auto& C = Fields.Color;
		Sprite.Colours[0] = Sprite.ColourTargets[0] = {C.Red, C.Green, C.Blue, C.Alpha};
		Sprite.ColourFades[0] = 0;
		if (StartAtEnd || Sprite.Animation != Fields.Anime)
		{
			const float Time = StartAtEnd ? static_cast<float>(Sprite.Set->Sequences[Animation.FirstSequence + Animation.MainTrack].Duration) : 0.f;
			if (!SetRefinedSpritePose(Sprite, Fields.Anime, Time, &Events)) { return false; }
		}

		FRefinedSpritePlacement Placement;
		Placement.Position = Fields.Pos;
		Placement.Scale = Fields.Scale;
		Placement.Rotation[2] = Fields.RotZ * 0.017453292f;
		Sprite.Matrix = RefinedSpriteMatrix(Placement, Sprite.Flags);
		auto Draw = Sprite.Matrix;
		constexpr float Epsilon = std::numeric_limits<float>::epsilon();
		if (!(std::abs(Fields.Skew[0]) < Epsilon && std::abs(Fields.Skew[1]) < Epsilon))
		{
			auto Skew = FMatrix44::Identity();
			Skew.Rows[0][1] = Fields.Skew[1];
			Skew.Rows[1][0] = -Fields.Skew[0];
			Draw = Multiply(Skew, Sprite.Matrix);
		}
		DrawMatrix = Draw;
		Fog = Fields.Fog;
		bFogs = Fog.Alpha != 0;
		HasEvents = Animation.Events != 0;
		if (Sprite.Flags & SpriteFlags::Playing) { Bounds = WorldBounds(Animation.Bounds, Draw); }
		Item = Definition;
		return true;
	}
}
