#include "Presentation/StageShadowBands.h"

#include "Presentation/RefinedSpritePlacement.h"
#include "Simulation/Math/TableSine.h"
#include "Text/GameTables.h"

#include <cmath>
#include <limits>

namespace Psypher::Presentation
{
	namespace
	{
		using StageShadow::FColumn;

		struct FDirection
		{
			float Sin, Cos;
			bool Reversed;
		};

		FDirection Direction(float Degrees)
		{
			const bool Reversed = std::abs(Degrees) > 90.0f;
			if (Reversed) { Degrees = std::copysign(180.0f, Degrees) - Degrees; }
			const auto Angle = Simulation::TableAngle(Degrees * 0.017453292f);
			const auto Quarter = GameQuarterSine();
			return {Simulation::TableSine(Quarter, Angle), Simulation::TableSine(Quarter, static_cast<uint16>(Angle + 0x4000)),
				Reversed};
		}

		bool Trim(FStageShadowEnd& End, const FStageShadowEnd& Other, float Width, const FStageShadowMaterial& Material)
		{
			if (!(Material.Cut <= End.LinkX))
			{
				if (!(Material.Cut <= End.LinkX + Width)) { return false; }
				const float Fraction = (Material.Cut - End.LinkX) / Width;
				for (std::size_t Axis = 0; Axis < 2; ++Axis)
				{
					End.Position[Axis] += Fraction * (Other.Position[Axis] - End.Position[Axis]);
				}
			}
			End.Open |= Material.Cut + Material.EdgeLength > End.LinkX;
			return true;
		}

		FColumn Column(const FStageShadowEnd& End, float Lower, float Height, float Extension,
			float SampleScale, float Sin)
		{
			const auto [X, Y] = End.Position;
			const auto Vertex = [X](float AtY, uint8 Alpha, float U, float V) {
				return FShapeVertex{{X, AtY, 0}, {255, 255, 255, Alpha}, {U, V}};
			};
			const float H = Height * SampleScale;
			const float D = Lower * SampleScale;
			const float UpperY = Y - Height;
			const float UpperU = X - SampleScale * (Height * Sin), UpperV = Y - H;
			return {Vertex(Y + Lower, End.Shape.A0, X + SampleScale * (Lower * Sin), Y + D), Vertex(Y, End.Shape.A0, X, Y),
				Vertex(UpperY, End.Shape.A1, UpperU, UpperV), Vertex(UpperY - Extension, End.Shape.A2, UpperU, UpperV - Extension)};
		}

		void Reflect(FColumn& Column, float Y, float Offset, std::size_t FirstRow)
		{
			for (std::size_t Row = FirstRow; Row < Column.size(); ++Row)
			{
				auto& Height = Column[Row].Position[1];
				Height = (Y + Offset) - (Height - Y);
			}
		}

		float SampleScale(const FDirection& Angle, float Scale, const FStageShadowProfileStyle& Style)
		{
			return (1.0f / Angle.Cos) / (Angle.Reversed && Style.ReversedCompression != 0 ? Style.ReversedCompression : Scale);
		}

		FColumn FadeCut(const FColumn& From, const FColumn& To, float T)
		{
			FColumn Cut{};
			for (std::size_t Row = 0; Row < Cut.size(); ++Row)
			{
				for (std::size_t Axis = 0; Axis < 2; ++Axis)
				{
					const auto Lerp = [T](float A, float B) { return A + T * (B - A); };
					Cut[Row].Position[Axis] = Lerp(From[Row].Position[Axis], To[Row].Position[Axis]);
					Cut[Row].Texel[Axis] = Lerp(From[Row].Texel[Axis], To[Row].Texel[Axis]);
				}
			}
			return Cut;
		}

