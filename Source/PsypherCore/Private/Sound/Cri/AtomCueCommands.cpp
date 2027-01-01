#include "Sound/Cri/AtomCueCommands.h"

#include "Foundation/BigEndian.h"
#include "Simulation/Math/SingleFloat.h"

namespace Psypher::Cri
{
	namespace
	{
		/** The library's limits of a random pitch, in cents (the configuration's range of 2,400). */
		constexpr float LowestPitch = -2400.0f;
		constexpr float HighestPitch = 2400.0f;
		/** A chance to play is drawn over 0 to 100. */
		constexpr float Percent = 100.0f;

		enum ECode : uint16
		{
			PitchCode = 5,
			RandomPitch = 8,
			PanAngleCode = 11,
			VoiceControlCode = 34,
			EnvelopeAttackCode = 36,
			EnvelopeHoldCode = 37,
			EnvelopeDecayCode = 38,
			EnvelopeSustainCode = 39,
			EnvelopeReleaseCode = 40,
			ChanceCode = 43,
			RandomPitchAround = 60,
			CategoryCode = 65,
			CueLimitCode = 79,
			PlaybackMarkCode = 81,
			CentreLevelCode = 83,
			LowFrequencyLevelCode = 85,
			VolumeCode = 87,
			RandomVolumeBelow = 88,
			RandomVolumeAround = 89,
			ComboCode = 94,
			BusSendCode = 111,
		};

		constexpr uint32 ComboBytes = 14;
		constexpr uint32 CueLimitBytes = 5;
		/** A cue limit's mode that stops the oldest of its playbacks for a new one (the only one the banks use). */
		constexpr uint8 StopOldest = 0;

		/** The bytes each carried command takes. */
		uint32 SizeOf(uint16 Code)
		{
			switch (Code)
			{
			case PitchCode:
			case RandomPitch:
			case PanAngleCode:
			case VoiceControlCode:
			case EnvelopeSustainCode:
			case CentreLevelCode:
			case LowFrequencyLevelCode:
			case VolumeCode:
			case RandomVolumeBelow:
				return 2;
			case EnvelopeAttackCode:
			case EnvelopeDecayCode:
			case EnvelopeReleaseCode:
				return 3;
			case PlaybackMarkCode:
			case ChanceCode:
				return 1;
			case ComboCode:
				return ComboBytes;
			case CueLimitCode:
				return CueLimitBytes;
			case EnvelopeHoldCode:
			case RandomPitchAround:
			case CategoryCode:
			case RandomVolumeAround:
			case BusSendCode:
				return 4;
			default:
				return 0;
			}
		}

		float Unsigned(std::span<const uint8> Bytes, std::size_t Offset)
		{
			return static_cast<float>(BigEndian::ReadU16(Bytes, Offset));
		}

		float Signed(std::span<const uint8> Bytes, std::size_t Offset)
		{
			return static_cast<float>(BigEndian::ReadS16(Bytes, Offset));
		}

		std::optional<uint8> BusOfName(std::span<const FSoundBus> Buses, const std::string& Name)
		{
			for (const FSoundBus& Bus : Buses)
			{
				if (!Name.empty() && Bus.Name == Name)
				{
					return static_cast<uint8>(Bus.Number);
				}
			}
			return std::nullopt;
		}
	}

	bool CueCommandsCarried(std::span<const uint8> List, EAtomCueSource Source)
	{
		std::size_t At = 0;
		while (At + 3 <= List.size())
		{
			const uint16 Code = BigEndian::ReadU16(List, At);
			const std::size_t Size = List[At + 2];
			At += 3 + Size;
			if (At > List.size())
			{
				return false;
			}
			if (Code == 0)
			{
				continue;
			}
			if (SizeOf(Code) == 0 || Size < SizeOf(Code) || (Code == ComboCode && Source != EAtomCueSource::Sequence)
				|| (Code == VoiceControlCode && Source != EAtomCueSource::Synth)
				|| (Code == ChanceCode && Source != EAtomCueSource::Track)
				|| (Code == CueLimitCode && (Source != EAtomCueSource::Sequence || List[At - Size + 4] != StopOldest)))
			{
				return false;
			}
			if (Code == ChanceCode && List[At - Size] == 0)
			{
				return true;
			}
		}
		return true;
	}

	bool CueCommandsNeverPlay(std::span<const uint8> List)
	{
		for (std::size_t At = 0; At + 3 <= List.size() && At + 3 + List[At + 2] <= List.size(); At += 3 + List[At + 2])
		{
			if (BigEndian::ReadU16(List, At) == ChanceCode && List[At + 2] >= SizeOf(ChanceCode) && List[At + 3] == 0)
			{
				return true;
			}
		}
		return false;
	}

