#include "Presentation/Classic/ClassicWorldMap.h"

#include "Presentation/Classic/Data/ClassicWorldMapData.h"
#include "Presentation/DisplayList.h"
#include "Presentation/ViewDraw.h"
#include "Simulation/Classic/ClassicPad.h"
#include "Simulation/Math/Matrix44.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <utility>

namespace Psypher::Presentation
{
	using namespace Simulation;

	namespace
	{
		using namespace ClassicWorldMapData;

		/** The map; what stands on it; what lies over it all. */
		constexpr uint32 GroundView = 0, MarksView = 1, FrameView = 2;
		constexpr int32 LightTime = 60;
		constexpr std::array<uint8, 4> Black{0, 0, 0, 255}, Clear{0, 0, 0, 0};

		constexpr std::string_view Map = "worldmap", Border = "frame", BorderGoes = "frame_end";
		/** The flags: where the story goes on, and elsewhere; the same as they are taken, and as they are told of. */
		constexpr std::string_view StoryFlag = "FLAG_A", StoryFlagTaken = "FLAG_A_END", OtherFlag = "FLAG_B", OtherFlagTaken = "FLAG_B_END",
			OtherFlagTold = "FLAG_B_FIRST";
		constexpr std::string_view NothingHere = "FLAG_C", SomethingHere = "FLAG_D";
		/** Who goes over the map, by the book, and as she sets out. */
		constexpr std::array<std::pair<std::string_view, std::string_view>, 5> Goers{{{"c_Gwendlyn", "c_Gwendlyn_set"}, {"c_pooka01", "c_pooka01_set"},
			{"c_Mercedes", "c_Mercedes_set"}, {"c_Oswald", "c_Oswald_set"}, {"c_Velbet", "c_Velbet_set"}}};

		constexpr int32 TellsOfThem = 0x15, AsksToLeave = 0x0B;
		constexpr int32 SaysMoves = 0x7F6, SaysLooks = 0x7F7, SaysGoes = 0x7F8, SaysTakes = 0x7F9, SaysLeaves = 0x7FA;
		constexpr float LabelsY = 18.0f, UseX = 60.0f, TakeX = 350.0f, LeaveX = 470.0f, NameX = 300.0f, NameY = 408.0f;
		constexpr std::array<float, 2> MarkAt{-285.0f, -190.0f};

		/** Half the map, and how much less of it the view leaves free at each side as it is nearer. */
		constexpr std::array<float, 2> Half{300.0f, 224.0f}, LeastBy{-320.0f, -250.0f}, MostBy{315.0f, 285.0f};
		constexpr float Margins = 0.8f, NearShare = 0.4f, NearStep = 0.06f, BackStep = 0.08f, NearEnough = 0.001f, Follows = 0.1f, FarOff = 1.00001f;

		constexpr uint32 PointBox = 0x10;

		/** One of the points a drawing marks, by their number. */
		std::array<float, 2> PointOf(const FSprite& Sprite, int32 Number)
		{
			for (std::size_t Index = 0; Index < Sprite.BoxesUsed && Index < Sprite.Boxes.size(); ++Index)
			{
				const FSpriteBoxResult& Box = Sprite.Boxes[Index];
				if (Box.Box.Kind != PointBox || 0 < Number--) { continue; }
				return {Box.Corners[0].X, Box.Corners[0].Y};
			}
			return {};
		}

		FMatrix44 Scaled(float Scale, const std::array<float, 2>& At)
		{
			FMatrix44 Made = ScaleRotateZXY({Scale, Scale}, {});
			Made.Rows[3] = {At[0], At[1], 0.0f, 1.0f};
			return Made;
		}
	}

