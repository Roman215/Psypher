#include "Formats/RefinedParameters.h"
#include "Games/GameFiles.h"
#include "Simulation/Player/PadBindings.h"
#include "Support/Environment.h"
#include "Support/GameFiles.h"
#include "Support/Outcome.h"
#include "Support/XorShift32.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <bit>
#include <fstream>

using namespace Psypher;
using namespace Psypher::Tests;

namespace
{
	using enum EPadButton;
	using FButtons = std::vector<EPadButton>;

	struct FPlayed
	{
		FPadState Pad;
		bool bIgnores = false;
	};

	std::vector<FPlayed> Played(std::initializer_list<std::pair<int32, FButtons>> Steps)
	{
		std::vector<FPlayed> Out;
		for (const auto& [Frames, Buttons] : Steps)
		{
			FPlayed Frame;
			for (const EPadButton Button : Buttons)
			{
				Frame.Pad.Hold(Button);
			}
			Out.insert(Out.end(), static_cast<std::size_t>(Frames), Frame);
		}
		return Out;
	}

	/** Buttons pressed and let go at random, the sticks pushed, now and then square and circle ignored. */
	std::vector<FPlayed> Drawn(uint32 Seed)
	{
		constexpr float Pushes[] = {-1.0f, -0.96f, -0.86f, -0.5f, -0.3f, -0.2f, 0.0f, 0.0f, 0.25f, 0.3f, 0.6f, 0.84f, 0.95f,
			1.0f};
		FXorShift32 Random(Seed);
		std::vector<FPlayed> Out;
		FPlayed Frame;
		for (int32 Step = 0; Step < 240; ++Step)
		{
			const uint32 Changes = Random.Below(3);
			for (uint32 Change = 0; Change < Changes; ++Change)
			{
				Frame.Pad.Buttons.flip(Random.Below(static_cast<uint32>(EPadButton::Count)));
			}
			if (Random.Below(4) == 0)
			{
				const float Push = Pushes[Random.Below(static_cast<uint32>(std::size(Pushes)))];
				Frame.Pad.Axes[Random.Below(4)] = Push;
			}
			if (Random.Below(12) == 0)
			{
				Frame.Pad.Buttons.reset();
			}
			Frame.bIgnores = Random.Below(30) == 0;
			Out.push_back(Frame);
		}
		return Out;
	}

	std::string Outcome(const FRefinedParameters& Parameters, const std::vector<FPlayed>& Frames, const char* Name,
		const FButtonCodes& Codes = DefaultButtons)
	{
		FPadBindings Bindings(Parameters, Codes);
		FLogicalInputs Inputs;
		FOutcome Out;
		const auto Float = [&Out](float Value) { Out.U32(std::bit_cast<uint32>(Value)); };
		for (const FPlayed& Frame : Frames)
		{
			Bindings.Advance(Frame.Pad, Inputs);
			for (std::size_t Index = 0; Index < FLogicalInputs::Count; ++Index)
			{
				const FLogicalInput& Input = Inputs[static_cast<ELogicalInput>(Index)];
				Out.U8(Input.bHeld);
				Out.U8(Input.bSuppressed);
				Out.U32(static_cast<uint32>(Input.HeldTicks));
				Out.U32(static_cast<uint32>(Input.ReleasedTicks));
				Float(Input.bHeld ? Input.Value : 0.0f);
				Float(Input.Facing);
				Out.U32(static_cast<uint32>(Input.Rank));
			}
			for (const auto& [X, Y] : {Inputs.Pushed(), Inputs.Direction()})
			{
				Float(X);
				Float(Y);
			}
			if (Frame.bIgnores)
			{
				Inputs.IgnoreButton(ELogicalInput::Square);
				Inputs.IgnoreButton(ELogicalInput::Talk);
				Inputs.IgnoreButton(ELogicalInput::KeepEating);
			}
		}
		// A folder to write each case's outcome to, to set beside the oracle's.
		if (const std::optional<std::string> Folder = EnvironmentValue("PSYPHER_PAD_DUMP"))
		{
			std::ofstream(*Folder + "/" + Name + ".port") << Out.HexFrom(0);
		}
		return Out.Digest();
	}
}

