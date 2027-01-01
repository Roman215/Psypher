#include "Sound/StageMusic.h"

#include "Formats/RefinedParameters.h"
#include "Sound/RefinedSound.h"

#include <algorithm>
#include <array>
#include <cstddef>

namespace Psypher
{
	namespace
	{
		/** A town's tables (its kitchen, its café), whatever the round. */
		constexpr int32 FirstTable = 2, LastTable = 3;
		constexpr int32 Rounds = 8, Town = 9, Rift = 10, LastBattles = 11, Characters = 5, Chapters = 8;
		constexpr int32 MiddleBossStage = 1, BossStage = 2, PeacefulStage = 3;

		namespace Cue
		{
			constexpr int32 NoRound = 3, TownTable = 0x17, Town = 0x13, Boss = 0x0D, LastBoss = 0x0F, MiddleBoss = 0x0B;
			constexpr int32 Victory = 0x11, Table = 0x3D, World = 4, Book = 0x27, Shelf = 0x3C;
			constexpr int32 TitleComes = 0x28, TitleStands = 0x3F, OtherMiddleBoss = 0x3B;
		}

		/** The home's music by the chapter (the prologue's first) and the character. A prologue has none of its own: the game
		 * reads the numbers before its table, of which only the first is a music. */
		constexpr int32 HomeMusic[Chapters][Characters] = {
			{0x1A, -1, -1, 0x00, 0x00}, {0x12, 0x1D, 0x18, 0x1B, 0x13}, {0x12, 0x20, 0x15, 0x1B, 0x13},
			{0x12, 0x24, 0x19, 0x1B, 0x13}, {0x18, 0x24, 0x24, 0x1D, 0x13}, {0x18, 0x13, 0x22, 0x20, 0x20},
			{0x18, 0x1B, 0x1B, 0x18, 0x13}, {0x18, 0x24, 0x09, 0x24, 0x13}};

		/** A round's music: at peace, in a battle, on the way; the last two again once the last chapter has come to it. */
		enum EPart : int32 { Peace, Fight, Way, LastFight, LastWay };
		constexpr int32 RoundMusic[Rounds][5] = {
			{0x25, 0x0C, 0x2F, 0x36, 0x35}, {0x21, 0x08, 0x2C, 0x08, 0x2C}, {0x1F, 0x06, 0x2A, 0x06, 0x2A},
			{0x20, 0x07, 0x2B, 0x3A, 0x39}, {0x23, 0x0A, 0x2E, 0x38, 0x37}, {0x22, 0x09, 0x2D, 0x09, 0x2D},
			{0x1E, 0x05, 0x29, 0x32, 0x31}, {0x24, 0x0E, 0x30, 0x34, 0x33}};

		/** The last battles' music, by their number from the first; the last's, and as it is fought in the right order. */
		constexpr std::array<int32, 4> LastBattleMusic{0x16, 0x10, 0x0F, 0x1A};
		constexpr int32 LastOfAll = 0x1B, LastInOrder = 4, ClassicLastOfAll = 0x14;

		/** The Churning Rift's, by its map stages in turn: silence past its last battle; two, where she rests, sound as the
		 * round their stage is of. */
		constexpr int32 OfItsArea = -2;
		constexpr std::array<int32, 34> RiftMusic{0x35, 0x0B, 0x0D, 0x3B, 0x0D, 0x0B, 0x0D, 0x3B, 0x0D, 0x3B, 0x0F, 0x3B, 0x0D,
			OfItsArea, 0x0B, 0x0D, 0x3B, 0x0D, 0x0B, 0x0D, 0x0B, 0x0D, 0x0B, 0x0F, 0x3B, 0x0D, 0x3B, OfItsArea, 0x16, 0x10, 0x0F,
			0x1A, -1, -1};
		/** A battle of it won, and its last battle's stage, whose file has that number. */
		constexpr int32 RiftWon = 0x1B, LastStageNumber = 20;
		/** The rounds its resting stages are of, by their files' numbers. */
		constexpr int32 ValentineNumber = 54, Valentine = 1, WinterhornNumber = 2, Winterhorn = 3;

		/** A middle boss's music by its character type, from the first that has one of its own. */
		constexpr int32 FirstMiddleBoss = 0x2A;
		constexpr std::array<int32, 15> MiddleBossMusic{0x3B, 0x0B, 0x0B, 0x0B, 0x3B, 0x3B, 0x0B, 0x0B, 0x0B, 0x0B, 0x3B, 0x3B,
			0x3B, 0x0B, 0x3B};

