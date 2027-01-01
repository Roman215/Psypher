#pragma once

#include "Games/ClassicScenes.h"
#include "Games/GameFiles.h"
#include "Input/HeartBeat.h"
#include "Presentation/Classic/ClassicInRefined.h"
#include "Presentation/Classic/ClassicKitchenView.h"
#include "Presentation/Classic/ClassicLessonPanel.h"
#include "Presentation/Classic/ClassicShopView.h"
#include "Presentation/Classic/ClassicWorldMap.h"
#include "Presentation/Classic/ClassicTexts.h"
#include "Presentation/Classic/ClassicTips.h"
#include "Presentation/Classic/ClassicZoneMap.h"
#include "Simulation/Classic/ClassicKitchen.h"
#include "Simulation/Classic/ClassicLessons.h"
#include "Simulation/Classic/ClassicRound.h"
#include "Simulation/Classic/ClassicSave.h"
#include "Simulation/Classic/ClassicShop.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Classic/ClassicZoneWalk.h"

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace Psypher
{
	class FClassicSound;
	class FRefinedStageSound;
	enum class EHudArea : uint8;
	namespace Presentation
	{
		class FClassicCockpit;
		class FClassicStatusBoard;
		class FClassicWindows;
		struct FClassicCovered;
	}

	/** What a chapter of the Classic game is played with, all of it the running game's. */
	struct FClassicChapterParts
	{
		Simulation::FClassicSave& Game;
		Simulation::FClassicTrophyAsks& Trophies;
		Simulation::FClassicPad& Pad;
		/** What the scripts hold back, for as long as the game runs. */
		const Simulation::FClassicHolds& Held;
		Presentation::FClassicPen Pen;
		/** With the world map's own art. */
		Presentation::FClassicPen Atlas;
		Presentation::FClassicWindows& Windows;
		/** The glow of a gate is among it. */
		Presentation::FSpriteSheet Effects;
		FRefinedStageSound& Sound;
		FHeartBeat& Heart;
		/** What the windows sound with. */
		FClassicSound& Plays;
		ELanguage Language;
		/** The interface's picture that has the soft edges of its windows. */
		uint32 Edges;
		/** Some saved game has been played to its end. */
		std::function<bool()> AnyEnded;
		/** Refined's gauges and its music in the place of Classic's, if they are wanted. */
		std::optional<Presentation::FRefinedGaugeParts> RefinedGauges = std::nullopt;
		bool bRefinedMusic = false;
		/** How far out the gauges stand on a wider picture. */
		EHudArea HudArea{};
		/** The archive of texts is heard. */
		bool bTextsSound = false;
	};

	/**
	 * A book of the Classic game as it is played: its character, the zone she goes through from stage to stage, the battle that is
	 * fought in each as its script has it, and what is kept of her on the way. In the book of the last battles that is whoever of
	 * the five was sent to each, as their own books left them, and nothing is kept of them; the last of all has nobody.
	 */
	class FClassicChapter final : private Simulation::IClassicFight, private Simulation::IClassicShops, private Simulation::IClassicKitchens
	{
	public:
		/** The script of the room the books lie in: one that goes on with it has come to its book's end. */
		static constexpr std::string_view RoomScript = "AREA30.SSB";

		PSYPHERCORE_API FClassicChapter(const FClassicChapterParts& InParts, int32 InBook);
		PSYPHERCORE_API ~FClassicChapter();
		FClassicChapter(const FClassicChapter&) = delete;
		FClassicChapter& operator=(const FClassicChapter&) = delete;

		/** The script to be run as the book is opened: that of the stage she was last in, or the first of all. */
		PSYPHERCORE_API TResult<std::string> Open(const FGameFiles& Files);
		/** She goes on somewhere else: whether now, or only once all is dark. */
		bool GoesOn(bool bDark) const
		{
			const bool bWaits = Goes == EGoes::Falls && !Tips.WasTold(Presentation::FClassicTips::ETip::Falls);
			return Goes != EGoes::Stays && !bWaits && (bDark || Goes == EGoes::ToZone || Goes == EGoes::Again);
		}
		/** She goes on by a door, or has come to another zone or home: where her game is saved on its own; and whether a battle was won since
		 * that was last asked. */
		bool GoesByDoor() const { return Goes == EGoes::ByDoor && !IsLate(); }
		/** She is put back to where she was. */
		bool GoesBack() const { return Goes == EGoes::Again || Goes == EGoes::Falls; }
		bool HasComeToZone() { return bArrived && !IsLate() && std::exchange(bComesToZone, false); }
		bool HasWon() { return std::exchange(bWonBattle, false); }
		/** She has come home for the first time in the chapter. */
		bool BeginsChapter() const { return bBeginsChapter; }
		/** The script of where she comes to. */
		PSYPHERCORE_API TResult<std::string> GoOn(const FGameFiles& Files);
		/** Once more from before the battle she was led to; or back to the last home. */
		void BeginAgain() { Goes = EGoes::Again; }
		void GoHome(IClassicScript& Script);
		/** She is kept as she is, at home. */
		void KeepAtHome() { Keep(EWhen::AtHome); }

		int32 PlaysBook() const { return Book; }
		/** The one of the five who is played, by their own book. */
		PSYPHERCORE_API int32 PlaysWhom() const;
		/** The book has been told to its end, and all is dark. */
		bool IsOver() const { return bOver; }
		/** The zone she is in (none: null), the battle of the stage (no area: null), and how the last one was fought. */
		const Simulation::FClassicZoneWalk* Walk() const { return Zone ? &*Zone : nullptr; }
		const Simulation::FClassicRound* Round() const { return Battle ? &*Battle : nullptr; }
		const std::optional<Simulation::FClassicScore>& Score() const { return Scored; }
		const Simulation::FClassicPlayer* Her() const { return Who; }
		/** What is told on the screen while she is in an area (else: null). */
		const Presentation::FClassicCockpit* Cockpit() const { return InPlay.get(); }
		/** The shop of the seller she deals with (none: null). */
		const Simulation::FClassicShop* Shopping() const { return Dealt ? &*Dealt : nullptr; }
		/** The world map, while she chooses where to go (else: null). */
		const Presentation::FClassicWorldMap* WorldMap() const { return Worlds ? &*Worlds : nullptr; }
		/** What is told her once. */
		const Presentation::FClassicTips& FirstTold() const { return Tips; }
		/** Nothing is under way that the pause menu would break into. */
		bool MayPause() const
		{
			return Goes == EGoes::Stays && !bAtDoor && !bNoPause && !Lessons.BarsPause() && !Parts.Held.IsHeldBack(Simulation::ClassicHeld::Pause) && !Tips.Holds() && !TellsResults() && !HasRingOpen() && !Texts && (Who != nullptr || Worlds) && (World == nullptr || (!World->bServes && !World->HoldsOthers() && !World->AreWindowsShut()));
		}
		/** The lessons hold the pad, or what is told once: she hears none of it, and only the windows do. */
		bool HoldsPad() const { return bLessonsHold || Tips.Holds(); }
		/** She has asked how she stands, and nothing is under way that the board of it would break into: that is asked once. */
		bool TakeAskedBoard();
		/** That board, of her as she is now (nobody is played: null); it covers the gauges while it is up. */
		std::unique_ptr<Presentation::FClassicStatusBoard> MakeBoard() const;
		void CoverGauges(bool bCovered);
		/** The words that what she has open covers. */
		Presentation::FClassicCovered Covers() const;
		bool GivesLessons() const { return Lessons.bOn; }
		/** A step of play more that somebody was played in. */
		void CountStep();
		/** Nobody fights where she is, at home or where the doors stand open; and there the button is pressed that puts what is
		 * said on. */
		bool IsPeaceful() const { return bHome || bOpen; }
		bool PutsLineOn() const;
		/** What is so about her where she is, for whoever follows the game from outside: she has her bag, its board or the ring of spells
		 * open; it is home, or for a while only; the doors stand open; the lessons are given; something is told her once; the pause menu is
		 * kept away; she knows the chapter's map. */
		struct FSituation
		{
			bool bRingOpen = false, bHome = false, bVisits = false, bDoorsOpen = false, bLessons = false, bToldOnce = false, bNoPause = false, bKnowsMap = false;
		};
		FSituation Situation() const { return {HasRingOpen(), bHome, bVisits, bOpen, Lessons.bOn, Tips.Holds(), bNoPause, KnowsMap()}; }
		/** There is a home to go back to, and a battle to begin again. */
		bool HasHome() const { return !IsLate() && Kept(Simulation::FClassicSave::EWhen::AtHome).At.Stage.has_value(); }
		bool HasBattle() const { return !IsWon() && Parts.Game.Of(PlaysWhom(), Simulation::FClassicSave::EWhen::BeforeBattle).Her.has_value(); }
		/** It is the last battles' book or the last of all, which are nobody's own. */
		bool IsLate() const { return Simulation::FClassicSave::Characters <= Book; }

		/** The part of it that its scripts are run for. */
		void Enter(IClassicScript& Script);
		void Leave(IClassicScript& Script);
		std::string AreaFor(const std::string& Named, bool bTells);
		std::vector<Simulation::FClassicArtFiles> ArtsFor(const FStageCommand& Command);
		std::optional<bool> Run(const FStageCommand& Command, int32 Passes, IClassicScript& Script);
		bool Holds() const { return bAtDoor || Goes == EGoes::ByDoor || Tips.Holds(); }
		/** Whoever is played, or another body that has at home, by the name a script makes them under. */
		std::unique_ptr<Simulation::FClassicActor> MakePlayer(Simulation::FClassicWorld& World, std::string_view Name);
		Presentation::FClassicCard::EBefore Before() const;
		FClassicPiece MusicFor(int32 Number) const;
		/** Refined's gauges in the place of Classic's (none: they are not), its music from the next piece on, and how far out the gauges are. */
		void Wear(const std::optional<Presentation::FRefinedGaugeParts>& Gauges, bool bRefinedMusic, EHudArea HudArea, bool bTextsSound);
		/** A step after the area's and the script's; `bTells`: a scene is played; `bFree`: no window asks for the pad. */
		void Step(IClassicScript& Script, bool bTells, bool bFree);
		/** `Area`: the one she is in (none: null). */
		void Draw(Presentation::FDisplayList& List, const Simulation::FClassicWorld* Area);

	private:
		enum class EGoes : uint8 { Stays, ByDoor, ToZone, Again, Home, Falls };
		using EWhen = Simulation::FClassicSave::EWhen;

		void Harmed(const Simulation::FClassicCharacter& Of, int32 Amount) override;
		void Mended(const Simulation::FClassicCharacter& Of, int32 Amount) override;
		void Ailed(const Simulation::FClassicCharacter& Of, Simulation::EClassicAilment Which, int32 Now, int32 Before) override;
		void Resisted(const Simulation::FClassicCharacter& Of, Simulation::EClassicAilment Which) override;
		void ShakeView() override;
		void ShakeView(const FCameraShakeWave& Wave) override;
		void SteadyView() override;
		void TrembleView(int32 Steps) override;
		void LookTo(const Simulation::FClassicLook& Look) override;
		void HoldViewsHeight() override;
		void LetViewBack() override;
		void LookAside(const std::array<float, 2>& At, float Share) override;
		bool LooksBack() override;
		void Warns(int32 Message) override { Warning = Message; }
		void Said(int32 Message) override;
		void Read(uint16 Item) override;
		bool Tells() const override { return Texts.has_value(); }
		void ClockBack() override;
		void Grew(const Simulation::FClassicPlayer& Her, bool bOfLife) override;
		void Met(const Simulation::FClassicCharacter& Foe) override;
		void WasStruck() override;
		int32 Chain() const override;
		void AsksHowSheStands() override { bAsksBoard = true; }
		bool GroundWears() const override { return !TellsResults() && !IsWon() && MayBeFoughtIn(); }
		void HeartBeats() override;
		void ShowLifeOf(const Simulation::FClassicFoe& Boss, std::optional<std::size_t> Place) override;
		bool IsAtHome() const override { return bHome; }
		bool AreDoorsOpen() const override { return bOpen; }

		Simulation::FClassicShop& OpenShop(Simulation::FClassicActor& Seller) override;
		Simulation::FClassicShop* Shop() override { return Dealt ? &*Dealt : nullptr; }
		void CloseShop() override;
		void ShowCockpit(bool bShown) override;
		void Hint(int32 Message) override;
		void Ask(int32 Message) override;
		IClassicShops::EAnswer Answer() override;
		/** The shop's step after the area's, and what its windows tell. */
		void StepShop();

		Simulation::FClassicKitchen& OpenKitchen(Simulation::EClassicKitchen Of, Simulation::FClassicKitchenKept& Left) override;
		Simulation::FClassicKitchen* Kitchen() override { return Cookery ? &*Cookery : nullptr; }
		void CloseKitchen() override;
		const Simulation::FClassicPad& Pad() const override { return Parts.Pad; }
		void Say(int32 Message) override;
		bool TellsGrowth() const override;
		bool LeaveByFirstWay() override;
		/** A cook's menu's step after the area's, and what it tells; and it is gone with the area, which has its ingredients. */
		void StepKitchen();
		void DropKitchen();

		/** She has read the map of the chapter she plays. */
		bool KnowsMap() const;
		const Simulation::FClassicKept& Kept(EWhen When) const { return Parts.Game.Of(Book, When); }
		Simulation::FClassicKept& Kept(EWhen When) { return Parts.Game.Of(Book, When); }
		/** What she is and where, kept as it is now; what is kept before a battle counts as at home there. */
		void Keep(EWhen When);
		TResult<std::string> PutBack(const FGameFiles& Files, EWhen When);
		TResult<std::string> ComeTo(const FGameFiles& Files, const std::string& File, std::optional<int32> Stage);
		/** The next of the last battles, before it is chosen who fights it; or their book from its beginning. */
		TResult<std::string> GoOnLate(const FGameFiles& Files);
		/** What ends a book and what the last ones have of their own (none: it is none of that). */
		std::optional<bool> RunEnd(const FStageCommand& Command, int32 Passes);
		/** A book has been told to its end: the next lies in the room; nothing is left of where its character was but what they are. */
		void EndBook(int32 Which);
		void LetZoneGo();
		/** A text opened to be read, by the number of the thing that tells it. */
		void OpenText(int32 Number);
		/** The script of the stage of the zone she is now led to. */
		std::string Begin();
		/** She has been made by the stage's script: she is as she was kept, and comes to her place. */
		void Arrive();
		void StepDoors(IClassicScript& Script, bool bFree);
		/** She has come to rest by somebody who may be spoken to: it is told how. */
		void HintToSpeak(bool bFree);
		/** Another script in the place of the one that runs, which leaves nothing behind of what it has told of the stage. */
		void Follow(IClassicScript& Script, std::string_view Name);
		void BeNowhere();
		void BeHome(bool bIt);
		/** She is kept as she goes on through a door. */
		void Take(const FZoneDoor::FWay& Way);
		bool GoByMap(int32 Passes, IClassicScript& Script);
		void Win(bool bBest = false);
		bool IsWon() const { return Zone && Zone->IsWon(Zone->Now()); }
		/** Neither peaceful nor given lessons in. */
		bool MayBeFoughtIn() const { return !IsPeaceful() && !Lessons.bOn; }
		/** Its stage has no light: all is dark but about the players. */
		bool IsDark() const { return Zone && (Zone->Now().Flags & ZoneStageFlags::NoMap) != 0; }
		/** How the battle went is reckoned and told; and whether that is still being done. */
		bool EndBattle(int32 Passes);
		/** What the battle's rank brings, all in one chest near her. */
		void LeaveRewards();
		PSYPHERCORE_API bool TellsResults() const override;
		/** She has her bag open, or the ring of spells. */
		PSYPHERCORE_API bool HasRingOpen() const;
		/** She has come to her place as she was kept: what befalls her from then on is told. */
		/** Refined's gauges for whoever is played, if they are wanted. */
		std::optional<Presentation::FRefinedGaugeParts> GaugesWorn() const;
		bool IsHere() const { return InPlay != nullptr && Who != nullptr && (bArrived || !Zone); }
		std::optional<bool> TellGenerator(const FStageCommand& Command);
		bool LetBegin(int32 Passes, IClassicScript& Script);

		/** While the lessons are passed over, what is over at once without being done (else: none). */
		std::optional<bool> PassOver(const FStageCommand& Command, IClassicScript& Script);
		/** A pass of a lesson's command (none: it is none). */
		std::optional<bool> RunLesson(const FStageCommand& Command, int32 Passes);
		bool Lesson(int32 Number, int32 Passes);
		bool OfferSkip(int32 Passes);
		bool LetFall(const FStageCommand& Command);
		/** A phial before what is seen, near or far, for her to take. */
		void GivePhial(bool bFar);
		/** Something held back from her by the lessons' number of it, or let go; and the pad's buttons that are refused then. */
		void Bar(int32 Number, bool bBarred);
		void RefuseBarred();
		/** Nothing the lessons gave, showed or barred is left as the area is. */
		void EndLessons();
		void StepLessons();
		void DrawLessons(Presentation::FDisplayList& List);
		bool FightWave(int32 Passes);
		/** What is told once; nothing is while a scene is, or while she has anything open but her bag. */
		void StepTips(IClassicScript& Script, bool bTells);
		void Go(EGoes How, IClassicScript& Script, int32 Frames);

		FClassicChapterParts Parts;
		int32 Book;
		Presentation::FClassicTips Tips;

		std::optional<Simulation::FClassicZoneWalk> Zone;
		std::string File;
		std::optional<Presentation::FClassicZoneMap> Map;
		std::optional<Presentation::FClassicDoorSigns> Signs;
		std::optional<Presentation::FClassicWorldMap> Worlds;
		/** The area the zone has for its stage, until a script has asked for one. */
		std::string StageArea;

		std::optional<Simulation::FClassicRound> Battle;
		/** Those who come as she begins in a stage she has won before. */
		std::vector<Simulation::FClassicComing> Back;
		Simulation::FClassicPlayer* Who = nullptr;
		Simulation::FClassicWorld* World = nullptr;
		Simulation::FClassicCamera* Camera = nullptr;
		std::optional<Simulation::FClassicScore> Scored;
		std::unique_ptr<Presentation::FClassicCockpit> InPlay;
		/** How much farther out than on the original's picture its sides stood as it was last drawn. */
		float Beside = 0.0f;
		/** The seller's shop she deals with, and its windows as they are drawn. */
		std::optional<Presentation::FClassicShopView> Counter;
		std::optional<Simulation::FClassicShop> Dealt;
		/** A cook's menu, and how it is drawn; she leaves by the way out of the kitchen, which darkens. */
		std::optional<Presentation::FClassicKitchenView> Seen;
		std::optional<Simulation::FClassicKitchen> Cookery;
		bool bLeavesKitchen = false;
		/** What she found and read, told her in the texts that were read; it is gone the step after she leaves it. */
		std::optional<Presentation::FClassicTexts> Texts;
		/** What she had over from her battles. */
		int32 Over = 0;
		/** The steps since the last foe of a wave was gone (none: there is one). */
		std::optional<int32> Cleared;
		/** The line that stands in the middle until it is taken back (0: none). */
		int32 Warning = 0;
		/** The light has been asked to come. */
		bool bLit = false;
		bool bArrived = false;
		bool bComesToZone = false, bWonBattle = false, bBeginsChapter = false;
		/** Where the game is offered to be saved between two chapters, and before each of the last battles. */
		static constexpr std::string_view ZoneBetween = "SAVEZONE.ZLD";
		/** She is at home, or (and) where it is as at home but for a while only; and the doors are open though nothing was won. */
		bool bHome = false, bVisits = false, bOpen = false;
		/** Its scripts have the pause menu kept away. */
		bool bNoPause = false;
		bool bAtDoor = false, bShowsWindows = true;
		bool bAsksBoard = false;
		/** What is said about her has the lessons' pictures put away. */
		bool bTalksAway = false;

		/** What the lessons wait for and bar, and what they show over the area: the dark, and a mark or the pictures over it. */
		Simulation::FClassicLessons Lessons;
		std::optional<Presentation::FClassicLessonPanel> Shade, Panel;
		/** The lessons are passed over; she is made well as the battle begins; they hold the pad. */
		bool bSkips = false, bMendsFirst = false, bLessonsHold = false;
		/** How many views the zone map is raised by. */
		uint32 MapRaised = 0;

		EGoes Goes = EGoes::Stays;
		bool bOver = false;
		std::optional<FZoneDoor::FWay> Through;
		std::string Asked;

		/** What the areas one after another share. */
		struct FNumbers
		{
			Simulation::FLibraryRand Random;
			Simulation::FMersenneTwister Luck, Shared;
			uint32 Frame = 0;
		};
		std::optional<FNumbers> Numbers;
	};
}
