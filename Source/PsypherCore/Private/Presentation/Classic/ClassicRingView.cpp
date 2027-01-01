#include "Presentation/Classic/ClassicRingView.h"

#include "Presentation/Classic/ClassicFigures.h"
#include "Presentation/Classic/ClassicWindows.h"
#include "Presentation/SpriteSubmission.h"
#include "Simulation/Classic/ClassicFlags.h"
#include "Simulation/Classic/ClassicLessons.h"
#include "Simulation/Classic/ClassicMixing.h"
#include "Simulation/Classic/ClassicPlayer.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Math/SingleFloat.h"

#include <cmath>

namespace Psypher::Presentation
{
	using namespace Simulation;

	namespace
	{
		using FPoint = std::array<float, 2>;

		constexpr uint32 RingView = 0x2F;
		constexpr int32 EmptyPlace = 0x3E2;
		/** The things lie so far about the middle, and the one before her an eighth of a round under the level. */
		constexpr float Radius = 100.0f, HalfRound = 180.0f, Chosen = 45.0f, Degree = 0.017453292f;
		constexpr float MiddleAcross = 0.3535535f, MiddleDown = 0.707107f;
		/** Past so much of the way up they lie behind her. */
		constexpr float BehindFrom = -0.707107f;
		constexpr float EmptySize = 0.5f;
		constexpr FSpriteColour Others{150, 150, 255, 255}, White{255, 255, 255, 255}, Barred{0x50, 0x50, 0x50, 255};
		constexpr std::array<float, 2> DraughtsAt{16.0f, 16.0f};

		/** The options: all lies before her; and all is as light as what is chosen. */
		constexpr int32 AllInFront = 0x1A2, AllLight = 0x1A3;
		constexpr int32 BagButton = ClassicWord::FirstButton + 8;

		constexpr int32 FirstBag = 0x230, OfEachBag = 4;
		constexpr float BagsOver = 268.0f, BagSize = 0.53f, OpenBagSize = 0.7f, BagsApart = 36.342857f, ButtonWide = 64.0f, ButtonBack = 16.0f;
		constexpr float BagShines = 0.3f;

		/** The mixing's two figures, each two letters ending so far from its place, to the right and to the left; the first is a mix's
		 * letter where it tells one. */
		constexpr uint32 FiguresView = 0x31;
		constexpr std::array<float, 2> FiguresEnd{106.0f, 53.0f}, FiguresEndLeft{-90.0f, -37.0f};
		constexpr float FigureWide = 16.0f;

		constexpr uint32 ShinesFor = 64;
		constexpr float MostShine = 127.0f;

		/** What is said of an empty place: which button opens the bag. */
		int32 SaysEmpty(int32 Button)
		{
			switch (Button)
			{
				case 8:
				case 9: return 0x816;
				case 0xB: return 0x817;
				case 0xC: return 0x818;
				default: return 0x815;
			}
		}
	}

	FClassicRingView::FClassicRingView(const FClassicPen& InPen, const FClassicArt& InThings, const FClassicFlags& InFlags)
		: Pen(InPen), Things(InThings), Flags(InFlags), Turns{InPen.Sprite("BUTTON07_2", RingView), InPen.Sprite("BUTTON08_2", RingView)}
	{
	}

	float FClassicRingView::Shines() const
	{
		return static_cast<float>(Clock < ShinesFor / 2 ? Clock : ShinesFor - Clock) / static_cast<float>(ShinesFor / 2);
	}

	void FClassicRingView::Step(const FClassicWorld& World, const FClassicPlayer& Her, float Zoom, FClassicWindows& Windows)
	{
		Clock = (Clock + 1) % ShinesFor;
		const FClassicItemRing& Ring = Her.Ring();
		if (Ring.IsShut() || Ring.MakesWay()) { return; }
		// Paying, it turns her purse.
		const bool bPays = Ring.Mode() == FClassicItemRing::EMode::Pays;
		const FClassicCarried* Before = (bPays ? Her.Purse.Places() : Her.Bags.Now()).InHand();
		if (Before == nullptr && bPays) { return; }
		if (Before == nullptr) { return Windows.Hint(SaysEmpty(Flags.Word(BagButton))); }
		if (!Ring.IsOpen() || Ring.Turned() != 0) { return; }
		// What is chosen lies right at her hand.
		const auto [Ahead, Down] = Her.RingFrom();
		const FClassicItemRecord& Is = *FindClassicItem(Before->Item);
		Windows.Name(Is.Name, {(World.Around(Her.Place[0]) - World.View[0] - World.PictureAside + Her.Side * Ahead) * Zoom, (Her.Place[1] - World.View[1] + Down) * Zoom});
		Windows.Hint(Is.Tells);
	}

