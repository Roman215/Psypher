#pragma once

#include "Simulation/Classic/ClassicActor.h"

#include <memory>
#include <optional>

namespace Psypher::Simulation
{
	class FClassicFlags;
	class FClassicPad;

	/** The game around the room where its books lie: what Alice asks it there, and how it answers. */
	class IClassicRoom
	{
	public:
		enum class EAnswer : uint8 { None, Yes, No };
		/** The first questions of a game: how hard it is, and the voices' language. */
		enum class EChoice : uint8 { Difficulty, Voices };

		/** The books that lie there once all do. */
		static constexpr int32 Books = 7;

		virtual const FClassicPad& Pad() const = 0;
		virtual FClassicFlags& Flags() = 0;
		/** There are English voices to choose beside the Japanese ones. */
		virtual bool HasEnglishVoices() const = 0;
		/** How many books have been played to their end. */
		virtual int32 BooksTold() const = 0;

		/** For as long as each step asks: a line in the middle of the screen, a hint at its foot, the name of a thing over it (so
		 * far to the side of its middle). */
		virtual void Say(int32 Message) = 0;
		virtual void Hint(int32 Message) = 0;
		virtual void Name(int32 Message, const FClassicActor& Of, float Aside) = 0;
		/** What is told of a book is up from now on (none: of none). */
		virtual void ShowPlate(std::optional<int32> Book) = 0;

		/** A question by yes or no, that stands on yes; and how it was answered, once (left without an answer: no). */
		virtual void Ask(int32 Message) = 0;
		virtual EAnswer Answer() = 0;
		/** One of the first questions, standing on a row; and the row taken, once. */
		virtual void Choose(EChoice Which, int32 StandsOn) = 0;
		virtual std::optional<int32> Chosen() = 0;

		/** A sound begun (0: none plays), and whether it is still heard. */
		virtual int32 Play(int32 Sound) = 0;
		virtual bool IsHeard(int32 Playing) const = 0;
		/** The game's own sign is up. */
		virtual bool ShowsSign() const = 0;

		/** The story's scenes to be seen again are up, until they are left. */
		virtual void OpenArchive() = 0;
		virtual bool ShowsArchive() const = 0;
		/** A book is played from here on. */
		virtual void OpenBook(int32 Book) = 0;

	protected:
		~IClassicRoom() = default;
	};

	/** What Alice does in the room, by its number. */
	namespace AliceDoes
	{
		constexpr uint8 Questions = 0, ComesIn = 1, Free = 2, Crouches = 3, GoesToChair = 4, Sits = 5, GoesToCat = 6, PutsCatDown = 7,
			GoesToBook = 8, PutsBookBack = 9, OpensBook = 10, SeesArchive = 11;
	}

	/** Alice, who comes into the room and finds there her cat, her chair and the books; or who is back in her chair out of the
	 * archive, the cat in her lap. */
	PSYPHERCORE_API std::unique_ptr<FClassicActor> MakeClassicAlice(FClassicWorld& World, IClassicRoom& Room, bool bOutOfArchive = false);
	/** The arts the room is drawn from beside its area's. */
	PSYPHERCORE_API std::span<const FClassicArtFiles> ClassicRoomArts();
}
