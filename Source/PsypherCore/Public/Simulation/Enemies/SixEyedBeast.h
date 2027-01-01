#pragma once

#include "Simulation/Enemies/RefinedEnemy.h"

namespace Psypher
{
	/** The Six-Eyed Beast's actions above the common ones, by the game's own numbers. */
	namespace BeastAction
	{
		constexpr uint16 Roar = 100, Leap = 101, LeftHand = 102, RightHand = 103, GreatBlow = 104, Needles = 105;
	}

	/** Its heads', the same. */
	namespace BeastHeadAction
	{
		constexpr uint16 Fireballs = 100, GreatFireball = 101, RingOfFire = 102, IceBlock = 103, IcePillar = 104;
		constexpr uint16 IceMines = 105, PoisonStream = 106, PoisonBreath = 107, Bite = 108;
	}

	/** The shots the Beast and its heads loose, by the game's own numbers. */
	namespace BeastShot
	{
		/** Where it comes down, or its left hand does; the dust of either; the whirlwind of its right. */
		constexpr int32 LeapImpact = 0x85, HandImpact = 0x87, ImpactDust = 0x9D, Whirlwind = 0x9E;
		/** Its great blow's two, and what its middle head's element adds: fire along the ground, ice on it, a mist. */
		constexpr int32 BlowFirst = 0x88, BlowSecond = 0x89, BlowFire = 0x8D, BlowIce = 0x96, BlowMist = 0x9B;
		/** The poison its leap and its great blow stir up. */
		constexpr int32 LeapPoison = 0x86, BlowPoison = 0x9A;
		/** Its heads': of fire. */
		constexpr int32 Fireball = 0x8A, GreatFireball = 0x8B, RingOfFire = 0x8C;
		/** Of ice: a block, and the two it breaks into (back, and on); a mine. */
		constexpr int32 IceBlock = 0x8E, IceShardBack = 0x8F, IceShardOn = 0x90, IceMine = 0x95;
		/** Of poison: a stream and where it meets the ground, a breath. */
		constexpr int32 PoisonStream = 0x97, PoisonSplash = 0x98, PoisonBreath = 0x99;
	}

	class FRefinedShot;
	class FSixEyedBeast;

	/** One of the bodies the Beast is made of: all of one type, drawn out of one file. */
	class FBeastPart : public FRefinedEnemy
	{
	public:
		static constexpr int32 Type = 38;
		/** Its variants: the body as it is fought in its story and in the last battles, its head in the one and its heads of
		 * fire, ice and poison in the other, a pillar of ice's four pieces (the one at its foot first), and a spike. */
		static constexpr int32 StoryVariant = 0, LastVariant = 1, StoryHeadVariant = 2, FireHeadVariant = 3;
		static constexpr int32 IceHeadVariant = 4, PoisonHeadVariant = 5, PillarFootVariant = 6, PillarTopVariant = 9;
		static constexpr int32 SpikeVariant = 10;
		static constexpr int32 HeadCount = 3;
		/** The game's file of its animations. */
		static constexpr std::string_view BodyFile = "character/REHD_Darkover.mbs";

		FBeastPart(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant);

	protected:
		bool ChooseAttacking() override { return false; }
		void ClassAction(uint16 /*Action*/) override {}
		bool CanGuard() const override { return false; }

		friend class FSixEyedBeast;
		friend class FBeastHead;
		friend class FBeastIcePillar;
	};

	/**
	 * A head of the Beast's (variants 2 to 5) at the end of one of its necks: it turns toward its target within what its
	 * neck allows, and breathes what its element is. In the last battles each has hit points and a gauge of its own, and
	 * falls off once they are out; in the story what strikes it strikes the body.
	 */
	class FBeastHead final : public FBeastPart
	{
	public:
		enum class EElement : uint8 { Fire, Ice, Poison, Felled };

		FBeastHead(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant);
		void Forget(const FRefinedObject& Gone) override;
		bool RiddenAloft() const override;
		PSYPHERCORE_API void ThirdPass() override;
		PSYPHERCORE_API void DrawPass() override;

		/** The neck it is on now, and what it breathes (or that it has fallen). */
		int32 OnNeck() const { return Neck; }
		EElement Element() const { return Breathes; }

	protected:
		int32 MapAnimation(int32 Request) override;
		void AnimationSet() override;
		void ClassSetUp() override;
		void ClassBeforeStep() override { StepAction = Action(); }
		void ClassFrameFlags() override;
		void AfterStep() override;
		void ClassThirdPass() override;
		void AfterHit(FHitRecord& Hit) override;
		void GaugeBroken() override;
		void FlashBegun(bool bBlinking) override;
		bool IdleStep(uint32 Level) override;
		std::array<float, 4> Ranges() const override;
		int32 IdleChoiceFrames(uint16 Ended) const override;
		bool ChooseAttacking() override;
		void ClassAction(uint16 Action) override;
		bool DeathSequence(uint32 Level) override;
		void DressShot(int32 Kind, FShotLook& Look) override;
		void ShotLoosed(FRefinedShot& Shot) override;

