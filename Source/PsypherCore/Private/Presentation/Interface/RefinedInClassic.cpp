#include "Presentation/Interface/RefinedInClassic.h"

#include "CockpitGauges.h"

#include "Presentation/Classic/ClassicLabels.h"
#include "Presentation/Interface/ItemRingView.h"
#include "Simulation/Interface/ChainCounter.h"
#include "Simulation/Interface/DamageNumbers.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"

#include <algorithm>

namespace Psypher::Presentation
{
	using namespace Simulation;

	namespace
	{
		/** Refined's view of the picture, the one its numbers rise in on the stage, and the still one over that. */
		constexpr uint32 PictureView = 49, NumbersView = 44, StillView = 45;
		constexpr FSpriteColour LostColour{255, 215, 180, 255}, MendedColour{128, 255, 215, 255};
		constexpr float RisesBy = 3.0f;

		/** Classic's rows by Refined's states: the frog is a change of hers there, and no state. */
		constexpr std::array<std::pair<FClassicAilmentRows::ERow, int32>, 4> Rows{{{FClassicAilmentRows::Dizzy, StatusNumber::Stun},
			{FClassicAilmentRows::Flame, StatusNumber::Burn}, {FClassicAilmentRows::Freeze, StatusNumber::Freeze},
			{FClassicAilmentRows::Poison, StatusNumber::Poison}}};
	}

	FClassicPen FRefinedInClassic::PenOf(const FInterfaceArtwork& Artwork) { return FClassicPen(Artwork.Letters, *Artwork.Classic, 0, {}); }

	FRefinedInClassic::FRefinedInClassic(const FInterfaceArtwork& Artwork)
		: AtLeft{PictureView}, AtMiddle{PictureView}, ChainAt{PictureView}, Pen(PenOf(Artwork)), Gauge(Pen.PlacedBy(AtLeft)), Ailments(Pen.PlacedBy(AtLeft))
		, Bosses(Pen.PlacedBy(AtMiddle)), Chain(Pen.PlacedBy(ChainAt), FClassicLabels::Of(Artwork.Language))
	{
	}

	bool FRefinedInClassic::HasRow(int32 State)
	{
		return std::ranges::any_of(Rows, [State](const auto& Row) { return Row.second == State; });
	}

	void FRefinedInClassic::Follow(const FCockpitFrame& Frame, const FStands& Stands)
	{
		bShown = !Stands.bAway;
		AtLeft.Off[0] = -Stands.Beside;
		AtLeft.Opacity = Stands.HerOpacity;

		const FHerStanding Her = FMainGauge::Of(Frame);
		const auto Share = [](float Has, float Most) { return 0.0f < Most ? Has / Most : 0.0f; };
		FClassicStanding Told{.Life = std::max(Her.HitPoints, 0), .MostLife = Her.MostHitPoints};
		// The stone tells the points she has, its bar how many of all she may hold; her one level is that of her life and of her strength.
		Told.Stone = static_cast<int32>(Her.PhozonPoints);
		Told.StoneShare = Share(Her.PhozonPoints, Her.MostPhozonPoints);
		Told.LifeLevel = Told.StrengthLevel = Her.Level;
		Told.LifeLevelShare = Told.StrengthLevelShare = Her.LevelShare;
		Told.PowShare = Share(Her.Power, Her.MostPower);
		Told.bPowSpent = 0.0f < Her.MostPower && Her.Power < 1.0f;
		(void)Gauge.Step(Told, Frame.Objects.FrameCount(), Random);

		const FStatesShown Upon = StatesUpon(Frame.Player);
		std::array<FClassicAilmentRows::FShown, FClassicAilmentRows::Count> Ails{};
		for (const auto& [Row, State] : Rows)
		{
			const FStateShown& Has = Upon[static_cast<std::size_t>(State)];
			Ails[Row] = {Has.Levels, Has.Share};
		}
		Ailments.Step(Ails);

		const FBossesShown Fought = BossesOf(Frame.Objects.Gauges());
		Lives = {};
		AtMiddle.Opacity = 0;
		for (std::size_t Each = 0; Each < Fought.size(); ++Each)
		{
			const FBossShown& Boss = Fought[Each];
			if (Boss.Colour[3] == 0) { continue; }
			AtMiddle.Opacity = std::max(AtMiddle.Opacity, Boss.Colour[3]);
			// One with a reserve has all of that to lose too.
			Lives[Each] = {std::max(Boss.Bar + (Boss.bMain ? Boss.Reserve : 0), 0), Boss.BarMost + (Boss.bMain ? Boss.ReserveMost : 0)};
		}
	}

	void FRefinedInClassic::FollowChain(const FChainCounter& Counter, float Beside)
	{
		ChainAt.Off[0] = -Beside;
		Chain.Follow(0.0f < Counter.Way() ? Counter.Strikes() : 0, static_cast<float>(Counter.Alpha()) / 255.0f, Random);
	}

	void FRefinedInClassic::FollowNumbers(const FDamageNumbers& Raised, const FInterfaceViews& Views, const std::function<float(float)>& NearerX)
	{
		for (const FDamageNumber& Number : Raised.All())
		{
			FNumber& Made = Numbers.emplace_back(FNumber{FClassicFigures(Pen, StillView, {}, 1.0f), Number.Place, Number.bOnScreen});
			if (Number.bOnScreen) { Made.Place = Views.Carry(Number.Place, NumbersView, StillView); }
			Made.Figures.Fit();
			Made.Figures.Say(ClassicNumberText("%d", std::max(Number.Value, -Number.Value)));
			Made.Figures.Tint(Number.Kind == FDamageNumber::EKind::Healed ? MendedColour : LostColour);
			Made.Figures.Go(FClassicFigures::EGoes::Up);
		}
		for (FNumber& Each : Numbers)
		{
			if (Each.bHeld) { continue; }
			const std::array<float, 2> At = Each.bOnScreen ? Each.Place : Views.Carry({NearerX(Each.Place[0]), Each.Place[1]}, NumbersView, StillView);
			Each.Figures.MoveTo({At[0], At[1] - RisesBy * static_cast<float>(Each.Clock++)});
			Each.Figures.Step(Random);
		}
		std::erase_if(Numbers, [](const FNumber& Each) { return Each.Figures.IsGone(); });
	}

	void FRefinedInClassic::Hold(bool bHold)
	{
		for (FNumber& Each : Numbers) { Each.bHeld = bHold; }
	}

	void FRefinedInClassic::DrawGauges(FDisplayList& List)
	{
		if (!bShown) { return; }
		Gauge.Draw(List);
		Ailments.Draw(List);
		if (AtMiddle.Opacity != 0) { Bosses.Draw(List, Lives); }
	}

	void FRefinedInClassic::DrawNumbers(FDisplayList& List)
	{
		for (FNumber& Each : Numbers)
		{
			if (!Each.bHeld) { Each.Figures.Draw(List); }
		}
	}
}
