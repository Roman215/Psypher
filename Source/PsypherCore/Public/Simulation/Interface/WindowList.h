#pragma once

#include "Games/GameId.h"
#include "Simulation/Interface/DeviceFiles.h"
#include "Simulation/Interface/GameWindow.h"
#include "Simulation/Interface/PortRows.h"

#include <cstddef>
#include <optional>
#include <vector>

namespace Psypher
{
	/** The game's language and its window among the port's options: the display it stands on where there are several, the window's mode,
	 * its size in a frame or how large the picture is drawn in full screen, how often it is drawn, and what the game does while another window is in front. A choice is the window's at
	 * once, and a window changed by hand is followed; the language's is taken as the title is begun anew. */
	class PSYPHERCORE_API FWindowList final : public IPortRows
	{
	public:
		enum class EItem : uint8 { Language, GameFiles, Log, Display, Mode, Size, VerticalSync, FrameLimit, FrameCounter, Graphics, Pauses, Sounds, Defaults };

		/** By the window and the options as they stand; without a window (null) it does without its items. */
		void Read(IGameWindow* InWindow, const FPortOptions& Options, const FTextLanguages& InLanguages);
		void Follow();
		EItem ItemAt(int32 Place) const { return Listed[static_cast<std::size_t>(Place)]; }
		const FWindowShape& Shape() const { return Chosen; }

		int32 Title() const override;
		int32 Count() const override { return static_cast<int32>(Listed.size()); }
		int32 LineOf(int32 Place) const override;
		int32 HelpOf(int32 Place) const override;
		FListValue Value(int32 Place) const override;
		void Change(int32 Place, int32 Side) override;
		void SetBack() override;
		bool MayTake(int32 Place) const override { return ItemAt(Place) == EItem::GameFiles || ItemAt(Place) == EItem::Log || IsLast(Place); }
		void Take(int32 Place) override;
		void Hand(FPortOptions& Into) const override;

	private:
		void Choose(EWindowMode Mode, int32 Display);
		void Keep(const FWindowPace& Wanted);
		/** In full screen, where the window enlarges what is drawn: the sizes of that, and which it is. */
		bool ChoosesPicture() const;
		std::vector<FWindowSize> Pictures() const { return PictureSizes(Chosen.Size, Pace.MostLines); }
		static int32 PictureOf(const std::vector<FWindowSize>& Offered, int32 MostLines);

		IGameWindow* Window = nullptr;
		FTextLanguages Languages;
		std::optional<ELanguage> Language;
		std::vector<EItem> Listed;
		/** As the window was last seen, and as it is to be. */
		FWindowShape Stood, Chosen;
		FWindowPace Pace;
		/** Those of the mode, the window's own among them. */
		std::vector<FWindowSize> Sizes;
		/** The most pictures a second that may be chosen, the window's own among them. */
		std::vector<int32> Limits;
		bool bCounts = false, bPauses = true, bSounds = false;
		/** How the copy of the log has fared that was last to be put somewhere (none was, or it was left). */
		std::optional<EPutFile> LogPut;
	};
}
