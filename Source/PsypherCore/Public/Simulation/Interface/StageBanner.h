#pragma once

#include "Simulation/Interface/InterfaceScreen.h"

namespace Psypher
{
	struct FMapStageFields;

	/** Words that come up once and are gone once they have played through. */
	class PSYPHERCORE_API FPassingWords
	{
	public:
		void SetAnimations(const FSpriteAnimationSet* Set) { Picture.SetAnimations(Set); }
		void Clear() { Picture.Restart(-1, 1.0f); }
		void Finish();
		/** The interface's animation they play, or -1. */
		int32 Playing() const { return Picture.Playing(); }

	protected:
		FScreenSprite Picture;
	};

	/** The words as a stage opens, or a battle begins on one that had none: what is to be met there. */
	class PSYPHERCORE_API FStageBanner : public FPassingWords
	{
	public:
		static constexpr int32 View = 61;

		/** For a map stage and whether its battle is on; a round's boss comes without any. */
		void Show(const FMapStageFields& Map, bool bBattle);
	};

	/** The words of a level gained, as her experience's bar comes to it. */
	class PSYPHERCORE_API FLevelUpWords : public FPassingWords
	{
	public:
		static constexpr int32 View = 62;

		void Show();
		/** How often they have come up: each time from their start. */
		uint32 Times() const { return Shown; }

	private:
		uint32 Shown = 0;
	};
}