	bool ApplyCueCommands(std::span<const uint8> List, std::span<const std::string> Names,
		std::span<const FSoundBus> Buses, FAtomRandom& Random, FAtomExParameters& Parameters, FAtomCueSettings& Settings)
	{
		std::size_t At = 0;
		while (At + 3 <= List.size())
		{
			const uint16 Code = BigEndian::ReadU16(List, At);
			const std::size_t Size = List[At + 2];
			if (At + 3 + Size > List.size())
			{
				return false;
			}
			const std::span<const uint8> Bytes = List.subspan(At + 3, Size);
			At += 3 + Size;
			if (Code == 0)
			{
				continue;
			}
			if (Bytes.size() < SizeOf(Code))
			{
				continue;
			}
			switch (Code)
			{
			case VolumeCode:
				Parameters.Set(EAtomExParameter::Volume, Unsigned(Bytes, 0) / 100.0f);
				break;
			case RandomVolumeBelow:
				Parameters.Set(EAtomExParameter::Volume,
					RandomizeParameter(1.0f, Unsigned(Bytes, 0) / 100.0f, 0.0f, 1.0f, Random));
				break;
			case RandomVolumeAround:
			{
				const float Base = Unsigned(Bytes, 0) / 100.0f;
				Parameters.Set(EAtomExParameter::Volume, RandomizeParameter(Base, Unsigned(Bytes, 2) / 100.0f, 0.0f,
					Simulation::MaximumOf(Base, 1.0f), Random));
				break;
			}
			case PitchCode:
				Parameters.Set(EAtomExParameter::Pitch, Signed(Bytes, 0));
				break;
			case RandomPitch:
				Parameters.Set(EAtomExParameter::Pitch,
					RandomizeParameter(0.0f, Signed(Bytes, 0), LowestPitch, HighestPitch, Random));
				break;
			case RandomPitchAround:
				Parameters.Set(EAtomExParameter::Pitch,
					RandomizeParameter(Signed(Bytes, 0), Signed(Bytes, 2), LowestPitch, HighestPitch, Random));
				break;
			case PanAngleCode:
				Parameters.Set(EAtomExParameter::PanAngle, Signed(Bytes, 0) / 10.0f);
				break;
			case CentreLevelCode:
				Parameters.Set(EAtomExParameter::CentreLevel, Unsigned(Bytes, 0) / 10000.0f);
				break;
			case LowFrequencyLevelCode:
				Parameters.Set(EAtomExParameter::LowFrequencyLevel, Unsigned(Bytes, 0) / 10000.0f);
				break;
			case EnvelopeAttackCode:
				Parameters.Set(EAtomExParameter::EnvelopeAttack, Unsigned(Bytes, 0));
				break;
			case EnvelopeHoldCode:
				// Four bytes of which the library reads the last two.
				Parameters.Set(EAtomExParameter::EnvelopeHold, Unsigned(Bytes, 2));
				break;
			case EnvelopeDecayCode:
				Parameters.Set(EAtomExParameter::EnvelopeDecay, Unsigned(Bytes, 0));
				break;
			case EnvelopeSustainCode:
				Parameters.Set(EAtomExParameter::EnvelopeSustain, Unsigned(Bytes, 0) / 10000.0f);
				break;
			case EnvelopeReleaseCode:
				Parameters.Set(EAtomExParameter::EnvelopeRelease, Unsigned(Bytes, 0));
				break;
			case VoiceControlCode:
				Settings.VoiceControl = Bytes[0];
				Parameters.SetPriority(Bytes[1]);
				break;
			case CategoryCode:
				Settings.Category = BigEndian::ReadU32(Bytes, 0);
				break;
			case PlaybackMarkCode:
				// A byte of the playback that nothing the library does in a play, a stop or its end reads.
				break;
			case ChanceCode:
			{
				const uint8 Draw = static_cast<uint8>(
					static_cast<int32>(RandomizeParameter(0.0f, Percent, 0.0f, Percent, Random)));
				if (Bytes[0] <= Draw)
				{
					Settings.bPlays = false;
					return true;
				}
				break;
			}
			case CueLimitCode:
				Settings.CueLimit = FAtomCueLimit{BigEndian::ReadU16(Bytes, 0), BigEndian::ReadU16(Bytes, 2), Bytes[4]};
				break;
			case ComboCode:
				Settings.Combo = FAtomCueCombo{BigEndian::ReadU32(Bytes, 0), BigEndian::ReadU16(Bytes, 4),
					BigEndian::ReadU64(Bytes, 6)};
				break;
			case BusSendCode:
			{
				const uint16 Name = BigEndian::ReadU16(Bytes, 0);
				if (Name < Names.size())
				{
					if (const std::optional<uint8> Bus = BusOfName(Buses, Names[Name]))
					{
						Parameters.SetSend(*Bus, Unsigned(Bytes, 2) / 10000.0f);
					}
				}
				break;
			}
			default:
				break;
			}
		}
		return true;
	}
}
