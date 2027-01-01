#include "Sound/SoundNumbers.h"

#include "Sound/Data/GameSoundData.h"

#include <array>
#include <cstring>

namespace Psypher::SoundNumbers
{
	namespace
	{
		using namespace GameSoundData;

		static_assert(std::size(GameSoundData::Records) == SoundNumbers::Records);
		static_assert(std::size(VoiceCues) == Voices);

		constexpr FSoundRecord MakeRecord(const FSoundRecordEntry& Entry)
		{
			FSoundRecord Record;
			Record.Cue = Entry.Cue;
			Record.Kind = Entry.Kind;
			Record.Replay = static_cast<EReplay>(Entry.Rule);
			Record.Level = Entry.Level;
			Record.Flags = Entry.Flags;
			if (Entry.Variants >= 0)
			{
				const FVariantListEntry& List = VariantLists[Entry.Variants];
				Record.bHasVariants = true;
				Record.VariantKind = static_cast<EVariants>(List.Kind);
				Record.Variants = std::span<const int32>(List.Cues, List.Kind == 1 ? 6 : 5);
			}
			return Record;
		}

		constexpr std::array<FSoundRecord, SoundNumbers::Records> MakeRecords()
		{
			std::array<FSoundRecord, SoundNumbers::Records> Made{};
			for (size_t Index = 0; Index < Made.size(); ++Index)
			{
				Made[Index] = MakeRecord(GameSoundData::Records[Index]);
			}
			return Made;
		}

		constexpr std::array<FSoundRecord, SoundNumbers::Records> SoundRecords = MakeRecords();

		/** The variant a character's record gives the Refined mode, by the character and its ground; -1 for none. */
		int32 CharacterVariant(int32 Character, int32 Ground)
		{
			switch (Character)
			{
			case 2:
				switch (Ground)
				{
				case 0:
				case 5:
					return 0;
				case 1:
				case 2:
				case 3:
				case 4:
					return Ground;
				default:
					return -1;
				}
			case 3:
			case 32:
				return 4;
			case 25:
				return 3;
			case 33:
				return 2;
			default:
				return -1;
			}
		}

		bool InRuns(std::span<const FCueRunEntry> Runs, int32 Cue)
		{
			for (const FCueRunEntry& Run : Runs)
			{
				if (Cue >= Run.First && Cue <= Run.Last)
				{
					return true;
				}
			}
			return false;
		}

		char Capital(char Letter)
		{
			return Letter >= 'a' && Letter <= 'z' ? static_cast<char>(Letter - 'a' + 'A') : Letter;
		}

		/** A name's last part of a path (either slash), without its extension. */
		std::string_view BaseName(std::string_view Name)
		{
			const size_t Slash = Name.find_last_of("/\\");
			if (Slash != std::string_view::npos)
			{
				Name.remove_prefix(Slash + 1);
			}
			const size_t Dot = Name.rfind('.');
			if (Dot != std::string_view::npos)
			{
				Name = Name.substr(0, Dot);
			}
			return Name;
		}

		/** The C library's comparison of the bytes of two strings, ending at the shorter's end. */
		int32 Compare(std::string_view Key, const char* Name)
		{
			const size_t Length = std::strlen(Name);
			const size_t Shared = Key.size() < Length ? Key.size() : Length;
			for (size_t Index = 0; Index < Shared; ++Index)
			{
				const uint8 A = static_cast<uint8>(Key[Index]);
				const uint8 B = static_cast<uint8>(Name[Index]);
				if (A != B)
				{
					return A < B ? -1 : 1;
				}
			}
			return Key.size() == Length ? 0 : (Key.size() < Length ? -1 : 1);
		}
	}

	const FSoundRecord* FindRecord(int32 Number)
	{
		return static_cast<uint32>(Number) < static_cast<uint32>(SoundNumbers::Records) ? &SoundRecords[Number]
			: nullptr;
	}

	int32 SpecialCue(int32 Number, int32 Special)
	{
		int32 First = 0;
		if (Number >= 0 && Number <= 30)
		{
			First = Number;
		}
		else if (Number == 739)
		{
			First = 19;
		}
		else
		{
			return -1;
		}
		// The game gives only special 0, which keeps every number within its table.
		const int32 Index = First + Special;
		return Index >= 0 && Index < static_cast<int32>(std::size(SpecialCues)) ? SpecialCues[Index] : -1;
	}

