#pragma once

#include "Presentation/DisplayList.h"
#include "Simulation/Sprites/Sprite.h"

namespace Psypher::Presentation
{
	/**
	 * What a sprite's owner sets of its drawing, beside its animation, colours, matrix and flags: the blend, the part
	 * groups hidden, fog, tone curves, grey and the colour matrix, and a second file's pictures. A new sprite has none.
	 */
	struct FSpriteLook
	{
		/** A blend mode for every part; 0 each keyframe's own. */
		int32 Blend = 0;
		uint16 HiddenLayers = 0;
		/** The fog is copied to the draw only while its amount or blend is above zero. */
		uint8 FogSwitch = 0;
		uint8 FogAmount = 0;
		uint8 FogBlend = 0;
		std::array<std::array<uint8, 4>, 2> FogColours{{{255, 255, 255, 255}, {255, 255, 255, 255}}};
		float FogScale = 1.0f;
		uint8 ToneSwitch = 0;
		std::array<FSpriteToneCurve, 2> ToneCurves{};
		uint8 Grey = 0;
		/** Read with the sprite's colour matrix flag: a preset (1-5) or the rows and scales below. */
		uint8 ColourPreset = 0;
		std::array<std::array<float, 3>, 3> ColourMatrix{};
		std::array<float, 3> ColourScales{};
		/** Read with the sprite's second picture flag: the textures a part's texture number names. */
		std::array<FTextureReference, 8> SecondPicture{};
		/** A mask over the picture it is drawn under. */
		std::optional<FScreenMask> Mask;
		/** Cut off by an edge of the original's screen, it goes on to a wider one's. */
		bool bRunsOn = false;
		/** A picture moved across the screen, every part of it seen in turn: none is cut at the original's edges, and it goes on only from
		 * the ends of the whole of it. */
		bool bWhole = false;
	};

	/**
	 * Every posed track of the sprite queued as its keyframe's draw on the track's view and layer, as the framework's
	 * keyframe draw ends: a track whose colour is visible and whose frame has parts, unless the keyframe draws no item.
	 * The draw names the sprite's animation and the texture set of its own picture. Returns the items queued.
	 */
	PSYPHERCORE_API uint32 QueueSpriteDraws(FDisplayList& List, const Simulation::FSprite& Sprite, const FSpriteLook& Look,
		uint32 Picture);
}
