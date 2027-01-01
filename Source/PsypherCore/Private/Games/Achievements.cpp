#include "Games/Achievements.h"

#include "Formats/Png.h"
#include "Foundation/WholeFiles.h"
#include "Games/WebPages.h"

#include <rc_client.h>
#include <rc_error.h>

#include <algorithm>
#include <system_error>
#include <utility>

namespace Psypher
{
	namespace
	{
		constexpr double RetrySeconds = 60.0, LeftSeconds = 10.0;
		/** From this number on the service's set holds words to the player, not achievements. */
		constexpr uint32 FirstWarning = 101000001;
		constexpr std::size_t PicturesAtOnce = 4;
		constexpr std::size_t MostPictureBytes = 1 << 20;
		constexpr uint32 WidestPicture = 256;
		constexpr std::string_view SecureAddress = "https://";
		constexpr int32 Granted = 200;

		const char* SystemName()
		{
#if defined(_WIN32)
			return "Windows";
#elif defined(__ANDROID__)
			return "Android";
#elif defined(__APPLE__)
			return "macOS";
#else
			return "Linux";
#endif
		}

		std::string AgentOf(rc_client_t* Client, const std::string& Version)
		{
			char Library[64]{};
			rc_client_get_user_agent_clause(Client, Library, sizeof Library);
			return "Psypher/" + Version + " (" + SystemName() + ") " + Library;
		}

		/** The service turned the account down, rather than not answering. */
		bool IsRefusal(int Result) { return Result == RC_INVALID_CREDENTIALS || Result == RC_EXPIRED_TOKEN || Result == RC_ACCESS_DENIED; }

		std::string Text(const char* Words) { return Words != nullptr ? std::string(Words) : std::string(); }

		/** A name can be a picture's: it names a file here. */
		bool IsPictureName(std::string_view Name)
		{
			return !Name.empty() && std::ranges::all_of(Name, [](char Letter)
			{
				return (Letter >= '0' && Letter <= '9') || (Letter >= 'a' && Letter <= 'z') || (Letter >= 'A' && Letter <= 'Z');
			});
		}

		std::optional<std::vector<uint8>> FileBytes(const std::filesystem::path& File)
		{
			auto Read = ReadWholeFile(File);
			return Read ? std::move(*Read) : std::nullopt;
		}

		std::optional<FTexture> PictureOf(std::span<const uint8> File)
		{
			if (MostPictureBytes < File.size()) { return std::nullopt; }
			auto Read = ReadPng(File);
			return Read && Read->Width <= WidestPicture && Read->Height <= WidestPicture ? std::optional(std::move(*Read)) : std::nullopt;
		}
	}

	struct FAchievements::FQuestion
	{
		uint32 Number = 0;
		rc_client_server_callback_t Answered = nullptr;
		void* Data = nullptr;

		void Answer(int32 Status, const std::string& Body) const
		{
			rc_api_server_response_t Response{};
			Response.body = Body.c_str();
			Response.body_length = Body.size();
			Response.http_status_code = Status != 0 ? Status : RC_API_SERVER_RESPONSE_RETRYABLE_CLIENT_ERROR;
			Answered(&Response, Data);
		}
	};

	void FAchievements::FClosing::operator()(rc_client_t* InClient) const { rc_client_destroy(InClient); }

	struct FAchievements::FCallbacks
	{
		static FAchievements& Owner(const rc_client_t* Client) { return *static_cast<FAchievements*>(rc_client_get_userdata(Client)); }

		static uint32_t RC_CCONV ReadMemory(uint32_t Address, uint8_t* Bytes, uint32_t Count, rc_client_t* Client)
		{
			const IConsoleMemory* const Of = Owner(Client).Memory;
			return Of != nullptr ? Of->Read(Address, {Bytes, Count}) : 0;
		}

		static void RC_CCONV Ask(const rc_api_request_t* Request, rc_client_server_callback_t Answered, void* Data, rc_client_t* Client)
		{
			FAchievements& Self = Owner(Client);
			// Where it cannot be asked, the library hears so with the next answers, as it does of a server that is not reached.
			const uint32 Number = Self.Web.Ask({Text(Request->url), Text(Request->post_data), Self.Agent});
			Self.Questions.push_back({Number, Answered, Data});
		}

		static void RC_CCONV Told(const char* Message, const rc_client_t* Client) { Owner(Client).Log("RetroAchievements: " + Text(Message)); }

