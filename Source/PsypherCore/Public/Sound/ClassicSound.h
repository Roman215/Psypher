#pragma once

#include "Simulation/Classic/ClassicWorld.h"
#include "Sound/SoundEffects.h"
#include "Sound/SoundNumbers.h"

#include <vector>

namespace Psypher
{
	class FSoundManager;

	/**
	 * What the Classic mode sounds like: each of its numbers played as its record has it, again, beside itself or once for whose
	 * it is, and what those in an area sound with: heard from where they are for as long as it lasts, and ended as they go.
	 */
	class FClassicSound final : public Simulation::IClassicSounds, public Simulation::ISpriteEvents
	{
	public:
		PSYPHERCORE_API explicit FClassicSound(FSoundManager& InManager);

		/** The area that is heard from now on, by its number; and none, all of it ended. */
		PSYPHERCORE_API void Enter(const Simulation::FClassicWorld& InWorld, Simulation::FLibraryRand& InRandom, int32 InArea);
		PSYPHERCORE_API void Leave();

		/** A sound of the game's own, nowhere: its handle (0: nothing plays). */
		PSYPHERCORE_API int32 Start(int32 Number);
		void Play(int32 Number) override { (void)Start(Number); }
		PSYPHERCORE_API void PlayOf(Simulation::FClassicActor& Of, int32 Number) override;
		PSYPHERCORE_API void PlayOf(Simulation::FClassicPicture& Of, const std::array<float, 2>& At, int32 Number) override;
		PSYPHERCORE_API void Stop(uint64 Voice) override;
		PSYPHERCORE_API void Stop(uint64 Voice, int32 Number) override;
		PSYPHERCORE_API void EndLoops(uint64 Voice) override;
		/** What the parts of the area itself sound with is heard alike from everywhere. */
		PSYPHERCORE_API void OnSpriteEvent(const FSpriteEventValues& Values) override;

		/** Behind the area's step and its drawing: each sound goes with whose it is. */
		PSYPHERCORE_API void Step();

		/** The voices among them are the English ones. */
		bool bEnglish = false;
		/** Nothing of the area is heard: a scene is told in it, or it goes dark to be left. */
		bool bSilent = false;

	private:
		struct FFollowed
		{
			uint32 Handle = 0;
			uint64 Voice = 0;
			int32 Level = 0;
			/** It is heard alike from everywhere. */
			bool bUnplaced = false;
			/** Whose it is has gone. */
			bool bLeft = false;
		};

		int32 CueOf(const SoundNumbers::FSoundRecord& Record) const;
		/** A record's level as it is drawn anew for each sound. */
		int32 Rolled(const SoundNumbers::FSoundRecord& Record);
		int32 Start(int32 Number, uint64 Voice, const FSoundPoint* Point);
		void Follow(uint64& Voice, const std::array<float, 2>& At, int32 Number);
		FSoundPoint PointAt(const std::array<float, 2>& At) const;
		/** The loops of one that are flagged so die away. */
		void Fade(uint64 Voice, SoundNumbers::ERecordFlags Which);

		FSoundManager& Manager;
		const Simulation::FClassicWorld* World = nullptr;
		Simulation::FLibraryRand* Random = nullptr;
		int32 Area = 0;
		uint64 Voices = 0;
		std::vector<FFollowed> Followed;
	};
}