TEST_CASE("The pad reads as the original's configurations read it", "[Player][GameData]")
{
	// The expected values are the original's, made by the oracle.
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Data = Files->Read("DbReg/DbReg.drg");
	REQUIRE(Data);
	const auto Parameters = ReadRefinedParameters(*Data, EPlatform::PlayStation4);
	REQUIRE(Parameters);

	const FButtons None, D{Down}, U{Up}, L{Left}, R{Right};
	const FButtons DL{Down, Left}, DR{Down, Right}, UL{Up, Left}, UR{Up, Right};
	const auto Check = [&](const char* Name, const std::vector<FPlayed>& Frames, const char* Expected)
	{
		INFO(Name);
		CHECK(Outcome(*Parameters, Frames, Name) == Expected);
	};
	Check("quarters", Played({{3, D}, {3, DL}, {3, L}, {2, {Left, Circle}}, {9, None}, {3, D}, {3, DR}, {3, R},
		{2, {Right, Circle}}, {30, None}, {4, L}, {3, UL}, {3, U}, {2, {Up, Circle}}, {9, None}, {4, R}, {3, UR}, {3, U},
		{2, {Up, Circle}}, {30, None}, {3, D}, {3, DL}, {3, L}, {2, {Left, Square}}, {8, None}, {3, UR}, {3, U},
		{2, {Up, Square}}, {25, None}}), "52884ae196474032");
	Check("halves", Played({{3, R}, {3, DR}, {3, D}, {3, DL}, {3, L}, {2, {Left, Circle}}, {20, None}, {3, L}, {3, DL},
		{3, D}, {3, DR}, {3, R}, {3, {Right, Square}}, {20, None}, {3, R}, {3, DR}, {3, D}, {11, DL}, {3, L},
		{2, {Left, Circle}}, {20, None}}), "6a26b2430df9db51");
	Check("columns", Played({{10, D}, {2, None}, {3, U}, {2, {Up, Circle}}, {20, None}, {12, D}, {3, U}, {2, {Up, Square}},
		{20, None}, {13, D}, {3, U}, {2, {Up, Square}}, {20, None}, {15, U}, {3, D}, {2, {Down, Circle}}, {20, None},
		{16, U}, {3, D}, {2, {Down, Circle}}, {20, None}, {5, D}, {21, None}, {3, U}, {2, {Up, Circle}}, {5, None}}),
		"a2fe7c9a082a37dd");
	Check("runs", Played({{2, {Square}}, {6, None}, {2, {Square}}, {6, None}, {2, {Square}}, {9, None}, {2, {Square}},
		{12, None}, {30, {Square}}, {4, {Down, Square}}, {5, D}, {19, {R1}}, {4, None}, {20, {R1}}, {3, {R1, Triangle}},
		{3, {Triangle}}, {3, {Triangle, R1}}, {50, {L1, Cross}}, {35, {Cross, Square, Down}}, {9, None}}), "d995782a4c2b6daf");
	const char* Expected[] = {"3f53b34011b8fd6c", "0cdb063574bb464f", "e1bc45b0ebc1b0d6", "5a40784d9eb261bc", "62462167e57503cf", "b33f954e488aad91", "305ccb1a1c2ef2d1", "a7b38d1c1756b9ba"};
	for (uint32 Seed = 1; Seed <= std::size(Expected); ++Seed)
	{
		Check(("drawn" + std::to_string(Seed)).c_str(), Drawn(Seed), Expected[Seed - 1]);
	}

	// Others than the default: every action on another button, buttons shared between a press and a hold, the absorbing
	// and the release by each other's.
	constexpr FButtonCodes Configurations[] = {{3, 2, 1, 0x12, 0x14, 6, 0x11, 0x14, 0, 7, 5},
		{2, 1, 0, 0x16, 0x0B, 5, 0x17, 0x13, 6, 4, 0x15}, {5, 3, 2, 0x10, 0x0C, 4, 0x12, 0x0D, 3, 4, 5},
		{4, 0, 7, 0x16, 0x09, 7, 0x0F, 0x0E, 2, 1, 4}, {0, 1, 6, 0x13, 0x11, 5, 0x14, 0x18, 0x15, 5, 6}};
	constexpr const char* Set[] = {"3e9ab6e4c5896756", "84dade6412705857", "eba6767f5ea51b18", "86a20944e2541a3f", "a54a9dce2d076b81",
		"d948223b4cbc3f9a", "863b7e2d8e5ef4c3", "2807ee0ebb9bbba2", "b42d5a6412a7915b", "97f6e2c0ff3387d4"};
	for (uint32 Index = 0; Index < std::size(Set); ++Index)
	{
		const std::string Name = "set" + std::to_string(Index + 9);
		INFO(Name);
		CHECK(Outcome(*Parameters, Drawn(Index + 9), Name.c_str(), Configurations[Index / 2]) == Set[Index]);
	}
}