		static void RC_CCONV SignedIn(int Result, const char*, rc_client_t* Client, void*)
		{
			FAchievements& Self = Owner(Client);
			if (Result == RC_ABORTED) { return; }
			if (Result == RC_OK)
			{
				const rc_client_user_t* const User = rc_client_get_user_info(Client);
				Self.Name = Text(User->username);
				Self.Token = Text(User->token);
				Self.Player = Text(User->display_name);
				Self.Problem = ESignInProblem::None;
				Self.WriteAccount();
				Self.LoadSet();
				return;
			}
			const bool bRefused = IsRefusal(Result);
			if (!Self.Token.empty() && !bRefused)
			{
				Self.State = EAchievementsState::Unreachable;
				Self.RetryIn = RetrySeconds;
				return;
			}
			Self.SignOut();
			Self.Problem = bRefused ? ESignInProblem::Refused : ESignInProblem::Unreachable;
		}

		static void RC_CCONV SetLoaded(int Result, const char*, rc_client_t* Client, void*)
		{
			FAchievements& Self = Owner(Client);
			switch (Result)
			{
			case RC_ABORTED: break;
			case RC_OK:
			{
				Self.State = EAchievementsState::Ready;
				const FAchievementsStatus Now = Self.Status();
				Self.Log("RetroAchievements: " + std::to_string(Now.Unlocked) + " of " + std::to_string(Now.Count) + " achievements unlocked");
				break;
			}
			case RC_NO_GAME_LOADED:
				Self.State = EAchievementsState::UnknownGame;
				Self.Log("RetroAchievements does not know the game");
				break;
			default:
				Self.State = EAchievementsState::Unreachable;
				Self.RetryIn = RetrySeconds;
				break;
			}
		}

		static void RC_CCONV Happened(const rc_client_event_t* Event, rc_client_t* Client)
		{
			FAchievements& Self = Owner(Client);
			switch (Event->type)
			{
			case RC_CLIENT_EVENT_ACHIEVEMENT_TRIGGERED:
			{
				const rc_client_achievement_t& Unlocked = *Event->achievement;
				if (FirstWarning <= Unlocked.id)
				{
					// Its words to a client it does not know are of hardcore unlocks, which there are none of here.
					Self.Log("RetroAchievements: " + Text(Unlocked.title) + ": " + Text(Unlocked.description));
					break;
				}
				const std::string Badge = Unlocked.badge_name;
				Self.NamePicture(Badge, Unlocked.badge_url);
				Self.Notices.push_back({Text(Unlocked.title), Badge});
				Self.Log("RetroAchievements: unlocked " + Text(Unlocked.title));
				break;
			}
			case RC_CLIENT_EVENT_SERVER_ERROR:
				Self.Log("RetroAchievements answered with an error: " + Text(Event->server_error->error_message));
				break;
			case RC_CLIENT_EVENT_DISCONNECTED: Self.Log("RetroAchievements cannot be reached: what was unlocked is sent once it can be"); break;
			case RC_CLIENT_EVENT_RECONNECTED: Self.Log("RetroAchievements was reached again, and has everything unlocked"); break;
			default: break;
			}
		}
	};

	FAchievements::FAchievements(IWebPages& InWeb, const std::string& Version, std::filesystem::path InFolder, FLogged InLogged)
		: Web(InWeb), Folder(std::move(InFolder)), Log(std::move(InLogged)), Client(rc_client_create(&FCallbacks::ReadMemory, &FCallbacks::Ask))
	{
		rc_client_set_userdata(Client.get(), this);
		// The service allows a port casual mode alone.
		rc_client_set_hardcore_enabled(Client.get(), 0);
		rc_client_set_event_handler(Client.get(), &FCallbacks::Happened);
		rc_client_enable_logging(Client.get(), RC_CLIENT_LOG_LEVEL_WARN, &FCallbacks::Told);
		Agent = AgentOf(Client.get(), Version);
		ReadAccount();
	}

	FAchievements::~FAchievements()
	{
		// The library frees what it keeps for a question as the question is answered.
		Log = [](const std::string&) {};
		while (!Questions.empty())
		{
			for (const FQuestion& Question : std::exchange(Questions, {}))
			{
				rc_api_server_response_t Unanswered{};
				Unanswered.http_status_code = RC_API_SERVER_RESPONSE_CLIENT_ERROR;
				Question.Answered(&Unanswered, Question.Data);
			}
		}
	}