	FClassicWorldMap::FClassicWorldMap(const FClassicPen& InPen, const FClassicPen& InAtlas, int32 Book, int32 InChapter)
		: Pen(InPen), Atlas(InAtlas),
		  Chapter(static_cast<std::size_t>(std::clamp(Book, 0, static_cast<int32>(Goers.size()) - 1)) * ChaptersOfBook
			  + static_cast<std::size_t>(std::clamp(InChapter, 1, static_cast<int32>(ChaptersOfBook)) - 1)),
		  Who(Chapter / ChaptersOfBook), Place(Chapters[Chapter].Goal), Ground(InAtlas.Sprite(Map, GroundView)),
		  Goer(InAtlas.Sprite(Goers[Who].first, MarksView)), Frame(InAtlas.Sprite(Border, FrameView)), Mark(InAtlas.Sprite(NothingHere, FrameView))
	{
		Ground.Pose();
		for (std::size_t Each = 0; Each < PlaceCount; ++Each)
		{
			LooksAt[Each] = PointOf(Ground, Places[Each].Looks);
			StandsAt[Each] = PointOf(Ground, Places[Each].Stands);
			const std::string_view Other = Chapters[Chapter].bTold ? OtherFlagTold : OtherFlag;
			Flags[Each] = Atlas.Sprite(Script(Each).empty() ? std::string_view() : Each == Chapters[Chapter].Goal ? StoryFlag : Other, MarksView);
		}
	}

	std::string_view FClassicWorldMap::Script(std::size_t Of) const { return Chapters[Chapter].Scripts[Of]; }

	void FClassicWorldMap::Tell(FLabel& Label, int32 Message) const
	{
		if (Label.Message == Message) { return; }
		Label.Message = Message;
		Label.Words = Pen.Letter(Pen.Message(Message), ClassicViews::Labels);
	}

	void FClassicWorldMap::TellUse(int32 OfOpen)
	{
		const bool bStory = Place == Chapters[Chapter].Goal;
		Tell(Use, OfOpen == SaysLooks && bStory ? SaysMoves : IsOpen() ? OfOpen : SaysMoves);
		Tell(Take, IsOpen() || bStory ? SaysTakes : 0);
		Tell(Leave, SaysLeaves);
	}

	int32 FClassicWorldMap::Choose(const FClassicPad& Pad)
	{
		Tell(Name, Chapters[Chapter].Names[Place]);
		FClassicPen::Change(Mark, IsOpen() && Place != Chapters[Chapter].Goal ? SomethingHere : NothingHere);
		TellUse(SaysLooks);
		if (1.0f < Nearness) { return 0; }
		constexpr std::array Ways{EClassicButton::Up, EClassicButton::Down, EClassicButton::Left, EClassicButton::Right};
		const auto Way = std::ranges::find_if(Ways, [&Pad](EClassicButton Each) { return Pad.Pressed(Each); });
		int32 Sound = 0;
		if (Way != Ways.end())
		{
			const std::size_t From = std::exchange(Place, Places[Place].Around[static_cast<std::size_t>(Way - Ways.begin())]);
			Sound = Place != From ? ClassicSounds::Move : 0;
		}
		else if (Pad.Pressed(EClassicButton::Take))
		{
			if (!IsOpen()) { return ClassicSounds::Refuse; }
			Goal = NearGoal;
			Part = EPart::Near;
			Sound = ClassicSounds::Take;
		}
		else if (Pad.Pressed(EClassicButton::Cancel))
		{
			Asked.emplace(Pen, AsksToLeave);
			Part = EPart::Leaves;
			Sound = ClassicSounds::Cancel;
		}
		else { return 0; }
		if (Tells) { Tells->Close(); }
		return Sound;
	}

	int32 FClassicWorldMap::Set(const FClassicPad& Pad)
	{
		if (Nearness < NearGoal) { return 0; }
		FClassicPen::Change(Mark, IsOpen() ? std::string_view() : NothingHere);
		TellUse(SaysGoes);
		if (Pad.Pressed(EClassicButton::Cancel))
		{
			Goal = 1.0f;
			Part = EPart::Chooses;
			return ClassicSounds::Cancel;
		}
		if (!Pad.Pressed(EClassicButton::Take)) { return 0; }
		FClassicPen::Change(Flags[Place], Place == Chapters[Chapter].Goal ? StoryFlagTaken : OtherFlagTaken);
		FClassicPen::Change(Goer, Goers[Who].second);
		FClassicPen::Change(Frame, BorderGoes);
		Part = EPart::Goes;
		return ClassicSounds::Take;
	}