TEST_CASE("A phone's way back leaves the menus and pauses, and is nothing else", "[Player][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Data = Files->Read("DbReg/DbReg.drg");
	REQUIRE(Data);
	const auto Parameters = ReadRefinedParameters(*Data, EPlatform::PlayStation4);
	REQUIRE(Parameters);
	for (const bool bCrossTakes : {false, true})
	{
		FPadBindings Bindings(*Parameters, DefaultButtons, bCrossTakes);
		FLogicalInputs Out;
		Bindings.Advance({}, Out);
		FPadState Back;
		Back.bGoesBack = true;
		for (int32 Frame = 0; Frame < 3; ++Frame)
		{
			Bindings.Advance(Back, Out);
			for (uint8 Input = 0; Input < FLogicalInputs::Count; ++Input)
			{
				const auto Read = static_cast<ELogicalInput>(Input);
				const bool bAsks = Read == ELogicalInput::MenuCancel || Read == ELogicalInput::Pause;
				INFO("input " << static_cast<int32>(Input) << " at " << Frame);
				CHECK(Out.Held(Read) == bAsks);
				CHECK(Out.Pressed(Read) == (bAsks && Frame == 0));
			}
		}
		Bindings.Advance({}, Out);
		CHECK_FALSE(Out.Held(ELogicalInput::MenuCancel));
	}
}

TEST_CASE("A finger's stick has one way at a time in the menus, and its axes on the stage", "[Player][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Data = Files->Read("DbReg/DbReg.drg");
	REQUIRE(Data);
	const auto Parameters = ReadRefinedParameters(*Data, EPlatform::PlayStation4);
	REQUIRE(Parameters);
	using EWay = ELogicalInput;
	const auto Holds = [&](const FPadState& Pad, std::initializer_list<EWay> Ways)
	{
		FPadBindings Bindings(*Parameters, DefaultButtons);
		FLogicalInputs Out;
		Bindings.Advance(Pad, Out);
		for (const EWay Way : {EWay::MenuUp, EWay::MenuDown, EWay::MenuLeft, EWay::MenuRight, EWay::Up, EWay::Down, EWay::Left, EWay::Right})
		{
			INFO("input " << static_cast<int32>(Way));
			CHECK(Out.Held(Way) == (std::ranges::find(Ways, Way) != Ways.end()));
		}
	};
	FPadState Slanted;
	Slanted.Push(EPadAxis::LeftX, -0.8f);
	Slanted.Push(EPadAxis::LeftY, 0.4f);
	Holds(Slanted, {EWay::MenuLeft, EWay::MenuDown, EWay::Left, EWay::Down});
	Slanted.bByFinger = true;
	Holds(Slanted, {EWay::Left, EWay::Down});
	Slanted.Points = Left;
	Holds(Slanted, {EWay::MenuLeft, EWay::Left, EWay::Down});
	// So has a directional pad on the screen, and one in the hands both.
	FPadState Crossed;
	Crossed.Hold(Left);
	Crossed.Hold(Up);
	Holds(Crossed, {EWay::MenuLeft, EWay::MenuUp, EWay::Left, EWay::Up});
	Crossed.bByFinger = true;
	Crossed.Points = Up;
	Holds(Crossed, {EWay::MenuUp, EWay::Left, EWay::Up});
}

TEST_CASE("With cross to take the menus' two buttons change places, and nothing else does", "[Player][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Data = Files->Read("DbReg/DbReg.drg");
	REQUIRE(Data);
	const auto Parameters = ReadRefinedParameters(*Data, EPlatform::PlayStation4);
	REQUIRE(Parameters);
	using enum ELogicalInput;
	for (const auto Button : {EPadButton::Circle, EPadButton::Cross, EPadButton::Square, EPadButton::R1})
	{
		FPadBindings Usual(*Parameters, DefaultButtons), Swapped(*Parameters, DefaultButtons, true);
		FLogicalInputs ByUsual, BySwapped;
		for (int32 Frame = 0; Frame < 80; ++Frame)
		{
			FPadState Pad;
			if (Frame % 35 < 5 || 60 < Frame)
			{
				Pad.Hold(Button);
			}
			Usual.Advance(Pad, ByUsual);
			Swapped.Advance(Pad, BySwapped);
			for (uint8 Input = 0; Input < FLogicalInputs::Count; ++Input)
			{
				const auto Read = static_cast<ELogicalInput>(Input);
				const ELogicalInput Place = Read == MenuConfirm ? MenuCancel : Read == MenuCancel ? MenuConfirm : Read;
				INFO("input " << static_cast<int32>(Input) << " at " << Frame);
				REQUIRE(BySwapped.Held(Place) == ByUsual.Held(Read));
				REQUIRE(BySwapped.Pressed(Place) == ByUsual.Pressed(Read));
			}
		}
	}
}
