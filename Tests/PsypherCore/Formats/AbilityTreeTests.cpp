#include "Formats/AbilityTree.h"

#include "Foundation/BigEndian.h"
#include "Foundation/LittleEndian.h"
#include "Games/GameFiles.h"
#include "Support/GameFiles.h"

#include <catch_amalgamated.hpp>

#include <bit>
#include <string>
#include <vector>

using namespace Psypher;

namespace
{
	/** A tree of one node with one part of two states and one link of two points and a vertex, in a console's order. */
	std::vector<uint8> MadeTree(EPlatform Platform)
	{
		std::vector<uint8> Bytes(0x200);
		const auto Word = [&](std::size_t At, uint32 Value)
		{
			Platform == EPlatform::PlayStation3 ? BigEndian::WriteU32(Bytes, At, Value)
												: LittleEndian::WriteU32(Bytes, At, Value);
		};
		const auto Float = [&](std::size_t At, float Value) { Word(At, std::bit_cast<uint32>(Value)); };
		Bytes[0] = 'O';
		Bytes[1] = 'A';
		Bytes[2] = 'B';
		Word(4, 0x10);
		Word(8, 0x20);
		Word(12, 0x40);
		Float(0x10, 4.0f);
		Float(0x14, -8.0f);
		Bytes[0x40] = 'S';
		Bytes[0x41] = 'K';
		Bytes[0x42] = 'L';
		Bytes[0x43] = 'H';
		Word(0x44, 1);
		const std::size_t Node = 0x48;
		Bytes[Node] = 'F';
		Bytes[Node + 1] = 'R';
		Bytes[Node + 2] = 'E';
		Bytes[Node + 3] = 'E';
		Float(Node + 4, -385.5f);
		Float(Node + 8, 77.25f);
		Word(Node + 12, 1);
		Word(Node + 16, 0x40);
		Word(Node + 20, 1);
		Word(Node + 24, 0x80);
		Word(Node + 28, 7);
		const std::size_t Part = Node + 0x40;
		Word(Part, 1);
		Word(Part + 4, 3);
		Float(Part + 8, 2.0f);
		Float(Part + 12, -3.0f);
		Float(Part + 16, 1.5f);
		Float(Part + 20, 0.5f);
		Word(Part + 24, 9);
		Word(Part + 28, 2);
		Word(Part + 32, 36);
		Word(Part + 36 + 4, 11);
		Word(Part + 48 + 4, 79);
		const std::size_t Link = Node + 0x80;
		Word(Link, 11);
		for (uint32 Index = 0; Index < 5; ++Index)
		{
			Word(Link + 4 + Index * 4, 104 + Index);
		}
		Word(Link + 24, 2);
		Word(Link + 28, 40);
		Word(Link + 32, 1);
		Word(Link + 36, 64);
		Float(Link + 40, -98.5f);
		Float(Link + 44, -60.5f);
		Word(Link + 48, 0);
		Float(Link + 52, -146.0f);
		Float(Link + 56, -89.5f);
		Word(Link + 60, 12);
		Float(Link + 64, 433.0f);
		Float(Link + 68, 112.0f);
		Word(Link + 72, 0x01EAF201);
		return Bytes;
	}
}

