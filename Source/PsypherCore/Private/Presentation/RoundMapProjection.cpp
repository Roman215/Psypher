#include "Presentation/RoundMapProjection.h"

#include "Simulation/Math/TableSine.h"
#include "Text/GameTables.h"

namespace Psypher::Presentation
{
	FRoundMapProjection::FRoundMapProjection(const FMapStageFields& Stage, Simulation::EMultiplyAdd Arithmetic)
		: Minimum(Stage.StageBoxMin), Maximum(Stage.StageBoxMax), Centre(Stage.Pos), Rotation(Stage.Rotate),
		  Loop(Stage.LoopStage), Empty(Minimum == std::array{100000.f,100000.f} && Maximum == std::array{-100000.f,-100000.f}),
		  Rule(Arithmetic)
	{
		const float Width = Empty ? 0.f : Maximum[0] - Minimum[0];
		const float Height = Empty ? 0.f : Maximum[1] - Minimum[1];
		if (Stage.StageBattle == 2)
		{
			Icon = 9;
			SizeClass = 2;
			Radius = 64;
		}
		else if (Loop)
		{
			SizeClass = Width >= 8000.f ? 2 : Width >= 4000.f ? 1 : 0;
			Icon = SizeClass;
			Radius = 32.f + 16.f * SizeClass;
		}
		else
		{
			const int32 Column = Width >= 6000.f ? 2 : Width >= 2000.f ? 1 : 0;
			const bool Tall = Height >= 2000.f;
			Icon = 3 + Column + (Tall ? 3 : 0);
			Size = {std::array{58.f,111.f,163.f}[Column],Tall ? 111.f : 48.f};
		}
		AlternateIcon = Icon + 10;
		if (Loop) { Bounds = {Centre[0]-Radius,Centre[1]-Radius,Centre[0]+Radius,Centre[1]+Radius}; }
		else
		{
			const auto Low = Project(Minimum), High = Project(Maximum);
			Bounds = {Low[0],Low[1],High[0],High[1]};
		}
	}

	std::array<float,2> FRoundMapProjection::Project(std::array<float,2> Point) const
	{
		using namespace Simulation;
		constexpr float Epsilon = std::numeric_limits<float>::epsilon();
		if (Empty) { return Point; }
		const float Width = Maximum[0] - Minimum[0];
		if (Loop)
		{
			if (std::abs(Width) < Epsilon) { return Point; }
			const float Degrees = MultiplyAdd(1.f - Point[0]/Width,360.f,90.f,Rule) + Rotation;
			const float Radians = Degrees * 0.017453292f;
			const uint16 Angle = TableAngle(Radians,Rule);
			const auto Quarter = GameQuarterSine();
			return {Centre[0] + TableSine(Quarter,static_cast<uint16>(Angle+0x4000)) * Radius,
				Centre[1] - TableSine(Quarter,Angle) * Radius};
		}
		for (int Axis = 0; Axis < 2; ++Axis)
		{
			const float Sum = Minimum[Axis] + Maximum[Axis];
			// The fused negative multiply-subtract also preserves the sign of an exact zero.
			Point[Axis] = Rule == EMultiplyAdd::Fused ? -std::fma(Sum,0.5f,-Point[Axis])
				: Point[Axis] - Sum * 0.5f;
		}
		const float Height = Maximum[1] - Minimum[1];
		if (std::abs(Width) >= Epsilon && std::abs(Height) >= Epsilon)
		{
			Point = {Point[0] * (Size[0]/Width) + Centre[0],Point[1] * (Size[1]/Height) + Centre[1]};
		}
		return Point;
	}

	FRoundMapPortal FRoundMapProjection::PlacePortal(const FMapPortalFields& Portal, FRoundPortalState State) const
	{
		auto Point = Portal.WorldPos;
		if (Loop) { Point[1] = 0; }
		State.MapPosition = Project(Point);
		FRoundMapPortal Placement{MakeRoundPortalMarker(Portal,State)};
		const float X = State.MapPosition[0] - Centre[0], Y = State.MapPosition[1] - Centre[1];
		const float Distance = std::sqrt(Simulation::MultiplyAdd(X,X,Y*Y,Rule));
		if (Distance >= std::numeric_limits<float>::epsilon())
		{
			const float Inverse = 1.f / Distance;
			Placement.Direction = {X * Inverse,Y * Inverse};
		}
		return Placement;
	}
}
