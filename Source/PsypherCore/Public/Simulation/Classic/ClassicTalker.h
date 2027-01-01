#pragma once

#include "Simulation/Classic/ClassicCast.h"
#include "Simulation/Classic/ClassicCharacter.h"

#include <array>
#include <memory>
#include <span>
#include <string>
#include <string_view>

namespace Psypher::Simulation
{
	class FClassicSeller;

	/** What one of the townsfolk is by its kind: its art, how it walks, where its mark stands, how it talks, its animations. */
	struct FClassicTalkerKind
	{
		static constexpr std::size_t Numbered = 37;

		uint16 Number = 0;
		std::string_view Name;
		FClassicArtFiles Art;
		uint8 Layer = 4;
		/** What a step of its walk adds to its speed, what a step of its stopping takes from it, and the most it goes. */
		std::array<float, 3> Pace{};
		/** Where the mark that it may be spoken to stands over its place. */
		float MarkHeight = 0.0f;
		/** How it talks: 1 a mouth of its own drawn over it; 2 to 4 its own animations, each kind in its way; 0 not at all. */
		uint8 Mouth = 0;
		/** How far it stands out from its place, for who is near enough to speak to it. */
		float Breadth = 70.0f;
		/** Its art is drawn the other way (0x10); it casts no shadow (0x80). */
		uint8 Looks = 0;
		/** Its animations by the numbers all of them share, from the first on (-1: the number itself); and facing left, where it
		 * has others then (all 0: it has not). */
		std::array<int16, Numbered> Animations{};
		std::array<int16, Numbered> Leftward{};
	};

	/** One of the townsfolk by the name a stage's script makes it under (none: null). */
	PSYPHERCORE_API const FClassicTalkerKind* FindClassicTalker(std::string_view Name);

	/**
	 * One of the townsfolk of the Classic game's home and rest stages. It stands about its place and strolls within so far
	 * of it, looks up at her as she comes by, and shows its mark when she is near and faces it; spoken to, it turns to her
	 * and its talk is played, a scene of its own.
	 */
	class PSYPHERCORE_API FClassicTalker : public FClassicCharacter
	{
	public:
		/** Spoken to: it begins its talk; the talk is over; what a scene has it say begins and ends. */
		static constexpr uint8 TalkIsOver = 0xF2;
		static constexpr uint8 BeginsTalk = 0xF3;
		static constexpr uint8 TalkStart = 0xF4;
		static constexpr uint8 TalkEnd = 0xF5;
		/** How far she stands out from her place, for what she is near enough to speak to. */
		static constexpr float HerBreadth = 70.0f;

		FClassicTalker(FClassicWorld& InWorld, const FClassicFlags& InFlags, const FClassicTalkerKind& InKind);

		/** As a stage's script leaves it: at its place, with what it strolls within (none: it stays) and its talk, the scene of
		 * that name told with those words. */
		void Settle(float InRadius, std::string InTalk, std::string InWords);
		FClassicTalker* AsTalker() override { return this; }
		/** And when it is a seller. */
		virtual FClassicSeller* AsSeller() { return nullptr; }
		void SceneEnds() override { SetState(bByScript ? TalkIsOver : Idle); }
		/** A script made it, and placed it. */
		bool IsByScript() const { return bByScript; }
		const FClassicTalkerKind& Kind() const { return OwnKind; }
		float Radius() const { return Within; }
		/** Whether it may be spoken to: made by a script, near her and before her, and facing her if it strolls nowhere. */
		bool CanBeSpokenTo(const FClassicCharacter& By) const;
		/** She is near: its mark is shown in the next drawing. */
		void ShowMark() { MarkGoal = MarkFull; }
		/** How much its mood is shown in a talk as she is, by where she is about it: 0 none, 1 to 4 the four of its kind. */
		uint8 Mood() const { return Feels; }
		/** Its mark's opacity, 0 to 255. */
		int32 MarkShown() const { return Marked; }
		/** Which part of its state it is in. */
		uint8 PartOfState() const { return Part(); }
		std::span<const FClassicCommand> Commands() const override;
		std::span<FClassicPicture* const> Over() override { return OverIt; }

	protected:
		void Do() override;
		void Prepare(bool bHeld) override;
		void ShowUnder(bool bHeld) override;
		void ShowOver(bool bHeld) override;

		/** Its animation by a number of those all of them share. */
		virtual int32 AnimationOf(int32 Number) const;
		void Animate(int32 Number) { ChangeAnimation(AnimationOf(Number)); }
		/** Its talk is left as it is played, when she asks to. */
		void LeavesOnCancel();
		/** A scene has it begin to talk, or end. */
		void HearsTalk(bool bStarts);
		const std::string& Scene() const { return TalkScene; }
		const std::string& Words() const { return TalkWords; }
		void SetFeels(uint8 Mood) { Feels = Mood; }

	private:
		static constexpr int32 MarkFull = 255;

		void AnimateMood(int32 None, int32 First);
		/** The next of its strolls; or it stands, when it strolls nowhere. */
		void Choose();
		void Stands();
		/** A stroll: so far, after so long standing; and whether it turns as it stops wherever it is. */
		void Strolls(float Distance, int32 Waits, bool bTurns);
		void Walks(float Distance);
		bool Stops(bool bTurns);
		void Turns();
		/** Off its ground the way it faces; at the area's end the way it faces. */
		bool IsAstray() const;
		bool IsAtEnd() const;
		/** Where she is about it, as a mood: 0 none, 1 above before it, 2 below before it, 3 above behind, 4 below behind. */
		uint8 MoodFor() const;
		/** Spoken to: it stops, turns to her, shows the mood its talk begins with and has the talk played. */
		void BeginTalk();
		/** What its talking shows in its body as a scene has it begin and end. */
		void ShowsTalk();

		const FClassicTalkerKind& OwnKind;
		/** Where it stands about, and how far it strolls from there. */
		float Home = 0.0f;
		float Within = 0.0f;
		std::string TalkScene;
		std::string TalkWords;
		bool bByScript = false;
		uint8 Feels = 0;
		/** The mood its talk has it in (none: 255, it keeps its own). */
		uint8 TalkMood = 0;
		/** Its mark's opacity, and what it goes to in the next drawing. */
		int32 Marked = 0;
		int32 MarkGoal = 0;
		/** A scene has it begin to talk (1) or end (2), until its body shows it; how far a talk's beginning has gone. */
		uint8 Talks = 0;
		uint8 TalkBegun = 0;
		/** A coin it holds out in a scene, and which. */
		bool bHoldsCoin = false;
		int32 Coin = 0;
		FClassicPicture Mark;
		FClassicPicture OwnMouth;
		FClassicPicture HeldCoin;
		std::array<FClassicPicture*, 3> OverIt{&OwnMouth, &Mark, &HeldCoin};
	};

	PSYPHERCORE_API std::unique_ptr<FClassicTalker> MakeClassicTalker(FClassicWorld& World, const FClassicFlags& Flags,
		const FClassicTalkerKind& Kind);
}
