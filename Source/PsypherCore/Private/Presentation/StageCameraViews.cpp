#include "Presentation/StageCameraViews.h"

#include "Presentation/DisplayList.h"

#include <algorithm>

namespace Psypher::Presentation
{
	void AdvanceStageCamera(FDisplayList& List, const FStageCameraLayout& Layout, FStageCameraSequence& Sequence,
		Simulation::FMersenneTwister& Random, const FStageCameraInputs& Inputs, std::array<float, 2> DrawOffset,
		bool StageActive, bool HorizontalWall)
	{
		PublishStageCameraViews(List, Layout,
			TickStageCameraSequence(Layout, Sequence, Random, Inputs, DrawOffset, StageActive, HorizontalWall));
	}

	FStageCameraBounds StageLaneBounds(const Simulation::FMatrix44& InversePixels, float ScreenWidth, float ScreenHeight)
	{
		const auto& M = InversePixels.Rows;
		const auto At = [&](float X, float Y, std::size_t Axis) {
			return M[3][Axis] + (X * M[0][Axis] + Y * M[1][Axis]);
		};
		return {At(0, 0, 0), At(0, 0, 1), At(ScreenWidth, ScreenHeight, 0), At(ScreenWidth, ScreenHeight, 1)};
	}

	void PublishStageCameraViews(FDisplayList& List, const FStageCameraLayout& Layout, const FStageCameraViews& Views)
	{
		const FStageCameraPose& Pose = Views.Pose;
		const float X = Pose.X + std::clamp(Views.DrawOffset[0], -16.0f, 16.0f), Y = Pose.Y + Views.DrawOffset[1];
		for (std::size_t I = 0; I < Layout.Lanes.size() && I + 1 < List.Settings.size(); ++I)
		{
			const auto& Lane = Layout.Lanes[I];
			const float Scale = Lane.InvGameZoom ? (1.0f / Pose.Zoom) * Pose.Zoom : Pose.Zoom;
			float ScrollX = 0, ScrollY = 0;
			if (Lane.AttachPlayer)
			{
				const auto At = Views.PlayerPosition.value_or(std::array{0.f, 0.f});
				ScrollX = X - At[0];
				ScrollY = Y - At[1];
			}
			else if (!Lane.AttachSpotTarget)
			{
				ScrollX = X * Lane.ScrollX;
				ScrollY = Y * Lane.ScrollY;
			}
			auto Matrix = Simulation::FMatrix44::Identity();
			for (std::size_t Row = 0; Row < 3; ++Row)
			{
				Matrix.Rows[Row][0] *= Scale;
				Matrix.Rows[Row][1] *= Scale;
			}
			Matrix.Rows[3][0] = -(Scale * ScrollX);
			Matrix.Rows[3][1] = -(Scale * ScrollY);
			SetView(List.Settings[I + 1], Matrix);
		}
		if (Layout.CharacterView && *Layout.CharacterView < List.Settings.size())
		{
			const auto Character = List.Settings[*Layout.CharacterView].View;
			for (auto View : {46, 37, 39, 44}) { SetView(List.Settings[View], Character); }
		}
	}
}
