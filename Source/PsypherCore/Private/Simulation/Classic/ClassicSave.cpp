#include "Simulation/Classic/ClassicSave.h"

#include "Foundation/SaveArchive.h"
#include "Foundation/SealedBytes.h"

#include <string_view>

namespace Psypher::Simulation
{
	namespace
	{
		constexpr std::string_view Name = "PSYPHERC";
		constexpr uint32 Version = 9;
		constexpr int32 LastChapter = 99;

		void Exchange(FSaveArchive& Archive, FClassicKept& Kept)
		{
			Archive.Maybe(Kept.Her, [&Archive](FClassicPlayerKept& Her) { Her.Exchange(Archive); });
			Archive.Value(Kept.Over);
			Kept.At.Exchange(Archive);
			Archive.Within(Kept.Chapter, 0, LastChapter);
			Archive.Within(Kept.Act, 0, LastChapter);
		}

		void Exchange(FSaveArchive& Archive, FClassicSave& Game)
		{
			Game.Flags.Exchange(Archive);
			Game.KeptFlags.Exchange(Archive);
			Archive.Within(Game.BooksTold, 0, FClassicSave::Books);
			Archive.Value(Game.Steps);
			Archive.Value(Game.StepsOf);
			Archive.Value(Game.Counts.MandragoraBlows);
			Archive.Value(Game.Counts.Phozons);
			for (int32* Field : {&Game.Saved.Year, &Game.Saved.Month, &Game.Saved.Day, &Game.Saved.Hour, &Game.Saved.Minute, &Game.Saved.Second})
			{
				Archive.Value(*Field);
			}
			Archive.Value(Game.Order);
			for (auto& Book : Game.Kept)
			{
				for (FClassicKept& Kept : Book) { Exchange(Archive, Kept); }
			}
		}
	}

	std::vector<uint8> FClassicSave::Write() const
	{
		FSaveArchive Fields;
		FClassicSave Game = *this;
		Exchange(Fields, Game);
		return SealBytes(Name, Version, Fields.TakeWritten());
	}

	TResult<std::unique_ptr<FClassicSave>> FClassicSave::Read(std::span<const uint8> Bytes)
	{
		const auto Body = OpenSealedBytes(Name, Version, Bytes);
		if (!Body) { return Body.Error(); }
		FSaveArchive Fields(*Body);
		auto Game = std::make_unique<FClassicSave>();
		Exchange(Fields, *Game);
		if (!Fields.IsThrough()) { return MakeError("a saved game whose fields do not fit"); }
		return Game;
	}
}