	int32 FClassicWorldMap::Step(const FClassicPad& Pad, FClassicFade& Light)
	{
		int32 Sound = 0;
		if (Part == EPart::Comes)
		{
			if (!std::exchange(bBegun, true)) { Light.To(Clear, LightTime); }
			else if (Light.Over())
			{
				if (Chapters[Chapter].bTold) { Tells.emplace(Pen, TellsOfThem, false); }
				Part = EPart::Chooses;
			}
		}
		if (Tells)
		{
			Tells->Step();
			if (Tells->IsGone()) { Tells.reset(); }
		}
		switch (Part)
		{
		case EPart::Chooses: Sound = Choose(Pad); break;
		case EPart::Near: Sound = Set(Pad); break;
		case EPart::Leaves:
			Sound = Asked->Step(FClassicAsks::Of(Pad));
			if (Asked->Answer() == FClassicYesNo::EAnswer::None) { break; }
			bLeft = Asked->Answer() == FClassicYesNo::EAnswer::Yes;
			Part = bLeft ? EPart::Goes : EPart::Chooses;
			Asked.reset();
			if (bLeft) { FClassicPen::Change(Frame, BorderGoes); }
			break;
		case EPart::Goes:
			if ((Frame.Flags & SpriteFlags::Marked) == 0) { break; }
			Light.To(Black, 0);
			Part = EPart::Over;
			return 0;
		default: break;
		}
		Move();
		return Sound;
	}

	void FClassicWorldMap::Move()
	{
		const float Off = std::max(std::min((Goal - Nearness) * NearShare, NearStep), -BackStep);
		Nearness = std::abs(Off) < NearEnough ? Goal : Nearness + Off;
		const float Further = Nearness * (Nearness - 1.0f) * Margins;
		const FPlace& On = Places[Place];
		for (std::size_t Axis = 0; Axis < 2; ++Axis)
		{
			const std::array<float, 2>& Margin = Axis == 0 ? On.Across : On.Down;
			const float Least = Nearness * LeastBy[Axis] + Half[Axis] + Further * Margin[0];
			const float Most = Nearness * MostBy[Axis] - Half[Axis] - Further * Margin[1];
			const float To = std::max(std::min(Nearness * LooksAt[Place][Axis], Most), Least);
			View[Axis] = FarOff < Nearness ? To : View[Axis] + (To - View[Axis]) * Follows;
			Stands[Axis] += (StandsAt[Place][Axis] - Stands[Axis]) * Follows;
		}
	}

	void FClassicWorldMap::Draw(FDisplayList& List)
	{
		FMatrix44 Seen = FMatrix44::Identity();
		Seen.Rows[0][0] = Seen.Rows[1][1] = Nearness;
		Seen.Rows[3] = {-View[0], -View[1], 0.0f, 1.0f};
		SetView(List.Settings[GroundView], Seen);
		SetView(List.Settings[MarksView], Seen);
		SetView(List.Settings[FrameView], FMatrix44::Identity());

		Atlas.Draw(List, Ground);
		const float Same = 1.0f / Nearness;
		for (std::size_t Each = 0; Each < PlaceCount; ++Each)
		{
			if (Flags[Each].Animation < 0) { continue; }
			Flags[Each].Matrix = Scaled(Same, StandsAt[Each]);
			Atlas.Draw(List, Flags[Each]);
		}
		Goer.Matrix = Scaled(Same, Stands);
		Atlas.Draw(List, Goer);
		Atlas.Draw(List, Frame);
		if (Part != EPart::Leaves && Part != EPart::Goes && Part != EPart::Over && Part != EPart::Comes)
		{
			Mark.Matrix = Scaled(1.0f, MarkAt);
			if (0 <= Mark.Animation) { Atlas.Draw(List, Mark); }
			for (const auto& [Label, X] : {std::pair{&Use, UseX}, std::pair{&Take, TakeX}, std::pair{&Leave, LeaveX}})
			{
				if (Label->Message != 0) { Pen.Draw(List, Label->Words, X, LabelsY); }
			}
			if (Name.Message != 0) { Pen.DrawMiddle(List, Name.Words, NameX, NameY); }
		}
		if (Tells) { Tells->Draw(List); }
		if (Asked) { Asked->Draw(List); }
	}
}