		void QueueFadePass(FDisplayList& List, const FStageShadowFloor& Floor, const FStageShadowMaterial& Material,
			const FStageShadowProfileStyle& Style, const Simulation::FMatrix44& Matrix, FDirection Active, bool FromLeft)
		{
			const float Scale = SampleScale(Active, (FromLeft ? Floor.Left : Floor.Right).Shape.Scale, Style);
			const auto Make = [&](const FStageShadowEnd& End) {
				const float Height = Active.Reversed ? Style.ReversedWallHeight :
					(Floor.Type == 1 ? End.Shape.H0 * End.Shape.Scale : End.Shape.H0);
				const float Extension = Active.Reversed || Floor.Type == 1 ? 0 : End.Shape.H1;
				auto Side = Column(End, Style.FloorHeight, Height, Extension, Scale, Active.Sin);
				if (Active.Reversed)
				{
					Reflect(Side, End.Position[1], Style.ReversedYOffset, 1);
					Side[0].Colour[3] = 0;
				}
				return Side;
			};
			auto Left = Make(Floor.Left), Right = Make(Floor.Right);
			const auto Mid = FromLeft ? FadeCut(Left, Right, Style.FadeEdgeRate) : FadeCut(Right, Left, Style.FadeEdgeRate);
			for (auto& Vertex : FromLeft ? Right : Left) { Vertex.Colour = {}; }
			std::array Columns{Left, Mid, Right};
			StageShadow::QueueBands(List, Columns, Matrix, Material, true);
		}
	}

	void QueueStageShadow(FDisplayList& List, const FStageShadowFloor& Source, const FStageShadowMaterial& Material,
		const FStageShadowProfileStyle& Style)
	{
		if (Source.Type == 3 || Material.View >= List.Settings.size() ||
			Source.Left.Shape.Scale == 0 || Source.Right.Shape.Scale == 0) { return; }
		auto Floor = Source;
		const float Width = std::abs(Floor.Right.Position[0] - Floor.Left.Position[0]);
		if (!Trim(Floor.Left, Source.Right, Width, Material) || !Trim(Floor.Right, Source.Left, Width, Material)) { return; }

		const bool Vertical = Floor.Type == 1;
		const FDirection Straight{0, 1, false};
		const auto L = Vertical ? Straight : Direction(Floor.Left.Shape.Angle);
		const auto R = Vertical ? Straight : Direction(Floor.Right.Shape.Angle);
		constexpr float Epsilon = std::numeric_limits<float>::epsilon();
		if (!(std::abs(L.Cos) >= Epsilon && std::abs(R.Cos) >= Epsilon)) { return; }
		const auto& Settings = List.Settings[Material.View];
		const auto Matrix = Multiply(ShadowViewMatrix(Settings.Clip, Material.RenderScale), Settings.Viewport);
		if (Floor.Fade || L.Reversed != R.Reversed)
		{
			QueueFadePass(List, Floor, Material, Style, Matrix, L, true);
			QueueFadePass(List, Floor, Material, Style, Matrix, R, false);
			return;
		}
		const auto Make = [&](const FStageShadowEnd& End, FDirection Angle) {
			if (Vertical) { return Column(End, Material.VerticalOffset, End.Shape.H0 * End.Shape.Scale, 0, 1, 0); }
			const float Lower = Angle.Reversed ? Style.ReversedFloorHeight : Style.FloorHeight;
			return Column(End, Lower, Angle.Reversed ? Style.ReversedWallHeight : End.Shape.H0,
				Angle.Reversed ? 0 : End.Shape.H1, SampleScale(Angle, End.Shape.Scale, Style), Angle.Sin);
		};
		auto Left = Make(Floor.Left, L), Right = Make(Floor.Right, R);
		if (L.Reversed)
		{
			const float RightDepth = Right[3].Position[1] - Floor.Right.Position[1];
			Reflect(Left, Floor.Left.Position[1], Style.ReversedYOffset, 0);
			Reflect(Right, Floor.Right.Position[1], Style.ReversedYOffset, 0);
			// The last right vertex reflects about the left end's shifted height.
			Right[3].Position[1] = (Floor.Left.Position[1] + Style.ReversedYOffset) - RightDepth;
		}
		StageShadow::QueueJoinedBands(List, Left, Right, Floor, Matrix, Material);
	}

	void QueueVerticalStageShadow(FDisplayList& List, const FStageShadowFloor& Floor, const FStageShadowMaterial& Material)
	{
		if (Floor.Type == 1 && !Floor.Fade) { QueueStageShadow(List, Floor, Material, {}); }
	}
}
