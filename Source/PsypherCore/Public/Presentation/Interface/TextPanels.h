#pragma once

#include "Presentation/Interface/InterfaceLines.h"
#include "Presentation/Interface/SpriteWidget.h"
#include "Presentation/Interface/TextWidget.h"

#include <array>
#include <optional>
#include <string>
#include <string_view>

namespace Psypher
{
	struct FDialogPicture;
	class FInterfaceScreen;
	class FMessageDialog;
	class FQuestionDialog;
	struct FRefinedParameters;
}

namespace Psypher::Presentation
{
	/** A panel with a text on it, as high as the text has lines: it opens, stands and closes by its own animations, and
	 * the text fades with it. */
	class FTextPanel final : public FWidget
	{
	public:
		/** First is the panel's animation as it opens on a text of one line: it stands by the next and closes by the one
		 * after, and each line more has its own three. */
		FTextPanel(const FInterfaceArtwork& Artwork, EGameFont Font, int32 InFirst);

		int32 First;
		/** The lines it stands open for; 0, as many as its text has. */
		int32 Lines = 0;
		FSpriteWidget& Back;
		FTextWidget& Text;

		/** From its start: the text not shown yet. */
		void Open();
		void Stand();
		void Close();

	private:
		int32 Picture(int32 Motion) const;
	};

	/**
	 * A panel of help the stage or a menu asks for every frame: it goes by itself soon after the asking ends, and of two
	 * that are asked for the one that matters more is shown.
	 */
	class FHelpPanel
	{
	public:
		virtual ~FHelpPanel() = default;

		/** One frame, after what it was asked for. */
		void Follow();
		/** Drawn within a carrier, faded with it (none: by itself). */
		void Draw(FDisplayList& List, const FWidget* Carrier = nullptr);
		void Step();
		/** On its way out at once, without staying a while. */
		void Release() { Left = 0; }

	protected:
		/** Asked for; false while something that matters more is shown, or it is on its way out. */
		bool Ask(int32 Weight);
		virtual void Open() = 0;
		virtual void Stand() {}
		virtual void Close() = 0;
		virtual bool Opened() const { return true; }
		virtual bool Gone() const = 0;
		virtual FWidget& Root() = 0;

		enum class EState : uint8 { Closed, Asked, Opening, Open, Closing };
		EState State = EState::Closed;

	private:
		int32 Left = 0, Matters = 0;
	};

	/** The help at the picture's foot: a hint of the stage's, or what the item chosen in a menu is. */
	class FFootHelp final : public FHelpPanel
	{
	public:
		PSYPHERCORE_API explicit FFootHelp(const FInterfaceArtwork& InArtwork);

		/** A line told, whole or letter by letter as a clock comes to them (a lesson's help). */
		PSYPHERCORE_API void Tell(std::string_view Line, int32 Weight, const FRefinedParameters& Parameters,
			float Reveal = -1.0f);
		PSYPHERCORE_API void TellItem(const FInventoryItem& Record, const FRefinedParameters& Parameters);

	private:
		void Open() override { Panel.Open(); }
		void Stand() override { Panel.Stand(); }
		void Close() override { Panel.Close(); }
		bool Opened() const override { return Panel.Back.Over(); }
		bool Gone() const override { return Panel.Back.Over(); }
		FWidget& Root() override { return Panel; }

		const FInterfaceArtwork& Artwork;
		FTextPanel Panel;
		/** The grade of a material or a potion, or the plate of an accessory's resistance with its number. */
		FSpriteWidget& Grade;
		FTextWidget& Resistance;
	};

	/** The line at the picture's top that names the buttons a menu reads. */
	class FKeyLine final : public FHelpPanel
	{
	public:
		PSYPHERCORE_API explicit FKeyLine(const FInterfaceArtwork& InArtwork);

		/** A line of the game's by its number; another than the one shown begins anew. */
		PSYPHERCORE_API void Tell(int32 Line, const FRefinedParameters& Parameters);
		/** Gone at once. */
		PSYPHERCORE_API void Dismiss();

	private:
		void Open() override;
		void Close() override;
		bool Gone() const override { return !Panel.Colour.Fading(); }
		FWidget& Root() override { return Panel; }

		const FInterfaceArtwork& Artwork;
		FTextPanel Panel;
		int32 Shown = -1;
	};

	class FPictureWidget;

	/** A message's or a question's panel, as its screen opens and closes. */
	class FDialogView
	{
	public:
		PSYPHERCORE_API explicit FDialogView(const FInterfaceArtwork& InArtwork);

		PSYPHERCORE_API void Follow(const FMessageDialog& Message, const FRefinedParameters& Parameters);
		PSYPHERCORE_API void Follow(const FQuestionDialog& Question, const FRefinedParameters& Parameters);
		PSYPHERCORE_API void Draw(FDisplayList& List);
		PSYPHERCORE_API void Step();

		/** What its panel says, the panel's animation, and how far below its usual place it stands. */
		const std::string& Words() const { return Panel.Text.Text(); }
		int32 PanelPicture() const { return Panel.Back.Playing(); }
		float Down() const { return Panel.Position[1]; }

	private:
		/** The words a dialog names: a skill's name, else a thing's. */
		std::string_view NameOf(int32 Skill, int32 Item) const;
		/** The panel moved as its screen does; whether the screen has begun to open since the frame before. */
		bool FollowScreen(const FInterfaceScreen& Screen, bool bStands, bool bLeaves);
		/** A page's picture, or none. */
		void ShowPicture(const std::optional<FDialogPicture>& Picture, int32 Item);

		const FInterfaceArtwork& Artwork;
		FWidget Root;
		/** A question's yes and no, under its panel; the picture of the thing a message tells of, before its text. */
		FSpriteWidget& Choice;
		FTextPanel& Panel;
		FSpriteWidget& Thing;
		/** The phozon's light before the words that tell of phozons. */
		FPictureWidget& Glow;
		/** A message's picture from each sheet it may be drawn from, carried by the panel: one that fades takes the
		 * text's opacity. */
		std::array<FSpriteWidget*, 4> Pictures{};
		bool bPictureFades = false;
		uint32 LastAge = 0;
		uint16 LastStep = 0;
		bool bShown = false, bLeaving = false;
	};
}
