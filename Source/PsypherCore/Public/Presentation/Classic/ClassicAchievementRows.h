#pragma once

#include "Simulation/Interface/GameAchievements.h"
#include "Simulation/Interface/PortRows.h"

#include <optional>
#include <string>
#include <vector>

namespace Psypher
{
	enum class ELanguage : uint8;
}

namespace Psypher::Presentation
{
	/** RetroAchievements as a page of the port's options: the name and the password one signs in with, or the achievements, each with what
	 * it is for and how far one is. The last row signs in, or out. */
	class FClassicAchievementRows final : public IPortRows
	{
	public:
		/** They outlast the page. */
		PSYPHERCORE_API FClassicAchievementRows(IGameAchievements& InFollowed, ELanguage InLanguage);

		/** What is known of them has changed: the rows are made anew. */
		PSYPHERCORE_API bool Follow();

		int32 Title() const override;
		int32 Count() const override { return static_cast<int32>(Rows.size()); }
		int32 LineOf(int32 Place) const override { return Rows[static_cast<std::size_t>(Place)].Name; }
		PSYPHERCORE_API int32 HelpOf(int32 Place) const override;
		PSYPHERCORE_API FListValue Value(int32 Place) const override;
		void Change(int32, int32) override {}
		/** Signs out. */
		PSYPHERCORE_API void SetBack() override;
		void Hand(FPortOptions&) const override {}
		PSYPHERCORE_API bool MayTake(int32 Place) const override;
		/** Signs in. */
		PSYPHERCORE_API void Take(int32 Place) override;

		bool IsSignedOut() const { return Known.State == EAchievementsState::SignedOut || (Known.State == EAchievementsState::SigningIn && Known.Player.empty()); }
		/** The text of a row is the player's to type (none: it has none); it is a password, which is shown as stars. */
		PSYPHERCORE_API std::string* TextOf(int32 Place);
		bool IsSecret(int32 Place) const { return Place == PasswordRow; }
		/** A row's text is being typed (none: none is). */
		void SetTyped(std::optional<int32> Place) { Typed = Place; }

	private:
		static constexpr int32 NameRow = 0, PasswordRow = 1;

		struct FRow
		{
			int32 Name = 0, Help = 0, Says = 0;
		};

		void Make();

		IGameAchievements& Followed;
		ELanguage Language;
		FAchievementsStatus Known;
		std::vector<FRow> Rows;
		std::string Name, Password;
		std::optional<int32> Typed;
	};
}