TEST_CASE("A skills tree reads in either byte order, and a damaged one is refused", "[Formats][AbilityTree]")
{
	for (const EPlatform Platform : {EPlatform::PlayStation3, EPlatform::PlayStation4})
	{
		const std::vector<uint8> Bytes = MadeTree(Platform);
		const TResult<FAbilityTree> Tree = ReadAbilityTree(Bytes, Platform);
		REQUIRE(Tree);
		CHECK(Tree->BackgroundX == 4.0f);
		CHECK(Tree->BackgroundY == -8.0f);
		REQUIRE(Tree->Nodes.size() == 1);
		const FAbilityNode& Node = Tree->Nodes[0];
		CHECK(std::string(Node.Tag.begin(), Node.Tag.end()) == "FREE");
		CHECK(Node.X == -385.5f);
		CHECK(Node.Y == 77.25f);
		CHECK(Node.Skill == 7);
		REQUIRE(Node.Parts.size() == 1);
		CHECK(Node.Parts[0].Sheet == 1);
		CHECK(Node.Parts[0].Role == 3);
		CHECK(Node.Parts[0].X == 2.0f);
		CHECK(Node.Parts[0].ScaleX == 1.5f);
		CHECK(Node.Parts[0].Order == 9);
		CHECK(Node.Parts[0].States == std::vector<int32>{11, 79});
		REQUIRE(Node.Links.size() == 1);
		const FAbilityLink& Link = Node.Links[0];
		CHECK(Link.Skill == 11);
		CHECK(Link.Animations == std::array<int32, 5>{104, 105, 106, 107, 108});
		REQUIRE(Link.Points.size() == 2);
		CHECK(Link.Points[1].X == -146.0f);
		CHECK(Link.Points[1].Frame == 12);
		REQUIRE(Link.Line.size() == 1);
		CHECK(Link.Line[0].Word == 0x01EAF201u);

		CHECK_FALSE(ReadAbilityTree(std::vector<uint8>(Bytes.begin(), Bytes.begin() + 0x100), Platform));
		std::vector<uint8> Untagged = Bytes;
		Untagged[0x41] = 'X';
		CHECK_FALSE(ReadAbilityTree(Untagged, Platform));
	}
}

// Gwendolyn's tree: 38 nodes, the first the skill 7's, linked onward to 11, 2 and 5, each link's points lit 12 frames
// apart; the cursor three sprites of three states; the same on both consoles.
TEST_CASE("Both releases' skills trees read, and are the same", "[Formats][AbilityTree][GameData]")
{
	std::vector<std::vector<int32>> Skills;
	for (const EReleaseId Id : {EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe})
	{
		const std::optional<FFoundRelease> Release = Tests::FindTestRelease(Id);
		if (!Release)
		{
			Tests::SkipTest("release not found in Games/");
		}
		TResult<FGameFiles> Files = FGameFiles::Open(*Release, ELanguage::English);
		REQUIRE(Files);
		REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
		for (const char* Name : {"GWENDLYN", "CORNELIUS", "MERCEDES", "OSWALD", "VELBET"})
		{
			const TResult<std::vector<uint8>> Bytes = Files->Read(std::string("ABILITY/OSE_") + Name + "_P.OAB");
			REQUIRE(Bytes);
			const TResult<FAbilityTree> Tree = ReadAbilityTree(*Bytes, ReleasePlatform(Id));
			REQUIRE(Tree);
			REQUIRE(Tree->Nodes.size() >= 30);
			std::vector<int32> Numbers;
			for (const FAbilityNode& Node : Tree->Nodes)
			{
				Numbers.push_back(Node.Skill);
				for (const FAbilityPart& Part : Node.Parts)
				{
					CHECK_FALSE(Part.States.empty());
				}
			}
			Skills.push_back(std::move(Numbers));
			if (std::string(Name) != "GWENDLYN")
			{
				continue;
			}
			CHECK(Tree->Nodes.size() == 38);
			const FAbilityNode& First = Tree->Nodes[0];
			CHECK(std::string(First.Tag.begin(), First.Tag.end()) == "FREE");
			CHECK(First.Skill == 7);
			CHECK(First.X == Catch::Approx(-385.4).margin(0.1));
			REQUIRE(First.Parts.size() == 4);
			CHECK(First.Parts[0].Role == 2);
			CHECK(First.Parts[0].States.size() == 13);
			REQUIRE(First.Links.size() == 3);
			CHECK(First.Links[0].Skill == 11);
			CHECK(First.Links[1].Skill == 2);
			CHECK(First.Links[2].Skill == 5);
			REQUIRE(First.Links[0].Points.size() == 5);
			CHECK(First.Links[0].Points[4].Frame == 48);
			REQUIRE(Tree->Cursor.size() == 3);
			CHECK(Tree->Cursor[0].States == std::vector<int32>{91, 94, 91});
			REQUIRE(Tree->Background.size() == 1);
			CHECK(Tree->Background[0].States == std::vector<int32>{1});
		}
	}
	if (Skills.size() == 10)
	{
		for (std::size_t Character = 0; Character < 5; ++Character)
		{
			CHECK(Skills[Character] == Skills[Character + 5]);
		}
	}
}
