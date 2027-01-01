#pragma once

#include "Formats/Texture.h"
#include "Simulation/Interface/GameAchievements.h"

#include <deque>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

struct rc_client_t;

namespace Psypher
{
	class IWebPages;

	/**
	 * The Classic game's achievements at RetroAchievements, those of the PlayStation 2 game it is, followed by the service's own library
	 * as the service gives them: their conditions are read against the original's memory at every step, and what is unlocked is reported to
	 * the player's account. Casual mode only, which is what the service allows a port. Nothing is asked of it until the player signs in;
	 * then the name and a token of the service's are kept, never the password.
	 */
	class FAchievements final : public IGameAchievements
	{
	public:
		/** What the service knows the game's disc by: the American release's. */
		static constexpr std::string_view GameHash = "c009009a60892d20caf75c0b26a7047b";

		/** Takes a line for the log. */
		using FLogged = std::function<void(const std::string& Line)>;

		/** `Version` is the port's own; the account and the pictures are kept in the folder. The web outlasts it. */
		PSYPHERCORE_API FAchievements(IWebPages& InWeb, const std::string& Version, std::filesystem::path InFolder, FLogged InLogged);
		PSYPHERCORE_API ~FAchievements() override;
		FAchievements(const FAchievements&) = delete;
		FAchievements& operator=(const FAchievements&) = delete;

		/** Seconds of real time pass, whether the game goes on or stands: answers are taken in and what is due is asked. */
		PSYPHERCORE_API void Update(double Seconds);

		PSYPHERCORE_API FAchievementsStatus Status() const override;
		PSYPHERCORE_API bool SignIn(const std::string& InName, const std::string& Password) override;
		PSYPHERCORE_API void SignOut() override;
		PSYPHERCORE_API std::vector<FAchievement> List() override;
		PSYPHERCORE_API void BeginGame(const IConsoleMemory& InMemory) override;
		PSYPHERCORE_API void EndGame() override;
		PSYPHERCORE_API void Follow() override;
		PSYPHERCORE_API std::optional<FAchievementNotice> TakeNotice() override;
		PSYPHERCORE_API const FTexture* Badge(const std::string& PictureName) override;

	private:
		/** What the library calls. */
		struct FCallbacks;
		/** A question of the library's, waiting for the server. */
		struct FQuestion;

		struct FPicture
		{
			std::string Address;
			/** Looked for once a session: in the folder, then at the service. */
			bool bSought = false;
			uint32 Question = 0;
			std::optional<FTexture> Image;
		};

		struct FClosing
		{
			void operator()(rc_client_t* InClient) const;
		};

		void ReadAccount();
		void WriteAccount();
		void SignInAgain();
		void LoadSet();
		void TakeAnswers();
		void TakePictures();
		void NamePicture(const std::string& PictureName, const char* Address);
		std::filesystem::path PictureFile(const std::string& PictureName) const;
		bool IsReady() const { return State == EAchievementsState::Ready; }

		IWebPages& Web;
		const std::filesystem::path Folder;
		FLogged Log;
		std::string Agent;

		EAchievementsState State = EAchievementsState::SignedOut;
		ESignInProblem Problem = ESignInProblem::None;
		/** The account: its name and token, which the folder's file keeps, and the name as the service shows it. */
		std::string Name;
		std::string Token;
		std::string Player;

		/** What the conditions are read against (null: the game is not played, and the service hears nothing of it). */
		const IConsoleMemory* Memory = nullptr;
		/** Seconds until a service that did not answer is asked again; and until the game that was left is given up, which may begin again at
		 * once. */
		double RetryIn = 0.0, GivenUpIn = 0.0;

		std::vector<FQuestion> Questions;
		std::map<std::string, FPicture> Pictures;
		/** The pictures still to be asked for, in order. */
		std::deque<std::string> PicturesWanted;
		std::deque<FAchievementNotice> Notices;
		/** The library's client, closed before what it calls goes. */
		std::unique_ptr<rc_client_t, FClosing> Client;
	};
}
