#include "CockpitGauges.h"

#include "Simulation/Interface/StageScreens.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"

namespace Psypher::Presentation
{
	namespace
	{
		constexpr int32 WindowPicture = 0xDF, Ones = 6, Digits = 6;
		/** How far over her head it stands, by her character. */
		constexpr std::size_t OverHead = 6060;
		/** The kind of her boxes she is struck in, which her head is the top of. */
		constexpr std::size_t StruckBox = 1;
	}

	FExperienceWindow::FExperienceWindow(const FInterfaceArtwork& Artwork) : Picture(Carry<FSpriteWidget>(Artwork, WindowPicture))
	{
	}

	void FExperienceWindow::Follow(const FCockpitFrame& Frame)
	{
		const FRefinedPlayer& Player = Frame.Player;
		const FExperienceGauge& Gauge = Frame.Screens.Experience;
		Position = {Player.Body.Motion.Position[0], Player.Body.Motion.Position[1]};
		if (const FStrikeBox& Box = Player.Boxes().Kinds[StruckBox]; !Box.Empty())
		{
			Position = {Position[0] + (Box.X0 + Box.X1) * 0.5f, Position[1] + Box.Y0};
		}
		constexpr int32 CharactersWithHeights = 5;
		const int32 Character = Player.Character < CharactersWithHeights ? Player.Character : 0;
		Position[1] += Frame.Objects.Parameters().Float(OverHead + static_cast<std::size_t>(Character));
		Colour.Now[3] = Gauge.WindowAlpha();
		Picture.StandAt(Gauge.ShownShare());
		Picture.HideTracks();
		Picture.ShowTrack(0);
		Picture.ShowTrack(Ones);
		Picture.SetTrackKey(Ones, 0);
		Picture.ShowNumber(Ones, Gauge.ShownToNext(), Digits);
	}
}
