#pragma once

#include "Foundation/Result.h"
#include "Foundation/Types.h"

#include <span>
#include <string>
#include <variant>
#include <vector>

namespace Psypher
{
	/** A command's argument: a whole number, a number or a name. */
	using FStageArgument = std::variant<int32, float, std::string>;

	/** The commands of a Classic stage's script, by what the story's scenes are played with. */
	namespace StageCommands
	{
		constexpr uint16 Jump = 0x8002;
		/** Unless the last comparison held. */
		constexpr uint16 JumpUnless = 0x8003;
		/** A numbered word of the save's. */
		constexpr uint16 SetWord = 0x8006;
		constexpr uint16 Compare = 0x8007;
		constexpr uint16 LoadFile = 0x8008;
		constexpr uint16 LoadArea = 0x800A;
		constexpr uint16 MakeActor = 0x800B;
		constexpr uint16 RemoveActor = 0x800C;
		/** One of the townsfolk, or a seller, made with the talk it has when it is spoken to. */
		constexpr uint16 PlaceTalker = 0x805A;
		constexpr uint16 PlayScene = 0x800F;
		constexpr uint16 PushNumber = 0x8012;
		constexpr uint16 PushOfKind = 0x8014;
		constexpr uint16 PushFoes = 0x8015;
		constexpr uint16 ClearStage = 0x8016;
		constexpr uint16 FadeOut = 0x8017;
		constexpr uint16 FadeIn = 0x8018;
		constexpr uint16 Wait = 0x8019;
		/** A generator of foes, told from its place on to its end. */
		constexpr uint16 BeginGenerator = 0x802B;
		constexpr uint16 GeneratorKind = 0x802C;
		constexpr uint16 GeneratorVariants = 0x802D;
		constexpr uint16 GeneratorAll = 0x802E;
		constexpr uint16 GeneratorFirst = 0x802F;
		constexpr uint16 GeneratorBetween = 0x8030;
		constexpr uint16 GeneratorLot = 0x8031;
		constexpr uint16 GeneratorEach = 0x8032;
		constexpr uint16 GeneratorPlaces = 0x8033;
		constexpr uint16 GeneratorSpeeds = 0x8034;
		constexpr uint16 GeneratorAtOnce = 0x8035;
		constexpr uint16 GeneratorFirstWaits = 0x8037;
		constexpr uint16 GeneratorGoes = 0x803B;
		constexpr uint16 EndGenerator = 0x803C;
		/** A wave is sent, and fought to its end. */
		constexpr uint16 FightWave = 0x803D;
		constexpr uint16 PushWord = 0x803F;
		/** The battle is won: it is told how well. */
		constexpr uint16 EndBattle = 0x8040;
		constexpr uint16 EndFile = 0x8043;
		constexpr uint16 NextFile = 0x8046;
		/** A numbered flag of the save's. */
		constexpr uint16 SetFlag = 0x8047;
		constexpr uint16 ClearFlag = 0x8048;
		constexpr uint16 PushFlag = 0x8049;
		constexpr uint16 LoadActor = 0x804A;
		/** A chapter's stages are led into. */
		constexpr uint16 LeadTo = 0x804D;
		/** She is at home here, or no longer. */
		constexpr uint16 BeAtHome = 0x804E;
		constexpr uint16 LeaveHome = 0x804F;
		/** What is between these two is a scene: the second is the script's end while it is shown for itself. */
		constexpr uint16 BeginScenes = 0x8050;
		constexpr uint16 EndScenes = 0x8051;
		/** Places go round the area from here, or it ends at its sides; the view may lie anywhere, or within the area again. */
		constexpr uint16 GoRound = 0x8052;
		constexpr uint16 EndAtSides = 0x8053;
		constexpr uint16 HoldView = 0x8054;
		constexpr uint16 FreeView = 0x8055;
		/** A wave told: how many of which kinds come in it. */
		constexpr uint16 BeginWave = 0x8056;
		constexpr uint16 AddFoes = 0x8057;
		/** A wave is sent while the script goes on; until no foe is left. */
		constexpr uint16 SendWave = 0x805B;
		constexpr uint16 WaitFoes = 0x805C;
		constexpr uint16 AddBoss = 0x805D;
		constexpr uint16 AddMiddleBoss = 0x805E;
		/** The light comes, and the battle with it. */
		constexpr uint16 LetBegin = 0x805F;
		constexpr uint16 FollowActor = 0x8060;
		constexpr uint16 PlayMusic = 0x8061;
		constexpr uint16 StopMusic = 0x8062;
		constexpr uint16 ShowTitle = 0x8065;
		constexpr uint16 WaitTitle = 0x8066;
		/** A book has been told to its end; and which one is played from here on. */
		constexpr uint16 EndBook = 0x806F;
		constexpr uint16 SetBook = 0x8071;
		constexpr uint16 Chapter = 0x8070;
		/** The stage is won, without a word of it. */
		constexpr uint16 WinStage = 0x8072;
		/** Who was sent to the last battles' boss; the staff roll, and how it went; everyone was sent to the battle that is
		 * theirs, and every scene of them has been seen. */
		constexpr uint16 PushSent = 0x8078;
		/** Who is sent there is chosen. */
		constexpr uint16 ChooseWho = 0x8077;
		/** The doors stand open though nothing was won. */
		constexpr uint16 OpenDoors = 0x807A;
		/** Whether the game is to be saved is asked, and it is. */
		constexpr uint16 OfferSave = 0x807C;
		constexpr uint16 RollStaff = 0x807D;
		constexpr uint16 PushRollEnd = 0x807E;
		constexpr uint16 GoByMap = 0x806A;
		/** A line for so many steps, told by its number among the stages' lines. */
		constexpr uint16 ShowLine = 0x807F;
		constexpr int32 FirstLine = 0x3CA;
		constexpr uint16 PushRightOrder = 0x8083;
		constexpr uint16 PushAllSeen = 0x8084;
		/** Back to the title. */
		constexpr uint16 GoToTitle = 0x8085;
		constexpr uint16 BeginClock = 0x808B;
		constexpr uint16 LeaveZone = 0x808F;
		constexpr uint16 KeepGame = 0x8090;
		/** A text is found, or read, by its number. */
		constexpr uint16 FindText = 0x8092;
		constexpr uint16 ReadText = 0x8093;
		/** One hold more on something of the game's, by its number, or one less. */
		constexpr uint16 Hold = 0x8099;
		constexpr uint16 BarPause = 0x8095;
		constexpr uint16 LetPause = 0x8096;
		constexpr uint16 BeAtVisit = 0x8097;
		constexpr uint16 WaitShown = 0x809B;
		/** A lesson's step, by its number: until she has done what it teaches, or what it shows, bars or makes. */
		constexpr uint16 Lesson = 0x8069;
		/** A lesson's words at the foot: standing until they are taken away (for no steps), or for so many; and taken away. */
		constexpr uint16 Teach = 0x8076;
		constexpr uint16 EndTeaching = 0x8086;
		/** The lessons are given from here, and whoever has played the game to its end is asked whether to pass them over; and they
		 * are no longer. */
		constexpr uint16 OfferSkip = 0x8087;
		constexpr uint16 EndLessons = 0x8088;
		/** A thing, of a degree, let fall before her for a lesson. */
		constexpr uint16 LetFall = 0x8079;
		/** Of the things in her ring only one is free (0: all are); of the phials only those of one number. */
		constexpr uint16 FreeOnlyThing = 0x808C;
		constexpr uint16 FreeOnlyPhial = 0x8094;
		/** Something held back from her, by its number among the lessons' holds; and let go. */
		constexpr uint16 HoldBack = 0x808D;
		constexpr uint16 LetGo = 0x808E;
		/** She is made well as the next battle begins. */
		constexpr uint16 MendAtStart = 0x809A;
		/** The word after the last command. */
		constexpr uint32 End = 0xFFFFFFFF;
	}