	private:
		friend class FSixEyedBeast;
		friend class FBeastIcePillar;

		/** Its body is the one fought in the last battles. */
		bool OfLastBattles() const;
		/** The gauge its hit points stand behind is not spent: its own, or in the story its body's. */
		bool GaugeStands() const;
		/** What it does, which its element and its neck make (or its idle). */
		int32 Choose(const FTargetMeasure& Measure);
		/** It faces and stands as its neck's end does. */
		void HangFromNeck();
		/** An angle held to what its neck allows. */
		float WithinNeck(float Angle) const;
		/** The angle at its target, within what its neck allows. */
		float AngleAtTarget() const;
		/** Where the way it looks meets the ground. */
		float LooksToGround() const;
		/** Its breath begins: its wait, then its mouth open for its frames, in two steps from a step on; true once past
		 * them. */
		bool DrawsBreath(uint32 Level, uint16 First);
		/** It closes its mouth; true once it has. */
		bool ClosesMouth(uint32 Level);
		/** Its mouth as its shot leaves it, and the way out of it; none without. */
		struct FMouth
		{
			std::array<float, 2> Place{}, Way{};
		};
		std::optional<FMouth> Mouth() const;
		/** It breathes for a number of frames: what it breathes loosed as its mouth opens (and once more at a frame of its
		 * mouth's; none: -1), where that has a place. True once its mouth is closed. */
		template <typename FLoose>
		bool Breath(uint32 Level, uint32 Frames, int32 SecondAt, const FLoose& Loose);
		/** The same of a shot out of its mouth: one, or with its gauge spent two, the second at a frame a number gives. */
		bool BreathesShot(uint32 Level, int32 Kind, std::size_t SecondAt);
		void RaisePillar(const FMouth& From);
		void LayMines(const FMouth& From);
		bool StreamsPoison(uint32 Level);
		/** Its stream held at its mouth and along its way, and where it meets the ground. */
		void HoldStream(const FMouth& From, std::array<float, 2> Ground);
		void LetStreamGo();
		void BiteStep();
		/** Off its neck: its body staggers; the last of them fells the body. True while there is a fall of its own. */
		bool BeginsFall();

		FSixEyedBeast* Beast = nullptr;
		int32 Neck = 0;
		EElement Breathes = EElement::Fire;
		/** Its neck's end and the angle that gives it, as its body's pose last had them. */
		std::array<float, 2> NeckEnd{};
		float NeckAngle = 0.0f;
		/** The angle it turns to, the one it has, and how fast it turns (a share, each step anew). */
		float TurnsTo = 0.0f, Turned = 0.0f, TurnRate = 1.0f;
		uint32 LooksAgain = 0;
		/** Its breath's: the frames its shot's box has been posed, the frames it waits and those its mouth stands open. */
		int32 MouthFrames = 0;
		uint32 BreathWait = 0, MouthOpen = 0;
		/** It has come off its neck, or is to. */
		bool bOff = false;
		/** The action the step began with. */
		uint16 StepAction = 0;
		class FBeastIcePillar* Pillar = nullptr;
		FRefinedShot* Stream = nullptr;
		FRefinedShot* Splash = nullptr;
		FRefinedShot* GreatFire = nullptr;
	};

	/** A piece of a pillar of ice (variants 6 to 9) a head raises: the foot stands where the head looked, and each of the
	 * others on the one under it, leaning on from it toward the head's target. It shatters as it strikes, or as the one
	 * under it has. */
	class FBeastIcePillar final : public FBeastPart
	{
	public:
		FBeastIcePillar(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant);
		void Forget(const FRefinedObject& Gone) override;

	protected:
		int32 MapAnimation(int32 Request) override;
		void ClassFrameFlags() override;
		bool IdleStep(uint32 Level) override;
		bool DeathSequence(uint32 Level) override;
		void AfterStrike(FHitRecord& Hit) override;

	private:
		friend class FBeastHead;

		/** It stands on another piece, or comes from a head. */
		void StandOn(FBeastPart* On);
		/** The way the foot leans, by where its target stands from a place. */
		float LeanFrom(std::array<float, 2> Place) const;
		/** Turned by an angle, facing the way that points. */
		void TurnBy(float Angle);

		FBeastPart* Under = nullptr;
		/** The foot's lean, and how far it is turned with those under it. */
		float Lean = 0.0f, Turn = 0.0f;
	};

