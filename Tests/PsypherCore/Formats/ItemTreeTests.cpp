#include "Formats/ItemTree.h"

#include "Foundation/LittleEndian.h"
#include "Games/GameFiles.h"
#include "Support/GameFiles.h"
#include "Support/Outcome.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <bit>
#include <concepts>
#include <set>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <vector>

using namespace Psypher;

namespace
{
	template <typename T>
	concept CFields = requires(T& Fields) { Fields.VisitFields([](auto&&...) {}); };

	/** Writes fields as the game's editor wrote them, in a console's byte order (a colour blue first on the PS4). */
	struct FFieldWriter
	{
		std::vector<uint8> Bytes;
		bool bBigEndian = false;

		void operator()(bool Value) { Bytes.push_back(Value ? 1 : 0); }

		template <std::integral T>
		void operator()(T Value)
		{
			const auto Bits = static_cast<std::make_unsigned_t<T>>(Value);
			for (std::size_t Index = 0; Index < sizeof(T); ++Index)
			{
				const std::size_t Shift = 8 * (bBigEndian ? sizeof(T) - 1 - Index : Index);
				Bytes.push_back(static_cast<uint8>(Bits >> Shift));
			}
		}

		void operator()(float Value) { (*this)(std::bit_cast<uint32>(Value)); }

		void operator()(const FItemColour& Colour)
		{
			const uint8 First = bBigEndian ? Colour.Red : Colour.Blue;
			const uint8 Third = bBigEndian ? Colour.Blue : Colour.Red;
			Bytes.insert(Bytes.end(), {First, Colour.Green, Third, Colour.Alpha});
		}

		void operator()(const std::string& Text, std::size_t Width)
		{
			Bytes.insert(Bytes.end(), Text.begin(), Text.end());
			Bytes.resize(Bytes.size() + Width - Text.size());
		}

		template <typename T, std::size_t N>
		void operator()(const std::array<T, N>& Values)
		{
			for (const T& Value : Values)
			{
				(*this)(Value);
			}
		}

		template <CFields T>
		void operator()(const T& Fields)
		{
			const_cast<T&>(Fields).VisitFields(*this);
		}

		template <typename T, typename TCountType, std::size_t TCapacity>
		void operator()(const std::vector<T>& Values, TItemCount<TCountType, TCapacity>)
		{
			(*this)(static_cast<TCountType>(Values.size()));
			for (const T& Value : Values)
			{
				(*this)(Value);
			}
		}

		/** An item and its descendants: the header (its kind, its fields' size, its children, a zero word). */
		void Item(const FItem& Item, int32 SizeError = 0)
		{
			FFieldWriter Own{{}, bBigEndian};
			Own(Item.Label, ItemLabelWidth);
			Own(Item.Group);
			std::visit(
				[&Own](const auto& Fields)
				{
					if constexpr (CFields<std::remove_cvref_t<decltype(Fields)>>)
					{
						Own(Fields);
					}
				},
				Item.Fields);
			(*this)(static_cast<uint32>(Item.Kind));
			(*this)(static_cast<uint32>(static_cast<int32>(Own.Bytes.size()) + SizeError));
			(*this)(static_cast<uint32>(Item.Children.size()));
			(*this)(uint32{0});
			Bytes.insert(Bytes.end(), Own.Bytes.begin(), Own.Bytes.end());
			for (const FItem& Child : Item.Children)
			{
				this->Item(Child);
			}
		}

		/** A whole file: the header, the resources' table, the tree. */
		static std::vector<uint8> File(const FItemTree& Tree, EPlatform Platform, int32 SizeError = 0)
		{
			FFieldWriter Out{{'O', 'S', 'B', 0}, Platform == EPlatform::PlayStation3};
			Out(uint32{4});
			Out(uint64{0});
			const std::size_t Offsets = 8 + 4 * Tree.Resources.size();
			std::vector<uint8> Strings;
			std::vector<uint32> At;
			for (const std::string& Path : Tree.Resources)
			{
				At.push_back(static_cast<uint32>(Offsets + Strings.size()));
				Strings.insert(Strings.end(), Path.begin(), Path.end());
				Strings.push_back(0);
			}
			Out(static_cast<uint32>(Tree.Resources.size()));
			Out(static_cast<uint32>(Offsets + Strings.size()));
			for (const uint32 Offset : At)
			{
				Out(Offset);
			}
			Out.Bytes.insert(Out.Bytes.end(), Strings.begin(), Strings.end());
			Out.Item(Tree.Root, SizeError);
			return Out.Bytes;
		}
	};

