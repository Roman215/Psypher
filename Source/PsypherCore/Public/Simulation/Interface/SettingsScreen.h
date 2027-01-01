#pragma once

#include "Simulation/Interface/ListScreen.h"

#include <array>
#include <cstddef>
#include <vector>

namespace Psypher
{
	/** What an item of the settings' lists sets: one of the player's options, the difficulty, or all of them as a new game has
	 * them. */
	enum class ESetting : uint8
	{
		Difficulty, Output, Music, Effects, Voices, SceneVoices, Balloons, MixingOpens, DropsThrough, MapByStick, Language, Radar,
		SmallMap, SmallGauges, Experience, Tips, CameraFixed, BossZoom, Defaults, Count
	};

	/**
	 * The settings' lists (Refined): the game's, those of them the attic offers, and the display's. A value changed is the
	 * game's at once; confirm takes the last item alone, which sets the list's values as a new game has them.
	 */
	class PSYPHERCORE_API FSettingsScreen final : public FListScreen
	{
	public:
		enum class EKind : uint8 { Game, Attic, Display };

		explicit FSettingsScreen(EKind InKind);

		EKind Kind() const { return Which; }
		ESetting Setting(int32 Place) const { return Listed[static_cast<std::size_t>(Place)]; }
		FListValue Value(int32 Place) const override;
		int32 Help() const override;

	protected:
		void SetUp(const FScreenFrame& Frame) override;
		void WhileRunning(FScreenFrame& Frame) override;
		int32 LineOf(int32 Place) const override;
		/** As far as its values go; one that is held tells why. */
		void Change(FScreenFrame& Frame, int32 By) override;
		void Take() override;

	private:
		int32& ValueOf(ESetting Setting) { return Values[static_cast<std::size_t>(Setting)]; }
		int32 ValueOf(ESetting Setting) const { return Values[static_cast<std::size_t>(Setting)]; }
		/** The values given to the game. */
		void Give(FScreenFrame& Frame) const;

		EKind Which;
		std::vector<ESetting> Listed;
		std::array<int32, static_cast<std::size_t>(ESetting::Count)> Values{};
		/** Why the difficulty may not be changed here (its message), or -1. */
		int32 DifficultyHeld = -1;
	};
}
