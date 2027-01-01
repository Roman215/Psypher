#include "Presentation/Classic/ClassicBalloons.h"

#include "Presentation/Classic/ClassicShow.h"
#include "Presentation/Data/BalloonInkData.h"
#include "Presentation/DisplayList.h"
#include "Simulation/Classic/ClassicCamera.h"
#include "Simulation/Math/SingleFloat.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace Psypher::Presentation
{
	using namespace Simulation;

	namespace
	{
		using FPoint = std::array<float, 2>;

		namespace BalloonFlags
		{
			/** It stays where the speaker was, in the area or on the screen. */
			constexpr uint32 StaysInArea = 0x01;
			/** It goes once its time is over. */
			constexpr uint32 IsTimed = 0x02;
			constexpr uint32 StaysOnScreen = 0x20;
			constexpr uint32 Split = 0x04;
			/** The speaker's box is taken once, and moves with the balloon. */
			constexpr uint32 CarriesTail = 0x08;
			constexpr uint32 NoShadow = 0x40;
			constexpr uint32 Styles = 0xF00;
			constexpr uint32 NoTail = 0xF0000;
			constexpr uint32 WideTail = 0x10000;
		}

		/** Of its styles: a round one. */
		constexpr uint32 Round = 0x100, Alternate = 0x200, OnlyLetters = 0x700;
		constexpr int32 NoBalloon = 4;
		/** A layout so far across only gives its balloon more time. */
		constexpr int16 GivesTime = 3000;

		constexpr float LetterScale = 0.8f, LineHeight = 19.2f;
		constexpr float LeastWidth = 65.0f, Margin = 6.0f;
		constexpr uint8 LetterFade = 18;
		constexpr int16 LetterView = 0x2B, SplitView = 0x2C;
		/** The balloon's own layer in a view it shares with its letters. */
		constexpr int32 Layer = 3;
		constexpr uint32 SpeakerBox = 0x20;

		FSceneBalloonStyle StyleOfClassic()
		{
			FSceneBalloonStyle Style{LetterScale, 0.0f, 18.0f, LetterFade, 1, 0, {0.4f, 0.5f, 0.7f, 0.5f, false, {}}};
			Style.Shapes.Rounds = 3;
			Style.Shapes.BorderView = 0x29;
			Style.Shapes.FillView = 0x2A;
			Style.Shapes.SplitView = SplitView;
			Style.PaperMargin = 12.0f;
			Style.PaperSwell = 4.0f;
			return Style;
		}

		/** The corners of the box the speaker's art marks them with: its least and its greatest, in the area. */
		std::optional<std::array<FPoint, 2>> BoxOf(const FClassicActor& Speaker)
		{
			const FSprite& Sprite = Speaker.Picture.Sprite;
			for (std::size_t Index = 0; Index < Sprite.BoxesUsed && Index < Sprite.Boxes.size(); ++Index)
			{
				const FSpriteBoxResult& Box = Sprite.Boxes[Index];
				if (Box.Box.Kind != SpeakerBox || Sprite.Tracks.size() <= Box.Track) { continue; }
				const auto [Left, Right] = std::ranges::minmax(Box.Corners, {}, &FSpritePoint::X);
				const auto [Top, Bottom] = std::ranges::minmax(Box.Corners, {}, &FSpritePoint::Y);
				const FMatrix44& World = Sprite.Tracks[Box.Track].World;
				return std::array{TransformPoint(World, Left.X, Top.Y), TransformPoint(World, Right.X, Bottom.Y)};
			}
			return std::nullopt;
		}

		FPoint MiddleOf(const std::array<FPoint, 2>& Corners)
		{
			return {(Corners[0][0] + Corners[1][0]) * 0.5f, (Corners[0][1] + Corners[1][1]) * 0.5f};
		}

		/** Where one without such a box speaks from. */
		FPoint BodyOf(FClassicActor& Speaker)
		{
			std::array<float, 4> Extent{};
			Speaker.Picture.Sprite.MeasureBounds(Extent);
			return {(Extent[0] + Extent[2]) * 0.5f + Speaker.Place[0], (Extent[1] + Extent[3]) * 0.5f + Speaker.Place[1]};
		}

		/** An area's place on the screen, from its middle, the camera's shaking left out. */
		FPoint Project(const FDisplayList& Views, const FClassicWorld& World, const FPoint& Steadied, const FPoint& At)
		{
			const FPoint Seen = TransformPoint(Views.Settings[World.GroundLayer].View, At[0], At[1]);
			return {Seen[0] + Steadied[0], Seen[1] + Steadied[1]};
		}

		FPoint SteadiedBy(const FClassicCamera& Camera) { return {Camera.Zoom * Camera.Shaken[0], Camera.Zoom * Camera.Shaken[1]}; }
	}

	FClassicBalloons::FClassicBalloons(const FLettering& InLetters, uint32 FontPicture) : Letters(InLetters), Font(FontPicture)
	{
		Settings.Font = &Letters.Font(EGameFont::B).Drawing;
		Settings.Tables = &Letters.Classic();
		Settings.WidthFactor = Letters.Width();
		Settings.Lower = Letters.Lower();
	}

	void FClassicBalloons::Use(FClassicWords InWords)
	{
		Words = std::move(InWords);
		Stack = {};
		Last = 0;
		Whole.assign(Words.Messages.size(), false);
	}

	void FClassicBalloons::CloseAll() { Shown.clear(); }

	bool FClassicBalloons::ShowWhole(bool bOnceThere)
	{
		const auto Line = static_cast<std::size_t>(Last);
		// Without words nothing is ever put on.
		if (Whole.size() <= Line) { return true; }
		const auto Of = std::ranges::find(Shown, Last, &FBalloon::Line);
		if (bOnceThere && (Of == Shown.end() || Of->Shape.RevealFinished)) { return false; }
		const bool bWas = Whole[Line];
		Whole[Line] = true;
		return !bWas;
	}

	void FClassicBalloons::Open(FClassicActor& Speaker, const FSceneKey& Key, const FDisplayList& Views, const FClassicWorld& World,
		const FClassicCamera& Camera)
	{
		if (Key.Message < 0 || Words.Messages.size() <= static_cast<std::size_t>(Key.Message) || Key.Integers[0] == NoBalloon) { return; }
		const auto Number = static_cast<std::size_t>(Key.Message);
		const FBalloonMessagePlacement* const Layout = Number < Words.Layouts.size() ? &Words.Layouts[Number] : nullptr;
		const auto Nibble = [](int32 Value) { return static_cast<uint32>(Value) & 0xFu; };
		const uint32 Flags = (Key.Integers[0] == -1 ? 0u : Nibble(Key.Integers[0]) << 8) | (Key.Flags & 0xFE7Fu)
			| (Key.Integers[1] == -1 ? BalloonFlags::NoTail : Nibble(Key.Integers[1]) << 16);
		const int32 More = Layout != nullptr && Layout->Across == GivesTime ? -Layout->Down : 0;
		Place(Speaker, Words.Messages[Number], {Key.Values[2], Key.Values[3]}, Layout, Flags, Key.Length + More, Key.Integers[0] == 0, Views,
			World, Camera).Line = Last = Key.Message;
	}

	void FClassicBalloons::Say(FClassicActor& Speaker, const std::string& Text, const FPoint& Offset, int32 Steps, const FDisplayList& Views,
		const FClassicWorld& World, const FClassicCamera& Camera)
	{
		// Its tail is toward who says it.
		Place(Speaker, Text, Offset, nullptr, Round, Steps, false, Views, World, Camera);
	}

	void FClassicBalloons::Mark(FClassicActor& Whom, const std::string& Text, const FPoint& Offset, const FDisplayList& Views, const FClassicWorld& World,
		const FClassicCamera& Camera)
	{
		Unmark();
		FBalloon& Made = Place(Whom, Text, Offset, nullptr, Round | BalloonFlags::CarriesTail, 0, false, Views, World, Camera);
		Made.Shape.Flags &= ~BalloonFlags::IsTimed;
		Made.bMark = true;
	}

	void FClassicBalloons::Unmark()
	{
		std::erase_if(Shown, [](const FBalloon& Each) { return Each.bMark; });
	}

	FClassicBalloons::FBalloon& FClassicBalloons::Place(FClassicActor& Speaker, const std::string& Text, FPoint Offset, const FBalloonMessagePlacement* Layout, uint32 Flags,
		int32 Length, bool bSimple, const FDisplayList& Views, const FClassicWorld& World, const FClassicCamera& Camera)
	{
		FBalloon Made;
		FClassicTextStyle Lettering;
		Lettering.Step = 1;
		Lettering.Fade = LetterFade;
		Lettering.Scale = LetterScale;
		Lettering.bCentred = true;
		Made.Text = LayOutClassicText(Text, Lettering, Settings);

		const FPoint Steadied = SteadiedBy(Camera);
		const auto OnScreen = [&](const FPoint& At) { return Project(Views, World, Steadied, At); };
		const std::optional<std::array<FPoint, 2>> Box = BoxOf(Speaker);
		const std::array<FPoint, 2> Corners = Box.value_or(std::array<FPoint, 2>{});
		const FPoint Least = OnScreen({std::min(Corners[0][0], Corners[1][0]), std::min(Corners[0][1], Corners[1][1])});
		const FPoint Greatest = OnScreen({std::max(Corners[0][0], Corners[1][0]), std::max(Corners[0][1], Corners[1][1])});
		const FPoint At = OnScreen(Speaker.Place);

		FBalloonPlacementFrame Frame;
		Frame.Anchor = OnScreen(Box ? MiddleOf(*Box) : BodyOf(Speaker));
		Frame.Speaker = {Least[0], Least[1], Greatest[0], Greatest[1]};
		Frame.Balloon = {Offset[0] + At[0], Offset[1] + At[1], Offset[0] + At[0] + Made.Text.Width, Offset[1] + At[1] + Made.Text.Height};
		Frame.Scale = LetterScale;
		Frame.LineHeight = LineHeight;
		Frame.SimpleStyle = bSimple;
		Frame.ConstrainToView = true;
		Made.Offset = PlaceBalloon(Offset, Layout, Frame, Stack, EBalloonOffsets::ExtendedMarkers, EMultiplyAdd::Rounded);

		Made.Shape.Flags = Flags | BalloonFlags::IsTimed;
		Made.Shape.Seed = static_cast<uint32>(TruncateToInt32(Offset[1] * Offset[0]));
		Made.Shape.Remaining = std::max(0, Length - Made.Text.RevealEnd);
		if ((Made.Shape.Flags & BalloonFlags::StaysInArea) != 0) { Made.Place = Speaker.Place; }

		Made.Speaker = Speaker.Name;
		if ((Made.Shape.Flags & BalloonFlags::NoTail) != BalloonFlags::NoTail)
		{
			// Its speaker's other balloons are theirs no more.
			for (FBalloon& Other : Shown)
			{
				if (Other.Speaker == Made.Speaker) { Other.Shape.Flags |= BalloonFlags::NoTail; }
			}
		}
		return Shown.emplace_back(std::move(Made));
	}

	void FClassicBalloons::Draw(FDisplayList& List, const FClassicWorld& World, const FClassicCamera& Camera, bool bHeld)
	{
		for (auto At = Shown.begin(); At != Shown.end();)
		{
			FBalloon& Balloon = *At;
			Balloon.Age += bHeld ? 0 : 1;
			DrawOne(List, World, SteadiedBy(Camera), bHeld, Balloon);
			FSceneBalloon& Shape = Balloon.Shape;
			Shape.RevealFinished = (Balloon.Box.Flags & EClassicTextBoxFlags::Finished) != 0;
			constexpr uint32 Fades = 0x10;
			if (Shape.RevealFinished && !bHeld && (Shape.Flags & Fades) != 0 && Shape.Remaining == Shape.FadeLength >> 1)
			{
				Balloon.Box.Flags |= EClassicTextBoxFlags::FadingOut;
				Balloon.Box.FadeSteps = Balloon.Box.FadeLeft = Shape.FadeLength;
			}
			At = !bHeld && Shape.StepLifetime(false) ? Shown.erase(At) : std::next(At);
		}
	}

	void FClassicBalloons::DrawOne(FDisplayList& List, const FClassicWorld& World, const FPoint& Steadied, bool bHeld, FBalloon& Balloon)
	{
		const auto OnScreen = [&](const FPoint& At) { return Project(List, World, Steadied, At); };
		const uint32 Flags = Balloon.Shape.Flags;
		FClassicActor* const Speaker = World.Find(Balloon.Speaker);
		FPoint Origin = Balloon.Place;
		if ((Flags & BalloonFlags::StaysOnScreen) != 0)
		{
			if (Speaker != nullptr && !std::exchange(Balloon.bFixed, true))
			{
				// Where they are seen, the shaking and all.
				const FPoint Seen = Project(List, World, {}, Speaker->Place);
				Origin = Balloon.Place = {Balloon.Place[0] + Seen[0], Balloon.Place[1] + Seen[1]};
			}
		}
		else
		{
			if (Speaker != nullptr && (Flags & BalloonFlags::StaysInArea) == 0)
			{
				Origin = {Origin[0] + Speaker->Place[0], Origin[1] + Speaker->Place[1]};
			}
			Origin = OnScreen({World.Around(Origin[0]), Origin[1]});
		}

		const uint32 Style = Flags & BalloonFlags::Styles;
		if (Style != 0 && Style != OnlyLetters)
		{
			static const FSceneBalloonStyle ClassicStyle = StyleOfClassic();
			FSceneBalloonFrame Frame;
			float Left = Origin[0] + Balloon.Offset[0], Width = Balloon.Text.Width;
			const float More = Width <= ClassicStyle.FontSize ? 8.0f : Width <= ClassicStyle.FontSize * 2.0f ? 16.0f : 0.0f;
			Left -= More * 0.5f + Margin;
			Width += More + Margin * 2.0f;
			if (Width < LeastWidth)
			{
				Left -= (LeastWidth - Width) * 0.5f;
				Width = LeastWidth;
			}
			Frame.Body = {Left, Origin[1] + Balloon.Offset[1] - Margin, Width, Balloon.Text.Height + Margin * 2.0f};
			const bool bTail = (Flags & BalloonFlags::NoTail) != BalloonFlags::NoTail;
			if (bTail && Speaker != nullptr) { PointTail(Balloon, *Speaker, Origin, OnScreen); }
			if ((bTail && Speaker != nullptr) || (Flags & BalloonFlags::Split) != 0)
			{
				Frame.Tail = FBalloonTailTarget{MiddleOf(Balloon.Tail), Balloon.Tail, false};
			}
			Balloon.Shape.QueueGeometry(List, Frame, Balloon.Age, Theme, ClassicStyle);
		}
		DrawLetters(List, Origin, bHeld, Balloon);
	}

	void FClassicBalloons::PointTail(FBalloon& Balloon, FClassicActor& Speaker, const FPoint& Origin,
		const std::function<FPoint(const FPoint&)>& OnScreen)
	{
		const uint32 Flags = Balloon.Shape.Flags;
		const bool bCarries = (Flags & BalloonFlags::CarriesTail) != 0;
		if (!bCarries || !Balloon.Seen)
		{
			if (std::optional<std::array<FPoint, 2>> Box = BoxOf(Speaker))
			{
				if ((Flags & BalloonFlags::NoTail) == BalloonFlags::WideTail)
				{
					constexpr float Wider = 0.35f;
					for (std::size_t I = 0; I < 2; ++I)
					{
						const float By = ((*Box)[1][I] - (*Box)[0][I]) * Wider;
						(*Box)[0][I] -= By;
						(*Box)[1][I] += By;
					}
				}
				if (bCarries) { *Box = {OnScreen((*Box)[0]), OnScreen((*Box)[1])}; }
				Balloon.Seen = Box;
				Balloon.SeenAt = OnScreen(Speaker.Place);
			}
		}
		if (!Balloon.Seen)
		{
			const FPoint At = OnScreen(BodyOf(Speaker));
			Balloon.Tail = {At, At};
		}
		else if (bCarries)
		{
			for (std::size_t Corner = 0; Corner < 2; ++Corner)
			{
				for (std::size_t I = 0; I < 2; ++I) { Balloon.Tail[Corner][I] = (*Balloon.Seen)[Corner][I] + (Origin[I] - Balloon.SeenAt[I]); }
			}
		}
		else { Balloon.Tail = {OnScreen((*Balloon.Seen)[0]), OnScreen((*Balloon.Seen)[1])}; }
	}

	void FClassicBalloons::DrawLetters(FDisplayList& List, const FPoint& Origin, bool bHeld, FBalloon& Balloon) const
	{
		FClassicTextBox& Box = Balloon.Box;
		const uint32 Flags = Balloon.Shape.Flags, Style = Flags & BalloonFlags::Styles;
		Box.Flags = bHeld ? Box.Flags | EClassicTextBoxFlags::Held : Box.Flags & ~EClassicTextBoxFlags::Held;
		Box.Layer = (Flags & BalloonFlags::Split) != 0 ? SplitView : LetterView;
		FClassicTextPlacement Placement;
		Placement.bShownWhole = 0 <= Balloon.Line && Whole[static_cast<std::size_t>(Balloon.Line)];
		const BalloonInkData::FInk& Ink = BalloonInkData::Themes[Theme < std::size(BalloonInkData::Themes) ? Theme : FirstBalloonTheme];
		const auto Queue = [&](const FPoint& At, const std::array<uint8, 4>& Colour, uint8 Copy)
		{
			Box.Colour = Colour;
			FClassicTextDrawing Drawing;
			Drawing.X = At[0] + Balloon.Offset[0];
			Drawing.Y = At[1] + Balloon.Offset[1];
			Drawing.Copy = Copy;
			QueueClassicLetters(List, static_cast<uint32>(Box.Layer), Layer, DrawClassicText(Balloon.Text, Placement, &Box, Drawing, Settings),
				Font);
		};
		if (Style != 0 && (Flags & BalloonFlags::NoShadow) == 0)
		{
			Queue({Origin[0] + Ink.Offset[0], Origin[1] + Ink.Offset[1]}, Style == Alternate ? Ink.AlternateShadow : Ink.Shadow, 1);
		}
		constexpr std::array<uint8, 4> White{255, 255, 255, 255};
		Queue(Origin, Style == 0 ? White : Style == Alternate ? Ink.AlternateLetter : Ink.Letter, 0);
	}
}
