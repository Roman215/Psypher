#pragma once

#include "Foundation/Result.h"
#include "Foundation/Types.h"
#include "Simulation/PortOptions.h"

#include <array>
#include <span>
#include <vector>

namespace Psypher
{
	/** What the buttons' configuration gives a button to, in its list's order. */
	namespace ButtonAction
	{
		constexpr std::size_t Attack = 0, Jump = 1, Skill = 2, Guard = 3, Berserk = 4, Evade = 5, Absorb = 6, Release = 7,
			ItemRing = 8, SkillMenu = 9, Map = 10, Count = 11;
	}
	/** Each one's button, by the game's codes for them. */
	using FButtonCodes = std::array<uint8, ButtonAction::Count>;
	inline constexpr FButtonCodes DefaultButtons{2, 1, 0, 0x16, 0x0B, 5, 0x12, 0x18, 3, 4, 0x15};
	inline constexpr uint8 ButtonCodes = 0x1A;
	/** A code is one an action may be given. */
	PSYPHERCORE_API bool MayPress(std::size_t Action, uint8 Code);

	/** The player's options (Refined), as a new game has them. */
	struct FGameOptions
	{
		/** The loudest a volume is, and the speech balloons' choice without any of them drawn. */
		static constexpr uint8 Loudest = 10, VoiceOnly = 5;

		/** How loud the music, the effects, the voices and the scenes' voices are; and both channels as one. */
		uint8 Music = Loudest, Effects = Loudest, Voices = Loudest, SceneVoices = Loudest;
		bool bMono = false;
		/** The speech balloons' colours, from 1. */
		uint8 Balloons = 1;
		/** The kind of item the ring turns to as a mixing begins (ItemRingKind): the mandragoras, as it starts. */
		uint8 MixingOpensAt = 5;
		/** A tap of down drops her through a floor, as cross with down does; the right stick shows the map while it is held. */
		bool bTapDropsThrough = false, bMapByStick = true;
		bool bEnglishVoices = true;
		/** Left out of what is drawn over the stage. */
		bool bNoRadar = false, bNoSmallMap = false, bNoExperience = false, bNoTips = false;
		/** The small gauges over bodies: all, hers alone, the foes' alone, none. */
		uint8 SmallGauges = 0;
		/** The camera stays on her, not ahead of her; and how near it closes in on a lone boss beside her (0 no nearer than
		 * the stage's own zoom, 1 to 0.92, any other to 1). */
		bool bCameraFixed = false;
		uint8 BossZoom = 1;
		FButtonCodes Buttons = DefaultButtons;
		/** What the port offers beside them. */
		FPortOptions Port;

		bool operator==(const FGameOptions&) const = default;

		/** A button of the pad does something in play: L2 and R2 only where an action is given to them, or what another button does. */
		PSYPHERCORE_API bool Uses(EPadButton Button) const;

		/** As they are kept in a file, and read from one. */
		PSYPHERCORE_API std::vector<uint8> Write() const;
		PSYPHERCORE_API static TResult<FGameOptions> Read(std::span<const uint8> Bytes);
	};
}
