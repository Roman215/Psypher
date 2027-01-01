#include "Presentation/Classic/ClassicGauges.h"

#include "Presentation/Classic/ClassicLabels.h"
#include "Simulation/Classic/ClassicFoe.h"
#include "Simulation/Classic/ClassicPlayer.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Math/SingleFloat.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace Psypher::Presentation
{
	using namespace Simulation;

	namespace
	{
		constexpr std::array<std::string_view, 9> PartNames{"U_GAUGE_1_00", "GAUGE_1_00", "U_GAUGE_2_A_00", "GAUGE_4_A_00", "U_GAUGE_3_A_00", "GAUGE_2_00",
			"U_GAUGE_3_A_2_00", "GAUGE_3_1_00", "GAUGE_3_2_00"};
		constexpr std::string_view PowSpent = "U_GAUGE_3_A_R_00", PowHeld = "U_GAUGE_3_A_00", StoneFlash = "U_GAUGE_2_A_E_00";
		/** For the one who has shots: as there are any, none left, and what lies over them, not to be seen then. */
		constexpr std::string_view ShotsHeld = "U_GAUGE_3_B_1_00", ShotsSpent = "U_GAUGE_3_B_R_00", ShotsFront = "U_GAUGE_3_B_2_00";
		constexpr float Small = 0.6f, Middle = 0.75f;
		constexpr std::array<float, 2> LifeAt{-301.0f, -156.0f}, MostLifeAt{-256.0f, -156.0f}, AboutAt{245.0f, -133.0f};
		/** The last figure of a number stands there; one of two begins so much before it. */
		constexpr std::array<float, 2> HundredsAt{-359.0f, -133.0f}, LifeLevelAt{-319.0f, -173.0f}, StrengthLevelAt{-361.0f, -173.0f};
		constexpr float HundredsBefore = 12.0f, LevelBefore = 6.0f;
		/** Three figures have the room there is, as she has no more life in Classic; the four of Refined's share it. */
		constexpr int32 Thousand = 1000;
		constexpr float OfThousands = Small * 0.75f;
		constexpr int32 Hundred = 100, TwoFrom = 9, Ten = 10;
		constexpr int32 HurtShakes = 30, HurtBy = 2;
		/** With so little of her life left its number blinks, by these bits of its clock. */
		constexpr float Little = 0.1f;
		constexpr uint32 Blinks = 0x18, PowBlinks = 0x10, ShotsBlink = 8;

		constexpr FSpriteColour White{255, 255, 255, 255}, Yellow{255, 255, 12, 255}, Alarm{255, 100, 0, 255}, Red{255, 0, 0, 255};
		constexpr FSpriteColour LifeColour{231, 255, 91, 255}, PowColour{9, 166, 0, 255};
		constexpr FSpriteColour LifeLevelColour{237, 233, 146, 255}, StrengthLevelColour{148, 235, 231, 255};

		/** A bar's animation is as long as all of it is. */
		constexpr float BarLength = 100.0f;

		void SetBar(FSprite& Bar, float Share) { Bar.SetAnimation(Bar.Animation, std::clamp(Share, 0.0f, 1.0f) * BarLength, nullptr); }
		bool IsOver(const FSprite& Sprite) { return (Sprite.Flags & SpriteFlags::Marked) != 0 || Sprite.MainTrackTurnedBack(); }

		float ShareOf(int32 Part, int32 Whole) { return 0 < Whole ? static_cast<float>(std::max(Part, 0)) / static_cast<float>(Whole) : 0.0f; }

		struct FRowOf
		{
			EClassicAilment Which;
			std::string_view Ground;
			FSpriteColour Colour;
		};
		constexpr std::array<FRowOf, FClassicAilmentRows::Count> RowsOf{{
			{EClassicAilment::Dizzy, "MAD_A_00", {255, 200, 40, 255}}, {EClassicAilment::Flame, "MAD_B_00", {255, 50, 50, 255}},
			{EClassicAilment::Freeze, "MAD_C_00", {40, 160, 255, 255}}, {EClassicAilment::Poison, "MAD_D_00", {255, 50, 255, 255}},
			{EClassicAilment::Frog, "MAD_E_00", {100, 255, 50, 255}}}};
		constexpr std::array<std::string_view, 3> Degrees{"MAD_LV1_00", "MAD_LV2_00", "MAD_LV3_00"};
		constexpr std::string_view RowBar = "MAD_GAUGE_00";
		constexpr float RowDown = 24.0f, Slides = 0.9f, Arrives = 1.0f;

		constexpr std::string_view BossGround = "BOSS_GAUGE_1_00", BossBar = "BOSS_GAUGE_2_00";
		constexpr FSpriteColour BossColour{255, 150, 0, 255};

		constexpr std::array<float, 2> ChainAt{-358.0f, 62.0f};
		constexpr int32 GlowsFor = 30, Shakes = 5, ShakesLong = 10, Hundreds = 100;
		constexpr float GlowLarger = 0.3f;
		constexpr FSpriteColour GlowOfTen{115, 255, 125, 255}, GlowOfHundred{255, 128, 128, 255};

		constexpr float GaugeWidth = 32.0f, GaugeHeight = 4.0f, PowUp = 8.0f;
		using FColour = std::array<uint8, 4>;
		constexpr FColour Left{0, 255, 0, 255}, LeftOfTwo{231, 255, 91, 255}, Lost{160, 0, 0, 255}, Pow{9, 166, 0, 255}, PowLost{9, 80, 0, 255},
			Line{0, 0, 0, 255};

		void QueueGauge(FDisplayList& List, uint32 View, float X, float Y, float Share, const FColour& Is, const FColour& Under, uint8 Opacity)
		{
			const float Ends = X + GaugeWidth, Until = X + std::trunc(GaugeWidth * std::clamp(Share, 0.0f, 1.0f)), Foot = Y + GaugeHeight;
			const auto Corner = [Opacity](float AtX, float AtY, const FColour& Colour)
			{
				return FShapeVertex{{AtX, AtY, 0.0f}, {Colour[0], Colour[1], Colour[2], static_cast<uint8>(Colour[3] * Opacity / 255)}, {}};
			};
			const std::array<FShapeVertex, 8> Bars{Corner(Until, Y, Under), Corner(Ends, Y, Under), Corner(Ends, Foot, Under), Corner(Until, Foot, Under),
				Corner(X, Y, Is), Corner(Until, Y, Is), Corner(Until, Foot, Is), Corner(X, Foot, Is)};
			const std::array<FShapeVertex, 5> Round{Corner(X, Y, Line), Corner(Ends, Y, Line), Corner(Ends, Foot, Line), Corner(X, Foot, Line), Corner(X, Y, Line)};
			FShapeDrawItem Item;
			Item.Kind = static_cast<uint32>(EShapeKind::Quads);
			Item.Vertices = Bars;
			List.Queue(View, 0, 0, Item);
			Item.Kind = static_cast<uint32>(EShapeKind::LineStrip);
			Item.Vertices = Round;
			List.Queue(View, 0, 0, Item);
		}
	}

	FClassicStanding FClassicStanding::Of(const FClassicPlayer& Her)
	{
		const FClassicPlayer::FPowLeft Has = Her.PowToShow();
		return {.Life = std::max(Her.Life(), 0), .MostLife = Her.MostLife(), .Stone = Her.Stock() / Hundred, .StoneShare = ShareOf(Her.Stock() % Hundred, Hundred),
			.LifeLevel = Her.LifeLevel() + 1, .StrengthLevel = Her.StrengthLevel() + 1, .LifeLevelShare = Her.ShareOfLevel(true),
			.StrengthLevelShare = Her.ShareOfLevel(false), .PowShare = ShareOf(Has.Left, Has.Most), .bPowSpent = Has.bSpent, .bHasShots = Her.HasShots(),
			.bLetsGo = Has.bLetsGo};
	}

	FClassicHerGauge::FClassicHerGauge(const FClassicPen& InPen, const FClassicPen& InPenOfAbout)
		: Pen(InPen)
		, Figures{FClassicFigures(InPen, ClassicViews::Gauge, LifeAt, Small), FClassicFigures(InPen, ClassicViews::Gauge, MostLifeAt, Small),
			FClassicFigures(InPen, ClassicViews::Gauge, HundredsAt, Middle), FClassicFigures(InPen, ClassicViews::Gauge, LifeLevelAt, Middle),
			FClassicFigures(InPen, ClassicViews::Gauge, StrengthLevelAt, Middle), FClassicFigures(InPenOfAbout, ClassicViews::Gauge, AboutAt, Middle)}
	{
		static_assert(PartNames.size() == PartCount);
		for (std::size_t Part = 0; Part < PartCount; ++Part) { Parts[Part] = Pen.Sprite(PartNames[Part], ClassicViews::Gauge); }
		Parts[LifeBar].Colours[0] = LifeColour;
	}

	float FClassicHerGauge::FullOf(EPart Bar) const
	{
		const auto Found = std::ranges::find(Bars, Bar, &FBar::Part);
		return Found != Bars.end() ? Found->Share : 0.0f;
	}

	bool FClassicHerGauge::Step(const FClassicStanding& Her, uint32 Frame, FLibraryRand& Random)
	{
		const int32 LifeNow = Her.Life, Most = Her.MostLife, HundredsNow = Her.Stone;
		const auto Tell = [this](EFigures Which, const char* Format, int32 Number, const FSpriteColour& Colour)
		{
			Figures[Which].Set(ClassicNumberText(Format, Number));
			Figures[Which].Tint(Colour);
		};
		const bool bBlinks = (Clock & Blinks) == Blinks, bLittle = static_cast<float>(LifeNow) <= static_cast<float>(Most) * Little;
		Tell(Life, "%3d", LifeNow, LifeNow == 0 ? Alarm : !bLittle ? Yellow : bBlinks ? White : Alarm);
		Tell(MostLife, "%3d", Most, LifeNow == 0 ? Alarm : Yellow);
		for (const EFigures Which : {Life, MostLife}) { Figures[Which].Resize(Thousand <= Most ? OfThousands : Small); }
		if (Before && LifeNow < (*Before)[0]) { Figures[Life].Shake(HurtShakes, HurtBy); }
		++Clock;

		const bool bTwo = TwoFrom <= HundredsNow;
		Figures[Hundreds].MoveTo({HundredsAt[0] - (bTwo ? HundredsBefore : 0.0f), HundredsAt[1]});
		Tell(Hundreds, bTwo ? "%2d" : "%1d", HundredsNow, White);
		const bool bMore = Before && (*Before)[1] < HundredsNow;
		if (bMore) { Flash = Pen.Sprite(StoneFlash, ClassicViews::Gauge); }
		else if (Flash && IsOver(*Flash)) { Flash.reset(); }

		const auto TellLevel = [&](EFigures Which, const std::array<float, 2>& At, int32 Level, const FSpriteColour& Colour)
		{
			Figures[Which].MoveTo({At[0] - (Ten <= Level ? LevelBefore : 0.0f), At[1]});
			Tell(Which, "%d", Level, Colour);
		};
		TellLevel(LifeLevel, LifeLevelAt, Her.LifeLevel, LifeLevelColour);
		TellLevel(StrengthLevel, StrengthLevelAt, Her.StrengthLevel, StrengthLevelColour);
		if (Her.Phozons) { Figures[About].Set(ClassicNumberText("Phozon %2d", *Her.Phozons)); }
		else { Figures[About].Clear(); }

		const auto Fill = [this](EPart Part, float Share) { std::ranges::find(Bars, Part, &FBar::Part)->Share = Share; };
		Fill(LifeBar, ShareOf(LifeNow, Most));
		Fill(StoneBar, Her.StoneShare);
		Fill(PowBar, Her.PowShare);
		Fill(LifeLevelBar, Her.LifeLevelShare);
		Fill(StrengthLevelBar, Her.StrengthLevelShare);
		if (Her.bHasShots)
		{
			Parts[PowBar].Colours[0] = Her.bLetsGo && (Frame & ShotsBlink) == 0 ? White : PowColour;
			FClassicPen::Change(Parts[PowFrame], Her.bPowSpent ? ShotsSpent : ShotsHeld);
			FClassicPen::Change(Parts[PowFront], ShotsFront);
			bNoFront = Her.bPowSpent;
		}
		else
		{
			Parts[PowBar].Colours[0] = !Her.bPowSpent ? PowColour : (Frame & PowBlinks) != 0 ? Red : White;
			FClassicPen::Change(Parts[PowFrame], Her.bPowSpent ? PowSpent : PowHeld);
		}

		for (FClassicFigures& Each : Figures) { Each.Step(Random); }
		Before = {LifeNow, HundredsNow};
		return bMore;
	}

	void FClassicHerGauge::Draw(FDisplayList& List)
	{
		for (const FBar& Bar : Bars) { SetBar(Parts[Bar.Part], Bar.Share); }
		for (FSprite& Part : Parts)
		{
			if (&Part != &Parts[PowFront] || !bNoFront) { Pen.Draw(List, Part); }
		}
		for (FClassicFigures& Each : Figures) { Each.Draw(List); }
		if (Flash) { Pen.Draw(List, *Flash); }
	}

	FClassicAilmentRows::FClassicAilmentRows(const FClassicPen& InPen) : Pen(InPen)
	{
		for (std::size_t Row = 0; Row < Count; ++Row)
		{
			Rows[Row].Ground = Pen.Sprite(RowsOf[Row].Ground, ClassicViews::Cockpit);
			Rows[Row].Degree = Pen.Sprite(Degrees[0], ClassicViews::Cockpit);
			Rows[Row].Bar = Pen.Sprite(RowBar, ClassicViews::Cockpit);
			Rows[Row].Bar.Colours[0] = RowsOf[Row].Colour;
		}
	}

	std::array<FClassicAilmentRows::FShown, FClassicAilmentRows::Count> FClassicAilmentRows::Of(const FClassicCharacter& Her)
	{
		std::array<FShown, Count> Upon;
		for (std::size_t Each = 0; Each < Count; ++Each) { Upon[Each] = {Her.Ailment(RowsOf[Each].Which), Her.LeftOf(RowsOf[Each].Which)}; }
		return Upon;
	}

	void FClassicAilmentRows::Step(const std::array<FShown, Count>& Upon)
	{
		for (std::size_t Each = 0; Each < Count; ++Each)
		{
			FRow& Row = Rows[Each];
			const int32 Degree = Upon[Each].Degree;
			if (0 < Degree)
			{
				FClassicPen::Change(Row.Degree, Degrees[std::min(static_cast<std::size_t>(Degree), Degrees.size()) - 1]);
				Row.Share = Upon[Each].Share;
			}
			const float To = 0 < Degree ? 0.0f : Away;
			if (Row.X == To) { continue; }
			Row.X = Row.X * Slides + To * (1.0f - Slides);
			if (std::fabs(Row.X - To) < Arrives) { Row.X = To; }
		}
	}

	void FClassicAilmentRows::Draw(FDisplayList& List)
	{
		for (std::size_t Each = 0; Each < Count; ++Each)
		{
			FRow& Row = Rows[Each];
			if (!IsSeen(Each)) { continue; }
			SetBar(Row.Bar, Row.Share);
			for (FSprite* Part : {&Row.Ground, &Row.Degree, &Row.Bar})
			{
				Part->Matrix.Rows[3] = {Row.X, RowDown * static_cast<float>(Each), 0.0f, 1.0f};
				Pen.Draw(List, *Part);
			}
		}
	}

	FClassicBossGauge::FClassicBossGauge(const FClassicPen& InPen) : Pen(InPen), Ground(InPen.Sprite(BossGround, ClassicViews::Cockpit))
	{
		for (FPlace& Each : Places)
		{
			Each.Bar = Pen.Sprite(BossBar, ClassicViews::Cockpit);
			Each.Bar.Colours[0] = BossColour;
		}
	}

	void FClassicBossGauge::Add(const FClassicFoe& Of, std::optional<std::size_t> Place)
	{
		if (!Place)
		{
			if (std::ranges::any_of(Places, [&Of](const FPlace& Each) { return !Each.There.expired() && Each.Who == &Of; })) { return; }
			const auto Free = std::ranges::find_if(Places, [](const FPlace& Each) { return Each.There.expired(); });
			if (Free == Places.end()) { return; }
			Place = static_cast<std::size_t>(Free - Places.begin());
		}
		FPlace& Into = Places[*Place];
		Into.There = Of.Presence();
		Into.Who = &Of;
		Into.Most = Of.MostLife();
	}

	std::optional<int32> FClassicBossGauge::Length(std::size_t Place) const
	{
		if (Places[Place].There.expired()) { return std::nullopt; }
		int32 Most = 0, Lives = 0;
		for (std::size_t Each = 0; Each < Count; ++Each)
		{
			Most += Places[Each].Most;
			if (Each <= Place && !Places[Each].There.expired()) { Lives += Places[Each].Who->Life(); }
		}
		return Most == 0 ? 0 : std::min(Lives * Whole / Most, Whole);
	}

	bool FClassicBossGauge::IsUp() const
	{
		return std::ranges::any_of(Places, [](const FPlace& Each) { return !Each.There.expired(); });
	}

	FClassicBossGauge::FLives FClassicBossGauge::Lives() const
	{
		FLives Made;
		std::ranges::transform(Places, Made.begin(), [](const FPlace& Each) { return FLife{Each.There.expired() ? 0 : Each.Who->Life(), Each.Most}; });
		return Made;
	}

	void FClassicBossGauge::DrawBar(FDisplayList& List, std::size_t Place, int32 Long)
	{
		FSprite& Bar = Places[Place].Bar;
		Bar.SetAnimation(Bar.Animation, static_cast<float>(Long), nullptr);
		Pen.Draw(List, Bar);
	}

	void FClassicBossGauge::Draw(FDisplayList& List)
	{
		if (!IsUp()) { return; }
		Pen.Draw(List, Ground);
		// The longest first, so that the end of each is seen on it.
		for (std::size_t Place = Count; Place-- != 0;)
		{
			if (const std::optional<int32> Long = Length(Place)) { DrawBar(List, Place, *Long); }
		}
	}

	void FClassicBossGauge::Draw(FDisplayList& List, const FLives& Of)
	{
		int32 Most = 0, Lives = 0;
		for (const FLife& Each : Of)
		{
			Most += Each.Most;
			Lives += Each.Left;
		}
		if (Most == 0) { return; }
		Pen.Draw(List, Ground);
		for (std::size_t Place = Count; Place-- != 0;)
		{
			if (Of[Place].Most != 0) { DrawBar(List, Place, static_cast<int32>(std::min(static_cast<int64>(Lives) * Whole / Most, static_cast<int64>(Whole)))); }
			Lives -= Of[Place].Left;
		}
	}

	FClassicChainLine::FClassicChainLine(const FClassicPen& InPen, const FClassicLabels& InLabels)
		: Labels(InLabels), Figures(InPen, ClassicViews::Cockpit, ChainAt, 1.0f)
	{
	}

	void FClassicChainLine::Break()
	{
		if (!Chain.Break()) { return; }
		Glows = 0;
		Figures.Set(Labels.ChainBreak);
		Figures.Shake(ShakesLong, 2);
	}

	bool FClassicChainLine::Step(FLibraryRand& Random)
	{
		const FClassicChain::ETells Tells = Chain.Step(Random);
		if (Tells == FClassicChain::ETells::TooFew) { Figures.Clear(); }
		else if (Tells != FClassicChain::ETells::Nothing) { Tell(Chain.Told()); }
		Settle(Chain.Opacity(), Random);
		return Tells == FClassicChain::ETells::Ten;
	}

	void FClassicChainLine::Follow(int32 Told, float Opacity, FLibraryRand& Random)
	{
		constexpr int32 ToldFrom = 2;
		if (std::exchange(Followed, Told) != Told)
		{
			if (Told < ToldFrom) { Figures.Clear(); }
			else { Tell(Told); }
		}
		Settle(Opacity, Random);
	}

	void FClassicChainLine::Tell(int32 Blows)
	{
		const bool bTen = Blows % Ten == 0;
		Figures.Set(ClassicNumberText(Labels.Chain, Blows));
		Figures.Shake(bTen ? ShakesLong : Shakes, bTen ? 2 : 1);
		if (bTen)
		{
			Glows = GlowsFor;
			Glow = Blows % Hundreds == 0 ? GlowOfHundred : GlowOfTen;
		}
	}

	void FClassicChainLine::Settle(float Opacity, FLibraryRand& Random)
	{
		if (0 < Glows) { --Glows; }
		const float Share = static_cast<float>(Glows) / static_cast<float>(GlowsFor);
		const auto Mixed = [Share](uint8 Of) { return static_cast<uint8>(TruncateToInt32((1.0f - Share) * 255.0f + Share * static_cast<float>(Of))); };
		Figures.Tint({Mixed(Glow.R), Mixed(Glow.G), Mixed(Glow.B), static_cast<uint8>(TruncateToInt32(Opacity * 255.0f))});
		Figures.Resize(1.0f + GlowLarger * Share);
		Figures.Step(Random);
	}

	void DrawClassicLifeGauge(FDisplayList& List, uint32 View, const std::array<float, 2>& Feet, float Life, std::optional<float> Power, bool bTwo, uint8 Opacity)
	{
		const float X = Feet[0] - GaugeWidth * 0.5f;
		QueueGauge(List, View, X, Feet[1], Life, bTwo ? LeftOfTwo : Left, Lost, Opacity);
		if (Power) { QueueGauge(List, View, X, Feet[1] - PowUp, *Power, Pow, PowLost, Opacity); }
	}

	void DrawClassicLifeGauges(FDisplayList& List, const FClassicWorld& World, const FClassicPlayer* Her, bool bTwo)
	{
		for (const auto& Actor : World.Actors())
		{
			const FClassicCharacter* const Of = Actor->AsCharacter();
			if (Of == nullptr || !Of->Picture.bShown || Of->bGone || Of->IsGripped() || !Of->ShowsLife()) { continue; }
			DrawClassicLifeGauge(List, ClassicViews::Bodies, Of->Place, ShareOf(Of->Life(), Of->MostLife()),
				bTwo && Of == Her ? std::optional(Her->Pow() / FClassicPlayer::MostPow) : std::nullopt, bTwo);
		}
	}
}
