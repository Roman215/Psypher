#include "Simulation/StageCamera.h"

#include "Simulation/RefinedView.h"
#include "Simulation/Math/SingleFloat.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace Psypher
{
	namespace
	{
		constexpr float Epsilon = std::numeric_limits<float>::epsilon();

		void PrepareLimits(FStageCameraLayout& Layout, std::span<const FCameraLimitFields> Limits)
		{
			FStageCameraBounds Bounds{100000, 100000, -100000, -100000};
			for (const auto& Line : Limits)
			{
				for (const auto& P : {Line.Point0, Line.Point1})
				{
					Bounds.Left = std::min(Bounds.Left, P[0]);
					Bounds.Top = std::min(Bounds.Top, P[1]);
					Bounds.Right = std::max(Bounds.Right, P[0]);
					Bounds.Bottom = std::max(Bounds.Bottom, P[1]);
				}
				const float Dx = Line.Point1[0] - Line.Point0[0], Dy = Line.Point1[1] - Line.Point0[1];
				const float Length = std::sqrt(Dx * Dx + Dy * Dy);
				const bool Ceiling = Length >= Epsilon && Dx * (1.0f / Length) < 0;
				(Ceiling ? Layout.Ceiling : Layout.Ground).push_back(Line);
			}
			if (std::abs(Bounds.Bottom - Bounds.Top) < Epsilon)
			{
				const float X = (Bounds.Left + Bounds.Right) * 0.5f;
				const float Y = (Bounds.Top + Bounds.Bottom) * 0.5f;
				const float Radius = (Bounds.Right - Bounds.Left) * 0.5f;
				Bounds = {X - Radius, Y - 50, X + Radius, Y + 50};
			}
			Layout.Bounds = Bounds;
			const auto Order = [](const auto& A, const auto& B) { return A.Point0[0] < B.Point0[0]; };
			std::stable_sort(Layout.Ceiling.begin(), Layout.Ceiling.end(), Order);
			std::stable_sort(Layout.Ground.begin(), Layout.Ground.end(), Order);
		}

		float ConfineAxis(float Center, float Size, float Start, float End)
		{
			const float A = Size * -0.5f, B = Size * 0.5f;
			const float Near = Start - (Center + Simulation::MinimumOf(A, B));
			if (Near > 0) { return Center + Near; }
			const float Far = End - (Center + Simulation::MaximumOf(A, B));
			return Far < 0 ? Center + Far : Center;
		}

		template<class TLine>
		const TLine* FindLine(std::span<const TLine> Lines, float X, bool Ceiling)
		{
			// Both endpoints are inclusive. At a shared endpoint the search's first match wins.
			while (!Lines.empty())
			{
				const auto Middle = Lines.size() / 2;
				const auto& A = Lines[Middle].Point0;
				const auto& B = Lines[Middle].Point1;
				const bool Inside = Ceiling ? B[0] <= X && X <= A[0] : A[0] <= X && X <= B[0];
				if (Inside && A[0] != B[0])
				{
					return &Lines[Middle];
				}
				Lines = X > B[0] || (Inside && A[0] == B[0]) ? Lines.subspan(Middle + 1) : Lines.first(Middle);
			}
			return {};
		}

		float LineHeight(const FCameraLimitFields& Line, float X)
		{
			const auto& [A,B] = Line;
			const float Width = B[0] - A[0];
			return std::abs(Width) < Epsilon ? 100000.f : A[1] + ((X-A[0])/Width)*(B[1]-A[1]);
		}

		std::optional<float> HeightAt(std::span<const FCameraLimitFields> Lines, float X, bool Ceiling)
		{
			if (const auto* Line = FindLine(Lines,X,Ceiling)) { return LineHeight(*Line,X); }
			return {};
		}

		float LimitX(float X, const FStageCameraLayout& Layout)
		{
			if (!Layout.Loop) { return X; }
			const auto Width = Layout.CharacterLaneWidth();
			return Width ? StageLapX(X, *Width) : 0.f;
		}
	}

	std::optional<FStageSurfaceHit> FStageCameraLayout::MirrorAt(float X) const
	{
		X = LimitX(X,*this);
		if (const auto* Line = FindLine(std::span{Mirrors},X,false))
		{
			return FStageSurfaceHit{Line->ItemIndex,LineHeight(*Line,X)};
		}
		return {};
	}

	const FStageMirrorLine* FStageCameraLayout::MirrorOf(std::optional<int32> Item) const
	{
		const auto Line = Item ? std::ranges::find(Mirrors, *Item, &FStageMirrorLine::ItemIndex) : Mirrors.end();
		return Line != Mirrors.end() ? &*Line : nullptr;
	}

	bool FStageCameraLayout::Ripples() const
	{
		return std::ranges::any_of(Mirrors, [](const FStageMirrorLine& Line) { return Line.Floor.EffectType != 0; });
	}

	std::optional<float> FStageCameraLayout::CharacterLaneWidth() const
	{
		if (!CharacterView || *CharacterView == 0 || *CharacterView > Lanes.size()) { return {}; }
		return Lanes[*CharacterView - 1].LoopX;
	}

	std::optional<FError> FStageCameraLayout::BindFloors(std::span<const FStageFloorItem> ActiveFloors)
	{
		auto Collision = FStageFloorCollision::Build(*this, LinkStageFloors(ActiveFloors, Loop, CharacterLaneWidth(), FloorPeriod));
		if (!Collision) { return Collision.Error(); }
		Floors = std::move(*Collision);
		return {};
	}

	FStageCameraLayout BuildStageCameraLayout(const FStageFields& Stage, std::span<const FLaneFields> Lanes,
		std::span<const FCameraLimitFields> Limits, std::optional<FStageCameraBounds> WallBounds)
	{
		FStageCameraLayout Layout;
		Layout.Bounds = WallBounds.value_or(FStageCameraBounds{Stage.CamLimitMin[0], Stage.CamLimitMin[1],
			Stage.CamLimitMax[0], Stage.CamLimitMax[1]});
		Layout.MinimumZoom = Stage.MinCameraZoom;
		Layout.Lanes.assign(Lanes.begin(), Lanes.end());
		for (std::size_t I = 0; I < Lanes.size(); ++I)
		{
			const auto& Lane = Lanes[I];
			if (Lane.CharaLane)
			{
				Layout.CharacterView = static_cast<uint32>(I + 1);
				Layout.Loop = Lane.LoopLane;
				Layout.StageWidth = static_cast<float>(Simulation::TruncateToInt32(Lane.LoopX * Stage.MasterLoopTimes));
				Layout.StageReach = Layout.StageWidth * 0.5f;
				Layout.FloorPeriod = static_cast<float>(Simulation::TruncateToInt32(Lane.LoopX));
				Layout.FloorReach = Layout.FloorPeriod * 0.5f;
			}
			if (Lane.WaterLane) { Layout.WaterView = static_cast<uint32>(I + 1); }
		}
		for (auto& Lane : Layout.Lanes)
		{
			const bool SyncCharacter = Lane.SyncCharaLane && Layout.CharacterView.has_value();
			if (SyncCharacter || Lane.SyncMasterLoop)
			{
				const float Period = SyncCharacter ? Layout.Lanes[*Layout.CharacterView - 1].LoopX : Layout.StageWidth;
				const float Scrolled = Period * Lane.ScrollX;
				Lane.LoopX = Scrolled >= 640.0f ? Simulation::MinimumOf(64000.0f, Scrolled) : 640.0f;
			}
		}
		if (!Limits.empty()) { PrepareLimits(Layout, Limits); }
		return Layout;
	}

	/** Between the limits over and under it at two places across, its bottom last. */
	static void KeepBetweenLimits(FStageCameraPose& Pose, const FStageCameraLayout& Layout, float Left, float Right)
	{
		Left = LimitX(Left, Layout);
		Right = LimitX(Right, Layout);
		const float HalfHeight = 224.0f / Pose.Zoom;
		const float Top = Pose.Y - HalfHeight;
		const float Ceiling = std::max(HeightAt(Layout.Ceiling, Left, true).value_or(Top),
			HeightAt(Layout.Ceiling, Right, true).value_or(Top));
		if (Top < Ceiling) { Pose.Y += Ceiling - Top; }
		const float Bottom = Pose.Y + HalfHeight;
		const float Ground = std::min(HeightAt(Layout.Ground, Right, false).value_or(Bottom),
			HeightAt(Layout.Ground, Left, false).value_or(Bottom));
		if (Ground < Bottom) { Pose.Y += Ground - Bottom; }
	}

	FStageCameraPose ConstrainStageCamera(FStageCameraPose Pose, const FStageCameraLayout& Layout,
		bool StageActive, bool HorizontalWall)
	{
		if (!StageActive) { return Pose; }
		Pose.Zoom = Simulation::MaximumOf(Pose.Zoom, Layout.MinimumZoom);
		const auto& B = Layout.Bounds;
		const float Start = B.Left + 16, End = B.Right - 16;
		if (Layout.Ceiling.empty() && Layout.Ground.empty())
		{
			const bool ClampX = !Layout.Loop || HorizontalWall;
			float Fit = 448.0f / (B.Bottom - B.Top);
			if (ClampX) { Fit = Simulation::MaximumOf(800.0f / (End - Start), Fit); }
			if (Pose.Zoom < Fit) { Pose.Zoom = Fit; }
			if (ClampX) { Pose.X = ConfineAxis(Pose.X, 800.0f / Pose.Zoom, Start, End); }
			Pose.Y = ConfineAxis(Pose.Y, 448.0f / Pose.Zoom, B.Top, B.Bottom);
			return Pose;
		}
		const float HalfWidth = 400.0f / Pose.Zoom;
		float Left = Pose.X - HalfWidth, Right = Pose.X + HalfWidth;
		if (Left < Start)
		{
			Pose.X = Start + HalfWidth;
			Left = Start;
			Right = Start + 800.0f / Pose.Zoom;
		}
		if (Right > End)
		{
			Pose.X = End - HalfWidth;
			Left = End - 800.0f / Pose.Zoom;
			Right = End;
		}
		KeepBetweenLimits(Pose, Layout, Left, Right);
		return Pose;
	}

	FWidenedCamera WidenStageCamera(FStageCameraPose Pose, const FStageCameraLayout& Layout, bool StageActive, bool HorizontalWall,
		float Across)
	{
		constexpr float Usual = 800.0f;
		if (!StageActive) { return {Pose, Across}; }
		const bool bLimits = !Layout.Ceiling.empty() || !Layout.Ground.empty();
		if (Layout.Loop && !HorizontalWall && !bLimits)
		{
			return {Pose, std::clamp(Layout.StageWidth * Pose.Zoom, Usual, Across)};
		}
		const float Start = Layout.Bounds.Left + 16, End = Layout.Bounds.Right - 16;
		const float Shown = std::clamp((End - Start) * Pose.Zoom, Usual, Across);
		if (Usual < Shown)
		{
			Pose.X = ConfineAxis(Pose.X, Shown / Pose.Zoom, Start, End);
			if (bLimits)
			{
				const float Half = Shown * 0.5f / Pose.Zoom;
				KeepBetweenLimits(Pose, Layout, Pose.X - Half, Pose.X + Half);
			}
		}
		return {Pose, Shown};
	}
}