	FItem Leaf(EItemKind Kind, FItemFields Fields)
	{
		return FItem{Kind, "", 0, std::move(Fields), {}};
	}

	/** A round's tree with a field of every type: lists, treasures, colours, Shift-JIS labels. */
	FItemTree RoundFile()
	{
		FMapPortalFields Portal;
		Portal.WorldPos = {5329.5f, 256.0f};
		Portal.PortalType = 2;
		Portal.PortalLabel = "PORTAL02";
		Portal.LinkMsLabel = "MAPSTAGE18";
		Portal.KeyLabel = "\x82\x60";
		Portal.ConPts = {{255.75f, 54.5f}, {255.75f, 10.25f}};
		Portal.CheckPointIndex = 65535;

		FMapStageFields Stage;
		Stage.StageBoxMin = {0.0f, -564.0f};
		Stage.LoopStage = true;
		Stage.OedDrops = {93, 94};
		Stage.StageType = 3;
		Stage.OsbResID = 1;
		Stage.LevelOffset = -2;
		Stage.Treasures[1] = {7, 244, 1, 2};
		Stage.DramaText = "COR_REST1";
		Stage.StateFlags = {{"\x82\x60", 242, 620, 1}, {"masked", 65535, 0, 1}};
		Stage.Resources = {2, 3};

		FRoundFields Round;
		Round.TexIndex = 3;
		Round.AiTargets = {-1, 7};
		Round.CheckPoints = {{1, 2}};

		FItem MapStage = Leaf(EItemKind::MapStage, Stage);
		MapStage.Label = "MAPSTAGE04";
		MapStage.Children.push_back(Leaf(EItemKind::MapPortal, Portal));
		FItem RoundItem = Leaf(EItemKind::Round, Round);
		RoundItem.Children.push_back(std::move(MapStage));
		FItem Root = Leaf(EItemKind::RoundTree, std::monostate{});
		Root.Children.push_back(std::move(RoundItem));
		return FItemTree{{"Stage\\Alice\\Area30.osb", "Area/RE_Area30.mbs"}, std::move(Root)};
	}

	/** A stage's tree with one item of every kind a stage holds. */
	FItemTree StageFile()
	{
		FStageTreeFields Radar{2048, 256, 1, 10240.0f, 1864, 256, {-100.0f, -100.0f, 100.0f, 228.0f}};
		FSpriteFields Sprite;
		Sprite.Sprite.Scale = {1.0f, 1.25f};
		Sprite.Sprite.Color = {199, 251, 198, 255};
		Sprite.Sprite.Anime = 113;
		Sprite.LightColor = {255, 0, 0, 255};
		FFloorFields Floor;
		Floor.Flags = 0x8E00;
		Floor.ShadowR.Angle = -154.0f;
		FCameraEventFields Camera;
		Camera.Corners[2].FogColor = {255, 170, 0, 25};
		FAIFields Rule;
		Rule.TriggerParamStr0 = std::string(63, 'K');
		Rule.ActionParamStr0 = "belt-off";
		FStageCharacterFields Breakable;
		Breakable.Animes = {4, 5, -1, -1, -1, -1, -1, 1, -1};
		Breakable.DropLabel = "DP_PHOZON_S";

		FItem Layer = Leaf(EItemKind::Layer, FLayerFields{-1, "KAGE", false});
		Layer.Children = {Leaf(EItemKind::Sprite, Sprite), Leaf(EItemKind::Floor, Floor),
			Leaf(EItemKind::CameraEvent, Camera), Leaf(EItemKind::Portal, FPortalFields{}),
			Leaf(EItemKind::CameraLimit, FCameraLimitFields{}), Leaf(EItemKind::MirrorFloor, FMirrorFloorFields{}),
			Leaf(EItemKind::AI, Rule), Leaf(EItemKind::StageCharacter, Breakable),
			Leaf(EItemKind::Text, FTextFields{{3.0f, 4.0f}, 7, true}), Leaf(EItemKind::Layer, FLayerFields{})};
		FItem Lane = Leaf(EItemKind::Lane, FLaneFields{1.25f, 0.9f, 1280.0f, true});
		Lane.Children.push_back(std::move(Layer));
		FStageFields StageFields;
		StageFields.CamLimitMax = {5743.0f, -100.0f};
		StageFields.MasterLoopTimes = 3;
		StageFields.Shadow.Scale = 0.2f;
		FItem Stage = Leaf(EItemKind::Stage, StageFields);
		Stage.Children.push_back(std::move(Lane));
		FItem Root = Leaf(EItemKind::StageTree, Radar);
		Root.Children.push_back(std::move(Stage));
		return FItemTree{{"Radar/Area04_05.ftx"}, std::move(Root)};
	}

