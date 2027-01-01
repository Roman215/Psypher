#pragma once

#include "Presentation/Classic/ClassicAchievementRows.h"
#include "Presentation/Classic/ClassicPanels.h"
#include "Presentation/Classic/ClassicTrophyRows.h"
#include "Simulation/Interface/GameTyping.h"
#include "Simulation/Interface/PortList.h"
#include "Simulation/Interface/UpdateList.h"
#include "Simulation/Interface/WindowList.h"

#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace Psypher::Simulation { class FClassicPad; }

namespace Psypher::Presentation
{
	class FDisplayList;

	/** What the port's options are set by, besides themselves. */
	struct FClassicPortParts
	{
		/** The game's window (none: it is not to be set). */
		IGameWindow* Window = nullptr;
		FReleaseWays OwnWays;
		FTextLanguages Languages;
		/** The player's copy has English voices to choose beside the Japanese ones. */
		bool bHasEnglishVoices = true;
		/** There are trophies, and the PS3's notice to tell of them. */
		bool bTrophyStyles = false;
		/** What the list of its own trophies says, as they stand; and all of them are let go of (none: there are no trophies). */
		std::function<std::vector<std::string>()> TrophyLines;
		std::function<void()> ForgetsTrophies;
		/** The port's versions (none: there is no page of them). */
		IGameUpdates* Updates = nullptr;
		/** RetroAchievements', and what the player types their account in (none: there is no page of them). */
		IGameAchievements* Achievements = nullptr;
		IGameTyping* Typing = nullptr;
	};

	/** The port's own options among those of the Classic game: the pages the Refined mode has, each a choice in Classic's panel. What is
	 * changed is so at once. */
	class FClassicPortOptions
	{
	public:
		/** The options and the choice its pages are asked in outlast it. */
		PSYPHERCORE_API FClassicPortOptions(const FClassicPen& InPen, FClassicToldChoice& InRows, FPortOptions& InShared, const FClassicPortParts& InParts);

		/** The number of the sound to be heard (none: 0). */
		PSYPHERCORE_API int32 Step(const Simulation::FClassicPad& Pad);
		/** What is asked besides its pages. */
		PSYPHERCORE_API void Draw(FDisplayList& List);
		/** They have been left. */
		bool IsOver() const { return Phase == EPhase::Over; }

		/** The page that is open (none: null, they are chosen from). */
		const IPortRows* Page() const
		{
			if (Pages) { return &*Pages; }
			if (Trophies) { return &*Trophies; }
			if (Updates) { return &*Updates; }
			if (Achievements) { return &*Achievements; }
			return Window ? &*Window : nullptr;
		}
		const FPortList* List() const { return Pages ? &*Pages : nullptr; }
		const FClassicYesNo* Question() const { return Phase == EPhase::Warns && Asked ? &*Asked : nullptr; }
		bool WaitsForKey() const { return Phase == EPhase::Strikes; }
		bool IsTypedInto() const { return Phase == EPhase::Types; }

	private:
		/** The pages, in the order they are chosen from. */
		enum class EKind : uint8 { Window, Controls, Enhancements, Balance, Trophies, Achievements, Updates };
		enum class EPhase : uint8 { Chooses, Warns, Strikes, Types, LetsGo, Over };

		IPortRows* Open() { return const_cast<IPortRows*>(Page()); }
		/** Which page is to be opened is asked; and the open page is, standing on a row. */
		void AskWhich();
		void AskPage(int32 StandsOn);
		/** The open page's rows as they are now, and what each is set to. */
		std::vector<FClassicChoice::FRow> RowsNow() const;
		void Show(int32 StandsOn);
		/** The choice was answered with a row, or left. */
		void Go(int32 Row);
		/** The row it stands on is changed or taken: the sound of that. */
		int32 Choose(const Simulation::FClassicPad& Pad);
		/** It is asked first whether that may be; the row waits. */
		void Warn(int32 Row, int32 Message);
		int32 Strike(const Simulation::FClassicPad& Pad);
		/** The text of the row it stands on is typed, until it is done or given up. */
		int32 Type(const Simulation::FClassicPad& Pad);
		void Hear();

		FClassicPen Pen;
		FClassicToldChoice& Rows;
		FPortOptions& Shared;
		FClassicPortParts Parts;
		EPhase Phase = EPhase::Chooses;
		std::optional<FPortList> Pages;
		std::optional<FWindowList> Window;
		std::optional<FClassicTrophyRows> Trophies;
		std::optional<FUpdateList> Updates;
		std::optional<FClassicAchievementRows> Achievements;
		/** What a text was before it was typed anew. */
		std::string TextBefore;
		/** Those there are. */
		std::vector<EKind> Offered;
		/** The page last opened, by its row. */
		int32 Which = 0;
		std::optional<FClassicYesNo> Asked;
	};
}