	/** A spike of ice (variant 10) the body's great blow brings out of the ground, which each blow after makes larger, and
	 * the last shatters. It is ground she may stand on. */
	class FBeastSpike final : public FBeastPart
	{
	public:
		FBeastSpike(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant);

		/** Struck out of the ground again: a size larger, or past the last it is spent. */
		void Grow();
		int32 Size() const { return Grown; }

	protected:
		int32 MapAnimation(int32 Request) override;
		void ClassFrameFlags() override;
		bool IdleStep(uint32 Level) override;

	private:
		static constexpr int32 Sizes = 3;

		int32 Grown = 0;
		bool bSpent = false;
	};

	/**
	 * The Six-Eyed Beast (type 38, Darkova, the foe of Armageddon's first battle): a body no blow hurts with three heads,
	 * one of fire, one of ice and one of poison, whose order on its necks its great blow changes. It holds its heads back
	 * while it strikes itself, and lets them breathe while it stands. With its last head it falls.
	 */
	class FSixEyedBeast final : public FBeastPart
	{
	public:
		PSYPHERCORE_API FSixEyedBeast(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant = LastVariant);
		bool CastsNoShadow() const override { return true; }
		void Forget(const FRefinedObject& Gone) override;

		/** The head on a neck (from its breast outward), while it is about. */
		const FBeastHead* Head(int32 Neck) const
		{
			return 0 <= Neck && Neck < HeadCount ? Heads[static_cast<std::size_t>(Neck)] : nullptr;
		}
		/** How many heads live. */
		PSYPHERCORE_API int32 HeadsLeft() const;
		std::array<float, 2> DamageCentre() const override;
		PSYPHERCORE_API void ThirdPass() override;

	protected:
		int32 MapAnimation(int32 Request) override;
		void AnimationSet() override;
		void ClassSetUp() override;
		void ClassFrameFlags() override;
		void ClassBeforeStep() override;
		void ClassThirdPass() override;
		void ActionChanging(uint16 Next) override;
		void FlinchAction() override;
		void FlinchBegun() override;
		void GaugeBroken() override;
		bool TurnStep(uint32 Level) override;
		bool IdleStep(uint32 Level) override;
		std::array<float, 4> Ranges() const override;
		int32 IdleChoiceFrames(uint16 Ended) const override;
		bool MayChooseAfter(uint16 Action) const override;
		bool ChooseAttacking() override;
		void ClassAction(uint16 Action) override;
		void DressShot(int32 Kind, FShotLook& Look) override;
		void ShotLoosed(FRefinedShot& Shot) override;

	private:
		friend class FBeastHead;

		static constexpr int32 SpikeCount = 4;

		/** A neck's head breathes an element. */
		bool Breathes(int32 Neck, FBeastHead::EElement Element) const;
		/** Its necks' tracks shown as its heads are on them, and each head told where its neck ends. */
		void PlaceHeads();
		void ShowNecks();
		/** Its heads hang as their necks do. */
		void HangHeads();
		/** Its heads made to idle, but for one that has yet to stand ready, idles or falls. */
		void IdleHeads();
		/** Every head that lives idles or is on its way down. */
		bool HeadsAtRest() const;
		/** Its target stands above its heads; or is Cornelius, hanging on it. */
		bool TargetOverhead() const;
		bool CorneliusHangs() const;
		/** Its heads' places on its necks changed; asked to, until the one in the middle lives. */
		void ChangeNecks(bool bMiddleLives);
		void OrderHeads();
		/** It staggers as a head is lost or its gauge broken, sent off a way. */
		void Reel(float Facing);
		int32 Choose(const FTargetMeasure& Measure);

		void LeapStep();
		void LeftHandStep();
		void RightHandStep();
		void GreatBlowStep();
		void NeedlesStep();
		/** A shot of a kind out of the ground at a place, after a delay. */
		FRefinedShot* RaiseFromGround(int32 Kind, std::array<float, 2> Place, int32 Delay = 0);
		/** What its hand stirs up where it comes down. */
		void StrikeGround(int32 Kind, std::array<float, 2> Place);
		/** What its great blow's end brings: by its middle head's element, and its spikes. */
		void EndGreatBlow();
		void BringSpikes();
		void ShakeView(float Size, int32 Frames);

		/** By the neck they are on, and in the order it made them. */
		std::array<FBeastHead*, HeadCount> Heads{}, Made{};
		std::array<FBeastSpike*, SpikeCount> Spikes{};
		/** Its heads are held back, for it to strike. */
		bool bHoldsHeads = false;
		/** The turn of its heads' orders, and whether the next change puts one that lives in the middle. */
		std::size_t Order = 0;
		bool bMiddleLivesNext = false;
		/** A gauge of one of its heads (or its own) has broken: it leaps from now on. */
		bool bGaugeHasBroken = false;
		int32 BlowWait = 0, LeapWait = 0;
	};
}