	void FAchievements::BeginGame(const IConsoleMemory& InMemory)
	{
		Memory = &InMemory;
		if (IsReady()) { rc_client_reset(Client.get()); }
		else if (State == EAchievementsState::Loading) { LoadSet(); }
		else if (State == EAchievementsState::SignedOut && !Token.empty()) { SignInAgain(); }
	}

	void FAchievements::EndGame()
	{
		Memory = nullptr;
		Notices.clear();
		GivenUpIn = LeftSeconds;
		// Its addresses cannot be looked at any longer.
		if (State == EAchievementsState::Loading) { rc_client_unload_game(Client.get()); }
	}

	FAchievementsStatus FAchievements::Status() const
	{
		FAchievementsStatus Now{State, Problem, Player};
		if (IsReady())
		{
			rc_client_user_game_summary_t Summary{};
			rc_client_get_user_game_summary(Client.get(), &Summary);
			Now.Unlocked = static_cast<int32>(Summary.num_unlocked_achievements);
			Now.Count = static_cast<int32>(Summary.num_core_achievements);
		}
		return Now;
	}

	bool FAchievements::SignIn(const std::string& InName, const std::string& Password)
	{
		if (State != EAchievementsState::SignedOut || InName.empty() || Password.empty()) { return false; }
		State = EAchievementsState::SigningIn;
		Problem = ESignInProblem::None;
		rc_client_begin_login_with_password(Client.get(), InName.c_str(), Password.c_str(), &FCallbacks::SignedIn, nullptr);
		return State == EAchievementsState::SigningIn;
	}

	void FAchievements::SignInAgain()
	{
		State = EAchievementsState::SigningIn;
		rc_client_begin_login_with_token(Client.get(), Name.c_str(), Token.c_str(), &FCallbacks::SignedIn, nullptr);
	}

	void FAchievements::SignOut()
	{
		State = EAchievementsState::SignedOut;
		Problem = ESignInProblem::None;
		Name.clear();
		Token.clear();
		Player.clear();
		Notices.clear();
		rc_client_logout(Client.get());
		std::error_code Ignored;
		std::filesystem::remove(Folder / "Account.txt", Ignored);
	}

	void FAchievements::ReadAccount()
	{
		const std::optional<std::vector<uint8>> Bytes = FileBytes(Folder / "Account.txt");
		if (!Bytes) { return; }
		const std::string Kept(Bytes->begin(), Bytes->end());
		const std::size_t NameEnd = Kept.find('\n');
		if (NameEnd == std::string::npos) { return; }
		Name = Kept.substr(0, NameEnd);
		Token = Kept.substr(NameEnd + 1, Kept.find('\n', NameEnd + 1) - NameEnd - 1);
		Player = Name;
	}

	void FAchievements::WriteAccount()
	{
		const std::filesystem::path File = Folder / "Account.txt";
		const std::string Kept = Name + "\n" + Token + "\n";
		if (const std::optional<FError> Unwritten = ReplaceWholeFile(File, {reinterpret_cast<const uint8*>(Kept.data()), Kept.size()}))
		{
			Log("The RetroAchievements sign-in is not kept: " + Unwritten->Message);
			return;
		}
		// The token signs in as the player: on a shared computer nobody else's business.
		std::error_code Ignored;
		std::filesystem::permissions(File, std::filesystem::perms::owner_read | std::filesystem::perms::owner_write, Ignored);
	}

	void FAchievements::LoadSet()
	{
		State = EAchievementsState::Loading;
		if (Memory != nullptr) { rc_client_begin_load_game(Client.get(), std::string(GameHash).c_str(), &FCallbacks::SetLoaded, nullptr); }
	}

	void FAchievements::Update(double Seconds)
	{
		if (State == EAchievementsState::Unreachable && (RetryIn -= Seconds) <= 0.0)
		{
			if (rc_client_get_user_info(Client.get()) != nullptr) { LoadSet(); }
			else { SignInAgain(); }
		}
		if (Memory == nullptr && 0.0 < GivenUpIn && (GivenUpIn -= Seconds) <= 0.0 && IsReady())
		{
			rc_client_unload_game(Client.get());
			State = EAchievementsState::Loading;
		}
		TakeAnswers();
		TakePictures();
		if (State != EAchievementsState::SignedOut) { rc_client_idle(Client.get()); }
	}