	int32 RefinedCue(int32 Number, int32 Character, int32 Ground, int32 Kind, int32 Special)
	{
		const FSoundRecord* Record = FindRecord(Number);
		if (!Record)
		{
			return -1;
		}
		if (Record->Cue != -1)
		{
			return Record->Cue;
		}
		if (!Record->bHasVariants)
		{
			return -1;
		}
		if (Record->VariantKind == EVariants::Floors)
		{
			if (Record->Kind != 2)
			{
				return -1;
			}
			if (Special != -1)
			{
				const int32 Cue = SpecialCue(Number, Special);
				if (Cue >= 0)
				{
					return Cue;
				}
			}
			return Kind >= 0 && Kind <= 5 ? Record->Variants[Kind] : -1;
		}
		if (Record->Kind != 1)
		{
			return -1;
		}
		const int32 Variant = CharacterVariant(Character >= 0 ? Character : 2, Ground >= 0 ? Ground : 0);
		return Variant >= 0 ? Record->Variants[Variant] : -1;
	}

	int32 RefinedStepCue(int32 Number, int32 Character, int32 Ground, uint32 Step, bool bEnglish)
	{
		int32 Kind = 0;
		int32 Special = -1;
		if (Step < std::size(StepSounds))
		{
			Kind = StepSounds[Step].Kind;
			Special = StepSounds[Step].Special;
		}
		if (Number < 0)
		{
			return -1;
		}
		int32 Cue = Number;
		if (Number < SoundNumbers::Records)
		{
			Cue = RefinedCue(Number, Character, Ground, Kind, Special);
		}
		return bEnglish && IsRefinedEnglish(Cue) ? Cue + English : Cue;
	}

	bool IsRefinedEnglish(int32 Cue)
	{
		return InRuns(RefinedEnglishCues, Cue);
	}

	bool IsClassicEnglish(int32 Cue)
	{
		return InRuns(ClassicEnglishCues, Cue);
	}

	int32 VoiceCue(int32 Number)
	{
		return static_cast<uint32>(Number) < static_cast<uint32>(Voices) ? VoiceCues[Number] : -1;
	}

	FClassicMusic ClassicMusicOf(int32 Number)
	{
		if (Number < 0) { return {}; }
		if (static_cast<std::size_t>(Number) >= std::size(ClassicMusic)) { return {Number, 0}; }
		/** The story's scenes have another music for one than the stages. */
		constexpr int32 ScenesOwn = 0x6F, ScenesCue = 414;
		return {Number == ScenesOwn ? ScenesCue : ClassicMusic[Number].Music, ClassicMusic[Number].Ambience};
	}

	bool FindStageSound(std::string_view Round, FStageSound& Found)
	{
		// Far longer than any round's name in the table.
		std::array<char, 260> Key{};
		const std::string_view Base = BaseName(Round);
		if (Base.size() > Key.size())
		{
			return false;
		}
		for (size_t Index = 0; Index < Base.size(); ++Index)
		{
			Key[Index] = Capital(Base[Index]);
		}
		const std::string_view Capitals(Key.data(), Base.size());
		int32 Low = 0;
		int32 High = static_cast<int32>(std::size(StageSounds)) - 1;
		while (Low <= High)
		{
			const int32 Middle = (Low + High) / 2;
			const int32 Order = Compare(Capitals, StageSounds[Middle].Round);
			if (Order < 0)
			{
				High = Middle - 1;
			}
			else if (Order > 0)
			{
				Low = Middle + 1;
			}
			else
			{
				Found.Music = StageSounds[Middle].Music;
				Found.Snapshot = StageSounds[Middle].Snapshot;
				return true;
			}
		}
		return false;
	}

	uint32 StageSoundCount()
	{
		return static_cast<uint32>(std::size(StageSounds));
	}

	std::string_view StageSoundRound(uint32 Index)
	{
		return Index < std::size(StageSounds) ? StageSounds[Index].Round : std::string_view();
	}
}
