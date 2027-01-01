#include "Simulation/SceneActorPlayback.h"
#include "Support/Outcome.h"

#include <catch_amalgamated.hpp>

#include <bit>

using namespace Psypher;

namespace
{
	class FAnimations final : public ISceneActorAnimations
	{
	public:
		FSpriteAnimationSet Set;
		Simulation::FSprite Sprite;
		bool Present = true;
		uint8 Method = 0, Number = 0;
		float Time = 0;

		FAnimations()
		{
			Sprite.Set = &Set;
			Sprite.Time = 3.75f;
			Set.Animations.resize(3);
			Set.Animations[0].Name = "IDLE";
			Set.Animations[1].Name = "WALK";
			Set.Animations[2].Name = "REST";
			Set.Keys.resize(11);
			for (uint16 I = 0; I < 2; ++I)
			{
				FSpriteSequence Seq;
				Seq.FirstKey = 7 * I;
				Seq.Keys = I ? 4 : 7;
				Seq.Start = I ? 2 : 0;
				for (uint16 J = 0; J < Seq.Keys; ++J) { Set.Keys[Seq.FirstKey + J].Duration = J + I + 3; }
				Set.Sequences.push_back(Seq);
				auto& Track = Sprite.Tracks.emplace_back();
				Track.Sequence = I;
				Track.Start = Seq.Start;
			}
		}

		Simulation::FSprite* PrimarySprite() override { return Present ? &Sprite : nullptr; }
		void PlayAnimation(int32 Index, float Start, ESceneAnimationMethod Change) override
		{
			Number = static_cast<uint8>(Index);
			Time = Start;
			Method = Change == ESceneAnimationMethod::Set ? 1 : 2;
			for (auto& Track : Sprite.Tracks)
			{
				Track.Key = 0;
				Track.Remaining = 9000;
				Track.Duration = 9;
			}
		}
	};
}

TEST_CASE("Scene actors choose immediate and delayed animations and restore individual track keys", "[Scene][Simulation]")
{
	using enum ESceneKeyKind;
	constexpr std::array Kinds{Animate, Place, Move, MoveOn, Approach, Drift};
	constexpr std::array Expected{"247e094141f1b322", "d2de3afe9167e628", "4ca946c3e4a46dab",
		"4ca946c3e4a46dab", "60101c06ec19306b", "2362dd8a3d63eead"};
	for (std::size_t K = 0; K < Kinds.size(); ++K)
	{
		FAnimations Animations;
		FSceneTrack Data;
		auto& Key = Data.Keys.emplace_back();
		Key.Kind = Kinds[K];
		Key.Values = {72,-39,5,1};
		Key.Fields = 0x1000;
		Tests::FOutcome Out;
		for (uint16 I = 0; I < 48; ++I)
		{
			Animations.Present = I % 12 != 11;
			Animations.Method = Animations.Number = 0;
			Animations.Time = 0;
			Key.Length = I % 7 ? 5 : 0x8001;
			Key.Options = (I & 1 ? 2 : 0) | (I & 2 ? 4 : 0) | (I & 4 ? 8 : 0) | (I & 8 ? 128 : 0);
			Key.Integers[0] = I % 3 == 0 ? 5 : -1;
			Key.Animation = std::array{"IDLE", "absent", "WALK", "IDLE"}[I % 4];
			Key.NextAnimation = std::array{"REST", "", "missing"}[(I / 4) % 3];
			for (auto& T : Animations.Sprite.Tracks)
			{
				T.Key = T.Sequence ? 2 : std::array<int16,4>{-1,1,3,8}[(I / 3) % 4];
				T.Remaining = 1250;
				T.Duration = 5;
			}
			FSceneTrackPlayback Track{33, 19, 12, 1, 1};
			Track.KeepNextFrame = true;
			FSceneActorMotion Actor{{8,16}, {4,-2}};
			auto Result = ApplyRefinedSceneActorKey(Data, {0,0,0}, Track, Actor, Animations, ESceneCommandTable::Npc, {});
			Out.U8(Animations.Method);
			Out.U8(Animations.Number);
			Out.U32(std::bit_cast<uint32>(Animations.Time));
			Out.U16(static_cast<uint16>(Track.NextAnimation));
			Out.U16(static_cast<uint16>(Track.NextAnimationTicks));
			Out.U8(Track.KeepNextFrame);
			Out.U8(Result.Action.value_or(0));
			for (float V : Actor.Position) { Out.U32(std::bit_cast<uint32>(V)); }
			for (float V : Actor.Velocity) { Out.U32(std::bit_cast<uint32>(V)); }
			for (const auto& T : Animations.Sprite.Tracks)
			{
				Out.U16(static_cast<uint16>(T.Key));
				Out.U16(T.Duration);
				Out.U32(static_cast<uint32>(T.Remaining));
			}
		}
		CAPTURE(Kinds[K]);
		CHECK(Out.Digest() == Expected[K]);
	}
}
