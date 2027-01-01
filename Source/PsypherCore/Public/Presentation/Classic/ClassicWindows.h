#pragma once

#include "Presentation/Classic/ClassicArchive.h"
#include "Presentation/Classic/ClassicBookPlate.h"
#include "Presentation/Classic/ClassicPanels.h"
#include "Presentation/Classic/ClassicSign.h"

#include <functional>
#include <optional>

namespace Psypher::Simulation
{
	class FClassicActor;
	class FClassicPad;
	class FClassicWorld;
}

namespace Psypher::Presentation
{
	/** Words that are not seen for what is open over them: all that is asked for by each step, a lesson's, the middle's. */
	struct FClassicCovered
	{
		bool bAll = false, bLesson = false, bMiddle = false;
	};

	/** The Classic interface as the game has it open: one window of each kind, and the sounds they make. */
	class FClassicWindows
	{
	public:
		/** `Plays` hears the number of each sound. */
		PSYPHERCORE_API FClassicWindows(const FClassicPen& InPen, std::function<void(int32)> InPlays);

		/** Up for as long as each step asks for it: a line in the middle, a hint at the foot, the name of one in the area. */
		PSYPHERCORE_API void Say(int32 Message);
		/** A line in the middle that stays for three seconds of itself. */
		PSYPHERCORE_API void Tell(int32 Message);
		/** A stage's line: whatever else is asked for meanwhile, it stands. */
		void SayForStage(int32 Message);
		PSYPHERCORE_API void Hint(int32 Message);
		/** While the lessons are given no hint is. */
		void BarHints(bool bBarred) { bNoHints = bBarred; }
		/** A lesson's words in the tall box at the foot: standing until they are taken away, or up for as long as each step asks for
		 * them. */
		PSYPHERCORE_API void Teach(int32 Message, bool bStands);
		void EndTeaching()
		{
			if (Lesson) { Lesson->Close(); }
		}
		void Name(int32 Message, const Simulation::FClassicActor& Of, float Aside) { Named = {Message, &Of, Aside}; }
		/** The name of what lies at a place on the screen, over it. */
		void Name(int32 Message, const std::array<float, 2>& At) { Named = {Message, nullptr, 0.0f, At}; }

		/** A book's plate, up until it is taken away. */
		PSYPHERCORE_API void ShowPlate(int32 Book, const FClassicBookStanding& Standing);
		void HidePlate() { Plate.reset(); }

		/** A question by yes or no; its answer, once. `bMayLeave`: it may be left without either. */
		PSYPHERCORE_API void Ask(int32 Message, FClassicYesNo::EChoice StandsOn, bool bMayLeave = true);
		PSYPHERCORE_API FClassicYesNo::EAnswer TakeAnswer();
		/** A choice of rows; the one taken (`FClassicChoice::LeftIt`: none), once. */
		PSYPHERCORE_API void Choose(const FClassicChoice::FAsked& Asked);
		PSYPHERCORE_API std::optional<int32> TakeChosen();

		/** The game's own sign over all, until it has gone by itself. */
		void ShowSign(const FSpriteSheet& Art) { Sign.emplace(Art); }
		bool ShowsSign() const { return Sign.has_value(); }

		/** The archive of the story, over all that is in the area, until it has been left; `bSounds`: heard as it is gone over. */
		void OpenArchive(FStoryArchive& Story, bool bSounds) { Table.emplace(Pen, Story, bSounds); }
		bool ShowsArchive() const { return Table && Table->IsOpen(); }

		/** One of them waits for an answer, or tells what has to be read first. */
		bool AreAsking() const { return ShowsSign() || ShowsArchive() || Question() != nullptr || Choice() != nullptr; }
		/** A step of them, after all in the area have had theirs (none is there: null); then they are drawn. */
		PSYPHERCORE_API void Step(const Simulation::FClassicPad& Pad, const Simulation::FClassicWorld* World, float Zoom);
		PSYPHERCORE_API void Draw(FDisplayList& List, const FClassicCovered& Covered = {});

		/** What is up (none: null). */
		const FClassicLine* Line() const { return Middle ? &*Middle : nullptr; }
		const FClassicHint* FootLine() const { return Foot ? &*Foot : nullptr; }
		const FClassicHint* LessonLine() const { return Lesson ? &*Lesson : nullptr; }
		const FClassicYesNo* Question() const { return Asked && !bAnswered ? &*Asked : nullptr; }
		const FClassicChoice* Choice() const { return Rows && !bChosen ? &Rows->Choice : nullptr; }
		const FClassicBookPlate* BookPlate() const { return Plate ? &*Plate : nullptr; }
		const FClassicArchive* Archive() const { return Table ? &*Table : nullptr; }
		int32 NameShown() const { return Tag.Shown(); }

	private:
		void Play(int32 Sound) const
		{
			if (Sound != 0) { Plays(Sound); }
		}

		FClassicPen Pen;
		std::function<void(int32)> Plays;

		std::optional<FClassicLine> Middle;
		std::optional<FClassicHint> Foot;
		std::optional<FClassicHint> Lesson;
		bool bNoHints = false;
		std::optional<FClassicBookPlate> Plate;
		std::optional<FClassicYesNo> Asked;
		bool bAnswered = false;
		std::optional<FClassicToldChoice> Rows;
		bool bChosen = false;
		std::optional<FClassicArchive> Table;
		std::optional<FClassicSign> Sign;
		FClassicNameTag Tag;
		struct FNamed
		{
			int32 Message = 0;
			const Simulation::FClassicActor* Of = nullptr;
			float Aside = 0.0f;
			std::array<float, 2> At{};
		};
		std::optional<FNamed> Named;
	};
}
