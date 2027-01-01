#include "Sound/ClassicSound.h"

#include "Simulation/Classic/ClassicCharacter.h"
#include "Simulation/Random/LibraryRandom.h"
#include "Sound/ClassicSoundNumbers.h"
#include "Sound/SoundManager.h"

#include <utility>

namespace Psypher
{
	using namespace SoundNumbers;
	using namespace Simulation;

	namespace
	{
		constexpr int32 WholeLevel = 127, AtOnce = -1, FadesFor = 1501;
		/** So many of an area's sounds are followed; any more stay where they began. */
		constexpr std::size_t MostFollowed = 64;
	}

	FClassicSound::FClassicSound(FSoundManager& InManager) : Manager(InManager) {}

	void FClassicSound::Enter(const FClassicWorld& InWorld, FLibraryRand& InRandom, int32 InArea)
	{
		Leave();
		World = &InWorld;
		Random = &InRandom;
		Area = InArea;
		Manager.ApplySnapshot(ClassicSnapshot(Area));
	}

	void FClassicSound::Leave()
	{
		for (const FFollowed& Each : Followed)
		{
			if (!Each.bLeft) { Fade(Each.Voice, FadedLoopFirst); }
			if (!Each.bUnplaced) { Manager.Effects().Stop(Each.Handle, AtOnce); }
		}
		Followed.clear();
		World = nullptr;
		Random = nullptr;
	}

	int32 FClassicSound::CueOf(const FSoundRecord& Record) const
	{
		FClassicSoundSet Set;
		Set.bStageUp = World != nullptr;
		Set.Ground = Area;
		Set.bPlayerOut = World != nullptr && World->Played != nullptr;
		if (Set.bPlayerOut) { Set.Character = World->Played->Character(); }
		return ClassicCue(Record, -1, Set);
	}

	int32 FClassicSound::Rolled(const FSoundRecord& Record)
	{
		constexpr int32 Fixed = 70;
		const auto Within = [this](int32 Least) { return Least + static_cast<int32>(Random->Next()) % (WholeLevel + 1 - Least); };
		switch (Record.Level)
		{
		case 1: return Within(100);
		case 2: return Within(70);
		case 3: return Within(40);
		case 4: return Fixed;
		default: return WholeLevel;
		}
	}

	int32 FClassicSound::Start(int32 Number) { return Start(Number, 0, nullptr); }

	int32 FClassicSound::Start(int32 Number, uint64 Voice, const FSoundPoint* Point)
	{
		const FSoundRecord* const Record = FindRecord(Number);
		if (Record == nullptr) { return 0; }
		int32 Cue = CueOf(*Record);
		if (Cue < 0) { return 0; }
		if (bEnglish && IsClassicEnglish(Cue)) { Cue += English; }
		FSoundEffects& Effects = Manager.Effects();
		switch (Record->Replay)
		{
		case EReplay::Restart:
			if (const uint32 Playing = Effects.FindCue(Cue); Playing != 0) { Effects.Stop(Playing, AtOnce); }
			break;
		case EReplay::Keep:
			// One that was over before any other took its place counts as playing still.
			if (const uint32 Playing = Effects.FindCue(Cue); Playing != 0) { return static_cast<int32>(Playing); }
			break;
		case EReplay::Again: break;
		case EReplay::OncePerOwner:
			if (Voice == 0 || Effects.FindCueOfOwner(Cue, Voice) != 0) { return 0; }
			break;
		}
		const bool bFades = (Record->Flags & (FadedLoopFirst | FadedLoopSecond)) != 0;
		const int32 Handle = Effects.Play(Cue, bFades ? 0 : -1, (Record->Flags & Unplaced) != 0 ? nullptr : Point, WholeLevel, 0, false);
		if (Handle != 0)
		{
			Effects.SetOwner(static_cast<uint32>(Handle), Voice);
			Effects.SetNumber(static_cast<uint32>(Handle), Number);
		}
		return Handle;
	}

	FSoundPoint FClassicSound::PointAt(const std::array<float, 2>& At) const
	{
		return {World->Around(At[0]) - World->Camera[0], At[1] - World->Camera[1], 0.0f};
	}

