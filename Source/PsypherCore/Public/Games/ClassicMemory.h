#pragma once

#include "Simulation/Interface/GameAchievements.h"

#include <vector>

namespace Psypher
{
	class FClassicChapter;
	class FClassicScenes;
	namespace Simulation { class FClassicFlags; struct FClassicSave; }

	/**
	 * The state of the Classic game as it lies in the PlayStation 2's memory while the American release runs there, at the places
	 * RetroAchievements reads it. Whatever else lies there is not known.
	 */
	class FClassicMemory final : public IConsoleMemory
	{
	public:
		/** The game as a step has left it. */
		struct FNow
		{
			const Simulation::FClassicSave& Game;
			/** The book that is played, and its scenes or the room's (none: null). */
			const FClassicChapter* Chapter = nullptr;
			const FClassicScenes* Scenes = nullptr;
			/** All stands, for the pause menu or her board; the archive is open; the staff roll goes by; it is asked who is sent to a battle. */
			bool bStands = false, bArchive = false, bStaffRoll = false, bSends = false;
		};

		PSYPHERCORE_API FClassicMemory();
		PSYPHERCORE_API void Follow(const FNow& Now);
		PSYPHERCORE_API uint32 Read(uint32 Address, std::span<uint8> Into) const override;

	private:
		/** Bytes that are known, one after another. */
		struct FPart
		{
			uint32 At = 0;
			std::vector<uint8> Bytes;
		};

		const FPart* PartOf(uint32 Address) const;
		void Put(uint32 Address, uint32 Value, std::size_t Bytes = 4);
		void PutFlags(uint32 Words, uint32 Bits, const Simulation::FClassicFlags& Told);
		void PutBody(const FNow& Now);
		void PutBattle(const FClassicChapter* Chapter);

		std::vector<FPart> Parts;
	};
}
