#include "Formats/Cri/SoundConfiguration.h"

#include "Support/Outcome.h"
#include "Support/SoundBanks.h"

#include <catch_amalgamated.hpp>

#include <bit>
#include <string>
#include <vector>

using namespace Psypher;
using namespace Psypher::Cri;

namespace
{
	std::vector<uint8> ReadConfiguration(const FFoundRelease& Release)
	{
		TResult<FGameFiles> Files = FGameFiles::Open(Release, ELanguage::English);
		REQUIRE(Files);
		TResult<std::vector<uint8>> Bytes = Files->Read("Sound/os_sound.acf");
		REQUIRE(Bytes);
		return std::move(*Bytes);
	}

	/** Every value the reader keeps, little-endian, in the order the expected digest of the game's file was made. */
	std::string ConfigurationDigest(const FSoundConfiguration& Configuration)
	{
		Tests::FOutcome Out;
		const auto Text = [&](const std::string& Value)
		{
			for (const char Letter : Value)
			{
				Out.U8(static_cast<uint8>(Letter));
			}
			Out.U8(0);
		};
		const auto Float = [&](float Value) { Out.U32(std::bit_cast<uint32>(Value)); };
		const auto Buses = [&](const std::vector<FSoundBus>& List)
		{
			Out.U16(static_cast<uint32>(List.size()));
			for (const FSoundBus& Bus : List)
			{
				Out.U16(Bus.Number);
				Text(Bus.Name);
				for (const float Value : {Bus.Volume, Bus.PanVolume, Bus.PanAngle, Bus.PanDistance})
				{
					Float(Value);
				}
				Out.U16(static_cast<uint32>(Bus.Effects.size()));
				for (const FBusEffect& Effect : Bus.Effects)
				{
					Out.U8(Effect.Type);
					Out.U16(static_cast<uint32>(Effect.Parameters.size()));
					for (const float Value : Effect.Parameters)
					{
						Float(Value);
					}
				}
				Out.U16(static_cast<uint32>(Bus.Sends.size()));
				for (const FBusSend& Send : Bus.Sends)
				{
					Out.U8(Send.Type);
					Float(Send.Level);
					Text(Send.Bus);
				}
			}
		};

		Text(Configuration.Name());
		Out.U32(Configuration.Version());
		Out.U8(Configuration.CategoriesPerPlayback());
		for (const FSoundCategory& Category : Configuration.Categories())
		{
			Text(Category.Name);
			Out.U32(Category.Id);
			Out.U16(Category.Group);
		}
		for (const FVoiceLimitGroup& Group : Configuration.VoiceLimitGroups())
		{
			Text(Group.Name);
			Out.U32(Group.Limit);
		}
		for (const FDspSetting& Setting : Configuration.DspSettings())
		{
			Text(Setting.Name);
			Buses(Setting.Buses);
			for (const FBusSnapshot& Snapshot : Setting.Snapshots)
			{
				Text(Snapshot.Name);
				Buses(Snapshot.Buses);
			}
		}
		for (const FAisacControl& Control : Configuration.AisacControls())
		{
			Text(Control.Name);
			Out.U16(Control.Id);
		}
		for (const FGameVariable& Variable : Configuration.GameVariables())
		{
			Text(Variable.Name);
			Float(Variable.DefaultValue);
		}
		return Out.Digest();
	}
}

// The expected digest is of the game's own configuration, the same in both releases.
TEST_CASE("Both releases' sound configurations read alike", "[Formats][Cri][SoundConfiguration][GameData]")
{
	for (const EReleaseId Id : {EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe})
	{
		const std::optional<FFoundRelease> Release = Tests::FindTestRelease(Id);
		if (!Release)
		{
			Tests::SkipTest("release not found in Games/");
		}
		const TResult<FSoundConfiguration> Configuration = FSoundConfiguration::Parse(ReadConfiguration(*Release));
		REQUIRE(Configuration);
		CHECK(ConfigurationDigest(*Configuration) == "8fec24ce649e9fae");
	}
}

TEST_CASE("The game's DSP setting has two reverb buses and a snapshot for each kind of place",
	"[Formats][Cri][SoundConfiguration][GameData]")
{
	const TResult<FSoundConfiguration> Configuration = FSoundConfiguration::Parse(ReadConfiguration(Tests::RequireSoundRelease()));
	REQUIRE(Configuration);
	REQUIRE(Configuration->FindCategory(2));
	CHECK(Configuration->FindCategory(2)->Name == "NPC");
	REQUIRE(Configuration->FindVoiceLimitGroup("BsDwa"));
	CHECK(Configuration->FindVoiceLimitGroup("BsDwa")->Limit == 3);
	const FDspSetting* Setting = Configuration->FindDspSetting("FX_DEFAULT");
	REQUIRE(Setting);
	REQUIRE(Setting->Buses.size() == 8);
	CHECK(Setting->Buses[0].Name == "MasterOut");
	for (const std::size_t Reverb : {1u, 2u})
	{
		REQUIRE(Setting->Buses[Reverb].Effects.size() == 1);
		CHECK(Setting->Buses[Reverb].Effects[0].Type == 14);
		CHECK(Setting->Buses[Reverb].Effects[0].Parameters.size() == 17);
		REQUIRE(Setting->Buses[Reverb].Sends.size() == 1);
		CHECK(Setting->Buses[Reverb].Sends[0].Bus == "MasterOut");
	}
	REQUIRE(Setting->Snapshots.size() == 7);
	CHECK(Setting->Snapshots[6].Name == "Snapshot_TYPE5");
}

TEST_CASE("A damaged sound configuration is refused", "[Formats][Cri][SoundConfiguration][GameData]")
{
	const std::vector<uint8> Bytes = ReadConfiguration(Tests::RequireSoundRelease());
	REQUIRE(FSoundConfiguration::Parse(Bytes));
	CHECK_FALSE(FSoundConfiguration::Parse(std::span(Bytes).first(Bytes.size() / 2)));
	std::vector<uint8> Foreign = Bytes;
	Foreign[0] = 'X';
	CHECK_FALSE(FSoundConfiguration::Parse(Foreign));
}
