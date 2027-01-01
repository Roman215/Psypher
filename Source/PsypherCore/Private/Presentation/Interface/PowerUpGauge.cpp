#include "CockpitGauges.h"

#include "Simulation/Player/RefinedPlayer.h"

#include <cmath>

namespace Psypher::Presentation
{
	namespace
	{
		constexpr int32 PlatePicture = 0x2B0, GatheredPicture = 0xF4, StatePicture = 0xF5, SecondPicture = 0xF7;
		constexpr int32 Ready = 1, Loose = 2, StaysFrames = 900;
		/** The line of the game's that names the button that lets the power loose. */
		constexpr std::size_t ButtonLine = 0x32A;
		constexpr float PlateScale = 1.2f, NameScale = 0.6f, NameDown = 4.0f;
		constexpr float ButtonScale = 0.75f, ButtonDown = 15.0f, PlateWidth = 1.5f;
	}

	FButtonLabel::FButtonLabel(const FInterfaceArtwork& Artwork, std::size_t Line)
		: Plate(Carry<FSpriteWidget>(Artwork, PlatePicture))
	{
		Plate.SetScale(PlateScale);
		FTextWidget& Name = Carry<FTextWidget>(Artwork, EGameFont::A);
		Name.Position[1] = NameDown;
		Name.SetScale(NameScale);
		Name.Across = Name.Down = ETextAlignment::Centre;
		Name.SetText(Artwork.Line(Line));
	}

	FPowerUpGauge::FPowerUpGauge(const FInterfaceArtwork& Artwork)
		: FTimedWidget(StaysFrames), Gathered(Carry<FSpriteWidget>(Artwork, GatheredPicture)),
		State(Carry<FSpriteWidget>(Artwork, StatePicture)), Button(Carry<FButtonLabel>(Artwork, ButtonLine)),
		Second(Carry<FSpriteWidget>(Artwork, SecondPicture))
	{
		bStaysForItems = false;
		Button.Position[1] = ButtonDown;
		Button.SetScale(ButtonScale);
		Button.Plate.Scale[0] = PlateWidth;
	}

	void FPowerUpGauge::Follow(const FCockpitFrame& Frame)
	{
		++Frames;
		bHidden = Frame.Player.Character != PlayerCharacter::Oswald;
		if (bHidden)
		{
			return;
		}
		constexpr float Full = 100.0f;
		const FRefinedPlayer::FPowerUps Powers = Frame.Player.PowerUps();
		Gathered.PauseTracks();
		Gathered.SetTrackShare(0, static_cast<int32>(Powers.First));
		State.HideTracks();
		State.ShowTrack(0);
		State.ShowTrack(Loose, Powers.bFirst);
		const bool bReady = !Powers.bFirst && Full <= Powers.First;
		State.ShowTrack(Ready, bReady);
		Button.bHidden = !bReady;
		if (bReady)
		{
			constexpr float PulsePace = 30.0f, PulseDepth = 205.0f, Dimmest = 50.0f;
			const float Pulse = std::abs(std::sin(static_cast<float>(Frames) / PulsePace));
			Button.Colour.FadeAlphaTo(static_cast<uint8>(Pulse * PulseDepth + Dimmest), 0);
		}
		Gathered.bHidden = State.bHidden = Powers.bSecond;
		Second.bHidden = !Powers.bSecond;
		if (Powers.bSecond)
		{
			Second.SetTrackShare(0, static_cast<int32>(Powers.Second));
		}
		FTimedWidget::Follow(!Frame.Player.HasEffect(EffectKind::Curse) && ShownByPlay(Frame));
	}
}
