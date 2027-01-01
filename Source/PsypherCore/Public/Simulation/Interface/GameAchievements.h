#pragma once

#include "Foundation/Types.h"

#include <optional>
#include <span>
#include <string>
#include <vector>

namespace Psypher
{
	struct FTexture;

	/** How far the player's achievements are from being followed. */
	enum class EAchievementsState : uint8
	{
		/** Nobody is signed in: nothing is asked of RetroAchievements. */
		SignedOut,
		SigningIn,
		/** Signed in; the game's achievements are on their way. */
		Loading,
		Ready,
		/** RetroAchievements does not know the game, or no longer. */
		UnknownGame,
		/** RetroAchievements did not answer; it is asked again after a while. */
		Unreachable,
		Count
	};

	/** Why the last try to sign in failed. */
	enum class ESignInProblem : uint8
	{
		None,
		/** The name or the password was wrong, or the sign-in kept from before no longer holds. */
		Refused,
		Unreachable,
	};

	struct FAchievementsStatus
	{
		EAchievementsState State = EAchievementsState::SignedOut;
		ESignInProblem Problem = ESignInProblem::None;
		/** Whose achievements they are; empty while nobody is signed in or was before. */
		std::string Player{};
		/** How many are unlocked, of how many; both 0 until they are known. */
		int32 Unlocked = 0;
		int32 Count = 0;

		bool operator==(const FAchievementsStatus&) const = default;
	};

	/** One of the game's achievements, as RetroAchievements words it (in English). */
	struct FAchievement
	{
		std::string Title;
		std::string Description;
		int32 Points = 0;
		bool bUnlocked = false;
		/** How far the player is, "3/10" or "30%"; empty where it is not counted or done. */
		std::string Progress{};
	};

	/** An achievement unlocked, which the player is told over the game. */
	struct FAchievementNotice
	{
		std::string Title;
		/** Its picture's name. */
		std::string Badge{};
	};

	/** The memory of the console the original runs on, which the conditions of the achievements are read against. */
	class IConsoleMemory
	{
	public:
		virtual ~IConsoleMemory() = default;
		/** The bytes from an address on; how many of them are known (0: nothing is known there). */
		virtual uint32 Read(uint32 Address, std::span<uint8> Into) const = 0;
	};

	/** The Classic game's achievements at RetroAchievements, as the game and its menu know them. */
	class IGameAchievements
	{
	public:
		virtual ~IGameAchievements() = default;
		virtual FAchievementsStatus Status() const = 0;
		/** Signs in, once: from then on the program signs in by itself, without the password, which it does not keep. False while it cannot
		 * ask. */
		virtual bool SignIn(const std::string& Name, const std::string& Password) = 0;
		/** Forgets the player: nothing is asked of RetroAchievements until they sign in again. */
		virtual void SignOut() = 0;
		/** The achievements as they stand now, the ones still to unlock first. */
		virtual std::vector<FAchievement> List() = 0;

		/** The game begins, as if its console had just been started, whose memory this is until the game is left. */
		virtual void BeginGame(const IConsoleMemory& InMemory) = 0;
		virtual void EndGame() = 0;
		/** It took a step, which is one of its console's pictures, and the memory is as that left it. */
		virtual void Follow() = 0;
		/** The next to be told, the oldest first. */
		virtual std::optional<FAchievementNotice> TakeNotice() = 0;
		/** The picture of that name (null: it has not come yet, or never will). */
		virtual const FTexture* Badge(const std::string& Name) = 0;
	};
}