	void FClassicSound::Follow(uint64& Voice, const std::array<float, 2>& At, int32 Number)
	{
		if (Voice == 0) { Voice = ++Voices; }
		const FSoundRecord& Record = *FindRecord(Number);
		const int32 Level = Rolled(Record);
		const FSoundPoint Point = PointAt(At);
		const int32 Handle = Start(Number, Voice, &Point);
		if (Handle == 0 || MostFollowed <= Followed.size()) { return; }
		Followed.push_back({static_cast<uint32>(Handle), Voice, Level, (Record.Flags & Unplaced) != 0});
	}

	void FClassicSound::PlayOf(FClassicActor& Of, int32 Number)
	{
		constexpr int32 FirstArea = 1, Floors = 31;
		constexpr uint32 SecondKind = 1;
		if (bSilent || World == nullptr) { return; }
		Number = ClassicAlternative(Number, *Random, static_cast<int32>(World->Frame));
		const FSoundRecord* const Record = FindRecord(Number);
		if (Record == nullptr || CueOf(*Record) < 0) { return; }
		if (Area == FirstArea && Number < Floors && Of.StandsOn == SecondKind) { Number = ClassicStepThere(Number); }
		Follow(Of.Picture.Voice, Of.Place, Number);
	}

	void FClassicSound::PlayOf(FClassicPicture& Of, const std::array<float, 2>& At, int32 Number)
	{
		if (bSilent || World == nullptr) { return; }
		Number = ClassicAlternative(Number, *Random, static_cast<int32>(World->Frame));
		if (FindRecord(Number) != nullptr) { Follow(Of.Voice, At, Number); }
	}

	void FClassicSound::OnSpriteEvent(const FSpriteEventValues& Values)
	{
		if (bSilent || World == nullptr || Values[2] != 0) { return; }
		const int32 Number = ClassicAlternative(static_cast<int32>(Values[3]), *Random, static_cast<int32>(World->Frame));
		const FSoundRecord* const Record = FindRecord(Number);
		if (Record == nullptr) { return; }
		// It is drawn, but nothing is heard of it: only what is followed has its level set.
		(void)Rolled(*Record);
		(void)Start(Number);
	}

	void FClassicSound::Stop(uint64 Voice)
	{
		if (Voice != 0) { Manager.Effects().StopOwner(Voice); }
	}

	void FClassicSound::Stop(uint64 Voice, int32 Number)
	{
		const FSoundRecord* const Record = FindRecord(Number);
		if (Voice != 0 && Record != nullptr) { Manager.Effects().StopCueOfOwner(CueOf(*Record), Voice); }
	}

	void FClassicSound::EndLoops(uint64 Voice) { Fade(Voice, FadedLoopSecond); }

	void FClassicSound::Fade(uint64 Voice, ERecordFlags Which)
	{
		FSoundEffects& Effects = Manager.Effects();
		if (Voice == 0) { return; }
		for (uint32 Index = 0; Index < FSoundEffects::Slots; ++Index)
		{
			const FSoundEffects::FSlot& Slot = Effects.Slot(Index);
			if (Slot.Owner != Voice) { continue; }
			const FSoundRecord* const Record = FindRecord(static_cast<int32>(Slot.Number));
			if (Record != nullptr && (Record->Flags & Which) != 0) { Effects.Stop(Slot.Handle, FadesFor); }
		}
	}

	void FClassicSound::Step()
	{
		if (World == nullptr) { return; }
		FSoundEffects& Effects = Manager.Effects();
		for (const FFollowed& Each : Followed)
		{
			if (Each.bLeft || World->PlaceOf(Each.Voice)) { continue; }
			Fade(Each.Voice, FadedLoopFirst);
			for (FFollowed& Other : Followed) { Other.bLeft = Other.bLeft || Other.Voice == Each.Voice; }
		}
		std::erase_if(Followed, [&Effects](const FFollowed& Each) { return Effects.IsDone(Each.Handle); });
		for (const FFollowed& Each : Followed)
		{
			if (Each.bUnplaced) { continue; }
			if (Each.bLeft)
			{
				Effects.Stop(Each.Handle, AtOnce);
				continue;
			}
			const FSoundPoint Point = PointAt(*World->PlaceOf(Each.Voice));
			Effects.SetLevel(Each.Handle, Each.Level);
			Effects.Move(Each.Handle, &Point);
		}
	}
}
