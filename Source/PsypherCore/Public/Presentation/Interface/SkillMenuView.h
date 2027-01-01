#pragma once

#include "Presentation/Interface/ItemRingView.h"
#include "Presentation/Interface/ShapeWidget.h"
#include "Presentation/Interface/SpriteWidget.h"
#include "Presentation/Interface/TextWidget.h"
#include "Simulation/Interface/SkillMenu.h"

#include <array>

namespace Psypher::Presentation
{
	class FFootHelp;

	/**
	 * The skill menu as its simulation plays it: the stage darkened under it, its wheel's frame and bar, a plate for each
	 * row with the skill's icon, name and cost, and the buttons' help beside the chosen row; the shortcuts' wheel beside
	 * it, each row with its way and its skill; and the chooser of a new shortcut's way.
	 */
	class FSkillMenuView
	{
	public:
		PSYPHERCORE_API explicit FSkillMenuView(const FInterfaceArtwork& Artwork);

		PSYPHERCORE_API void Follow(const FSkillMenu& Menu, const FInterfaceFrame& Frame, FFootHelp& Foot);
		PSYPHERCORE_API void Draw(FDisplayList& List);
		PSYPHERCORE_API void Step();

	private:
		struct FRowView
		{
			FWidget* Group = nullptr;
			FSpriteWidget* Plate = nullptr;
			FSpriteWidget* Icon = nullptr;
			FTextWidget* Name = nullptr;
			FTextWidget* Cost = nullptr;
			/** The entry it was last written for (-1 none), and the frames it has blinked while held apart. */
			int32 Shown = -2;
			uint32 Blinks = 0;
		};

		struct FShortcutView
		{
			FWidget* Group = nullptr;
			FSpriteWidget* Plate = nullptr;
			FSpriteWidget* AirMark = nullptr;
			FTextWidget* Way = nullptr;
			FTextWidget* Name = nullptr;
			/** What it was last written for: the shortcut, and whether it was the one to add. */
			FSkillShortcut Shown{-2, -2, false};
			bool bBlank = false;
		};
		struct FWayView
		{
			FWidget* Group = nullptr;
			FTextWidget* Words = nullptr;
			FSpriteWidget* Cursor = nullptr;
			int32 Input = -1;
		};

		/** A row of the wheel written, placed and coloured; whether it is the chosen one. */
		void ShowRow(FRowView& View, const FSkillWheel::FRow& Row, bool bChosen, const FSkillMenu& Menu,
			const FInterfaceFrame& Frame);
		/** Its words written again for another entry. */
		void Write(FRowView& View, const FSkillMenuEntry& Entry, const FInterfaceFrame& Frame);
		/** The shortcuts' wheel, and one of its rows. */
		void FollowShortcuts(const FSkillMenu& Menu, const FInterfaceFrame& Frame);
		void ShowShortcut(FShortcutView& View, const FSkillWheel::FRow& Row, bool bChosen, const FSkillMenu& Menu);
		/** The chooser: its frame, its titles, the skill it binds and its ways. */
		void FollowChooser(const FSkillMenu& Menu, const FInterfaceFrame& Frame);

		const FInterfaceArtwork& Artwork;
		FWidget Root;
		FBoxWidget* Backdrop = nullptr;
		FWidget* Dial = nullptr;
		FSpriteWidget* WheelFrame = nullptr;
		FSpriteWidget* Bar = nullptr;
		FSpriteWidget* KeyPlate = nullptr;
		FTextWidget* KeyText = nullptr;
		/** The window's rows, and the one that leaves as the wheel turns. */
		std::array<FRowView, 7> Rows;
		int32 KeyLineShown = -1;
		FWidget* ShortcutDial = nullptr;
		FSpriteWidget* ShortcutFrame = nullptr;
		FSpriteWidget* ShortcutKeyPlate = nullptr;
		FTextWidget* ShortcutKeyText = nullptr;
		std::array<FShortcutView, 10> Shortcuts;
		int32 ShortcutKeyShown = -1;
		FWidget* Chooser = nullptr;
		FSpriteWidget* ChooserFrame = nullptr;
		FSpriteWidget* ChooserMark = nullptr;
		FTextWidget* ChooserTitle = nullptr;
		FTextWidget* ChooserAir = nullptr;
		/** The skill it binds, shown as a row of the wheel is with no cost. */
		FRowView ChooserSkill;
		std::array<FWayView, FShortcutChooser::Ways> WayViews;
		int32 TitleShown = -1;
	};
}
