#include "Presentation/Interface/SmallMap.h"

#include "Games/RefinedSpriteResource.h"
#include "Presentation/Interface/MapWindow.h"
#include "Presentation/ViewDraw.h"
#include "Simulation/Enemies/Penitent.h"
#include "Simulation/Enemies/KingOoze.h"
#include "Simulation/Enemies/StageEncounter.h"
#include "Simulation/Math/EasedProgress.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Objects/StageExits.h"
#include "Simulation/Player/RefinedPlayer.h"
#include "Simulation/Props/Butterfly.h"
#include "Simulation/RoundMemory.h"

#include <algorithm>
#include <cstdio>

namespace Psypher::Presentation
{
	namespace
	{
		constexpr int32 MapView = 47;
		/** The interface's texture that softens its edges, and how much of the map shows. */
		constexpr int32 Edge = 2;
		constexpr float MapOpacity = 192.0f;
		/** Between battles the place she stands at is drawn to the left of the window's middle. */
		constexpr float LeftOfMiddle = -25.0f;
		/** A window is never so small that the map in it would vanish. */
		constexpr float LeastScale = 0.1f;

		/** The map's pieces for a foe and for a boss, the most that are marked, and the arrow she is. */
		constexpr int32 FoeIcon = 0x38, BossIcon = 0x39;
		constexpr std::size_t MostFoes = 32;
		constexpr int32 ArrowPicture = 0x256;
		constexpr float ArrowScale = 1.2f;

		/** The best grade's piece (the others' before it) and gauge (the others' after it); the plate the time is on. */
		constexpr int32 BestGradeIcon = 0x27, BestGradeGauge = 600, PlatePicture = 688;
		constexpr uint32 Grades = 5;
		/** The gauge's size on a great battle's stage and on a boss's. */
		constexpr float GreatScale = 1.25f, BossScale = 1.5f;
		constexpr float NearingShare = 0.1f, NearingMost = 10.0f, NearingLeast = 0.1f;
		constexpr std::array<float, 2> TimePlace{-32.0f, 80.0f};
		constexpr uint32 FramesPerSecond = 60, SecondsPerMinute = 60;
		/** The last of the five books' rounds, where only the Last Dragon's battle is the stage's. */
		constexpr int32 LastRound = 10;

		namespace Parameter
		{
			constexpr std::size_t Width = 6344, Height = 6345, Scale = 6346, ScoreShown = 6351, PlateAcross = 6352,
				PlateDown = 6353, PlateBelow = 6354;
		}

		struct FRectangle
		{
			float Left, Top, Right, Bottom;
		};
		FRectangle About(const std::array<float, 2>& Place, float Width, float Height)
		{
			return {Place[0] - Width * 0.5f, Place[1] - Height * 0.5f, Place[0] + Width * 0.5f, Place[1] + Height * 0.5f};
		}
	}

	FSmallMap::FSmallMap(const FInterfaceArtwork& InArtwork)
		: Artwork(InArtwork), Arrow(InArtwork, ArrowPicture), GradeGauge(InArtwork, -1), TimePlate(InArtwork, PlatePicture),
		Time(InArtwork, EGameFont::A)
	{
		for (FWidget* Part : {static_cast<FWidget*>(&Arrow), static_cast<FWidget*>(&GradeGauge), static_cast<FWidget*>(&TimePlate),
			static_cast<FWidget*>(&Time)})
		{
			Part->View = MapView;
		}
		Arrow.SetScale(ArrowScale);
	}

	void FSmallMap::SetRound(FRoundMapView* Round)
	{
		Map = Round;
		Known.reset();
		bDrawn = false;
	}