	void DigestText(Tests::FOutcome& Out, const std::string& Text)
	{
		Out.U16(static_cast<uint32>(Text.size()));
		for (const char Letter : Text)
		{
			Out.U8(static_cast<uint8>(Letter));
		}
	}

	/** Every value the reader keeps, as the expected digests of the game's files were made: little-endian, the
	 * resources, then the items depth first (kind, label, group, fields in the file's order, child count). */
	struct FDigester
	{
		Tests::FOutcome& Out;

		void operator()(bool Value) { Out.U8(Value ? 1 : 0); }

		template <std::integral T>
		void operator()(T Value)
		{
			const auto Bits = static_cast<std::make_unsigned_t<T>>(Value);
			for (std::size_t Index = 0; Index < sizeof(T); ++Index)
			{
				Out.U8(static_cast<uint8>(Bits >> (8 * Index)));
			}
		}

		void operator()(float Value) { Out.U32(std::bit_cast<uint32>(Value)); }

		void operator()(const FItemColour& Colour)
		{
			for (const uint8 Channel : {Colour.Red, Colour.Green, Colour.Blue, Colour.Alpha})
			{
				Out.U8(Channel);
			}
		}

		void operator()(const std::string& Text, std::size_t) { DigestText(Out, Text); }

		template <typename T, std::size_t N>
		void operator()(const std::array<T, N>& Values)
		{
			for (const T& Value : Values)
			{
				(*this)(Value);
			}
		}

		template <CFields T>
		void operator()(const T& Fields)
		{
			const_cast<T&>(Fields).VisitFields(*this);
		}

		template <typename T, typename TCount>
		void operator()(const std::vector<T>& Values, TCount)
		{
			Out.U16(static_cast<uint32>(Values.size()));
			for (const T& Value : Values)
			{
				(*this)(Value);
			}
		}

		void Item(const FItem& Item)
		{
			Out.U8(static_cast<uint32>(Item.Kind));
			DigestText(Out, Item.Label);
			Out.U16(static_cast<uint16>(Item.Group));
			std::visit(
				[this](const auto& Fields)
				{
					if constexpr (CFields<std::remove_cvref_t<decltype(Fields)>>)
					{
						(*this)(Fields);
					}
				},
				Item.Fields);
			Out.U16(static_cast<uint32>(Item.Children.size()));
			for (const FItem& Child : Item.Children)
			{
				this->Item(Child);
			}
		}
	};

	std::string TreeDigest(const FItemTree& Tree)
	{
		Tests::FOutcome Out;
		Out.U16(static_cast<uint32>(Tree.Resources.size()));
		for (const std::string& Path : Tree.Resources)
		{
			DigestText(Out, Path);
		}
		FDigester{Out}.Item(Tree.Root);
		return Out.Digest();
	}
}

TEST_CASE("An item tree reads in either console's form, every field kept", "[Formats][ItemTree]")
{
	for (const EPlatform Platform : {EPlatform::PlayStation3, EPlatform::PlayStation4})
	{
		for (const FItemTree& Tree : {RoundFile(), StageFile()})
		{
			const TResult<FItemTree> Read = ReadItemTree(FFieldWriter::File(Tree, Platform), Platform);
			REQUIRE(Read);
			CHECK(*Read == Tree);
		}
	}
	const EPlatform Ps4 = EPlatform::PlayStation4;
	const TResult<FItemTree> Round = ReadItemTree(FFieldWriter::File(RoundFile(), Ps4), Ps4);
	REQUIRE(Round);
	const FItem& MapStage = Round->Root.Children[0].Children[0];
	CHECK(std::get<FMapStageFields>(MapStage.Fields).StateFlags[0].KeyItem == 620);
	CHECK(std::get<FMapPortalFields>(MapStage.Children[0].Fields).ConPts[1][1] == 10.25f);
}

