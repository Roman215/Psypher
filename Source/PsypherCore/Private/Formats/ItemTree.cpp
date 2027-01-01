#include "Formats/ItemTree.h"

#include "Foundation/BigEndian.h"
#include "Foundation/LittleEndian.h"

#include <algorithm>
#include <bit>
#include <concepts>
#include <optional>
#include <string>
#include <type_traits>

namespace Psypher
{
	namespace
	{
		constexpr std::size_t FileHeaderSize = 16;
		/** The game's files nest seven deep; the game sets no limit, the port this one. */
		constexpr std::size_t MaxDepth = 64;

		template <typename T>
		concept CItemFields = requires(T& Fields) { Fields.VisitFields([](auto&&...) {}); };

		/** Reads fields in the file's order and its console's byte order, until the first that does not fit. */
		class FFieldReader
		{
		public:
			FFieldReader(std::span<const uint8> InBytes, bool bInBigEndian) : Bytes(InBytes), bBigEndian(bInBigEndian) {}

			std::size_t Position() const { return At; }
			void Seek(std::size_t To) { At = To; }
			bool Failed() const { return !Error.empty(); }
			const std::string& Failure() const { return Error; }

			void Fail(std::string Why)
			{
				if (Error.empty())
				{
					Error = std::move(Why);
				}
			}

			void operator()(bool& Value)
			{
				uint8 Byte = 0;
				(*this)(Byte);
				Value = Byte != 0;
			}

			template <std::integral T>
			void operator()(T& Value)
			{
				if (!Take(sizeof(T)))
				{
					return;
				}
				uint64 Bits = 0;
				for (std::size_t Index = 0; Index < sizeof(T); ++Index)
				{
					const std::size_t Byte = bBigEndian ? Index : sizeof(T) - 1 - Index;
					Bits = Bits << 8 | Bytes[At - sizeof(T) + Byte];
				}
				Value = static_cast<T>(Bits);
			}

			void operator()(float& Value)
			{
				uint32 Bits = 0;
				(*this)(Bits);
				Value = std::bit_cast<float>(Bits);
			}

			/** The PS4's file holds a colour blue first, as its reader swaps red and blue back; the PS3's red first. */
			void operator()(FItemColour& Colour)
			{
				if (!Take(4))
				{
					return;
				}
				const uint8* Channels = &Bytes[At - 4];
				Colour = bBigEndian ? FItemColour{Channels[0], Channels[1], Channels[2], Channels[3]}
									: FItemColour{Channels[2], Channels[1], Channels[0], Channels[3]};
			}

			void operator()(std::string& Text, std::size_t Width)
			{
				if (!Take(Width))
				{
					return;
				}
				const auto First = Bytes.begin() + static_cast<std::ptrdiff_t>(At - Width);
				const auto End = std::find(First, First + static_cast<std::ptrdiff_t>(Width), uint8{0});
				if (End == First + static_cast<std::ptrdiff_t>(Width))
				{
					Fail("item tree: a text with no end");
					return;
				}
				Text.assign(First, End);
			}

			template <typename T, std::size_t N>
			void operator()(std::array<T, N>& Values)
			{
				for (T& Value : Values)
				{
					(*this)(Value);
				}
			}

			template <CItemFields T>
			void operator()(T& Fields)
			{
				Fields.VisitFields(*this);
			}

			template <typename T, typename TCountType, std::size_t TCapacity>
			void operator()(std::vector<T>& Values, TItemCount<TCountType, TCapacity>)
			{
				TCountType Count = 0;
				(*this)(Count);
				if (TCapacity != 0 && Count > TCapacity)
				{
					Fail("item tree: a list longer than the game has room for");
				}
				if (Failed())
				{
					return;
				}
				Values.resize(Count);
				for (T& Value : Values)
				{
					(*this)(Value);
				}
			}

		private:
			bool Take(std::size_t Count)
			{
				if (Failed())
				{
					return false;
				}
				if (Count > Bytes.size() - At)
				{
					Fail("item tree: a field runs past the file's end");
					return false;
				}
				At += Count;
				return true;
			}

			std::span<const uint8> Bytes;
			bool bBigEndian = false;
			std::size_t At = 0;
			std::string Error;
		};

		bool IsTreeKind(uint32 Kind)
		{
			return Kind == 1 || Kind == 2 || Kind == 4;
		}