	void FSmallMap::Follow(const FCockpitFrame& Frame)
	{
		const FRefinedObjects& Objects = Frame.Objects;
		const bool bShown = ShownByPlay(Frame) && !Objects.Settings.Options.bNoSmallMap;
		FTimedWidget::Follow(bShown);
		bDrawn = Map != nullptr && Objects.Exits != nullptr && !Objects.Lessons.HidesSmallMap()
			&& Frame.Screens.Map.Use() == FRoundMapScreen::EUse::None && !Frame.Screens.CheckPoints.Up();
		if (!bDrawn)
		{
			return;
		}
		// Its marks are made anew as she comes to a stage, as a battle is won and as she takes an item.
		FKnown Now{Map->Current(), Map->Drawn().Memory.WonBattles(), 0};
		for (const FInventoryItem& Each : Frame.Player.Inventory.Items())
		{
			Now.Carried = Now.Carried * 31 + static_cast<uint32>(Each.Item) * 7 + static_cast<uint32>(Each.Count);
		}
		if (Known != Now)
		{
			Known = Now;
			Map->Refresh(Frame.Player);
		}

		const FRefinedParameters& Parameters = Objects.Parameters();
		Size = {Parameters.Float(Parameter::Width), Parameters.Float(Parameter::Height)};
		Magnified = std::max(Parameters.Float(Parameter::Scale), LeastScale);
		ScoreShown = Parameters.Float(Parameter::ScoreShown);
		FollowScore(Frame);
		const FArrangementEncounter* Battle = Objects.Encounter != nullptr ? &Objects.Encounter->State() : nullptr;
		const bool bFights = bScored || (Battle != nullptr && Battle->Step != 0
			&& (Objects.Exits->Number != LastRound || Battle->AgainstLastDragon()));
		const std::array<float, 2>& Place = Frame.Player.Body.Motion.Position;
		Middle = bFights ? Map->StageFields().Pos : Map->PlaceOf(Place);
		Aside = bFights ? 0.0f : LeftOfMiddle;
		bAlone = Objects.BattleDelayed && Battle != nullptr && Battle->HoldsDoors();
		Foes.clear();
		if (bAlone)
		{
			MarkFoes(Objects);
		}
		Arrow.Position = Map->PlaceOf(Place);
		Arrow.Turn = Map->HeadingOf(Place, Frame.Player.Facing());
	}

	void FSmallMap::MarkFoes(const FRefinedObjects& Objects)
	{
		constexpr FItemColour ButterflyTint{120, 255, 120, 255}, PenitentTint{0, 180, 0, 255}, FoeTint{255, 120, 120, 255};
		for (const FRefinedObject* Body : Objects.Objects())
		{
			const bool bButterfly = Body->ObjectType == FButterfly::Type, bPenitent = Body->ObjectType == FPenitent::Type;
			if (Body->HitPoints == 0 || Foes.size() == MostFoes || !(Body->IsEnemy() || bButterfly || bPenitent))
			{
				continue;
			}
			if (!bButterfly && !bPenitent)
			{
				const FActorSpawnProperties* Class = RefinedActorSpawnProperties(Body->ObjectType, Body->Variant);
				if (Body->Group != 0 || Body->OutOfSight() || Class == nullptr
					|| !(Class->bTold || Body->ObjectType == FKingOoze::Type))
				{
					continue;
				}
			}
			const std::array<float, 2>& Place = Body->Body.Motion.Position;
			Foes.push_back({{Body->BossRank() != EBossRank::None ? BossIcon : FoeIcon, Map->PlaceOf(Place),
				Map->HeadingOf(Place, Body->Facing())}, bButterfly ? ButterflyTint : bPenitent ? PenitentTint : FoeTint});
		}
	}

	void FSmallMap::FollowScore(const FCockpitFrame& Frame)
	{
		const FStageEncounter* Encounter = Frame.Objects.Encounter;
		const std::span<const uint32> Asked = Encounter != nullptr ? Encounter->ScoresAsked() : std::span<const uint32>();
		const bool bShows = Encounter != nullptr && Encounter->ShowsScore() && Asked.size() == Grades - 1;
		if (!bShows)
		{
			bScored = false;
			return;
		}
		if (!std::exchange(bScored, true))
		{
			Score = 0.0f;
		}
		Simulation::StepToward(Score, static_cast<float>(Encounter->RunningScore()), NearingShare, NearingMost, NearingLeast);
		Grade = FEncounterScore::GradeOf(Asked.first<Grades - 1>(), static_cast<uint32>(Score));
		GradeGauge.Change(BestGradeGauge + static_cast<int32>(Grade));
		// The best grade goes on as far as it is from the next; the last begins at nothing.
		const auto At = [&Asked](std::size_t Which) { return static_cast<float>(Asked[Which]); };
		const float From = Grade + 1 == Grades ? 0.0f : At(Grade);
		const float To = Grade == 0 ? At(0) * 2.0f - At(1) : At(Grade - 1);
		if (From != To)
		{
			GradeGauge.StandAtTime(std::clamp((Score - From) / (To - From) * 100.0f, 0.0f, 100.0f));
		}
		constexpr int32 Great = 1, Boss = 2;
		const int32 Kind = Map->StageFields().StageBattle;
		GradeGauge.SetScale(Kind == Great ? GreatScale : Kind == Boss ? BossScale : 1.0f);
		const std::array<float, 2>& Place = Map->StageFields().Pos;
		GradeGauge.Position = Place;

		const FRefinedParameters& Parameters = Frame.Objects.Parameters();
		TimeLeft = Encounter->TimeLeft();
		char Told[16];
		const uint32 Seconds = TimeLeft / FramesPerSecond;
		std::snprintf(Told, sizeof(Told), "%02u:%02u", Seconds / SecondsPerMinute, Seconds % SecondsPerMinute);
		if (Time.Text() != Told)
		{
			Time.SetText(Told);
		}
		Time.Position = {Place[0] + TimePlace[0], Place[1] + TimePlace[1]};
		TimePlate.Position = {Time.Position[0], Time.Position[1] + Parameters.Float(Parameter::PlateBelow)};
		TimePlate.Scale = {Parameters.Float(Parameter::PlateAcross), Parameters.Float(Parameter::PlateDown)};
	}

