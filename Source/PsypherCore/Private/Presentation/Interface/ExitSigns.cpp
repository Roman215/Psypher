#include "Presentation/Interface/ExitSigns.h"

#include "Simulation/Enemies/StageEncounter.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Objects/StageExits.h"
#include "Simulation/Player/RefinedPlayer.h"

#include "../../Simulation/Objects/StagePlaces.h"

#include <algorithm>
#include <cmath>

namespace Psypher::Presentation
{
	namespace
	{
		constexpr int32 SignView = 46;
		/** The arrow over a door, and toward each side of the stage, whose place is a step inside. */
		constexpr int32 DoorSign = 315, LeftSign = 316, RightSign = 317;
		constexpr float Inside = 120.0f, Above = 50.0f;
		constexpr int32 LightPicture = 217, CheckPointPicture = 218;
		constexpr int32 LightRank = 8, LightFrames = 30;
		constexpr std::array<uint8, 4> White{0xFF, 0xFF, 0xFF, 0xFF}, Unreached{0x50, 0x50, 0x50, 0xFF};
		/** How near she must come, and how long the arrow takes to show and to go. */
		constexpr float Near = 300.0f;
		constexpr int32 NearFrames = 10, FarFrames = 30;

		/** The arrow's tracks: one tells what waits, its hard form the next, then a star for each step of difficulty and
		 * the two digits of the foes' level. */
		namespace Track
		{
			constexpr int32 Battle = 1, GreatBattle = 3, FiveStars = 5, Rest = 7, FirstStar = 8, FirstDigit = 13, LastDigit = 14,
				Nothing = 15;
		}

		constexpr int32 MostStars = 5;

		bool HasSign(const FPortalFields& Portal, const FMapPortalFields& Door)
		{
			return Portal.PortalType != PortalKind::Pit && Portal.PortalType != PortalKind::Point && !Door.AppearOnly;
		}
	}

	FExitSigns::FExitSigns(const FInterfaceArtwork& InArtwork) : Artwork(InArtwork) {}

	void FExitSigns::SetLights(const FSpriteSheet& Effects) { Lights = Effects; }

	void FExitSigns::Enter()
	{
		Marks.clear();
		bMade = bDrawn = false;
	}

	FExitSigns::FTold FExitSigns::Tell(const FStageExit& Exit, const FInterfaceFrame& Frame) const
	{
		const FStageExits& Exits = *Frame.Objects.Exits;
		const FMapPortalFields& Door = *Exits.Door(Exit);
		FTold Told;
		Told.bOpen = Exits.Open(Exit);
		Told.bReached = Exits.Memory.HasCheckPoint(Exits.Player, Exits.Number, Door.CheckPointIndex);
		Told.Track = Track::Nothing;
		const FRoundStages::FStage* Behind = Exits.Behind(Exit);
		if (Behind == nullptr)
		{
			return Told;
		}
		const FMapStageFields& Map = *Behind->Fields;
		constexpr int32 Great = 1, Boss = 2, Rest = 3;
		if (Map.StageBattle == Rest)
		{
			Told.Track = Track::Rest;
			return Told;
		}
		const FCombatSettings& Settings = Frame.Objects.Settings;
		if (!Behind->IsBattle() || Exits.Memory.HasWon(Behind->Battle)
			|| (Map.StageBattle == Boss && Settings.BossRound != Exits.Number))
		{
			return Told;
		}
		Told.Stars = Map.Difficulty + 1;
		Told.Level = Map.LevelOffset + Settings.RoundLevel;
		Told.Track = Told.Stars == MostStars && Map.StageBattle != Boss ? Track::FiveStars
			: Told.Stars != MostStars && Map.StageBattle == Great ? Track::GreatBattle : Track::Battle;
		Told.Track += Frame.Player.Level() < Told.Level;
		return Told;
	}

	void FExitSigns::Make(FMark& Mark, const FStageExit& Exit, const FTold& Told, const FInterfaceFrame& Frame) const
	{
		const FStageExits& Exits = *Frame.Objects.Exits;
		const FMapPortalFields& Door = *Exits.Door(Exit);
		const FPortalFields& Portal = *Exit.Portal;
		const int32 Kind = Portal.PortalType;

		FSpriteWidget& Sign = Mark.Sign;
		float X = Portal.CheckPos[0] + (Kind == PortalKind::LeftEdge ? Inside : Kind == PortalKind::RightEdge ? -Inside : 0.0f);
		if (const FStageCameraLayout& Stage = Frame.Objects.Stage(); !Stage.Loop)
		{
			X = std::min(std::max(X, Stage.Bounds.Left + Inside), Stage.Bounds.Right - Inside);
		}
		Sign.Position = {X, Portal.CheckPos[1] - Above};
		Sign.View = SignView;
		Sign.Change(Kind == PortalKind::LeftEdge ? LeftSign : Kind == PortalKind::RightEdge ? RightSign : DoorSign);
		for (int32 Each = Track::Battle; Each <= Track::Nothing; ++Each)
		{
			Sign.ShowTrack(Each, Each == Told.Track || (Track::FirstStar <= Each && Each < Track::FirstStar + Told.Stars));
		}
		if (0 < Told.Level)
		{
			constexpr int32 Ten = 10;
			if (Ten <= Told.Level)
			{
				Sign.ShowTrack(Track::FirstDigit);
				Sign.SetTrackKey(Track::FirstDigit, Told.Level / Ten);
				Sign.PauseTrack(Track::FirstDigit);
			}
			Sign.ShowTrack(Track::LastDigit);
			Sign.SetTrackKey(Track::LastDigit, Told.Level % Ten);
			Sign.PauseTrack(Track::LastDigit);
		}

		Mark.bLit = Exits.Lit(Exit);
		if (Mark.bLit)
		{
			const bool bCheckPoint = Door.PortalDst == PortalLeads::CheckPoints;
			Mark.Light.Change(bCheckPoint ? CheckPointPicture : LightPicture);
			Mark.Light.Position = Portal.CheckPos;
			// It stands on the lane of the floor below it.
			FStageFloorContact Ground;
			if (const FStageCameraLayout& Stage = Frame.Objects.Stage(); Stage.Floors)
			{
				Stage.Floors->HeightAt(Portal.CheckPos[0], Portal.CheckPos[1], {}, &Ground);
			}
			Mark.Light.View = 0 <= Ground.FloorView ? Ground.FloorView : static_cast<int32>(Frame.StageView);
			Mark.Light.Layer = FRefinedObject::LaneLayer;
			Mark.Light.SetDepth(FRefinedObject::RankSortKey(LightRank));
			Mark.Light.Colour.FadeTo(bCheckPoint && !Told.bReached ? Unreached : White, 0);
		}
		for (FSpriteWidget* Each : {&Mark.Sign, &Mark.Light})
		{
			Each->bHidden = !Told.bOpen;
			if (Told.bOpen)
			{
				Each->Colour.FadeTo(White, LightFrames);
			}
			else
			{
				Each->Colour.FadeAlphaTo(0, 0);
			}
		}
	}

