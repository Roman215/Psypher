#pragma once

#include "Formats/Cri/CueSheet.h"
#include "Platforms/PlayStation3/SystemResource.h"
#include "Simulation/GameOptions.h"
#include "Sound/Cri/AtomExCueSheet.h"
#include "Sound/Cri/AtomExLibrary.h"
#include "Sound/Cri/AtomRack.h"
#include "Sound/RefinedSound.h"
#include "Sound/SoundManager.h"
#include "Sound/StageMusic.h"
#include "Sound/StageSounds.h"

#include <memory>
#include <span>
#include <vector>

namespace Psypher
{
	class FGameFiles;

	/** Whether a running game is heard, or only its conversations' voices are kept in time (a line lasts as long as its
	 * voice does). */
	enum class EStageHearing : uint8 { VoicesOnly, Whole };

	/**
	 * The sound of the running game, of the bound Refined archives: its banks (the music's, the game's own sounds', the
	 * characters' voices'), the sound manager they play on, and what it mixes, a game step's length at a time. It lasts as
	 * long as the game runs, so that music goes on from stage to stage.
	 */
	class FRefinedStageSound
	{
	public:
		static constexpr uint32 MixRate = 48000;

		/** Views is the display's list that the stage is drawn by. */
		PSYPHERCORE_API static TResult<std::unique_ptr<FRefinedStageSound>> Load(const FGameFiles& Files,
			const FRefinedParameters& Parameters, const Presentation::FDisplayList& Views, EStageHearing Hearing);

		FSoundManager& Manager() { return Sounds; }
		const FSoundManager& Manager() const { return Sounds; }
		FRefinedSound& Owner() { return Refined; }
		const FRefinedSound& Owner() const { return Refined; }
		/** What the stage speaks to, and its music; none where only the voices are. */
		const FStageSounds* Stage() const { return Heard.get(); }
		FStageMusic* Music() { return Played.get(); }
		const FStageMusic* Music() const { return Played.get(); }
		/** The player's volumes, both channels or one, and the voices' language. */
		PSYPHERCORE_API void ReadOptions(const FGameOptions& Options);

		/** A frame behind the game's logic: the volumes eased, the voices placed by the stage's view, the manager's step. */
		PSYPHERCORE_API void Step(const FRefinedView& View);
		/**
		 * A game step's length of sound mixed (the steps' lengths are not whole frames, so now and then it is a little
		 * longer), and that mix, left and right by turns. Between two steps only the mixer runs: the game may go on mixing
		 * while a stage is read, so that what plays does not break off.
		 */
		PSYPHERCORE_API void Mix();
		/** A sound that is none of the game's mixed in over the game's from the next step on, as loud as the effects are set. */
		PSYPHERCORE_API void Ring(std::shared_ptr<const PlayStation3::FSystemSound> Chime);
		std::span<const float> Mixed() const { return Mixture; }

	private:
		struct FBank
		{
			FBank(Cri::FCueSheet InCues, FByteSourcePtr Stream) : Cues(std::move(InCues)), Sheet(Cues, std::move(Stream)) {}
			Cri::FCueSheet Cues;
			Cri::FAtomExCueSheet Sheet;
		};
		static TResult<std::unique_ptr<FBank>> ReadBank(const FGameFiles& Files, std::string_view Name);

		FRefinedStageSound(Cri::FSoundConfiguration InConfiguration, std::vector<std::unique_ptr<FBank>> InBanks,
			const FRefinedParameters& Parameters, const Presentation::FDisplayList& Views, EStageHearing Hearing);

		Cri::FSoundConfiguration Configuration;
		std::vector<std::unique_ptr<FBank>> Banks;
		Cri::FAtomRack Rack;
		Cri::FAtomExLibrary Library;
		FSoundManager Sounds;
		FRefinedSound Refined;
		std::unique_ptr<FStageSounds> Heard;
		bool bHasEnglish = true;
		std::unique_ptr<FStageMusic> Played;
		/** The sound owed to the steps so far, in frames of the mix times FramesASecond. */
		int64 Owed = 0;
		std::vector<float> Mixture;
		/** The sound rung, how much of it has been heard, and how loud. */
		std::shared_ptr<const PlayStation3::FSystemSound> Rung;
		std::size_t RungUpTo = 0;
		float RungLevel = 1.0f;
	};
}
