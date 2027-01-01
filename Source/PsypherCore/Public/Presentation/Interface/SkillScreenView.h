#pragma once

#include "Presentation/Interface/InterfaceArtwork.h"
#include "Presentation/Interface/SkillPageView.h"
#include "Presentation/Interface/TextWidget.h"
#include "Simulation/Interface/SkillScreen.h"

#include <array>
#include <memory>
#include <optional>
#include <vector>

namespace Psypher::Presentation
{
	/** What the skills screen is drawn from besides the interface's own: the sheets its sprites are of, each with its
	 * picture (its common one, and the characters' skills' and abilities'), its light lines' picture, and its font of
	 * skill names. */
	struct FSkillScreenArtwork
	{
		FSpriteSheet Common;
		std::array<FSpriteSheet, 5> Skills, Abilities;
		uint32 LightLine = 0, NameFont = 0;
	};

	/**
	 * The skills screen as its simulation posed it: the views of its tree and of the two backgrounds behind it, which
	 * follow its camera; its sprites; the light along its links; each item's name and level while they are shown; and
	 * the page beside the tree.
	 */
	class FSkillScreenView
	{
	public:
		PSYPHERCORE_API FSkillScreenView(const FInterfaceArtwork& InArtwork, const FSkillScreenArtwork& InArt,
			const FSkillScreen& InScreen, const FRefinedParameters& Parameters, const FRefinedPlayer& Player);

		/** A frame of what it draws on its own: the page's. */
		void Step(const FRefinedPlayer& Player) { Page.Step(Player); }
		PSYPHERCORE_API void Draw(FDisplayList& List);
		const FSkillPageView& PageView() const { return Page; }

	private:
		struct FItemWords
		{
			explicit FItemWords(const FInterfaceArtwork& Artwork);

			FTextWidget Name, Level;
		};

		void SetViews(FDisplayList& List) const;
		/** A sprite's picture: of the sheet its animations are of. */
		std::optional<uint32> PictureOf(const FScreenSprite& Sprite) const;
		void QueueSprite(FDisplayList& List, const FScreenSprite& Sprite) const;
		void QueueParts(FDisplayList& List, const std::vector<FSkillSprite>& Parts) const;
		void QueueItem(FDisplayList& List, const FSkillItem& Item, FItemWords& ItsWords) const;
		void QueueLightLine(FDisplayList& List, const FSkillLink& Link) const;

		const FInterfaceArtwork& Artwork;
		const FSkillScreenArtwork Art;
		const FSkillScreen& Screen;
		/** Each item's name and level, in the items' order. */
		std::vector<std::unique_ptr<FItemWords>> Words;
		FSkillPageView Page;
	};
}
