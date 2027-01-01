#include "Presentation/BalloonPlacement.h"

#include <algorithm>
#include <bit>
#include <cmath>

namespace Psypher::Presentation
{
	TResult<std::vector<FBalloonMessagePlacement>> PrepareSceneBalloonPlacements(
		const FBalloonLayouts& Layouts, std::string_view SheetPath, const FScenePage& Page)
	{
		const auto Slash = SheetPath.find_last_of("/\\");
		const auto Start = Slash != std::string_view::npos && Slash > 0 ? Slash + 1 : 0;
		const auto Dot = SheetPath.rfind('.');
		const auto Stem = SheetPath.substr(Start, Dot == std::string_view::npos ? Dot : Dot - Start);
		std::string Name(Stem.substr(0,63));
		for (char& C : Name) { if (C >= 'a' && C <= 'z') { C = static_cast<char>(C - 'a' + 'A'); } }
		constexpr std::string_view Marker = "DRAMAMSG_";
		const auto Prefix = Name.find(Marker);
		if (Prefix != std::string::npos) { Name.erase(0, Prefix + Marker.size()); }
		const auto It = Layouts.Sheets.find(Name);
		if (It == Layouts.Sheets.end()) { return std::vector<FBalloonMessagePlacement>{}; }
		return PrepareBalloonPlacements(It->second, Page);
	}

	TResult<std::vector<FBalloonMessagePlacement>> PrepareBalloonPlacements(std::span<const FBalloonLayout> Sheet,
		const FScenePage& Page)
	{
		std::vector<FBalloonMessagePlacement> Messages;
		Messages.reserve(Sheet.size());
		for (const auto& Row : Sheet) { Messages.push_back({Row.Width, Row.Raise, 0, Row.Across, Row.Down}); }
		if (Messages.empty()) { return Messages; }
		for (const auto& Track : Page.Tracks)
		{
			std::size_t Lead = 0;
			int32 End = -1;
			for (const auto& Key : Track.Keys)
			{
				if (Key.Kind != ESceneKeyKind::Balloon) { continue; }
				if (Key.Message < 0 || static_cast<std::size_t>(Key.Message) >= Messages.size())
				{
					return MakeError("scene balloon message is outside its layout sheet");
				}
				const int32 NextEnd = Key.Start + Key.Length;
				if (std::abs(NextEnd - End) < 3)
				{
					auto& Group = Messages[Lead];
					Group.Raise = std::bit_cast<int32>(static_cast<uint32>(Group.Raise)
						+ static_cast<uint32>(Messages[Key.Message].Raise));
					++Group.Followers;
				}
				if (NextEnd != End)
				{
					Lead = static_cast<std::size_t>(Key.Message);
					End = NextEnd;
				}
			}
		}
		return Messages;
	}

	namespace
	{
		using Simulation::EMultiplyAdd;
		using Simulation::MultiplyAdd;
		using Simulation::TruncateToInt32;

		float StackHeight(float Y, float TopOffset, const FBalloonMessagePlacement& Row,
			const FBalloonPlacementFrame& Frame, FBalloonStack& Stack, EMultiplyAdd Arithmetic)
		{
			if (Frame.SimpleStyle || (!Stack.Remaining && !Row.Raise)) { return Y; }
			const bool Above = (Frame.Balloon.Top + Frame.Balloon.Bottom) * 0.5f < Frame.Anchor[1];
			const int32 Direction = Stack.Remaining ? Stack.Direction : Above ? -1 : 1;
			const float Lines = static_cast<float>(Row.Raise) * Frame.LineHeight;
			float Adjustment = 0;
			Y += static_cast<float>(Stack.VerticalOffset);
			if (Stack.Remaining || Above)
			{
				Y -= Lines;
				const float Limit = Frame.LineHeight - 224.f;
				if (Frame.ConstrainToView && TopOffset + Y < Limit)
				{
					const float Clamped = Limit - TopOffset;
					Adjustment = Clamped - Y;
					Y = Clamped;
				}
				if (Row.Followers)
				{
					const float Shift = std::min(24.f, Lines * 0.5f);
					Y += Shift;
					Adjustment += Shift;
				}
			}
			const auto AddLines = [&](int32 Offset) {
				return TruncateToInt32(MultiplyAdd(static_cast<float>(Row.Raise), Frame.LineHeight,
					static_cast<float>(Offset), Arithmetic));
			};
			if (Stack.Remaining)
			{
				if (--Stack.Remaining == 0) { Stack = {}; }
				else if (Direction > 0 && Row.Raise) { Stack.VerticalOffset = AddLines(Stack.VerticalOffset); }
			}
			else if (Row.Followers)
			{
				const int32 Offset = TruncateToInt32(Adjustment);
				Stack = {Direction > 0 ? AddLines(Offset) : Offset, Direction, Row.Followers};
			}
			return Y;
		}
	}

