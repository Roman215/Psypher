#include "Presentation/Classic/ClassicAchievementRows.h"

#include "Text/PortLines.h"

namespace Psypher::Presentation
{
	FClassicAchievementRows::FClassicAchievementRows(IGameAchievements& InFollowed, ELanguage InLanguage)
		: Followed(InFollowed), Language(InLanguage), Known(InFollowed.Status())
	{
		Make();
	}

	int32 FClassicAchievementRows::Title() const { return PortLine::Achievements; }

	bool FClassicAchievementRows::Follow()
	{
		FAchievementsStatus Now = Followed.Status();
		if (Now == Known) { return false; }
		Known = std::move(Now);
		Make();
		return true;
	}

	void FClassicAchievementRows::Make()
	{
		using EState = EAchievementsState;
		Rows.clear();
		if (IsSignedOut())
		{
			const bool bAsks = Known.State == EState::SigningIn, bRefused = Known.Problem == ESignInProblem::Refused, bFailed = Known.Problem != ESignInProblem::None;
			Rows.push_back({PortLine::AccountName, PortLine::AccountNameHelp});
			Rows.push_back({PortLine::AccountPassword, PortLine::AccountPasswordHelp});
			Rows.push_back({PortLine::SignIn, bRefused ? PortLine::SignInRefused : bFailed ? PortLine::SignInUnanswered : PortLine::SignInHelp,
				bAsks ? PortLine::SigningIn : bFailed ? PortLine::SignInFailed : 0});
			return;
		}
		const bool bReady = Known.State == EState::Ready;
		const auto Count = [this] { return GivenLine::Of(std::to_string(Known.Unlocked) + " / " + std::to_string(Known.Count)); };
		Rows.push_back({PortLine::SignedInAs, PortLine::SignedInAsHelp, GivenLine::Of(Known.Player)});
		Rows.push_back({PortLine::Unlocked,
			Known.State == EState::Unreachable ? PortLine::AchievementsUnreachableHelp : Known.State == EState::UnknownGame ? PortLine::AchievementsUnknownHelp : PortLine::UnlockedHelp,
			bReady ? Count() : Known.State == EState::Unreachable ? PortLine::NoAnswer : Known.State == EState::UnknownGame ? PortLine::NotAvailable : PortLine::AchievementsLoading});
		for (const FAchievement& Each : Followed.List())
		{
			std::string Help = Each.Description + "\n" + std::string(PortLineIn(Language, PortLine::AchievementPoints)) + " " + std::to_string(Each.Points);
			if (Each.bUnlocked) { Help.append("    ").append(PortLineIn(Language, PortLine::AchievementHad)); }
			else if (!Each.Progress.empty()) { Help.append("    ").append(Each.Progress); }
			Rows.push_back({GivenLine::Of(Each.Title), GivenLine::Of(Help)});
		}
		Rows.push_back({PortLine::SignOut, PortLine::SignOutHelp});
	}

	int32 FClassicAchievementRows::HelpOf(int32 Place) const { return Typed == Place ? PortLine::TypingHelp : Rows[static_cast<std::size_t>(Place)].Help; }

	FListValue FClassicAchievementRows::Value(int32 Place) const
	{
		int32 Says = Rows[static_cast<std::size_t>(Place)].Says;
		if (const bool bPassword = IsSecret(Place); IsSignedOut() && Place <= PasswordRow)
		{
			std::string Shown = bPassword ? std::string(Password.size(), '*') : Name;
			if (Typed == Place) { Shown += '_'; }
			Says = Shown.empty() ? 0 : GivenLine::Of(Shown);
		}
		else if (Says == 0) { return {}; }
		return {.Shown = FListValue::EShown::Told, .Line = Says};
	}

	std::string* FClassicAchievementRows::TextOf(int32 Place)
	{
		if (Known.State != EAchievementsState::SignedOut || PasswordRow < Place) { return nullptr; }
		return Place == NameRow ? &Name : &Password;
	}

	bool FClassicAchievementRows::MayTake(int32 Place) const { return Known.State == EAchievementsState::SignedOut && IsLast(Place) && !Name.empty() && !Password.empty(); }

	void FClassicAchievementRows::Take(int32)
	{
		(void)Followed.SignIn(Name, Password);
		Password.assign(Password.size(), '\0');
		Password.clear();
	}

	void FClassicAchievementRows::SetBack() { Followed.SignOut(); }
}