TEST_CASE("An item's fields lie as the game's serializer reads them", "[Formats][ItemTree]")
{
	// A camera limit under a stage's tree, by hand: two points, after the label and group.
	std::vector<uint8> Bytes = {'O', 'S', 'B', 0, 4, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 8, 0, 0, 0};
	const auto Header = [&Bytes](uint32 Kind, uint32 Size, uint32 Children)
	{
		for (const uint32 Word : {Kind, Size, Children, 0u})
		{
			for (int Shift = 0; Shift < 32; Shift += 8)
			{
				Bytes.push_back(static_cast<uint8>(Word >> Shift));
			}
		}
	};
	Header(2, 18 + 40, 1);
	Bytes.resize(Bytes.size() + 18 + 40);
	Bytes[Bytes.size() - 40] = 0x00;
	Bytes[Bytes.size() - 39] = 0x08;  // RadarWidth 2048
	Header(12, 18 + 16, 0);
	const std::size_t Item = Bytes.size();
	Bytes.resize(Item + 18 + 16);
	Bytes[Item] = 'C';
	Bytes[Item + 16] = 0xFE;
	Bytes[Item + 17] = 0xFF;  // group -2
	LittleEndian::WriteU32(Bytes, Item + 18, std::bit_cast<uint32>(-64.0f));
	LittleEndian::WriteU32(Bytes, Item + 30, std::bit_cast<uint32>(497.0f));

	const TResult<FItemTree> Tree = ReadItemTree(Bytes, EPlatform::PlayStation4);
	REQUIRE(Tree);
	CHECK(Tree->Resources.empty());
	CHECK(std::get<FStageTreeFields>(Tree->Root.Fields).RadarWidth == 2048);
	const FItem& Limit = Tree->Root.Children.at(0);
	CHECK(Limit.Kind == EItemKind::CameraLimit);
	CHECK(Limit.Label == "C");
	CHECK(Limit.Group == -2);
	CHECK(std::get<FCameraLimitFields>(Limit.Fields).Point0 == std::array<float, 2>{-64.0f, 0.0f});
	CHECK(std::get<FCameraLimitFields>(Limit.Fields).Point1 == std::array<float, 2>{0.0f, 497.0f});

	// A colour is red first in the PS3's file and blue first in the PS4's; both read alike.
	const std::vector<uint8> Ps4 = FFieldWriter::File(StageFile(), EPlatform::PlayStation4);
	const std::vector<uint8> Ps3 = FFieldWriter::File(StageFile(), EPlatform::PlayStation3);
	const uint8 Colour[4] = {198, 251, 199, 255};
	CHECK(std::search(Ps4.begin(), Ps4.end(), std::begin(Colour), std::end(Colour)) != Ps4.end());
	CHECK(std::search(Ps3.begin(), Ps3.end(), std::begin(Colour), std::end(Colour)) == Ps3.end());
}

TEST_CASE("A damaged item tree is refused", "[Formats][ItemTree]")
{
	const EPlatform Platform = EPlatform::PlayStation4;
	const std::vector<uint8> Good = FFieldWriter::File(RoundFile(), Platform);
	REQUIRE(ReadItemTree(Good, Platform));

	CHECK_FALSE(ReadItemTree(std::span(Good).first(Good.size() - 1), Platform));
	std::vector<uint8> Longer = Good;
	Longer.push_back(0);
	CHECK_FALSE(ReadItemTree(Longer, Platform));
	CHECK_FALSE(ReadItemTree(FFieldWriter::File(RoundFile(), Platform, 1), Platform));
	CHECK_FALSE(ReadItemTree(std::span(Good).first(20), Platform));

	FItemTree Crowded = RoundFile();
	std::get<FMapPortalFields>(Crowded.Root.Children[0].Children[0].Children[0].Fields).ConPts.resize(5);
	CHECK_FALSE(ReadItemTree(FFieldWriter::File(Crowded, Platform), Platform));

	FItemTree NotATree{{}, Leaf(EItemKind::Stage, FStageFields{})};
	CHECK_FALSE(ReadItemTree(FFieldWriter::File(NotATree, Platform), Platform));
	FItemTree TreeBelow{{}, Leaf(EItemKind::StageTree, FStageTreeFields{})};
	TreeBelow.Root.Children.push_back(Leaf(EItemKind::EnemyTree, std::monostate{}));
	CHECK_FALSE(ReadItemTree(FFieldWriter::File(TreeBelow, Platform), Platform));
	FItemTree Unknown{{}, Leaf(EItemKind::StageTree, FStageTreeFields{})};
	Unknown.Root.Children.push_back(Leaf(static_cast<EItemKind>(3), std::monostate{}));
	CHECK_FALSE(ReadItemTree(FFieldWriter::File(Unknown, Platform), Platform));

	FItemTree Endless = RoundFile();
	Endless.Root.Children[0].Label = std::string(16, 'L');
	CHECK_FALSE(ReadItemTree(FFieldWriter::File(Endless, Platform), Platform));
}

