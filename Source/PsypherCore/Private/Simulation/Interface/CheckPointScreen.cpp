#include "Simulation/Interface/CheckPointScreen.h"

#include "Simulation/Interface/MenuSounds.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Objects/StageExits.h"

#include <cmath>
#include <limits>

namespace Psypher
{
	namespace
	{
		/** Where the search begins: farther than any stage. */
		constexpr float Farthest = 100000.0f;
		/** Ahead within these cosines: as far as it is; straight ahead and near, half as far. Aside, twice. */
		constexpr float Ahead = 0.707107f, StraightAhead = 0.927155f, Near = 150.0f;
	}

	std::optional<std::size_t> FCheckPointScreen::Toward(const FStageExits& Exits, std::size_t Stage, int32 Across,
		int32 Down)
	{
		const auto& Stages = Exits.Round.Stages();
		const std::array<float, 2> At = Stages[Stage].Fields->Pos;
		std::optional<std::size_t> Found;
		float Least = Farthest;
		for (std::size_t Other = 0; Other < Stages.size(); ++Other)
		{
			if (Other == Stage || Stages[Other].Fields == nullptr || !Exits.KnowsCheckPointOn(Other))
			{
				continue;
			}
			const std::array<float, 2> To = Stages[Other].Fields->Pos;
			const float X = To[0] - At[0], Y = To[1] - At[1];
			const float Length = std::sqrt(X * X + Y * Y);
			std::array<float, 2> Way{};
			if (std::numeric_limits<float>::epsilon() <= Length)
			{
				const float Inverse = 1.0f / Length;
				Way = {X * Inverse, Y * Inverse};
			}
			const float Along = Way[0] * static_cast<float>(Across) + Way[1] * static_cast<float>(Down);
			if (!(-0.0f <= Along))
			{
				continue;
			}
			const float Distance = std::sqrt((At[0] - To[0]) * (At[0] - To[0]) + (At[1] - To[1]) * (At[1] - To[1]));
			float Weight = Distance + Distance;
			if (Ahead <= Along)
			{
				Weight = Distance < Near && StraightAhead < Along ? Distance * 0.5f : Distance;
			}
			if (Weight < Least)
			{
				Found = Other;
			}
			Least = std::fmin(Weight, Least);
		}
		return Found;
	}

	void FCheckPointScreen::WhileOpening(FScreenFrame& Frame)
	{
		From = At = Frame.Objects.Exits->Stage;
		Taken.reset();
		bOffered = false;
		Frame.PlaySound(MenuSound::CheckPointsOpen);
		Sequence.SetStep(0, ScreenStep::Running);
	}

	void FCheckPointScreen::WhileRunning(FScreenFrame& Frame)
	{
		// Its first frame reads no button.
		if (Sequence.OnEntry(0, true))
		{
			return;
		}
		const FStageExits& Exits = *Frame.Objects.Exits;
		const auto Pressed = [&Frame](ELogicalInput Input) { return static_cast<int32>(Frame.Pressed(Input)); };
		const int32 Across = Pressed(ELogicalInput::MenuRight) - Pressed(ELogicalInput::MenuLeft);
		const int32 Down = Pressed(ELogicalInput::MenuDown) - Pressed(ELogicalInput::MenuUp);
		if (Across != 0 || Down != 0)
		{
			if (const std::optional<std::size_t> Next = Toward(Exits, At, Across, Down))
			{
				Frame.PlaySound(MenuSound::Cursor);
				At = *Next;
			}
		}
		// Only the cursor's first check point is looked at; her own stage's may not be taken.
		const std::optional<std::size_t> Door = Exits.CheckPointOn(At);
		const uint16 Index = Door ? Exits.Round.Doors()[*Door].Fields->CheckPointIndex : FStageExits::NoCheckPoint;
		const bool bMay = Index != FStageExits::NoCheckPoint && At != From;
		bOffered |= bMay;
		if (Frame.Pressed(ELogicalInput::MenuConfirm))
		{
			if (!bMay)
			{
				Frame.PlaySound(MenuSound::Refused);
				return;
			}
			Taken = Index;
			Close();
		}
		else if (Frame.Pressed(ELogicalInput::MenuCancel) || Frame.Pressed(ELogicalInput::Map))
		{
			Frame.PlaySound(MenuSound::Cancelled);
			Close();
		}
	}

	void FCheckPointScreen::WhileClosing(FScreenFrame&)
	{
		Sequence.SetStep(0, ScreenStep::Closed);
	}
}
