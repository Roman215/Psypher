#include "CockpitGauges.h"

#include "Simulation/Interface/MenuSounds.h"
#include "Simulation/Interface/StageScreens.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"

#include <algorithm>

namespace Psypher::Presentation
{
	namespace
	{
		constexpr int32 Picture = 0xF8, StaysFrames = 900;
		constexpr int32 ShownHitPointsAtMost = 9999, HitPointDigits = 4, PhozonPointDigits = 2;

		/** The picture's tracks: those always shown, the numbers' last digits (most hit points' and most phozon points'
		 * last digit stands as many tracks on as they have digits), and the second set the characters from the third on
		 * draw their phozon points with. */
		namespace Track
		{
			constexpr int32 Experience = 0, Character = 1, HitPoints = 2;
			/** The power's three layers: the lesser of what she has and what the bar shows, the greater, and what lies
			 * between. */
			constexpr int32 Power[] = {3, 4, 5};
			constexpr int32 LevelTens = 6, LevelOnes = 7, LevelAlone = 8;
			constexpr int32 HitPointOnes = 12;
			constexpr int32 PhozonPlate = 17, PhozonOnes = 20, PhozonBar = 27;
			constexpr int32 SecondPhozonDigits = 4;
		}

		/** A number, a none shown as one. */
		void WriteNumber(FSpriteWidget& Into, int32 OnesTrack, int32 Value, int32 MostDigits)
		{
			Into.ShowTrack(OnesTrack);
			Into.SetTrackKey(OnesTrack, 0);
			Into.ShowNumber(OnesTrack, Value, MostDigits);
		}
	}

	namespace
	{
		void ShowLevelOn(FSpriteWidget& Into, int32 Level, float Share)
		{
			Into.SetTrackShare(Track::Experience, static_cast<int32>(Share * 100.0f));
			if (Level < 10)
			{
				Into.ShowTrack(Track::LevelAlone);
				Into.SetTrackKey(Track::LevelAlone, Level);
				return;
			}
			Into.ShowTrack(Track::LevelTens);
			Into.SetTrackKey(Track::LevelTens, Level / 10);
			Into.ShowTrack(Track::LevelOnes);
			Into.SetTrackKey(Track::LevelOnes, Level % 10);
		}
	}

	FLevelShield::FLevelShield(const FInterfaceArtwork& Artwork) : Picture(Carry<FSpriteWidget>(Artwork, Presentation::Picture))
	{
		Picture.PauseTracks();
	}

	void FLevelShield::Show(int32 Level, float Share)
	{
		Picture.HideTracks();
		Picture.ShowTrack(Track::Experience);
		ShowLevelOn(Picture, Level, Share);
	}

	FMainGauge::FMainGauge(const FInterfaceArtwork& Artwork)
		: FTimedWidget(StaysFrames), Picture(Carry<FSpriteWidget>(Artwork, Presentation::Picture))
	{
		Picture.PauseTracks();
	}

	FHerStanding FMainGauge::Of(const FCockpitFrame& Frame)
	{
		const FRefinedPlayer& Player = Frame.Player;
		const FExperienceGauge& Experience = Frame.Screens.Experience;
		return {.HitPoints = Player.HitPoints + Player.KeptHeal, .MostHitPoints = Player.MostHitPoints(), .Power = Player.Gauge.Power,
			.MostPower = Player.Gauge.MaxPower, .PhozonPoints = Player.PhozonPoints, .MostPhozonPoints = Player.MostOfPhozonPoints(),
			.Character = Player.Character, .Level = Experience.ShownLevel() + 1, .LevelShare = Experience.ShownShare()};
	}

	void FMainGauge::Follow(const FCockpitFrame& Frame)
	{
		Show(Of(Frame));
		SoundAlarm(Frame);
		FTimedWidget::Follow(Shows(Frame));
	}

	void FMainGauge::Stand(const FHerStanding& Her)
	{
		Show(Her);
		FTimedWidget::Follow(true);
	}

	void FMainGauge::Show(const FHerStanding& Her)
	{
		Picture.HideTracks();
		for (int32 Always = Track::Experience; Always <= Track::Power[2]; ++Always)
		{
			Picture.ShowTrack(Always);
		}
		ShowHitPoints(Her);
		ShowPower(Her);
		ShowPhozonPoints(Her);
		ShowLevelOn(Picture, Her.Level, Her.LevelShare);
	}