namespace
{
	std::string RefinedDigest(EReleaseId Id, std::string_view Path)
	{
		const std::optional<FFoundRelease> Release = Tests::FindTestRelease(Id);
		if (!Release)
		{
			Tests::SkipTest("release not found in Games/");
		}
		TResult<FGameFiles> Files = FGameFiles::Open(*Release, ELanguage::English);
		REQUIRE(Files);
		REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
		TResult<std::vector<uint8>> Bytes = Files->Read(Path);
		REQUIRE(Bytes);
		const TResult<FItemTree> Tree = ReadItemTree(*Bytes, ReleasePlatform(Id));
		REQUIRE(Tree);
		return TreeDigest(*Tree);
	}
}

// The expected digests are of the game's own files, the same in both releases.
TEST_CASE("Both releases' rounds, stages and enemies read alike", "[Formats][ItemTree][GameData]")
{
	for (const EReleaseId Id : {EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe})
	{
		CHECK(RefinedDigest(Id, "Round/Alice.orb") == "d3e1420880d309a8");
		CHECK(RefinedDigest(Id, "Stage/Alice/Area30.osb") == "00803472c3d9ba29");
		CHECK(RefinedDigest(Id, "EnemyArrange/COR/1_Endelphia_ARRANGE01.oeb") == "de6047f5b65d7bff");
	}
}

TEST_CASE("Every round reads, and every stage and enemies' file a round names", "[Formats][ItemTree][GameData]")
{
	// The rounds' files: the four the game names apart, Pooka town, and each character's by region.
	static constexpr std::string_view Rounds[] = {"Alice", "BossRush", "PookaTown", "Ragnarok", "Tutorial",
		"COR/5_Valentine", "COR/3_Elrit", "COR/4_Winterhorn", "COR/2_Nebulapolis", "COR/6_Volkenon", "COR/1_Endelphia",
		"COR/7_Titania", "GWE/1_Valentine", "GWE/2_Elrit", "GWE/3_Winterhorn", "GWE/4_Nebulapolis", "GWE/5_Volkenon",
		"GWE/6_Ringford", "GWE/7_Endelphia", "MER/7_Valentine", "MER/1_Elrit", "MER/3_Winterhorn", "MER/6_Volkenon",
		"MER/2_Ringford", "MER/5_Endelphia", "MER/4_Titania", "OSW/2_Valentine", "OSW/3_Elrit", "OSW/5_Winterhorn",
		"OSW/1_Nebulapolis", "OSW/7_Volkenon", "OSW/4_Endelphia", "OSW/6_Titania", "VEL/3_Valentine", "VEL/5_Elrit",
		"VEL/4_Winterhorn", "VEL/7_Nebulapolis", "VEL/2_Ringford", "VEL/1_Endelphia", "VEL/6_Titania"};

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
		const auto Read = [&](std::string_view Path)
		{
			TResult<std::vector<uint8>> Bytes = Files->Read(Path);
			REQUIRE(Bytes);
			TResult<FItemTree> Tree = ReadItemTree(*Bytes, ReleasePlatform(Id));
			INFO(Path);
			REQUIRE(Tree);
			return std::move(*Tree);
		};

		std::set<std::string> Stages;
		std::set<std::string> Enemies;
		for (const std::string_view Round : Rounds)
		{
			const FItemTree Tree = Read("Round/" + std::string(Round) + ".orb");
			REQUIRE(Tree.Root.Kind == EItemKind::RoundTree);
			for (const FItem& RoundItem : Tree.Root.Children)
			{
				for (const FItem& Stage : RoundItem.Children)
				{
					const auto& Fields = std::get<FMapStageFields>(Stage.Fields);
					for (const auto& [Resource, Names, Kind] : {std::tuple{Fields.OsbResID, &Stages, EItemKind::StageTree},
							 std::tuple{Fields.OebResID, &Enemies, EItemKind::EnemyTree}})
					{
						if (Resource == 65535)
						{
							continue;
						}
						REQUIRE(Resource < Tree.Resources.size());
						if (Names->insert(Tree.Resources[Resource]).second)
						{
							CHECK(Read(Tree.Resources[Resource]).Root.Kind == Kind);
						}
					}
				}
			}
		}
		CHECK(Stages.size() == 448);
		CHECK(Enemies.size() == 966);
	}
}