	void FAchievements::TakeAnswers()
	{
		// An answer may bring the library to its next question, which waits for the next time.
		std::vector<std::pair<FQuestion, FWebAnswer>> Answers;
		std::erase_if(Questions, [&](const FQuestion& Question)
		{
			std::optional<FWebAnswer> Answer = Question.Number != 0 ? Web.TakeAnswer(Question.Number) : FWebAnswer{};
			if (Answer) { Answers.emplace_back(Question, std::move(*Answer)); }
			return Answer.has_value();
		});
		for (const auto& [Question, Answer] : Answers) { Question.Answer(Answer.Status, Answer.Body); }
	}

	void FAchievements::Follow()
	{
		if (IsReady()) { rc_client_do_frame(Client.get()); }
	}

	std::vector<FAchievement> FAchievements::List()
	{
		std::vector<FAchievement> Listed;
		if (!IsReady()) { return Listed; }
		rc_client_achievement_list_t* const Found =
			rc_client_create_achievement_list(Client.get(), RC_CLIENT_ACHIEVEMENT_CATEGORY_CORE, RC_CLIENT_ACHIEVEMENT_LIST_GROUPING_LOCK_STATE);
		for (uint32 Bucket = 0; Bucket < Found->num_buckets; ++Bucket)
		{
			for (uint32 Index = 0; Index < Found->buckets[Bucket].num_achievements; ++Index)
			{
				const rc_client_achievement_t& One = *Found->buckets[Bucket].achievements[Index];
				if (FirstWarning <= One.id) { continue; }
				const bool bUnlocked = One.state == RC_CLIENT_ACHIEVEMENT_STATE_UNLOCKED;
				Listed.push_back({Text(One.title), Text(One.description), static_cast<int32>(One.points), bUnlocked,
					bUnlocked ? std::string() : One.measured_progress});
			}
		}
		rc_client_destroy_achievement_list(Found);
		std::ranges::stable_partition(Listed, [](const FAchievement& One) { return !One.bUnlocked; });
		return Listed;
	}

	std::optional<FAchievementNotice> FAchievements::TakeNotice()
	{
		if (Notices.empty()) { return std::nullopt; }
		FAchievementNotice Next = std::move(Notices.front());
		Notices.pop_front();
		return Next;
	}

	void FAchievements::NamePicture(const std::string& PictureName, const char* Address)
	{
		if (IsPictureName(PictureName) && Address != nullptr && std::string_view(Address).starts_with(SecureAddress)) { Pictures[PictureName].Address = Address; }
	}

	std::filesystem::path FAchievements::PictureFile(const std::string& PictureName) const { return Folder / "Badges" / (PictureName + ".png"); }

	const FTexture* FAchievements::Badge(const std::string& PictureName)
	{
		const auto Found = Pictures.find(PictureName);
		if (Found == Pictures.end()) { return nullptr; }
		FPicture& Picture = Found->second;
		if (!std::exchange(Picture.bSought, true))
		{
			if (const std::optional<std::vector<uint8>> Kept = FileBytes(PictureFile(PictureName))) { Picture.Image = PictureOf(*Kept); }
			if (!Picture.Image) { PicturesWanted.push_back(PictureName); }
		}
		return Picture.Image ? &*Picture.Image : nullptr;
	}

	void FAchievements::TakePictures()
	{
		std::size_t Waiting = 0;
		for (auto& [PictureName, Picture] : Pictures)
		{
			if (Picture.Question == 0) { continue; }
			const std::optional<FWebAnswer> Answer = Web.TakeAnswer(Picture.Question);
			if (!Answer)
			{
				++Waiting;
				continue;
			}
			Picture.Question = 0;
			const std::span<const uint8> Bytes(reinterpret_cast<const uint8*>(Answer->Body.data()), Answer->Body.size());
			if (Answer->Status == Granted) { Picture.Image = PictureOf(Bytes); }
			// Kept for the next session; without it the picture is only asked for again.
			if (Picture.Image) { (void)ReplaceWholeFile(PictureFile(PictureName), Bytes); }
		}
		for (; Waiting < PicturesAtOnce && !PicturesWanted.empty(); ++Waiting)
		{
			FPicture& Picture = Pictures[PicturesWanted.front()];
			Picture.Question = Web.Ask({Picture.Address, {}, Agent});
			PicturesWanted.pop_front();
		}
	}
}
