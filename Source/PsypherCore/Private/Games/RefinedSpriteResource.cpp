#include "Games/RefinedSpriteResource.h"

#include "Data/RefinedActorAssets.h"
#include "Formats/ItemTree.h"
#include "Games/GameFiles.h"
#include "Simulation/Enemies/Galon.h"

namespace Psypher
{
	namespace
	{
		template<class Row, std::size_t N>
		const Row* Select(const Row (&Rows)[N], std::span<const uint16> Offsets,
			int64 Kind, int32 Variant)
		{
			if (Kind < 0 || static_cast<uint64>(Kind) >= Offsets.size()-1 || Variant < 0) { return nullptr; }
			const uint16 First = Offsets[Kind];
			if (Variant >= Offsets[Kind+1] - First) { return nullptr; }
			return &Rows[First + Variant];
		}

		std::string CompanionPath(std::string_view Path)
		{
			Path.remove_prefix(Path.find_last_of("/\\") + 1);
			Path = Path.substr(0, Path.find_last_of('.'));
			std::string Prefix(Path.substr(0, 5));
			for (char& C : Prefix)
			{
				if (C >= 'a' && C <= 'z') { C = static_cast<char>(C - 'a' + 'A'); }
			}
			if (Prefix == "REHD_" || Prefix == "RESD_") { Path.remove_prefix(5); }
			return ("OTM/" + std::string(Path) + ".otm").substr(0, 254);
		}
	}

	const FRefinedActorAssets* RefinedActorAssets(const FCharacterFields& Character)
	{
		using namespace RefinedActorData;
		if (Character.Npc) { return Select(Npcs, NpcsOffsets, Character.ObjType, Character.VariType); }
		return Select(Characters, CharactersOffsets, static_cast<int64>(Character.ObjType)-2, Character.VariType);
	}

	std::span<const FShotSprites> RefinedShotSprites(int32 Type)
	{
		static constexpr FShotSprites Galon[] = {{FGalonPart::WraithSprites, {"Character/REHD_Wraith_Attacker.mbs",
			"character/HD_Wraith.ftx", "", "", "OTM/Wraith_Attacker.otm"}}};
		return Type == FGalonPart::Type ? std::span<const FShotSprites>(Galon) : std::span<const FShotSprites>();
	}

	const FNpcInteraction* RefinedNpcInteraction(const FCharacterFields& Character)
	{
		using namespace RefinedActorData;
		return Character.Npc ? Select(Interactions, NpcsOffsets, Character.ObjType, Character.VariType) : nullptr;
	}

	const FActorSpawnProperties* RefinedActorSpawnProperties(int32 Type, int32 Variant)
	{
		using namespace RefinedActorData;
		return Select(SpawnProperties, CharactersOffsets, static_cast<int64>(Type)-2, Variant);
	}

	FReleaseWays WaysOf(const FFoundRelease& Copy)
	{
		const bool bAmerican = Copy.Release == EReleaseId::PlayStation3America || Copy.Release == EReleaseId::PlayStation4America;
		return {OriginalBelialScoreTime(Copy.Release), bAmerican ? ELessonBerserk::Slowed : ELessonBerserk::Full, Copy.bCrossTakes};
	}

	float RefinedActorScoreSeconds(int32 Type, int32 Variant, EBelialScoreTime Belial)
	{
		if (Type == 30 && Variant == 1 && Belial == EBelialScoreTime::NinetySeconds) { return RefinedActorData::ShortBelialAllowance; }
		const auto* Properties = RefinedActorSpawnProperties(Type,Variant);
		return Properties ? Properties->ScoreSeconds : 0.f;
	}

	TResult<FSpriteAnimationSet> LoadRefinedSprite(const FGameFiles& Files,
		std::string_view SpritePath, std::optional<std::string_view> SoundPath)
	{
		auto Bytes = Files.Read(SpritePath);
		if (!Bytes) { return Bytes.Error(); }
		auto Set = ReadFmbs(*Bytes);
		if (!Set) { return Set.Error(); }
		const std::string Companion = SoundPath ? std::string(*SoundPath) : CompanionPath(SpritePath);
		if (Companion.empty() || (!SoundPath && !Files.Has(Companion))) { return Set; }
		auto CueBytes = Files.Read(Companion);
		if (!CueBytes) { return CueBytes.Error(); }
		auto Timeline = ReadSoundTimeline(*CueBytes);
		if (!Timeline) { return Timeline.Error(); }
		Set->Sounds = std::make_shared<const FSoundTimeline>(std::move(*Timeline));
		return Set;
	}

	TResult<FSpriteAnimationSet> LoadRefinedActorSprite(const FGameFiles& Files, const FCharacterFields& Character)
	{
		const auto* Assets = RefinedActorAssets(Character);
		if (!Assets || Assets->Animation.empty()) { return MakeError("stage character has no main animation resource"); }
		std::optional<std::string_view> Override;
		if (!Assets->SoundTimeline.empty() && Files.Has(Assets->SoundTimeline)) { Override = Assets->SoundTimeline; }
		return LoadRefinedSprite(Files, Assets->Animation, Override);
	}
}
