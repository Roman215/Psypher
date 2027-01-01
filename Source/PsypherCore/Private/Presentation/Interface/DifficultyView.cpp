#include "Presentation/Interface/DifficultyView.h"

#include "Formats/RefinedParameters.h"

namespace Psypher::Presentation
{
	namespace
	{
		constexpr int32 View = 0x3D;
		/** How far down three of them stand, and four. */
		constexpr float ThreeDown = 65.0f, FourDown = 35.0f;
		/** How much the help matters. */
		constexpr int32 HelpWeight = 0xB;
	}

	FDifficultyView::FDifficultyView(const FSpriteSheet& Sheet, const FDifficultyScreen& Screen)
		: Items(Root.Carry<FSpriteWidget>(Sheet, FDifficultyScreen::Picture))
	{
		Root.View = View;
		Root.Position[1] = Screen.Items() == 3 ? ThreeDown : FourDown;
		Root.Colour.FadeAlphaTo(0, 0);
		Root.Colour.FadeAlphaTo(0xFF, FDifficultyScreen::ComesIn);
	}

	void FDifficultyView::Follow(const FDifficultyScreen& Screen, const FInterfaceArtwork& Artwork,
		const FRefinedParameters& Parameters, FFootHelp& Foot)
	{
		if (Screen.Plays() != Played)
		{
			Played = Screen.Plays();
			Items.Restart(FDifficultyScreen::Picture);
			Items.HideTracks();
			for (int32 Item = 0; Item < Screen.Items(); ++Item)
			{
				Items.ShowTrack(Item * FDifficultyScreen::TracksOfEach);
			}
			Items.ShowTrack(Screen.Choice() * FDifficultyScreen::TracksOfEach + (Screen.Taken() ? 2 : 1));
		}
		if (!Screen.Closed())
		{
			Foot.Tell(Artwork.Line(static_cast<std::size_t>(FDifficultyScreen::FirstHelp + Screen.Choice())), HelpWeight, Parameters);
		}
	}
}
