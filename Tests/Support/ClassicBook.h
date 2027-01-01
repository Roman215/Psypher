#pragma once

#include "Games/ClassicChapter.h"
#include "Presentation/Classic/ClassicCockpit.h"
#include "Simulation/Classic/ClassicFoe.h"
#include "Simulation/Classic/ClassicItemActors.h"

#include "Support/ClassicGamePlay.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <set>

namespace Psypher::Tests
{
	using namespace Simulation;
	using EWhen = FClassicSave::EWhen;

	constexpr int32 GwendolynsBook = 0;

	/** A book of the Classic game in play, opened in Alice's room. */
	struct FBook : FClassicPlayed
	{
		explicit FBook(const FPortOptions& Port = {}) : FClassicPlayed(EReleaseId::PlayStation4Europe, Port) {}

		/** One of the books, where its player was kept last; Alice is in her room. */
		void Keep(int32 Book, std::string_view File, std::optional<int32> Stage, const FClassicPlayerKept& Her, int32 Chapter, int32 Act)
		{
			FClassicKept& Last = Game->Played().Of(Book, EWhen::Last);
			Last.Her = Her;
			Last.At.File = File;
			Last.At.Stage = Stage;
			Last.Chapter = Chapter;
			Last.Act = Act;
			Game->Played().Flags.SetBit(ClassicBit::Asked, true);
			Enter(false);
			REQUIRE(0 < Until([&] { return Does(AliceDoes::Free); }));
		}

		/** Gwendolyn's, taken from the shelf and read in the chair. */
		void Open(std::string_view File, std::optional<int32> Stage, const FClassicPlayerKept& Her, int32 Chapter, int32 Act)
		{
			Keep(GwendolynsBook, File, Stage, Her, Chapter, Act);
			Pad.Hold(EPadButton::Right);
			REQUIRE(0 < Until([&] { return Windows().BookPlate() != nullptr; }));
			Pad.Hold(EPadButton::Right, false);
			REQUIRE(Windows().BookPlate()->Book() == GwendolynsBook);
			Press(EPadButton::Cross);
			REQUIRE(0 < Until([&] { return Does(AliceDoes::Free); }));
			Press(EPadButton::Up);
			REQUIRE(0 < Until([&] { return AsksYes(); }));
			Press(EPadButton::Cross);
			REQUIRE(0 < Until([&] { return Game->Plays() != nullptr; }));
		}

		const FClassicChapter& Plays() const { return *Game->Plays(); }
		const FClassicPlayer* Her() const { return Plays().Her(); }
		int32 Stage() const { return Plays().Walk()->Now().Number; }
		bool IsWon() const { return Plays().Walk()->IsWon(Plays().Walk()->Now()); }
		bool IsFighting() const { return Plays().Round() != nullptr && Plays().Round()->IsClockRunning() && Her() != nullptr; }

		/** Her windows may be opened: the picture is clear, and nothing holds them shut. */
		bool IsClear() const { return Game->Stage().World() != nullptr && !Game->Stage().World()->AreWindowsShut(); }

		/** From her to a place, the short way round. */
		float Way(float To) const
		{
			const float Width = Game->Stage().World()->Width;
			return std::remainder(To - Her()->Place[0], Width);
		}

		/** A step on to a place; whether she is there. */
		bool GoesTo(float To, float Near)
		{
			const float Off = Way(To);
			Pad.Hold(EPadButton::Right, Near < Off);
			Pad.Hold(EPadButton::Left, Off < -Near);
			Step();
			return std::abs(Off) <= Near;
		}

		/** What has been told on the screen of the battles fought. */
		bool bChained = false, bRose = false, bTold = false;
		/** The numbers of the sounds that were heard. */
		std::set<int64> Heard;
		/** Hears of each step of a fight (nobody does: empty). */
		std::function<void()> Watches;

		void Look()
		{
			if (Watches) { Watches(); }
			const FSoundEffects& Effects = Game->StageSound().Manager().Effects();
			for (const uint8 Slot : Effects.PlayingSlots()) { Heard.insert(Effects.Slot(Slot).Number); }
			const Presentation::FClassicCockpit* const Shown = Plays().Cockpit();
			if (Shown == nullptr) { return; }
			bChained = bChained || Shown->Row().Says() == "  2 Chain!!";
			bRose = bRose || !Shown->Rising().All().empty();
			if (Shown->Results() == nullptr || Shown->Results()->IsOver()) { return; }
			bTold = true;
			// It is won only once all of it has been told, and nothing breaks into that.
			CHECK_FALSE(IsWon());
			CHECK_FALSE(Plays().MayPause());
		}

		/** What is explained to her the first time holds all until it is read and put away; whether there was any. */
		bool ReadsTip()
		{
			if (!Plays().FirstTold().Holds()) { return false; }
			Pad = {};
			Press(EPadButton::Cross);
			return true;
		}

		/** A foe the battle goes on for, which one that hides in the ground is not. */
		static bool IsToBeat(const FClassicCharacter& Whom)
		{
			return Whom.WhoseSide() == EClassicTeam::Foe && (Whom.AsFoe() == nullptr || Whom.AsFoe()->Kind() != ClassicFoeKinds::Mandragora);
		}

		using FGoesFor = std::function<bool(const FClassicCharacter&)>;
		static bool ForAll(const FClassicCharacter&) { return true; }

		/** A step in which she goes for the nearest foe of those she is after, and strikes now and then. */
		void Strike(const FGoesFor& bGoesFor = ForAll)
		{
			constexpr int32 Between = 40;
			constexpr float Reach = 60.0f;
			REQUIRE(Her() != nullptr);
			Look();
			++StepsFought;
			if (ReadsTip()) { return; }
			const FClassicCharacter* Nearest = nullptr;
			for (const auto& Each : Game->Stage().World()->Actors())
			{
				const FClassicCharacter* const Foe = Each->AsCharacter();
				if (Foe == nullptr || !IsToBeat(*Foe) || !bGoesFor(*Foe)) { continue; }
				if (Nearest == nullptr || std::abs(Way(Each->Place[0])) < std::abs(Way(Nearest->Place[0]))) { Nearest = Foe; }
			}
			const bool bThere = Nearest == nullptr || GoesTo(Nearest->Place[0], Reach);
			if (Nearest == nullptr) { Step(); }
			Pad.Hold(EPadButton::Square, bThere && StrikesAfter < StepsFought);
			if (bThere && StrikesAfter < StepsFought) { StrikesAfter = StepsFought + Between; }
		}

		/** She strikes until the battle is won. */
		void Fight(const FGoesFor& bGoesFor = ForAll)
		{
			constexpr int32 Most = 12000;
			StepsFought = StrikesAfter = 0;
			while (StepsFought < Most && !IsWon()) { Strike(bGoesFor); }
			Pad = {};
			REQUIRE(IsWon());
		}
		int32 StepsFought = 0, StrikesAfter = 0;
	};

	inline FClassicPlayerKept Strong()
	{
		FClassicPlayerKept Her;
		Her.Life = 1000;
		Her.LifeLevel = Her.StrengthLevel = 60;
		return Her;
	}

	inline FClassicPlayerKept Weak()
	{
		FClassicPlayerKept Her;
		Her.Life = 1;
		return Her;
	}
}
