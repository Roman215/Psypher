#pragma once

#include "Formats/SpriteAnimation.h"
#include "Formats/Texture.h"

#include <optional>
#include <span>

namespace Psypher::Presentation
{
	/** What Gwendolyn does in her armour drawn in the dress she wears at home: her armour's own set but for its drawings, frame for frame. */
	struct FDressedSprites
	{
		FSpriteAnimationSet Sprites;
		/** Her head as it is seen from behind, which the dress's drawings have not: made of the two. */
		FTexture HeadBehind;
		/** A part's texture is her armour's below the dress's, which is that number; and this one's comes after it. */
		uint8 DressTexture = 0, HeadTexture = 0;
	};

	/** Nothing where the two are not the drawings that are known. */
	PSYPHERCORE_API std::optional<FDressedSprites> DressGwendolyn(const FSpriteAnimationSet& Armour, std::span<const FTexture> ArmourTextures,
		const FSpriteAnimationSet& Dress, std::span<const FTexture> DressTextures);
}
