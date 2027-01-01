#include "Sound/Cri/AtomExParameters.h"

namespace Psypher::Cri
{
	namespace
	{
		enum class EMerge : uint8
		{
			Multiply,
			Add,
			First,
			Mark,
		};

		struct FRule
		{
			EAtomExParameter Parameter;
			EMerge Merge;
		};

		constexpr FRule Rules[] = {
			{EAtomExParameter::Volume, EMerge::Multiply},
			{EAtomExParameter::Pitch, EMerge::Add},
			{EAtomExParameter::PanAngle, EMerge::Add},
			{EAtomExParameter::CentreLevel, EMerge::Multiply},
			{EAtomExParameter::LowFrequencyLevel, EMerge::Multiply},
			{EAtomExParameter::EnvelopeAttack, EMerge::First},
			{EAtomExParameter::EnvelopeHold, EMerge::First},
			{EAtomExParameter::EnvelopeDecay, EMerge::First},
			{EAtomExParameter::EnvelopeRelease, EMerge::First},
			{EAtomExParameter::EnvelopeSustain, EMerge::First},
			{EAtomExParameter::StartTime, EMerge::First},
			{EAtomExParameter::FaderVolume, EMerge::Multiply},
			{EAtomExParameter::CategoryPaused, EMerge::Mark},
		};
		static_assert(std::size(Rules) == 13, "a rule a parameter of the set");
	}

	uint32 FAtomExParameters::Slot(EAtomExParameter Parameter)
	{
		for (uint32 Index = 0; Index < std::size(Rules); ++Index)
		{
			if (Rules[Index].Parameter == Parameter)
			{
				return Index;
			}
		}
		return Count;
	}

	void FAtomExParameters::Set(EAtomExParameter Parameter, float Value)
	{
		const uint32 Index = Slot(Parameter);
		if (Index < Count)
		{
			Values[Index] = Value;
			Present = static_cast<uint16>(Present | (1u << Index));
		}
	}

	bool FAtomExParameters::Store(EAtomExParameter Parameter, float Value)
	{
		const std::optional<float> Held = Find(Parameter);
		if (Held && *Held == Value)
		{
			return false;
		}
		Set(Parameter, Value);
		return true;
	}

	std::optional<float> FAtomExParameters::Find(EAtomExParameter Parameter) const
	{
		const uint32 Index = Slot(Parameter);
		if (Index < Count && (Present & (1u << Index)) != 0)
		{
			return Values[Index];
		}
		return std::nullopt;
	}

	void FAtomExParameters::SetSend(uint8 Bus, float Level)
	{
		for (uint32 Index = 0; Index < Sends; ++Index)
		{
			if (SendList[Index].Bus == Bus)
			{
				SendList[Index].Level = Level;
				return;
			}
		}
		if (Sends < MostSends)
		{
			SendList[Sends++] = {Bus, Level};
		}
	}

	void FAtomExParameters::Merge(const FAtomExParameters& Next)
	{
		for (uint32 Index = 0; Index < std::size(Rules); ++Index)
		{
			const uint16 Bit = static_cast<uint16>(1u << Index);
			if ((Next.Present & Bit) == 0)
			{
				continue;
			}
			const float Value = Next.Values[Index];
			if ((Present & Bit) == 0)
			{
				Values[Index] = Value;
				Present = static_cast<uint16>(Present | Bit);
				continue;
			}
			switch (Rules[Index].Merge)
			{
			case EMerge::Multiply:
				Values[Index] = Value * Values[Index];
				break;
			case EMerge::Add:
				Values[Index] = Value + Values[Index];
				break;
			case EMerge::First:
				break;
			case EMerge::Mark:
				if (Value == 1.0f)
				{
					Values[Index] = 1.0f;
				}
				break;
			}
		}
		if (Next.bPriority)
		{
			SetPriority(Priority() + Next.PriorityValue);
		}
		for (uint32 Index = 0; Index < Next.Sends; ++Index)
		{
			const FAtomExSend& Send = Next.SendList[Index];
			bool bFound = false;
			for (uint32 Own = 0; Own < Sends; ++Own)
			{
				if (SendList[Own].Bus == Send.Bus)
				{
					SendList[Own].Level = SendList[Own].Level * Send.Level;
					bFound = true;
					break;
				}
			}
			if (!bFound && Sends < MostSends)
			{
				SendList[Sends++] = Send;
			}
		}
	}

	void FAtomExParameters::ApplyAisac(EAtomExParameter Parameter, float Value)
	{
		const uint32 Index = Slot(Parameter);
		if (Index >= Count)
		{
			return;
		}
		const uint16 Bit = static_cast<uint16>(1u << Index);
		if ((Present & Bit) == 0)
		{
			if (Parameter == EAtomExParameter::CentreLevel || Parameter == EAtomExParameter::LowFrequencyLevel)
			{
				return;
			}
			Values[Index] = Value;
			Present = static_cast<uint16>(Present | Bit);
			return;
		}
		switch (Rules[Index].Merge)
		{
		case EMerge::Multiply:
			Values[Index] = Value * Values[Index];
			break;
		case EMerge::Add:
			Values[Index] = Value + Values[Index];
			break;
		case EMerge::First:
		case EMerge::Mark:
			Values[Index] = Value;
			break;
		}
	}

	bool FAtomExParameters::SetControl(uint16 Id, float Value)
	{
		for (uint32 Index = 0; Index < Controls; ++Index)
		{
			if (ControlList[Index].Id == Id)
			{
				if (ControlList[Index].Value == Value)
				{
					return false;
				}
				ControlList[Index].Value = Value;
				return true;
			}
		}
		if (Controls == MostControls)
		{
			return false;
		}
		ControlList[Controls++] = {Id, Value};
		return true;
	}

	std::optional<float> FAtomExParameters::FindControl(uint16 Id) const
	{
		for (uint32 Index = 0; Index < Controls; ++Index)
		{
			if (ControlList[Index].Id == Id)
			{
				return ControlList[Index].Value;
			}
		}
		return std::nullopt;
	}
}