		int32 BattleMusic(const FStageMusicPlace& Place, const FStageMusicBattle& Battle, const int32 (&Round)[5])
		{
			switch (Place.StageBattle)
			{
			case BossStage: return Place.bLastBattle ? Cue::LastBoss : Cue::Boss;
			case MiddleBossStage:
			{
				const int32 Row = Battle.BossType - FirstMiddleBoss;
				return 0 <= Row && static_cast<std::size_t>(Row) < MiddleBossMusic.size()
					? MiddleBossMusic[static_cast<std::size_t>(Row)] : Cue::MiddleBoss;
			}
			default: return Round[Place.bLastBattle ? LastFight : Fight];
			}
		}

		/** The Churning Rift's music on a map stage, or that it sounds as its area's round. */
		int32 MusicInRift(const FStageMusicPlace& Place)
		{
			if (Place.bBattleground && Place.bWon)
			{
				return RiftWon;
			}
			if (Place.StageNumber == LastStageNumber)
			{
				return LastInOrder;
			}
			const std::size_t Stage = static_cast<std::size_t>(Place.Stage);
			return Stage < RiftMusic.size() ? RiftMusic[Stage] : -1;
		}

		FStageMusicChoice ChooseRefined(const FStageMusicPlace& Asked, const FStageMusicBattle& Battle)
		{
			FStageMusicPlace Place = Asked;
			if (Place.Round == Rift)
			{
				if (const int32 Cue = MusicInRift(Place); Cue != OfItsArea)
				{
					return {Cue};
				}
				Place.Round = Place.StageNumber == ValentineNumber ? Valentine : Place.StageNumber == WinterhornNumber ? Winterhorn : -1;
			}
			if (FirstTable <= Place.StageType && Place.StageType <= LastTable)
			{
				return {Cue::TownTable};
			}
			if (Place.Round == 0 || Place.Round == Town)
			{
				return {Place.Round == 0 ? Cue::NoRound : Cue::Town};
			}
			if (Place.Round == LastBattles)
			{
				const std::size_t Fought = static_cast<std::size_t>(Place.Chapter - 1);
				return {Fought < LastBattleMusic.size() ? LastBattleMusic[Fought] : Place.bRightOrder ? LastInOrder : LastOfAll};
			}
			if (Place.Round < 0 || Rounds < Place.Round || Place.Character < 0 || Characters <= Place.Character)
			{
				return {};
			}
			if (Place.bJoinsHome)
			{
				const int32 Chapter = std::clamp(Place.Chapter, 0, Chapters - 1);
				return {HomeMusic[Chapter][Place.Character]};
			}
			const auto& Round = RoundMusic[Place.Round - 1];
			if ((Place.bBattleground && !Place.bWon) || Battle.bOn)
			{
				return {BattleMusic(Place, Battle, Round)};
			}
			if (Place.StageBattle == PeacefulStage)
			{
				return {Round[Peace]};
			}
			return {Round[Place.bLastBattle ? LastWay : Way], true};
		}

		/** What Classic has in the place of a music that only Refined has: an area's battles for the way between them, the last
		 * chapter as those before. */
		int32 ClassicFor(int32 Cue)
		{
			for (const auto& Round : RoundMusic)
			{
				if (Cue == Round[Way] || Cue == Round[LastFight] || Cue == Round[LastWay])
				{
					return Round[Fight];
				}
			}
			return Cue == Cue::OtherMiddleBoss ? Cue::MiddleBoss : Cue;
		}
	}

	FStageMusicChoice ChooseStageMusic(const FStageMusicPlace& Place, const FStageMusicBattle& Battle, EMusicStyle Style)
	{
		const FStageMusicChoice Choice = ChooseRefined(Place, Battle);
		if (Style == EMusicStyle::Refined)
		{
			return Choice;
		}
		return {Place.Round == LastBattles && Choice.Cue == LastOfAll ? ClassicLastOfAll : ClassicFor(Choice.Cue)};
	}

	int32 RefinedMusicFor(int32 Cue, bool bWon, bool bLastChapter)
	{
		const auto Round = std::ranges::find(RoundMusic, Cue, [](const auto& Each) { return Each[Fight]; });
		if (Round == std::ranges::end(RoundMusic)) { return Cue; }
		return (*Round)[bLastChapter ? (bWon ? LastWay : LastFight) : bWon ? Way : Fight];
	}