	void DrawClassicThing(FDisplayList& List, FClassicPicture& Picture, const FClassicArt& Things, int32 Drawing, const FPoint& At, float Size, uint32 View)
	{
		if (Drawing < 0) { return; }
		if (Picture.Sprite.Set == nullptr) { Picture.Use(Things); }
		Picture.Change(Drawing);
		Picture.Sprite.Matrix = FMatrix44::Identity();
		Picture.Sprite.Matrix.Rows[0][0] = Picture.Sprite.Matrix.Rows[1][1] = Size;
		Picture.Sprite.Matrix.Rows[3] = {At[0], At[1], 0.0f, 1.0f};
		Picture.Sprite.DisplayList = static_cast<uint8>(View);
		Picture.Pose(false);
		QueueSpriteDraws(List, Picture.Sprite, Picture.Look, Picture.Picture);
	}

	void DrawClassicStack(FDisplayList& List, const FClassicPen& Pen, int32 HowMany, const FPoint& At, float Size, uint32 View)
	{
		constexpr FPoint StackAt{0.0f, -28.0f};
		constexpr float StackSize = 0.7f;
		if (HowMany < 2) { return; }
		FClassicFigures Told(Pen, View, {At[0] + StackAt[0] * Size, At[1] + StackAt[1] * Size}, Size * StackSize);
		Told.Set(ClassicNumberText("*%d", HowMany));
		Told.Draw(List);
	}

	void FClassicRingView::DrawBags(FDisplayList& List, const FClassicBags& Hers, const FPoint& Her, float Size)
	{
		const float Y = Her[1] - BagsOver * Size;
		const std::size_t Count = Hers.Count();
		float X = Her[0] - (static_cast<float>(Count * 48) / OpenBagSize * BagSize + ButtonWide) * 0.5f;
		const auto Button = [&](FSprite& Sprite, float At)
		{
			Sprite.Matrix.Rows[3] = {At, Y, 0.0f, 1.0f};
			Pen.Draw(List, Sprite);
		};
		Button(Turns[0], X);
		X += ButtonWide;
		for (std::size_t Index = 0; Index < Count; ++Index, X += BagsApart)
		{
			FClassicPicture& Bag = Bags[Index];
			const bool bOpen = Index == Hers.Opened();
			const int32 Shut = FirstBag + OfEachBag * Hers.All()[Index].Kind(), Opened = Shut + 1, Shuts = Shut + 2;
			const bool bShuts = Bag.Sprite.Animation == Opened || (Bag.Sprite.Animation == Shuts && !Bag.Over());
			Bag.Look.FogSwitch = bOpen ? 1 : 0;
			Bag.Look.FogAmount = static_cast<uint8>(TruncateToInt32(Shines() * BagShines * 255.0f));
			DrawClassicThing(List, Bag, Things, bOpen ? Opened : bShuts ? Shuts : Shut, {X, Y}, bOpen ? OpenBagSize : BagSize, RingView);
		}
		Button(Turns[1], X - ButtonBack);
	}

	void FClassicRingView::DrawMixing(FDisplayList& List, const FClassicMixing& Mixing)
	{
		if (Mixing.IsGone()) { return; }
		const FPoint& At = Mixing.Place();
		const auto DrawPicture = [&](const FClassicPicture& Picture)
		{
			FClassicPicture Shown = Picture;
			Shown.Sprite.Matrix.Rows[3] = {At[0], At[1], 0.0f, 1.0f};
			Shown.Sprite.Pose();
			QueueSpriteDraws(List, Shown.Sprite, Shown.Look, Shown.Picture);
		};
		const FClassicMixing::FPictures& Pictures = Mixing.Pictures();
		DrawPicture(Pictures.Frame);
		for (const std::optional<FClassicPicture>* Each : {&Pictures.Holding, &Pictures.Telling, &Pictures.Mixing})
		{
			if (*Each) { DrawPicture(**Each); }
		}
		for (std::size_t Which = 0; Which < Mixed.size(); ++Which)
		{
			const std::optional<FClassicMixing::FHeld>& Held = Mixing.Holds()[Which];
			if (!Held || Held->bMixed) { continue; }
			const FPoint Stands{At[0] + (Which == 0 ? FClassicMixing::FirstAt(Mixing.IsLeft()) : 0.0f) + Held->Off, At[1]};
			DrawClassicThing(List, Mixed[Which].Thing, Things, Held->What.Drawing(), Stands, 1.0f, RingView);
			DrawClassicThing(List, Mixed[Which].Tens, Things, Held->What.Tens(), Stands, 1.0f, RingView);
		}
		if (!Mixing.TellsFigures()) { return; }
		const std::array<float, 2>& Ends = Mixing.IsLeft() ? FiguresEndLeft : FiguresEnd;
		for (std::size_t Which = 0; Which < Ends.size(); ++Which)
		{
			const int32 Told = Mixing.Figures()[Which];
			if (Told < 0) { continue; }
			// Two figures of the last two: a nought before the last is blank only where there are no more.
			const std::string Text = Which == 0 && Mixing.TellsLetter() ? std::string{' ', static_cast<char>('A' + Told)}
				: ClassicNumberText(Told < 100 ? "%2d" : "%02d", Told % 100);
			FClassicFigures Figure(Pen, FiguresView, {At[0] + Ends[Which] - FigureWide, At[1]}, 1.0f);
			Figure.Set(Text);
			Figure.Draw(List);
		}
	}