	std::array<float, 2> PlaceBalloon(std::array<float, 2> Offset, const FBalloonMessagePlacement* Message,
		const FBalloonPlacementFrame& Frame, FBalloonStack& Stack, EBalloonOffsets Offsets, EMultiplyAdd Arithmetic)
	{
		if (!Message) { return Offset; }
		const auto& B = Frame.Balloon;
		const float Width = B.Right - B.Left, Height = B.Bottom - B.Top;
		const float LeftOffset = B.Left - Offset[0], TopOffset = B.Top - Offset[1];
		const float OriginalX = Offset[0];
		Offset[1] = StackHeight(Offset[1], TopOffset, *Message, Frame, Stack, Arithmetic);
		const float MidY = MultiplyAdd(Height, 0.5f, TopOffset + Offset[1], Arithmetic);
		const float EdgeA = MultiplyAdd(-0.5f, Height, MidY, Arithmetic);
		const float EdgeB = MultiplyAdd(0.5f, Height, MidY, Arithmetic);
		const int32 Excess = TruncateToInt32(MultiplyAdd(-static_cast<float>(Message->Width), Frame.Scale,
			static_cast<float>(TruncateToInt32(Width)), Arithmetic));
		const bool ClearOfSpeaker = std::max(EdgeA, EdgeB) < Frame.Speaker.Top
			|| Frame.Speaker.Bottom < std::min(EdgeA, EdgeB);
		const float Centred = MultiplyAdd(static_cast<float>(Excess), -0.5f, Offset[0], Arithmetic);
		if (Frame.SimpleStyle || ClearOfSpeaker || Excess < 0) { Offset[0] = Centred; }
		else if (Excess > 0 && (B.Right + B.Left) * 0.5f < Frame.Anchor[0])
		{
			Offset[0] = Centred;
			const float Limit = (Frame.Speaker.Left - Width) - 16.f;
			if (Limit < LeftOffset + Centred) { Offset[0] = Limit - LeftOffset; }
		}
		if (Frame.ConstrainToView)
		{
			const float Left = 64.f - Frame.ViewHalfWidth, Right = Frame.ViewHalfWidth - 64.f;
			if (LeftOffset + Offset[0] < Left) { Offset[0] = Left - LeftOffset; }
			if (Right < (LeftOffset + Offset[0]) + Width) { Offset[0] = (Right - LeftOffset) - Width; }
		}
		const int32 Across = Message->Across;
		if (Offsets == EBalloonOffsets::ExtendedMarkers && Across == 3000) { return Offset; }
		if (Across == 1000 || (Offsets == EBalloonOffsets::ExtendedMarkers && Across > 1000 && Across < 2000))
		{
			Offset[0] = OriginalX + static_cast<float>(Across - 1000);
		}
		else { Offset[0] += static_cast<float>(Across); }
		if (Across == 2000) { Offset[0] += 10000.f; }
		Offset[1] += static_cast<float>(Message->Down);
		return Offset;
	}
}