	void FMainGauge::SoundAlarm(const FCockpitFrame& Frame)
	{
		// The fewer are left, the sooner it sounds again.
		constexpr float Few = 0.3f, VeryFew = 0.1f;
		constexpr uint32 EveryFrames = 120, EveryFramesVeryFew = 60;
		const FRefinedPlayer& Player = Frame.Player;
		const int32 Points = Player.HitPoints + Player.KeptHeal;
		const float Most = static_cast<float>(Player.MostHitPoints());
		if (Points < 1 || Most * Few < static_cast<float>(Points) || Player.AtRestaurant() || Colour.Now[3] == 0)
		{
			return;
		}
		if (Frame.Objects.FrameCount() % (static_cast<float>(Points) <= Most * VeryFew ? EveryFramesVeryFew : EveryFrames) == 0)
		{
			Frame.Objects.PlaySound(MenuSound::FewHitPoints);
		}
	}

	void FMainGauge::ShowHitPoints(const FHerStanding& Her)
	{
		const int32 Points = std::min(Her.HitPoints, ShownHitPointsAtMost);
		const int32 Most = Her.MostHitPoints;
		const float Share = static_cast<float>(Points) / static_cast<float>(std::max(Most, 1));
		Picture.SetTrackShare(Track::HitPoints, Share <= 1.0f ? static_cast<int32>(Share * 100.0f) : 100);
		Picture.ShowNumber(Track::HitPointOnes, Points, HitPointDigits);
		if (Points < 1)
		{
			WriteNumber(Picture, Track::HitPointOnes, 0, 1);
		}
		Picture.ShowNumber(Track::HitPointOnes + DigitCount(Most), Most, HitPointDigits);
	}

	void FMainGauge::ShowPower(const FHerStanding& Her)
	{
		const float Most = static_cast<float>(static_cast<int32>(Her.MostPower));
		Power.Target = static_cast<float>(static_cast<int32>(Her.Power));
		Power.Most = Most;
		if (Most <= 0.0f)
		{
			return;
		}
		const float Has = Power.Target / Most, Shown = Power.Shown / Most;
		const int32 Fills = static_cast<int32>(Has * 100.0f), Trails = static_cast<int32>(Shown * 100.0f);
		const bool bGoesDown = Has <= Shown;
		Picture.SetTrackShare(Track::Power[0], bGoesDown ? Fills : Trails);
		Picture.SetTrackShare(Track::Power[1], Trails);
		Picture.SetTrackShare(Track::Power[2], bGoesDown ? Trails : Fills);
	}

	void FMainGauge::ShowPhozonPoints(const FHerStanding& Her)
	{
		const float Points = Her.PhozonPoints, Most = Her.MostPhozonPoints;
		Picture.SetTrackKey(Track::Character, Her.Character);
		const int32 Second = PlayerCharacter::Cornelius < Her.Character ? 1 : 0;
		Picture.ShowTrack(Track::PhozonPlate + Second);
		Picture.PauseTrack(Track::PhozonPlate + Second, false);
		const int32 Ones = Track::PhozonOnes + Second * Track::SecondPhozonDigits;
		WriteNumber(Picture, Ones, static_cast<int32>(Points), PhozonPointDigits);
		Picture.ShowNumber(Ones + DigitCount(static_cast<int32>(Most)), static_cast<int32>(Most), PhozonPointDigits);
		Picture.ShowTrack(Track::PhozonBar + Second);
		Picture.SetTrackShare(Track::PhozonBar + Second, 0.0f < Most ? static_cast<int32>(Points / Most * 100.0f) : 0);
	}

	bool FMainGauge::Shows(const FCockpitFrame& Frame)
	{
		if (Frame.Player.InDress() && !Frame.Player.AtRestaurant())
		{
			return false;
		}
		if (Frame.Player.AtRestaurant() || (Frame.Screens.Shop != nullptr && Frame.Screens.Shop->Wares.Running()))
		{
			return true;
		}
		if (SeenHitPoints != Frame.Player.HitPoints)
		{
			SeenHitPoints = Frame.Player.HitPoints;
			Wake();
			return true;
		}
		return ShownByPlay(Frame);
	}

	void FMainGauge::StepOwn()
	{
		FTimedWidget::StepOwn();
		Power.Step();
	}
}