	FStageMusic::FStageMusic(FRefinedSound& InOwner, const FRefinedParameters& Parameters) : Owner(InOwner)
	{
		constexpr std::size_t PlayStart = 0x19D1, FadeOutTime = 0x19D3;
		constexpr float FramesAMillisecond = 0.0625f;
		StartFrames = std::max(static_cast<int32>(Parameters.Float(PlayStart) * FramesAMillisecond), 1);
		FadeOut = static_cast<int32>(Parameters.Float(FadeOutTime));
	}

	void FStageMusic::Play(EOccasion For, int32 Cue, uint32 StartTime)
	{
		Occasion = For;
		Owner.PlayMusic(Cue, StartTime);
	}

	void FStageMusic::TakeStyle(EMusicStyle InStyle)
	{
		if (InStyle == Style)
		{
			return;
		}
		Style = InStyle;
		if (Countdown != 0)
		{
			return;
		}
		if (bContinued)
		{
			LeftAt = Owner.MusicTime();
		}
		switch (Occasion)
		{
		case EOccasion::Stage: Resume(Fought); break;
		case EOccasion::Table: Dine(); break;
		case EOccasion::Shelf: OpenShelf(); break;
		default: break;
		}
	}

	void FStageMusic::Silence()
	{
		Occasion = EOccasion::Other;
		Countdown = TitleCue = 0;
		Owner.StopAmbience();
		Owner.StopMusic(-1);
	}

	void FStageMusic::Enter(std::string_view StageName, const FStageMusicPlace& Place, const FStageMusicBattle& Battle)
	{
		Current = Place;
		Fought = Battle;
		Owner.EnterStage(StageName);
		const FStageMusicChoice Choice = ChooseStageMusic(Place, Battle, Style);
		if (0 <= Choice.Cue && Choice.Cue != Owner.MusicCue())
		{
			if (bContinued)
			{
				LeftAt = Owner.MusicTime();
			}
			Owner.StopMusic(FadeOut);
		}
		Countdown = StartFrames;
	}

	void FStageMusic::Step(const FStageMusicBattle& Battle)
	{
		if (Countdown != 0 && --Countdown == 0)
		{
			Resume(Battle);
		}
	}

	void FStageMusic::Resume(const FStageMusicBattle& Battle)
	{
		Fought = Battle;
		const FStageMusicChoice Choice = ChooseStageMusic(Current, Battle, Style);
		if (0 < Choice.Cue)
		{
			bContinued = Choice.bContinues;
			Play(EOccasion::Stage, Choice.Cue, Choice.bContinues ? LeftAt : 0);
		}
	}

	void FStageMusic::BeginBattle(const FStageMusicBattle& Battle)
	{
		bContinued = false;
		Fought = Battle;
		Play(EOccasion::Stage, ChooseStageMusic(Current, Battle, Style).Cue);
	}

	void FStageMusic::Win() { Play(EOccasion::Other, Cue::Victory); }

	void FStageMusic::OverTheWorld() { Play(EOccasion::Other, Cue::World); }

	void FStageMusic::OpenBook() { Play(EOccasion::Other, Cue::Book); }

	void FStageMusic::OpenShelf()
	{
		// Classic's books are read to the music of the place.
		const int32 Place = std::max(ChooseStageMusic(Current, Fought, Style).Cue, int32{Cue::NoRound});
		Play(EOccasion::Shelf, Style == EMusicStyle::Classic ? Place : Cue::Shelf);
	}

	void FStageMusic::Dine() { Play(EOccasion::Table, Style == EMusicStyle::Classic ? Cue::TownTable : Cue::Table); }

	void FStageMusic::BeginTitle(bool bStands)
	{
		Silence();
		TitleCue = bStands ? Cue::TitleStands : Cue::TitleComes;
		TitleWaits = 0;
		bTitlePlayedOut = false;
		Play(EOccasion::Other, TitleCue);
	}

	void FStageMusic::StepTitle()
	{
		constexpr int32 Between = 45;
		if (TitleCue == 0)
		{
			return;
		}
		if (TitleWaits != 0)
		{
			if (--TitleWaits == 0)
			{
				Owner.PlayMusic(TitleCue, 0);
			}
		}
		else if (!Owner.IsMusicPlaying())
		{
			bTitlePlayedOut = true;
			TitleWaits = Between;
			Owner.StopMusic(0);
		}
	}

	void FStageMusic::EndTitle()
	{
		constexpr int32 ComingGoesOver = 1500, StandingGoesOver = 500;
		Owner.StopMusic(TitleCue == Cue::TitleStands ? StandingGoesOver : ComingGoesOver);
		TitleCue = 0;
	}
}
