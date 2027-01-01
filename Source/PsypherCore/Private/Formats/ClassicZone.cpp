#include "Formats/ClassicZone.h"

#include "Foundation/LittleEndian.h"

#include <algorithm>
#include <bit>

namespace Psypher
{
	namespace
	{
		constexpr std::size_t HeadSize = 0x10, ZoneSize = 0x44, StageSize = 0xA4, DoorSize = 0x10, NameSize = 0x10;
		constexpr uint32 ZonePart = 0, StagesPart = 1, End = 0xFFFF;
		constexpr float DoorUnit = 600.0f;

		float ReadFloat(std::span<const uint8> Bytes, std::size_t Offset)
		{
			return std::bit_cast<float>(LittleEndian::ReadU32(Bytes, Offset));
		}

		std::string ReadName(std::span<const uint8> Bytes, std::size_t Offset)
		{
			const std::span<const uint8> Name = Bytes.subspan(Offset, NameSize);
			return std::string(Name.begin(), std::find(Name.begin(), Name.end(), uint8{0}));
		}

		std::array<int16, 2> ReadPlace(std::span<const uint8> Bytes, std::size_t Offset)
		{
			return {LittleEndian::ReadS16(Bytes, Offset), LittleEndian::ReadS16(Bytes, Offset + 2)};
		}

		std::optional<FZoneDoor> ReadDoor(std::span<const uint8> Bytes)
		{
			FZoneDoor Door;
			Door.X = ReadFloat(Bytes, 0) * DoorUnit;
			if (const int16 Stage = LittleEndian::ReadS16(Bytes, 4); 0 <= Stage) { Door.To = {Stage, LittleEndian::ReadS16(Bytes, 6)}; }
			Door.Number = LittleEndian::ReadS16(Bytes, 8);
			Door.OnMap = ReadPlace(Bytes, 0xA);
			if (static_cast<uint8>(EZoneDoorSide::Gate) < Bytes[0xE]) { return std::nullopt; }
			Door.Side = static_cast<EZoneDoorSide>(Bytes[0xE]);
			return Door;
		}

		std::optional<FZoneStage> ReadStage(std::span<const uint8> Bytes)
		{
			FZoneStage Stage;
			const int16 Way = LittleEndian::ReadS16(Bytes, 2);
			if (Way != 0 && Way != static_cast<int16>(FZoneStage::EWay::WorldMap) && Way != static_cast<int16>(FZoneStage::EWay::Village))
			{
				return std::nullopt;
			}
			Stage.Way = static_cast<FZoneStage::EWay>(Way);
			Stage.Number = LittleEndian::ReadS16(Bytes, 4);
			Stage.OnMap = ReadPlace(Bytes, 6);
			Stage.Size = LittleEndian::ReadS16(Bytes, 0xA);
			Stage.Angle = ReadFloat(Bytes, 0xC);
			/** The ways out of the zone lead to no file of their own, and name none. */
			if (Stage.Way == FZoneStage::EWay::Stage)
			{
				Stage.Area = ReadName(Bytes, 0x20);
				Stage.Script = ReadName(Bytes, 0x30);
			}
			Stage.Flags = LittleEndian::ReadU32(Bytes, 0x60);
			for (std::size_t Index = 0; Index < FZoneStage::RewardCount; ++Index)
			{
				Stage.Rewards[Index] = {LittleEndian::ReadS16(Bytes, 0x70 + Index * 2), LittleEndian::ReadS16(Bytes, 0x64 + Index * 2),
					LittleEndian::ReadS16(Bytes, 0x7C + Index * 2), Bytes[0x88 + Index]};
			}
			Stage.Kind = LittleEndian::ReadS16(Bytes, 0x90);
			Stage.Hardness = LittleEndian::ReadS16(Bytes, 0x92);
			Stage.Mandragoras = LittleEndian::ReadS16(Bytes, 0x94);
			Stage.Time = LittleEndian::ReadS32(Bytes, 0xA0);
			return Stage;
		}

		bool LeadsRight(const FClassicZone& Zone, const FZoneDoor& Door)
		{
			if (!Door.To) { return true; }
			const FZoneStage* To = Zone.Find(Door.To->Stage);
			return To != nullptr && std::ranges::find(To->Doors, Door.To->Door, &FZoneDoor::Number) != To->Doors.end();
		}
	}

	bool FZoneStage::FReward::IsGivenAt(int32 Rank) const
	{
		constexpr int32 Last = 4;
		switch (When)
		{
		case 0: return true;
		case 1:
		case 2:
		case 3:
		case 4: return Rank == Last - When;
		case 5: return Rank != Last;
		case 6: return Rank <= 2;
		case 7: return Rank <= 1;
		default: return false;
		}
	}

	const FZoneStage* FClassicZone::Find(int32 Number) const
	{
		const auto Found = std::ranges::find(Stages, Number, &FZoneStage::Number);
		return Found == Stages.end() ? nullptr : &*Found;
	}

	const FZoneStage* FClassicZone::Beginning() const
	{
		const auto Found = std::ranges::find_if(Stages, [](const FZoneStage& Stage) { return (Stage.Flags & ZoneStageFlags::Beginning) != 0; });
		return Found == Stages.end() ? nullptr : &*Found;
	}

	TResult<FClassicZone> ReadClassicZone(std::span<const uint8> Bytes)
	{
		const auto Short = [] { return MakeError("zone: a part runs past the file"); };
		FClassicZone Zone;
		std::size_t At = HeadSize;
		while (true)
		{
			if (Bytes.size() < At + HeadSize) { return Short(); }
			const uint32 Kind = LittleEndian::ReadU32(Bytes, At), Count = LittleEndian::ReadU32(Bytes, At + 4);
			At += HeadSize;
			if (Kind == End) { break; }
			if (Kind == ZonePart)
			{
				if (Bytes.size() < At + ZoneSize) { return Short(); }
				Zone.Level = ReadFloat(Bytes, At + 0x40);
				At += ZoneSize;
				continue;
			}
			if (Kind != StagesPart) { return MakeError("zone: a part of no known kind"); }
			for (uint32 Index = 0; Index < Count; ++Index)
			{
				if (Bytes.size() < At + StageSize) { return Short(); }
				std::optional<FZoneStage> Stage = ReadStage(Bytes.subspan(At, StageSize));
				if (!Stage) { return MakeError("zone: a stage of no known kind"); }
				const std::size_t Doors = LittleEndian::ReadU32(Bytes, At + 0x14);
				At += StageSize;
				if ((Bytes.size() - At) / DoorSize < Doors) { return Short(); }
				for (std::size_t Door = 0; Door < Doors; ++Door, At += DoorSize)
				{
					const std::optional<FZoneDoor> Read = ReadDoor(Bytes.subspan(At, DoorSize));
					if (!Read) { return MakeError("zone: a door at no known side"); }
					Stage->Doors.push_back(*Read);
				}
				Zone.Stages.push_back(std::move(*Stage));
			}
		}
		for (const FZoneStage& Stage : Zone.Stages)
		{
			for (const FZoneDoor& Door : Stage.Doors)
			{
				if (!LeadsRight(Zone, Door)) { return MakeError("zone: a door leads to one that is not there"); }
			}
		}
		if (Zone.Beginning() == nullptr) { return MakeError("zone: it has no beginning"); }
		return Zone;
	}
}