	void FSmallMap::DrawOwn(FDisplayList& List, const FPlaced& At)
	{
		if (!bDrawn)
		{
			return;
		}
		const std::array<float, 2> On{Position[0] + Aside, Position[1]};
		SetView(List.Settings[MapView], FMapWindow::Looks(Middle, On, Magnified));
		const FScreenMask Mask = FMapWindow{Position, {Size[0] * Magnified, Size[1] * Magnified}, Edge}.Mask(Artwork, List.Screen);
		// Cut to the window about the map's place, and (as the original has it) to another the size of it on the map about the
		// window's own place.
		const FRectangle First = About(On, Size[0] / Magnified, Size[1] / Magnified), Second = About(Middle, Size[0], Size[1]);
		const float Left = std::min(First.Left, Second.Left), Top = std::min(First.Top, Second.Top);
		List.Queue(MapView, 0, 0, FScissorItem{static_cast<uint32>(EScissorKind::Units), Left, Top,
			std::max(First.Right, Second.Right) - Left, std::max(First.Bottom, Second.Bottom) - Top});

		FRoundMapDrawSettings How;
		How.View = MapView;
		How.Dimmed = true;
		How.FocusedStage = bAlone ? static_cast<int32>(Map->Current()) : -1;
		How.Opacity = static_cast<uint8>(static_cast<float>(At.Colour[3]) / 255.0f * MapOpacity);
		How.Mask = Mask;
		Map->Queue(List, How);
		const FRoundMapSource& Source = Map->Drawn();
		FRoundIconStyle Style;
		Style.View = MapView;
		Style.TextureSet = Source.Picture;
		Style.Mask = Mask;
		for (const FFoe& Foe : Foes)
		{
			Style.Tint = Foe.Tint;
			Style.Tint.Alpha = How.Opacity;
			Source.Art.Queue(List, Foe.Icon, Style, How.Arithmetic);
		}
		Arrow.SetMask(Mask);
		Arrow.Colour.FadeAlphaTo(How.Opacity, 0);
		Arrow.Draw(List);
		List.Queue(MapView, 0, 0, FScissorItem{});
		if (bScored)
		{
			DrawScore(List, static_cast<uint8>(std::clamp(static_cast<float>(At.Colour[3]) * ScoreShown, 0.0f, 255.0f)));
		}
	}

	void FSmallMap::DrawScore(FDisplayList& List, uint8 Opacity)
	{
		FRoundIconStyle Style;
		Style.View = MapView;
		Style.TextureSet = Map->Drawn().Picture;
		Style.Tint.Alpha = Opacity;
		Map->Drawn().Art.Queue(List, {BestGradeIcon - static_cast<int32>(Grade), GradeGauge.Position, 0.0f}, Style,
			Simulation::EMultiplyAdd::Rounded);
		GradeGauge.Colour.FadeAlphaTo(Opacity, 0);
		GradeGauge.Draw(List);
		if (TimeLeft != 0)
		{
			for (FWidget* Part : {static_cast<FWidget*>(&TimePlate), static_cast<FWidget*>(&Time)})
			{
				Part->Colour.FadeAlphaTo(Opacity, 0);
				Part->Draw(List);
			}
		}
	}

	void FSmallMap::StepOwn()
	{
		FTimedWidget::StepOwn();
		Arrow.Step();
		if (bScored)
		{
			GradeGauge.Step();
			TimePlate.Step();
		}
	}
}
