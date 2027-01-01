#include "Presentation/StageShadow.h"

#include "Presentation/CircularShadow.h"
#include "Presentation/DisplayList.h"
#include "Simulation/Math/SingleFloat.h"
#include "Simulation/StageCamera.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace Psypher::Presentation
{
	FStageShadowView StageShadowViewOf(const FStageCameraLayout& Layout, const FStageCameraBounds& CharacterLaneBounds)
	{
		const auto B = Layout.CharacterView ? CharacterLaneBounds : FStageCameraBounds{};
		return {B.Left, B.Right, B.Top, B.Bottom, Layout.Loop, Layout.StageWidth, Layout.FloorPeriod, Layout.FloorReach};
	}

	void BeginStageShadowTarget(FDisplayList& List, std::optional<FScreenMask> Mask)
	{
		List.Queue(0, 3, 0, ERenderTarget::Stage);
		const float Half = List.Screen.Across(400.0f);
		const std::array<FShapeVertex, 2> Corners{{
			{{-Half, -224, 0}, {0, 0, 0, 255}, {}}, {{Half, 224, 0}, {0, 0, 0, 255}, {}}
		}};
		FShapeDrawItem Rectangle;
		Rectangle.Kind = static_cast<uint32>(EShapeKind::Rectangles);
		Rectangle.Mask = Mask;
		Rectangle.Vertices = Corners;
		List.Queue(0, 3, 0, Rectangle);
	}

	void EndStageShadowTarget(FDisplayList& List)
	{
		List.Queue(0, 3, 0, ERenderTarget::Frame);
	}

	void QueueCircularStageShadow(FDisplayList& List, const FCircularShadow& Shadow, const FCircularShadowStyle& Style,
		const FCircularShadowView& View, std::span<const FStageShadowFloor> Floors, std::size_t Contact)
	{
		if (Contact >= Floors.size())
		{
			return;
		}
		const auto Geometry = [](const FStageShadowFloor& F) {
			const auto End = [](const FStageShadowEnd& E) {
				return FShadowFloorEnd{E.Position[0], E.Position[1], E.Shape.H0, E.Shape.Scale};
			};
			return FShadowFloor{End(F.Left), End(F.Right), F.Left.Shape.Angle};
		};
		const auto& F = Floors[Contact];
		auto Current = Geometry(F);
		FShadowFloor Previous, Next;
		const auto Link = [&](std::optional<std::size_t> Index, FShadowFloor& Storage) -> const FShadowFloor* {
			if (!Index || *Index == Contact || *Index >= Floors.size())
			{
				return nullptr;
			}
			Storage = Geometry(Floors[*Index]);
			return &Storage;
		};
		Current.Previous = Link(F.Left.Neighbour, Previous);
		Current.Next = Link(F.Right.Neighbour, Next);
		FCircularShadow Placed = Shadow;
		Placed.Floor = &Current;
		QueueCircularShadow(List, Placed, Style, View);
	}

	FStageShadowFloor PrepareStageShadowFloor(const FFloorFields& Floor, std::optional<std::size_t> Previous,
		std::optional<std::size_t> Next, float StageLeft, float StageRight, bool Loop)
	{
		const bool OpenLeft = !Previous && (Loop ? -100000.0f : StageLeft) < Floor.Point0[0];
		const bool OpenRight = !Next && Floor.Point1[0] < (Loop ? 100000.0f : StageRight);
		return {Floor.ShadowType, Floor.ShadowGroup, Floor.ShadowFade,
			{Floor.Point0, Floor.ShadowL, Floor.LinkXL, OpenLeft, Previous},
			{Floor.Point1, Floor.ShadowR, Floor.LinkXR, OpenRight, Next}};
	}

	std::vector<FStageShadowFloor> VisibleStageShadowFloors(std::span<const FStageShadowFloor> Floors,
		const FStageShadowView& View)
	{
		using Simulation::MaximumOf;
		using Simulation::MinimumOf;
		constexpr std::size_t Limit = 64;
		std::vector<FStageShadowFloor> Visible;
		Visible.reserve(std::min(Limit, Floors.size()));
		float Left = View.Left - 100.0f, Right = View.Right + 100.0f;
		float Center = Left + (Right - Left) * 0.5f;
		float Lap = 0;
		if (View.Loop && View.FloorPeriod != View.StageWidth && View.FloorPeriod != 0)
		{
			Lap = View.FloorPeriod * static_cast<float>(Simulation::TruncateToInt32(Center / View.FloorPeriod)) + 0.0f;
			Left -= Lap;
			Right -= Lap;
			Center -= Lap;
		}
		const float LeftSeam = Center - View.FloorReach;
		const float RightSeam = Center + View.FloorReach;
		for (const auto& Floor : Floors)
		{
			const auto [X0, Y0] = Floor.Left.Position;
			const auto [X1, Y1] = Floor.Right.Position;
			const float H0 = (Y0 - Floor.Left.Shape.H0) - Floor.Left.Shape.H1;
			const float H1 = (Y1 - Floor.Right.Shape.H0) - Floor.Right.Shape.H1;
			const float Top = MinimumOf(MinimumOf(Y0, H0), MinimumOf(Y1, H1));
			const float Bottom = MaximumOf(MaximumOf(Y0, H0), MaximumOf(Y1, H1));
			if (!(Top <= View.Bottom + 100.0f && View.Top - 100.0f <= Bottom &&
				std::abs(X0 - X1) >= std::numeric_limits<float>::epsilon()))
			{
				continue;
			}
			const auto Append = [&](float Shift) {
				auto& Copy = Visible.emplace_back(Floor);
				Copy.Left.Position[0] = Shift + X0;
				Copy.Right.Position[0] = Shift + X1;
			};
			if (X0 <= Right && Left <= X1)
			{
				Append(Lap);
				if (Visible.size() == Limit)
				{
					break;
				}
			}
			if (View.Loop && (X0 < LeftSeam || X1 > RightSeam))
			{
				const float Offset = X0 < LeftSeam ? View.FloorPeriod : -View.FloorPeriod;
				if (X0 + Offset <= Right && Left <= X1 + Offset &&
					((Offset > 0 && Left < RightSeam) || (Offset < 0 && LeftSeam < Right)))
				{
					Append(Lap + Offset);
					if (Visible.size() == Limit)
					{
						break;
					}
				}
			}
		}
		return Visible;
	}
}
