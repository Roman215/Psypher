#pragma once

#include "Simulation/Objects/RefinedObject.h"

namespace Psypher
{
	class FAlice;

	/** One of the books in Alice's attic (character type 4, its first variant): it lies where it was put, lit until it has been
	 * taken up once, and slides aside for another. */
	class FAtticBook final : public FRefinedObject
	{
	public:
		static constexpr int32 Type = 4, Kind = 0;

		FAtticBook(const FSpriteAnimationSet& Animations, const FRefinedParameters& Parameters, Simulation::FMersenneTwister& Random,
			int32 Number);

		/** Its number (AtticBooks). */
		const int32 Number;
		/** It has appeared and lies still. */
		bool Lies() const { return Action() == ObjectAction::Idle; }
		/** It is in Alice's hands, which her own body draws. */
		bool bInHand = false;
		/** Laid at a place, facing a way. */
		void Lay(std::array<float, 2> Place, float Way);
		/** It slides to a place. */
		void SlideTo(std::array<float, 2> Place);
		std::array<float, 2> Place() const { return Body.Motion.Position; }

	protected:
		bool CastsNoShadow() const override { return true; }
		int32 MapAnimation(int32 Request) override { return Request; }
		int32 RemapPose(int32 Index) const override;
		void Request(uint16 Action) override { ObjectRequest(Action); }
		void EndAction(int32 Reason) override;
		void RunActions() override;
		void ClassSetUp() override { FacingX = -1.0f; }

	private:
		void Step();
		/** Lit as it first appears; what it shows at rest. */
		void AppearAction();
		void Rest();
		void Slide();

		std::array<float, 2> SlidesTo{};
		bool bSlides = false;
	};

	/** Socrates, Alice's cat (character type 4, its second variant): it dozes, strolls about the attic, comes to her and rubs
	 * against her as she stands, and keeps still to be taken up. */
	class FAtticCat final : public FRefinedObject
	{
	public:
		static constexpr int32 Type = 4, Kind = 1;

		FAtticCat(const FSpriteAnimationSet& Animations, const FRefinedParameters& Parameters, Simulation::FMersenneTwister& Random,
			FAlice& Mistress);

		/** It is in Alice's arms, which her own body draws. */
		bool bInHand = false;
		/** It begins to rub against her. */
		bool BeginsToNuzzle() const;
		void Lay(std::array<float, 2> Place, float Way);
		std::array<float, 2> Place() const { return Body.Motion.Position; }
		bool CastsNoShadow() const override { return true; }
		PSYPHERCORE_API void Forget(const FRefinedObject& Gone) override;

	protected:
		int32 MapAnimation(int32 Request) override;
		void Request(uint16 Action) override { ObjectRequest(Action); }
		/** What it does next. */
		void EndAction(int32 Reason) override;
		void RunActions() override;
		void ClassSetUp() override;
		/** Its rest: it sits, and now and then does something of its own. */
		bool IdleStep(uint32 Level) override;
		FMoveSpeeds WalkSpeeds() const override;
		float MoveWidth() const override;
		/** Its shadow, its second sprite, lies in a layer behind. */
		void SyncSprites() override;

	private:
		void Step();
		void Nuzzle();
		void KeepStill();
		/** The mistress stands right before it. */
		bool MistressBeforeIt() const;
		/** She holds it, or is taking it up. */
		bool IsTaken() const;
		/** A few seconds, drawn: 2 and more, below a count more. */
		int32 SomeSeconds(uint32 Count);

		FAlice* Mistress;
		int32 DozeFrames = 0;
	};
}
