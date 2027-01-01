#pragma once

#include "Formats/RefinedParameters.h"
#include "Presentation/Interface/SpriteWidget.h"
#include "Presentation/Interface/TextWidget.h"
#include "Simulation/Interface/SkillScreen.h"

#include <array>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace Psypher
{
	class FRefinedPlayer;
}

namespace Psypher::Presentation
{
	/**
	 * A skill's name as the skills screen's page writes it: each letter a quad of the screen's own font, shaded from
	 * the character's colour at its top to another at its foot, over a black copy of itself a little lower and to the
	 * right; centred across its place and down, narrowed and lowered to stand within a box.
	 */
	class FSkillNameWidget final : public FWidget
	{
	public:
		FSkillNameWidget(const FLettering& InLetters, uint32 InPicture, int32 InCharacter) : Letters(InLetters), Picture(InPicture), Character(InCharacter) {}

		/** The box it stands within: the most it is across and down. */
		std::array<float, 2> Box{};

		void SetText(std::string_view Text) { Shown = Text; }
		const std::string& Text() const { return Shown; }
		/** How wide its letters are, before it is narrowed. */
		PSYPHERCORE_API float Width() const;

	protected:
		PSYPHERCORE_API void DrawOwn(FDisplayList& List, const FPlaced& At) override;

	private:
		FLettering Letters;
		uint32 Picture;
		int32 Character;
		std::string Shown;
	};

	/**
	 * The page beside the skills tree: its frame's parts, and while the page is open the cursor's item told of (its
	 * name, kind, description, price or what a raise brings, its level's gauge), faded in and out with the page; below
	 * them, her phozon stock and her skill points, counted toward what she has. Told anew whenever the screen asks.
	 */
	class FSkillPageView
	{
	public:
		PSYPHERCORE_API FSkillPageView(const FInterfaceArtwork& InArtwork, const FSpriteSheet& InCommon, uint32 NamePicture,
			const FSkillScreen& InScreen, const FRefinedParameters& Parameters, const FRefinedPlayer& Player);

		/** A frame: the item told of anew when the screen has asked, then the sprites stepped and the counts. */
		PSYPHERCORE_API void Step(const FRefinedPlayer& Player);
		/** Its parts as the page draws them, the screen's page frame among them. */
		PSYPHERCORE_API void Draw(FDisplayList& List);

		/** What a text of the page says now (0-7, in the program's order), and what each of its counts shows. */
		PSYPHERCORE_API const std::string& Words(std::size_t Text) const;
		const std::string& Name() const { return SkillName.Text(); }
		float Count(std::size_t Row) const { return Rows[Row].Shown; }

	private:
		/** A text of the page in whichever font its style asks. */
		struct FStyledWords
		{
			explicit FStyledWords(const FInterfaceArtwork& Artwork);

			FTextWidget& Shown() { return *Fonts[Font]; }
			const FTextWidget& Shown() const { return *Fonts[Font]; }
			/** Its style taken, then its words; or emptied. */
			void Set(int32 Style, std::string_view Words, const std::array<uint8, 3>& Colour);
			void Clear() { Shown().SetText({}); }

			std::array<std::unique_ptr<FTextWidget>, 3> Fonts;
			std::size_t Font = 0;
		};
		/** A row of her figures: its icon, its words, the figure shown. */
		struct FRow
		{
			std::unique_ptr<FSpriteWidget> Icon;
			std::unique_ptr<FTextWidget> Words;
			float Shown = 0.0f;
		};

		void Refresh(const FRefinedPlayer& Player);
		/** Changed to an animation, showing only the character's track of five. */
		void Change(FSpriteWidget& Sprite, int32 Animation) const;
		FSpriteWidget& MakeSprite(int32 Animation);
		void TellRow(FRow& Row, std::size_t Line) const;

		const FInterfaceArtwork& Artwork;
		const FSpriteSheet Common;
		const FSkillScreen& Screen;
		int32 Character = 0;
		uint32 Refreshes = 0;
		/** Its frame's parts: under the screen's page frame, and the one that slides with the camera over it. */
		std::vector<std::unique_ptr<FSpriteWidget>> Sprites;
		FSpriteWidget* Back = nullptr;
		FSpriteWidget* SkillSide = nullptr;
		FSpriteWidget* AbilitySide = nullptr;
		FSpriteWidget* Slide = nullptr;
		/** The item's six: its backing, the price's icon and mark, the PP cost's icon, the level's gauge, its foot. */
		std::array<FSpriteWidget*, 6> Detail{};
		FSkillNameWidget SkillName;
		std::vector<std::unique_ptr<FStyledWords>> Texts;
		std::vector<FRow> Rows;
		/** The frames a count takes a share of its way over; the POW gauge's whole. */
		float Pace = 0.0f, GaugeMost = 0.0f;
		bool bAbility = false, bPassive = false, bPowCost = false;
	};
}
