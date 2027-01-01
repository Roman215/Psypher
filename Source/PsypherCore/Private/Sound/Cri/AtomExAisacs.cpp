#include "AtomExAisacs.h"

#include "Sound/Cri/AtomExVoice.h"

namespace Psypher::Cri::Aisacs
{
	namespace
	{
		/** The AISAC whose control its source's time drives (without an auto modulation). */
		constexpr uint8 TimeType = 1;
		constexpr uint16 NoAutoModulation = 0xFFFF;
		constexpr std::size_t MostAisacs = 8;

		/** A kind of graph: the parameter it drives, its points' values' scale, and what an update gives for it. */
		struct FGraphKind
		{
			uint16 Type;
			EAtomExParameter Parameter;
			float Scale;
			uint8 Given;
		};

		constexpr FGraphKind GraphKinds[] = {
			{1, EAtomExParameter::Volume, 10000.0f, AtomExGiven::Volume},
			{15, EAtomExParameter::PanAngle, 10.0f, AtomExGiven::Levels},
		};

		const FGraphKind* KindOf(uint16 Type)
		{
			for (const FGraphKind& Kind : GraphKinds)
			{
				if (Kind.Type == Type)
				{
					return &Kind;
				}
			}
			return nullptr;
		}

		float ValueAt(const FCueGraph& Graph, float Scale, float Control)
		{
			std::size_t Point = 0;
			float Reached = 0.0f;
			float Before = 0.0f;
			float BeforeControl = 0.0f;
			bool bBetween = false;
			for (std::size_t Index = 0; Index < Graph.Controls.size(); ++Index)
			{
				Reached = Graph.Controls[Index];
				if (Control <= Reached)
				{
					break;
				}
				Before = static_cast<float>(Graph.Destinations[Point]) / Scale;
				if (Index + 1 < Graph.Controls.size())
				{
					++Point;
				}
				BeforeControl = Reached;
				bBetween = true;
			}
			const float Value = static_cast<float>(Graph.Destinations[Point]) / Scale;
			if (Reached > Control && bBetween)
			{
				return Before + (Control - BeforeControl) * ((Value - Before) / (Reached - BeforeControl));
			}
			return Value;
		}

		/** A control's value: the last source's that holds it. */
		std::optional<float> ControlOf(std::span<const FAtomExParameters* const> Sources, uint16 Id)
		{
			for (auto Source = Sources.rbegin(); Source != Sources.rend(); ++Source)
			{
				if (*Source)
				{
					if (const std::optional<float> Value = (*Source)->FindControl(Id))
					{
						return Value;
					}
				}
			}
			return std::nullopt;
		}
	}

	bool Carried(const FCueSheet& Sheet, std::span<const uint16> List)
	{
		if (List.size() > MostAisacs)
		{
			return false;
		}
		for (const uint16 Row : List)
		{
			const FCueAisac& Aisac = Sheet.Aisacs()[Row];
			if (Aisac.Type != TimeType || Aisac.AutoModulation != NoAutoModulation || Aisac.RandomRange != 0.0f
				|| Aisac.Graphs.empty())
			{
				return false;
			}
			for (const uint16 Graph : Aisac.Graphs)
			{
				if (!KindOf(Sheet.Graphs()[Graph].Type) || Sheet.Graphs()[Graph].Controls.empty())
				{
					return false;
				}
			}
		}
		return true;
	}

	std::optional<uint16> TimeAisac(const FCueSheet& Sheet, std::span<const uint16> List)
	{
		std::optional<uint16> Time;
		for (const uint16 Row : List)
		{
			const FCueAisac& Aisac = Sheet.Aisacs()[Row];
			if (Aisac.Type == TimeType && Aisac.AutoModulation == NoAutoModulation)
			{
				Time = Row;
			}
		}
		return Time;
	}

	uint8 Apply(const FCueSheet& Sheet, std::span<const uint16> List,
		std::span<const FAtomExParameters* const> Sources, FAtomExParameters& Merged)
	{
		uint8 Given = 0;
		for (const uint16 Row : List)
		{
			const FCueAisac& Aisac = Sheet.Aisacs()[Row];
			const std::optional<float> Control = ControlOf(Sources, Aisac.Control);
			if (!Control)
			{
				continue;
			}
			for (const uint16 Graph : Aisac.Graphs)
			{
				const FGraphKind* Kind = KindOf(Sheet.Graphs()[Graph].Type);
				if (!Kind)
				{
					continue;
				}
				// A kind's value is read from the AISAC's first graph of that kind.
				const FCueGraph* Read = nullptr;
				for (const uint16 Each : Aisac.Graphs)
				{
					if (!Read && Sheet.Graphs()[Each].Type == Kind->Type)
					{
						Read = &Sheet.Graphs()[Each];
					}
				}
				Merged.ApplyAisac(Kind->Parameter, ValueAt(*Read, Kind->Scale, *Control));
				Given |= Kind->Given;
			}
		}
		return Given;
	}
}
