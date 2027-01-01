#include "Formats/AbilityTree.h"

#include "Foundation/BigEndian.h"
#include "Foundation/LittleEndian.h"

#include <algorithm>
#include <bit>
#include <string>

namespace Psypher
{
	namespace
	{
		constexpr std::size_t PartSize = 36, StateSize = 12, NodeSize = 64, LinkSize = 40, PointSize = 12;

		/** Reads words in the console's byte order; a read past the end is remembered and reads as nothing. */
		struct FTreeReader
		{
			std::span<const uint8> Bytes;
			bool bBigEndian = false;
			mutable bool bPastEnd = false;

			bool Fits(std::size_t At, std::size_t Size) const
			{
				if (At > Bytes.size() || Size > Bytes.size() - At)
				{
					bPastEnd = true;
					return false;
				}
				return true;
			}

			uint32 U32(std::size_t At) const
			{
				if (!Fits(At, 4))
				{
					return 0;
				}
				return bBigEndian ? BigEndian::ReadU32(Bytes, At) : LittleEndian::ReadU32(Bytes, At);
			}

			int32 S32(std::size_t At) const { return static_cast<int32>(U32(At)); }
			float F32(std::size_t At) const { return std::bit_cast<float>(U32(At)); }

			/** A count read as signed, a negative one taken as none. */
			std::size_t Count(std::size_t At) const { return static_cast<std::size_t>(std::max(S32(At), 0)); }

			/** Where an offset read at a record leads, from the record's start. */
			std::size_t From(std::size_t Record, std::size_t At) const
			{
				return Record + static_cast<std::size_t>(static_cast<int64>(S32(At)));
			}

			FAbilityPart Part(std::size_t At) const
			{
				FAbilityPart Part;
				Part.Sheet = S32(At);
				Part.Role = S32(At + 4);
				Part.X = F32(At + 8);
				Part.Y = F32(At + 12);
				Part.ScaleX = F32(At + 16);
				Part.ScaleY = F32(At + 20);
				Part.Order = S32(At + 24);
				const std::size_t States = Count(At + 28);
				const std::size_t First = From(At, At + 32);
				for (std::size_t Index = 0; Index < States && Fits(First + Index * StateSize, StateSize); ++Index)
				{
					Part.States.push_back(S32(First + Index * StateSize + 4));
				}
				return Part;
			}

			std::vector<FAbilityPart> Parts(std::size_t First, std::size_t Count) const
			{
				std::vector<FAbilityPart> Parts;
				for (std::size_t Index = 0; Index < Count && Fits(First + Index * PartSize, PartSize); ++Index)
				{
					Parts.push_back(Part(First + Index * PartSize));
				}
				return Parts;
			}

			FAbilityLink Link(std::size_t At) const
			{
				FAbilityLink Link;
				Link.Skill = S32(At);
				for (std::size_t Index = 0; Index < Link.Animations.size(); ++Index)
				{
					Link.Animations[Index] = S32(At + 4 + Index * 4);
				}
				const std::size_t Points = Count(At + 24), FirstPoint = From(At, At + 28);
				for (std::size_t Index = 0; Index < Points && Fits(FirstPoint + Index * PointSize, PointSize); ++Index)
				{
					const std::size_t Point = FirstPoint + Index * PointSize;
					Link.Points.push_back({F32(Point), F32(Point + 4), S32(Point + 8)});
				}
				const std::size_t Vertices = Count(At + 32), FirstVertex = From(At, At + 36);
				for (std::size_t Index = 0; Index < Vertices && Fits(FirstVertex + Index * PointSize, PointSize); ++Index)
				{
					const std::size_t Vertex = FirstVertex + Index * PointSize;
					Link.Line.push_back({F32(Vertex), F32(Vertex + 4), U32(Vertex + 8)});
				}
				return Link;
			}
		};
	}

	TResult<FAbilityTree> ReadAbilityTree(std::span<const uint8> Bytes, EPlatform Platform)
	{
		const FTreeReader Reader{Bytes, Platform == EPlatform::PlayStation3};
		if (Bytes.size() < 16 || Bytes[0] != 'O' || Bytes[1] != 'A' || Bytes[2] != 'B')
		{
			return MakeError("ability tree: not an OAB file");
		}
		FAbilityTree Tree;
		const std::size_t Background = Reader.U32(4), Cursor = Reader.U32(8), Nodes = Reader.U32(12);
		Tree.BackgroundX = Reader.F32(Background);
		Tree.BackgroundY = Reader.F32(Background + 4);
		Tree.Background = Reader.Parts(Background + 12, Reader.Count(Background + 8));
		Tree.Cursor = Reader.Parts(Cursor + 16, Reader.Count(Cursor + 8));
		Tree.CursorSkill = Reader.S32(Cursor + 12);
		if (!Reader.Fits(Nodes, 8) || Bytes[Nodes] != 'S' || Bytes[Nodes + 1] != 'K' || Bytes[Nodes + 2] != 'L' ||
			Bytes[Nodes + 3] != 'H')
		{
			return MakeError("ability tree: its nodes do not begin with SKLH");
		}
		const std::size_t NodeCount = Reader.Count(Nodes + 4);
		for (std::size_t Index = 0; Index < NodeCount && Reader.Fits(Nodes + 8 + Index * NodeSize, NodeSize); ++Index)
		{
			const std::size_t At = Nodes + 8 + Index * NodeSize;
			FAbilityNode Node;
			for (std::size_t Letter = 0; Letter < Node.Tag.size(); ++Letter)
			{
				Node.Tag[Letter] = static_cast<char>(Bytes[At + Letter]);
			}
			Node.X = Reader.F32(At + 4);
			Node.Y = Reader.F32(At + 8);
			Node.Parts = Reader.Parts(Reader.From(At, At + 16), Reader.Count(At + 12));
			const std::size_t Links = Reader.Count(At + 20), FirstLink = Reader.From(At, At + 24);
			for (std::size_t Link = 0; Link < Links && Reader.Fits(FirstLink + Link * LinkSize, LinkSize); ++Link)
			{
				Node.Links.push_back(Reader.Link(FirstLink + Link * LinkSize));
			}
			Node.Skill = Reader.S32(At + 28);
			Tree.Nodes.push_back(std::move(Node));
		}
		if (Reader.bPastEnd)
		{
			return MakeError("ability tree: a record runs past the file's end");
		}
		return Tree;
	}
}