		/** The fields of a known kind, default-made; nothing for a kind the game does not make. */
		std::optional<FItemFields> FieldsOfKind(uint32 Kind)
		{
			switch (static_cast<EItemKind>(Kind))
			{
			case EItemKind::RoundTree:
			case EItemKind::EnemyTree:
			case EItemKind::EnemyStage: return FItemFields{};
			case EItemKind::StageTree: return FStageTreeFields{};
			case EItemKind::Stage: return FStageFields{};
			case EItemKind::Lane: return FLaneFields{};
			case EItemKind::Layer: return FLayerFields{};
			case EItemKind::Floor: return FFloorFields{};
			case EItemKind::Sprite: return FSpriteFields{};
			case EItemKind::CameraEvent: return FCameraEventFields{};
			case EItemKind::Portal: return FPortalFields{};
			case EItemKind::CameraLimit: return FCameraLimitFields{};
			case EItemKind::MirrorFloor: return FMirrorFloorFields{};
			case EItemKind::AI: return FAIFields{};
			case EItemKind::StageCharacter: return FStageCharacterFields{};
			case EItemKind::Text: return FTextFields{};
			case EItemKind::Scroll: return FScrollFields{};
			case EItemKind::Character: return FCharacterFields{};
			case EItemKind::Round: return FRoundFields{};
			case EItemKind::MapStage: return FMapStageFields{};
			case EItemKind::MapPortal: return FMapPortalFields{};
			}
			return std::nullopt;
		}

		/** An item and its descendants, as the game's loader reads them: its header, the label and group every item
		 * has, its class's fields, then each child in turn. */
		std::optional<FItem> ReadItem(FFieldReader& In, std::size_t Depth)
		{
			uint32 Kind = 0;
			uint32 Size = 0;
			uint32 Children = 0;
			uint32 Unused = 0;
			In(Kind);
			In(Size);
			In(Children);
			In(Unused);
			if (In.Failed())
			{
				return std::nullopt;
			}
			std::optional<FItemFields> Fields = FieldsOfKind(Kind);
			if (Depth > MaxDepth)
			{
				In.Fail("item tree: items nested too deep");
				return std::nullopt;
			}
			if (!Fields || IsTreeKind(Kind) != (Depth == 0))
			{
				In.Fail("item tree: an item of an unknown kind, or of a tree's kind below the root");
				return std::nullopt;
			}
			FItem Item{static_cast<EItemKind>(Kind), {}, 0, std::move(*Fields), {}};
			const std::size_t Start = In.Position();
			In(Item.Label, ItemLabelWidth);
			In(Item.Group);
			std::visit(
				[&In](auto& Own)
				{
					if constexpr (CItemFields<std::remove_reference_t<decltype(Own)>>)
					{
						In(Own);
					}
				},
				Item.Fields);
			if (!In.Failed() && In.Position() - Start != Size)
			{
				In.Fail("item tree: an item whose fields do not fill its size");
			}
			for (uint32 Index = 0; Index < Children && !In.Failed(); ++Index)
			{
				std::optional<FItem> Child = ReadItem(In, Depth + 1);
				if (Child)
				{
					Item.Children.push_back(std::move(*Child));
				}
			}
			if (In.Failed())
			{
				return std::nullopt;
			}
			return Item;
		}
	}

	TResult<FItemTree> ReadItemTree(std::span<const uint8> Bytes, EPlatform Platform)
	{
		FFieldReader In(Bytes, Platform == EPlatform::PlayStation3);
		if (Bytes.size() < FileHeaderSize + 8)
		{
			return MakeError("item tree: too short for its header");
		}
		In.Seek(FileHeaderSize);
		const std::size_t Table = In.Position();
		uint32 Count = 0;
		uint32 Size = 0;
		In(Count);
		In(Size);
		if (Size < 8 || Size > Bytes.size() - Table || Count > (Size - 8) / 4)
		{
			return MakeError("item tree: the resources' table runs past the file's end");
		}
		FItemTree Tree;
		for (uint32 Index = 0; Index < Count; ++Index)
		{
			uint32 Offset = 0;
			In(Offset);
			const auto First = Bytes.begin() + static_cast<std::ptrdiff_t>(Table + std::min<std::size_t>(Offset, Size));
			const auto Last = Bytes.begin() + static_cast<std::ptrdiff_t>(Table + Size);
			const auto End = std::find(First, Last, uint8{0});
			if (End == Last)
			{
				return MakeError("item tree: a resource's path is not within its table");
			}
			Tree.Resources.emplace_back(First, End);
		}
		In.Seek(Table + Size);
		std::optional<FItem> Root = ReadItem(In, 0);
		if (!Root)
		{
			return MakeError(In.Failure());
		}
		if (In.Position() != Bytes.size())
		{
			return MakeError("item tree: bytes after the tree");
		}
		Tree.Root = std::move(*Root);
		return Tree;
	}
}
