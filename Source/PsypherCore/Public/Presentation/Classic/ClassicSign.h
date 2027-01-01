#pragma once

#include "Presentation/Interface/TextIcons.h"
#include "Simulation/Sprites/Sprite.h"

namespace Psypher::Presentation
{
	class FDisplayList;

	/** The game's own sign, that stands over all as a game begins and then goes. */
	class FClassicSign
	{
	public:
		static constexpr std::string_view AnimationFile = "LOGO.MBS", PictureFile = "LOGO.FTX";

		PSYPHERCORE_API explicit FClassicSign(const FSpriteSheet& InArt);

		PSYPHERCORE_API void Step();
		PSYPHERCORE_API void Draw(FDisplayList& List);
		bool IsGone() const { return bGone; }

	private:
		FSpriteSheet Art;
		Simulation::FSprite Sprite;
		bool bLeaves = false, bGone = false;
	};
}