	void FExitSigns::Follow(const FInterfaceFrame& Frame, bool bCockpitAway)
	{
		Window.FollowPlay(FCockpitFrame(Frame.Player, Frame.Objects, Frame.Screens));
		bAway = bCockpitAway || AtHerItems(Frame.Player);
		const FStageExits* Exits = Frame.Objects.Exits;
		const FStageEncounter* Encounter = Frame.Objects.Encounter;
		bDrawn = false;
		if (Exits == nullptr)
		{
			return;
		}
		if (!bMade)
		{
			for (const FStageExit& Exit : Exits->All())
			{
				const FMapPortalFields* Door = Exits->Door(Exit);
				Marks.push_back(Door != nullptr && HasSign(*Exit.Portal, *Door) ? std::make_unique<FMark>(Artwork, Lights) : nullptr);
			}
			bMade = true;
		}
		const FMapStageFields& Map = *Exits->MapStage().Fields;
		bDrawn = Exits->Number != 0 && !(Encounter != nullptr && Encounter->State().HoldsDoors())
			&& !Frame.Objects.Lessons.ShutsExits()
			&& !(MapStageType::FirstCafe <= Map.StageType && Map.StageType <= MapStageType::LastCafe);
		for (std::size_t At = 0; At < Marks.size(); ++At)
		{
			if (Marks[At] == nullptr)
			{
				continue;
			}
			FMark& Mark = *Marks[At];
			const FStageExit& Exit = Exits->All()[At];
			const FMapPortalFields& Door = *Exits->Door(Exit);
			if (const FTold Told = Tell(Exit, Frame); Mark.Told != Told)
			{
				Make(Mark, Exit, Told, Frame);
				Mark.Told = Told;
			}
			const FRoundStages::FStage* Behind = Exits->Behind(Exit);
			const bool bVisited = Behind != nullptr && Exits->Memory.Progress.HasVisited(Exits->Player, Exits->Number,
				static_cast<std::size_t>(Behind - Exits->Round.Stages().data()));
			Mark.bShown = Exits->Told(Exit);
			if (Behind == nullptr || !(Door.PortalDst == PortalLeads::RoundAgain || (Door.PortalDst == PortalLeads::Stage
				&& Map.StageType != MapStageType::Shooting && Exits->Number != FRoundMemory::Town)))
			{
				continue;
			}
			// The arrow of an exit she has gone by before is a dim one, but on a lesson's round.
			const uint8 Shade = bVisited && !Frame.Objects.Lessons.OnOwnRound() ? 0x80 : 0xFF;
			const float Place = Frame.Player.Body.Motion.Position[0];
			const float Across = std::fabs(Place - StagePlaces::NearerX(&Frame.Objects.Stage(), Place, Exit.Portal->CheckPos[0]));
			if (Across <= Near)
			{
				Mark.Sign.Colour.FadeTo({Shade, Shade, Shade, 0xFF}, NearFrames);
			}
			else if (!Mark.Sign.Colour.Fading())
			{
				Mark.Sign.Colour.FadeTo({Shade, Shade, Shade, 0}, FarFrames);
			}
		}
	}

	void FExitSigns::Draw(FDisplayList& List)
	{
		if (!bDrawn)
		{
			return;
		}
		Window.Draw(List);
		for (const std::unique_ptr<FMark>& Mark : Marks)
		{
			if (Mark == nullptr || !Mark->bShown)
			{
				continue;
			}
			if (Mark->bLit)
			{
				Mark->Light.Draw(List);
			}
			if (!bAway)
			{
				Mark->Sign.Draw(List, &Window);
			}
		}
	}

	void FExitSigns::Step()
	{
		Window.Step();
		for (const std::unique_ptr<FMark>& Mark : Marks)
		{
			if (Mark != nullptr)
			{
				Mark->Sign.Step();
				Mark->Light.Step();
			}
		}
	}
}
