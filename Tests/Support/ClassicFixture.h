#pragma once

#include "Simulation/Classic/ClassicActor.h"
#include "Simulation/Classic/ClassicWorld.h"

#include <catch_amalgamated.hpp>

#include <string>
#include <vector>

namespace Psypher::Tests
{
	/** Animations "a0", "a1", ...: each of some keys of four steps, and then over. */
	inline FSpriteAnimationSet Animations(int32 Count, uint16 Keys)
	{
		FSpriteAnimationSet Set;
		Set.Parts.resize(1);
		Set.Frames.push_back(FSpriteFrame{{-20, -100, 20, 0}, 0, 0, 1, 0, 0});
		Set.Transforms.push_back(FSpriteTransform{{0, 0, 0}, {0, 0, 0}, {1, 1}, {255, 255, 255, 255}});
		FSpriteKey Key;
		Key.Duration = 4;
		Set.Keys.assign(Keys, Key);
		for (int32 Index = 0; Index < Count; ++Index)
		{
			Set.Sequences.push_back(FSpriteSequence{0, Keys, 4 * Keys, -1, 0});
			Set.Animations.push_back(FSpriteAnimation{"a" + std::to_string(Index), {-20, -100, 20, 0}, static_cast<uint16>(Index), 1, 0, 0, 0, 0});
		}
		return Set;
	}

	/** A ground 4000 wide at two heights: 0, and 100 lower from 2000 on. */
	inline FClassicArea TwoFloors()
	{
		FClassicArea Area;
		Area.Width = 4000.0f;
		Area.Height = 1000.0f;
		Area.Lanes.resize(1);
		Area.Lanes[0].Flags = AreaLaneFlags::Ground;
		FAreaFloor First, Second, Third;
		First.From = {0.0f, 0.0f};
		First.To = {2000.0f, 0.0f};
		Second.From = {2000.0f, 100.0f};
		Second.To = {2900.0f, 100.0f};
		Third.From = {2900.0f, 100.0f};
		Third.To = {4000.0f, 100.0f};
		Area.Lanes[0].Floors = {First, Second, Third};
		return Area;
	}

	/** A scene that plays until it is told to stop. */
	struct FClassicSceneStub final : Simulation::IClassicStory
	{
		bool bPlays = true;
		std::vector<Simulation::FClassicActor*> Tracks;

		bool IsPlaying() const override { return bPlays; }
		Simulation::FClassicActor* TrackActor(int32 Track) const override
		{
			return 0 <= Track && static_cast<std::size_t>(Track) < Tracks.size() ? Tracks[static_cast<std::size_t>(Track)] : nullptr;
		}
	};

	struct FClassicFixture
	{
		FSpriteAnimationSet Set = Animations(0x100, 3);
		Simulation::FClassicWorld World;
		FClassicSceneStub Scene;

		FClassicFixture()
		{
			World.Floors = Simulation::FClassicFloors(TwoFloors());
			World.Width = 4000.0f;
			World.bGoesRound = true;
			World.GroundLayer = 0x20;
			World.View = {1000.0f, 0.0f};
			World.FindArt = [this](const Simulation::FClassicArtFiles&) { return Simulation::FClassicArt{&Set, 1}; };
		}

		void Step(int32 Times = 1)
		{
			for (; 0 < Times; --Times)
			{
				World.Step(false);
				World.Settle(false);
				World.Show(false);
			}
		}

		Simulation::FClassicActor& Make(const char* Name, int32 Variant = 0)
		{
			const Simulation::FClassicCastEntry* Entry = Simulation::FindClassicCast(Name);
			REQUIRE(Entry != nullptr);
			Simulation::FClassicActor& Actor = World.Add(Simulation::MakeClassicActor(World, *Entry, Variant));
			Actor.Name = Name;
			Actor.Story = &Scene;
			Actor.Place = {1000.0f, 0.0f};
			Actor.SetState(Simulation::FClassicActor::InScene);
			return Actor;
		}

		static bool Ask(Simulation::FClassicActor& Actor, std::string_view Command)
		{
			for (const Simulation::FClassicCommand& Known : Actor.Commands())
			{
				if (Known.Name != Command) { continue; }
				Actor.Key.Command = Command;
				Actor.SetState(Known.State);
				return true;
			}
			return false;
		}
	};
}