	void FClassicRingView::Draw(FDisplayList& List, const FClassicWorld& World, const FClassicPlayer& Her)
	{
		const FClassicItemRing& Ring = Her.Ring();
		for (const FClassicMixing& Each : Ring.EarlierMixings()) { DrawMixing(List, Each); }
		if (const FClassicMixing* Mixing = Ring.Mixing()) { DrawMixing(List, *Mixing); }
		if (Ring.IsShut() || Ring.MakesWay()) { return; }
		const FMatrix44& Hers = List.Settings[Her.Layer].View;
		const FMatrix44 ToBehind = Invert(List.Settings[World.GroundLayer].View);
		const float Zoom = Hers.Rows[0][0];
		const FPoint At = TransformPoint(Hers, World.Around(Her.Place[0]), Her.Place[1]);
		// Paying, it shows her purse, and her bags are not shown over it.
		const bool bPays = Ring.Mode() == FClassicItemRing::EMode::Pays;
		if (!bPays) { DrawBags(List, Her.Bags, At, Zoom); }

		const FClassicBag& Bag = bPays ? Her.Purse.Places() : Her.Bags.Now();
		const auto [Ahead, Down] = Her.RingFrom();
		const float Wide = Radius * Zoom;
		const FPoint Middle{Her.Side * Zoom * Ahead + At[0] - Her.Side * Wide * MiddleAcross, Zoom * Down + At[1] + Wide * MiddleDown};
		const int32 Count = static_cast<int32>(Bag.Places()), Before = static_cast<int32>(Bag.Chosen());
		const float Turned = HalfRound * -2.0f / static_cast<float>(Count) * static_cast<float>(Ring.Turned()) / static_cast<float>(FClassicItemRing::TurnsFor);
		const bool bAllLight = Flags.Word(AllLight) != 0;
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const int32 Apart = static_cast<int32>(HalfRound) * 2 / Count;
			const float Angle = (Turned - Chosen - static_cast<float>((Index - Before) * Apart)) * Degree;
			const float Up = std::sin(Angle), Out = std::cos(Angle);
			FPoint Lies{Wide * (Out + Up * 0.5f) * Her.Side + Middle[0], Wide * Up + Middle[1]};
			const bool bBehind = Up < BehindFrom && Flags.Word(AllInFront) == 0;
			if (bBehind) { Lies = TransformPoint(ToBehind, Lies[0], Lies[1]); }
			const uint32 View = bBehind ? World.GroundLayer : RingView;

			FPlace& Place = Shown[static_cast<std::size_t>(Index)];
			const bool bBefore = Index == Before;
			const std::optional<FClassicCarried>& What = Bag.At(static_cast<std::size_t>(Index));
			// What a lesson bars does not shine, and while it bars things in the ring they are dim.
			const bool bBarred = What && World.Lessons != nullptr && World.Lessons->IsBarred(*What);
			Place.Thing.Look.FogSwitch = What && bBefore && !bBarred ? 1 : 0;
			Place.Thing.Look.FogBlend = static_cast<uint8>(TruncateToInt32(Shines() * MostShine));
			Place.Thing.Sprite.Colours[0] = bBarred && World.Lessons->BarsThings() ? Barred : !What || bBefore || bAllLight ? White : Others;
			if (!What)
			{
				DrawClassicThing(List, Place.Thing, Things, EmptyPlace, Lies, bBefore ? 1.0f : EmptySize, View);
				continue;
			}
			const float Size = bBehind ? 1.0f : Zoom;
			DrawClassicThing(List, Place.Thing, Things, What->Drawing(), Lies, Size, View);
			DrawClassicThing(List, Place.Tens, Things, What->Tens(), Lies, Size, View);
			if (const int32 Draughts = What->DraughtsTold(); Draughts != 0)
			{
				FClassicFigures Told(Pen, View, {Lies[0] + DraughtsAt[0], Lies[1] + DraughtsAt[1]}, Size);
				Told.Set(ClassicNumberText("%d", Draughts));
				Told.Draw(List);
			}
			DrawClassicStack(List, Pen, Bag.HowMany(static_cast<std::size_t>(Index)), Lies, Size, View);
		}
	}
}
