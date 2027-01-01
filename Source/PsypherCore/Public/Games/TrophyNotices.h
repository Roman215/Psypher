#pragma once

#include "Formats/TrophyPack.h"
#include "Presentation/DisplayList.h"
#include "Presentation/Interface/TrophyNotice.h"
#include "Simulation/PortOptions.h"

#include <deque>
#include <memory>
#include <optional>
#include <span>
#include <string>

namespace Psypher
{
	struct FScenePictures;

	/** What is told over the game, whichever mode is played: the trophies earned, one after another, and the port's own lines. */
	class FTrophyNotices
	{
	public:
		/** The PS3's dress, which the notices are shown in from the next on where that is wanted (none: not there, they are plain). */
		void Dress(std::shared_ptr<const Presentation::FNoticeDress> InDress) { Own = std::move(InDress); }
		bool HasDress() const { return Own != nullptr; }

		/** To be told of, by their numbers; those that are waited with yet, and the one a notice tells of now. */
		void Tell(std::span<const int32> Numbers) { Waiting.insert(Waiting.end(), Numbers.begin(), Numbers.end()); }
		const std::deque<int32>& Waits() const { return Waiting; }
		const std::optional<int32>& Told() const { return Number; }
		/** The next notice is to come up. */
		bool IsDue() const { return !Waiting.empty() && Notice == nullptr; }
		/** It does, for one of these trophies, in the letters of the game's interface: the chime it comes with (null: it is none of them). */
		PSYPHERCORE_API std::shared_ptr<const PlayStation3::FSystemSound> PutUp(std::span<const FTrophy> Trophies, ETrophyStyle Style,
			FScenePictures& Pictures, const Presentation::FInterfaceArtwork& Artwork);
		/** Nothing is told of, nor waits to be. An achievement of the player's then is, plainly, with its picture (null: it has none): the
		 * chime it comes with. */
		bool IsFree() const { return Waiting.empty() && Notice == nullptr; }
		PSYPHERCORE_API std::shared_ptr<const PlayStation3::FSystemSound> PutUpAchievement(const std::string& Title, const FTexture* Badge,
			FScenePictures& Pictures, const Presentation::FInterfaceArtwork& Artwork);
		/** The one that is up stands on in the letters of an interface made anew. */
		PSYPHERCORE_API void MakeAnew(std::span<const FTrophy> Trophies, const Presentation::FInterfaceArtwork& Artwork);

		/** One of the port's lines is told; and which is (none: nothing is). */
		void TellLine(int32 Which) { Line.Tell(Which); }
		std::optional<int32> LineTold() const { return Line.Told(); }

		/** What is up laid over a frame, and a frame less of it; without an interface (null) no line is. */
		PSYPHERCORE_API void Show(Presentation::FDisplayFrame& Over, const Presentation::FInterfaceArtwork* Artwork);

	private:
		std::deque<int32> Waiting;
		/** The dress there is, and the one the notice that is up has. */
		std::shared_ptr<const Presentation::FNoticeDress> Own, Wears;
		std::unique_ptr<Presentation::FTrophyNotice> Notice;
		std::optional<int32> Number;
		uint32 Drawn = 0;
		Presentation::FDisplayList List;
		Presentation::FToldLine Line;
	};
}