	/** How the two last numbers pushed are compared. */
	enum class EStageComparison : int32
	{
		NotZero = 0x8025,
		Equal = 0x8026,
		Less = 0x8027,
		NotGreater = 0x8028,
		Greater = 0x8029,
		NotLess = 0x802A,
	};

	struct FStageCommand
	{
		/** A `StageCommands` number, or another the original's engine knows. */
		uint16 Code = 0;
		std::vector<FStageArgument> Arguments;

		int32 Whole(std::size_t Index) const { return std::get<int32>(Arguments[Index]); }
		float Number(std::size_t Index) const { return std::get<float>(Arguments[Index]); }
		const std::string& Name(std::size_t Index) const { return std::get<std::string>(Arguments[Index]); }
	};

	/** A Classic stage's script (.ssb): its commands in order, a jump's argument the number of the command it goes to. */
	struct FClassicStageScript
	{
		std::vector<FStageCommand> Commands;
	};

	/**
	 * Reads a stage script (.ssb), the same bytes on both consoles: little-endian words, each a command's number followed
	 * by its arguments, names as zero-ended bytes filled up to four, to the file's end or a word of ones. A command
	 * that is not known, one that runs past the file or a jump between commands makes the file an error.
	 */
	PSYPHERCORE_API TResult<FClassicStageScript> ReadClassicStageScript(std::span<const uint8> Bytes);
}
