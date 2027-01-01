#include "Simulation/Classic/ClassicFoes.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Classic/Data/ClassicFoeData.h"
#include "Simulation/Math/LibraryMath.h"
#include "Simulation/StageCameraShake.h"

#include <algorithm>
#include <cmath>

namespace Psypher::Simulation
{
	using namespace ClassicFoeData;

	namespace
	{
		using FPoint = std::array<float, 2>;

		constexpr float Pi = 3.1415927f, Degree = 0.017453292f, NoLength = 1.1920929e-07f;
		constexpr FClassicArtFiles LightArt{"EFFECT.MBP", "EFFECT.FTP"};
		constexpr uint8 LayerOfLight = 6;
		constexpr FCameraShakeWave Quake{-2.0f, 2.0f, 2.0f, 1.0f, 10}, LightQuake{-6.0f, 6.0f, 3.0f, 1.0f, 2};

		/** What each of his blows and shots is for. */
		enum class EBlow : uint8 { Fist = 0, Grasp = 4, Takes, Opens, Squeeze, Fling, Shot, Stone, StoneDrawn, StoneBack, Rush };
		const FClassicSkill& BlowOf(EBlow Which) { return BelialBlows[static_cast<std::size_t>(Which)]; }

		FPoint WayFrom(const FPoint& From, const FPoint& To) { return {To[0] - From[0], To[1] - From[1]}; }
		float Length(const FPoint& Of) { return std::sqrt(Of[0] * Of[0] + Of[1] * Of[1]); }
		float Radians(int32 Degrees) { return static_cast<float>(Degrees) * Pi / 180.0f; }

		/** How strongly he draws in what is so far from his mouth: the most near it, the least far from it. */
		float DrawnFrom(float Off)
		{
			constexpr float Nearby = 600.0f, FarOff = 1500.0f, Least = 0.5f, Most = 2.0f;
			if (FarOff < Off) { return Least; }
			return Off < Nearby ? Most : Most - std::clamp((Off - Nearby) / (FarOff - Nearby), Least, Most);
		}
	}

	/**
	 * Belial the dragon: he strikes with his fists, runs at her to grasp her, spits a great shot that breaks to stones, lets
	 * stones rain, and draws her and them into his mouth. Whom he has in his hand he squeezes, and flings away.
	 */
	class FClassicBelial final : public FClassicFoe
	{
	public:
		/** Where he is, for what he lets go: nowhere once he is gone. */
		struct FThere
		{
			const FClassicBelial* He = nullptr;
		};

		FClassicBelial(FClassicWorld& InWorld, const FClassicFlags& InFlags) : FClassicFoe(InWorld, InFlags, Belials[0]), There(std::make_shared<FThere>(this))
		{
			constexpr uint8 LayerBehindHer = 2;
			SetLayer(LayerBehindHer);
		}
		~FClassicBelial() override { There->He = nullptr; }

		bool IsDrawingIn() const { return bDrawsIn; }
		/** How much wilder he is for what is gone of his life, in quarters. */
		int32 Fury() const { return std::max(3 - Life() * 4 / MostLife(), 0); }
		FPoint Mouth() const { return {Side * 335.0f + Place[0], Place[1] - 109.0f}; }

	private:
		enum EPlan : uint8 { Rests = 0, StrikesWithFists = 3, RunsAtHer = 7, SpitsShot, LetsStonesRain, DrawsHerIn, HasHer, FallsDead = 13 };
		enum EShows : int16
		{
			Standing = 0x1D, Walking, Running, Grasping, BackingOff, TurnsRound, RaisesFists, FirstFist, BreathesIn = 0x28, DrawingIn, ShutsMouth,
			BeatsDown, FlingsDown, Spits, Dying, Shouting = 0x3F,
		};
		static constexpr FCameraShakeWave Tread{0.0f, 8.0f, 8.0f, 0.9f, 4};
		/** Where he lets her go: from over himself, or from before him. */
		static constexpr FPoint FromAbove{93.0f, -513.0f}, FromBefore{163.0f, -263.0f};

		bool Carry(uint8) override { return false; }
		void Do() override;
		void Choose() override;
		void Struck(FClassicCharacter* By) override { LoseLife(By, FallsDead); }
		void HasMet(FClassicCharacter& Whom) override
		{
			if ((State() == RunsAtHer || State() == DrawsHerIn) && &Whom == Her()) { bHasMetHer = true; }
		}

		void RestAwhile();
		void StrikeWithFists();
		void RunAtHer();
		void SpitShot();
		void LetStonesRain();
		void DrawHerIn();
		void SqueezeHer();
		void FallDead();

		void FallDown() { Fall(0.7f, 32.0f); }
		void StandStill() { Slow(1.0f); }
		/** He stands about, the shorter the wilder he is; true once he has. */
		bool HasStoodLong();
		/** He shouts, and beats the ground at it; true once he has. */
		bool HasShouted();
		bool HasStruck(int32 Fist);
		void BreathIn();

		void TreadAt(int32 Number, int32 Other) const
		{
			if (TrackKey() == Number || TrackKey() == Other) { ShakeView(Tread); }
		}
		void MarkFist();
		/** She is where his hand is, and it is looked at. */
		void TakeHerAlong();
		void FlingHer(const FPoint& From);

		std::shared_ptr<FThere> There;
		bool bGlows = false;
		bool bDrawsIn = false;
		bool bHasMetHer = false;
		bool bHolds = false;
		/** How fast his breath takes her along. */
		FPoint Pull{};
		/** Which row the last of his plans was of, and for how long he keeps to a mood: nothing comes of them but the numbers drawn. */
		int32 Mood = 1;
		int32 MoodLasts = 2;
	};

	namespace
	{
		/** The light of the wind that blows into his mouth, from one side of it. */
		class FBelialGlow final : public FClassicActor
		{
		public:
			FBelialGlow(FClassicWorld& InWorld, const FClassicBelial& InOf, bool bInLeft) : FClassicActor(InWorld), Of(InOf), bLeft(bInLeft)
			{
				constexpr int32 Blowing = 8;
				UseArt(World.FindArt(LightArt));
				SetAnimation(Blowing);
				Picture.Sprite.Flags |= SpriteFlags::StraightParts;
				bUnlit = bNoShadow = true;
				bOtherWay = bLeft;
				Fade = 0.0f;
				SetLayer(LayerOfLight);
			}

		private:
			void Act() override
			{
				constexpr float Share = 0.02f, Least = 40.0f, More = 215.0f, Whole = 255.0f;
				if (TruncateToInt32(Goal) != TruncateToInt32(Opacity))
				{
					Opacity += (Goal - Opacity) * Share;
					// With her near it goes past the whole, and begins anew from nothing.
					Fade = static_cast<float>(TruncateToInt32(Opacity) & 0xFF) / Whole;
				}
				Goal = 0.0f;
				if (World.Played == nullptr) { return; }
				Place[0] = World.Camera[0];
				const FPoint From = Of.Mouth(), &She = World.Played->Place;
				const bool bBlows = Of.IsDrawingIn() && (bLeft ? She[0] < From[0] : From[0] < She[0]);
				if (bBlows) { Goal = DrawnFrom(Length(WayFrom(From, She))) * More + Least; }
			}

			const FClassicBelial& Of;
			bool bLeft;
			float Opacity = 0.0f;
			float Goal = 0.0f;
		};

		/** Where his fist comes down, marked for a while. */
		class FBelialMark final : public FClassicActor
		{
		public:
			FBelialMark(FClassicWorld& InWorld, const FPoint& At) : FClassicActor(InWorld)
			{
				UseArt(World.FindArt(LightArt));
				Picture.Sprite.Flags |= SpriteFlags::StraightParts;
				bUnlit = bNoShadow = true;
				Fade = 0.0f;
				SetLayer(LayerOfLight);
				Place = At;
			}

		private:
			enum : uint8 { Comes, Stays, Goes, IsOver };
			static constexpr int32 Whole = 255;

			void Act() override
			{
				constexpr int32 Marking = 7, StaysFor = 0x4E, GoesIn = 0x1E, OverFor = 0x1F;
				ChangeAnimation(Marking);
				if (Part() == Comes)
				{
					if (0 < Left)
					{
						Opacity += (Whole - Opacity) / Left;
						--Left;
					}
					else
					{
						Opacity = Whole;
						Next();
					}
				}
				if (Part() == Stays && StaysFor <= Steps())
				{
					Left = GoesIn;
					Next();
				}
				if (Part() == Goes)
				{
					if (Left < 1) { Next(); }
					else
					{
						Opacity -= Opacity / Left;
						--Left;
					}
				}
				if (Part() == IsOver && OverFor <= Steps())
				{
					// It goes as one who was struck down does, for whom is drawn how often it may leave something.
					World.Random.Next();
					bGone = true;
				}
				Fade = static_cast<float>(Opacity) / static_cast<float>(Whole);
			}

			int32 Left = 0x14;
			int32 Opacity = 0;
		};

		/** A stone: it falls and lies, or goes into his mouth; struck, it flies back at him. */
		class FBelialStone final : public FClassicFoe
		{
		public:
			FBelialStone(FClassicWorld& InWorld, const FClassicFlags& InFlags, std::shared_ptr<const FClassicBelial::FThere> InThere, FClassicCharacter& By, int32 Looks)
				: FClassicFoe(InWorld, InFlags, Belials[2]), There(std::move(InThere)), Flying(FirstFlying + 2 * Looks)
			{
				GoOverTo(EClassicTeam::All);
				SetMeets(AnyBody, AnyBody);
				SetLayer(LayerOfLight);
				Owner = &By;
			}

			/** It turns as it flies, one way or the other. */
			void SpinByChance()
			{
				constexpr float Most = 30.0f;
				const float Way = (World.Shared.Next() & 1) != 0 ? 1.0f : -1.0f;
				Spin = ShareOf(World.Shared.Next()) * Most * Way * Degree;
			}
			/** It comes down on her from above the area, some steps later. */
			void RainAfter(int32 Steps)
			{
				SetState(Rains);
				Until = Steps;
			}

		private:
			enum EDoes : uint8 { IsThrown, Rains, IsDrawnIn, FliesBack, IsLetFall };
			static constexpr int32 FirstFlying = 0x31, CalmAfter = 0x14;

			static float ShareOf(uint32 Drawn) { return static_cast<float>(Drawn & 0x7FFF) / 32767.0f; }

			bool Carry(uint8) override { return false; }
			void Do() override
			{
				Stance.bPassesThrough = true;
				bNear = State() == IsThrown;
				switch (State())
				{
					case IsThrown: return Fly();
					case Rains: return Rain();
					case IsDrawnIn: return GoIn();
					case FliesBack: return FlyBack();
					default: return DropDown();
				}
			}
			void Struck(FClassicCharacter* By) override;

			void Fly();
			void Rain();
			void GoIn();
			void FlyBack();
			void DropDown();

			void Sound() { Sounds(0x24A); }
			void Lie()
			{
				constexpr float Slows = 0.4f;
				Stance.bHarmless = true;
				Slow(Slows);
				Play(Flying + 1);
			}
			/** Sprung up so fast it rolls over in the air; true once it is down again. */
			bool HasRebounded(float Up)
			{
				constexpr float Gravity = 0.4f, MostFall = 16.0f, Rolls = 0.2617994f;
				if (Begins())
				{
					SetDown(0.0f);
					Lift(-Up, Up);
				}
				Turn += Rolls;
				return Fall(Gravity, MostFall);
			}
			void LieAfterRebound()
			{
				constexpr float Gravity = 0.5f, MostFall = 16.0f;
				Fall(Gravity, MostFall);
				Turn = 0.0f;
				Lie();
			}
			/** While he draws in, what lies about goes to him. */
			void HearBreath()
			{
				constexpr float Most = 15.0f, AwayFromHim = -0.01745f;
				const FClassicBelial* He = There->He;
				if (He == nullptr) { return; }
				Stance.bHarmless = true;
				if (!He->IsDrawingIn()) { return; }
				Spin = ShareOf(World.Shared.Next()) * Most * He->Side * AwayFromHim;
				SetState(IsDrawnIn);
			}

			std::shared_ptr<const FClassicBelial::FThere> There;
			int32 Flying;
			float Spin = 0.0f;
		};

		/** His great shot: it bounds over the ground and lets stones go, and at last breaks to more of them. */
		class FBelialShot final : public FClassicFoe
		{
		public:
			FBelialShot(FClassicWorld& InWorld, const FClassicFlags& InFlags, std::shared_ptr<const FClassicBelial::FThere> InThere, FClassicCharacter& By)
				: FClassicFoe(InWorld, InFlags, Belials[1]), There(std::move(InThere))
			{
				constexpr uint8 LayerOfShots = 3;
				SetLayer(LayerOfShots);
				Owner = &By;
			}

		private:
			static constexpr int32 Looks = 7, BreaksTo = 10;

			bool Carry(uint8) override { return false; }
			void Do() override;
			void Struck(FClassicCharacter* By) override;

			void Sound(int32 Number, const FCameraShakeWave& Shakes)
			{
				Sounds(Number);
				ShakeView(Shakes);
			}
			FBelialStone& LetStoneGo(int32 Which, const FPoint& Goes)
			{
				auto& Made = static_cast<FBelialStone&>(World.Add(std::make_unique<FBelialStone>(World, Flags, There, *this, Which)));
				Made.Place = {Goes[0] + Place[0], Goes[1] + Place[1]};
				Made.Speed = Goes;
				Made.SpinByChance();
				return Made;
			}

			std::shared_ptr<const FClassicBelial::FThere> There;
		};

		void FBelialStone::Fly()
		{
			constexpr float Gravity = 0.7f, MostFall = 32.0f, Slows = 0.7f;
			enum : uint8 { IsAloft, Lies };
			if (Part() == IsAloft)
			{
				Play(Flying);
				StrikeWith(BlowOf(EBlow::Stone));
				// The game means it to rebound, but its speed is gone as it comes down: it only lies there.
				if (Fall(Gravity, MostFall))
				{
					Turn = Spin = 0.0f;
					Slow(Slows);
					Next();
				}
			}
			if (Part() == Lies)
			{
				Fall(Gravity, MostFall);
				Lie();
				GoOverTo(EClassicTeam::Foe);
			}
			HearBreath();
			Turn += Spin;
		}

		void FBelialStone::Rain()
		{
			enum : uint8 { Waits, Falls, Rebounds, Lies };
			constexpr float Gravity = 0.7f, AheadOfHer = 30.0f, Beside = -512.0f;
			const int32 Fury = There->He != nullptr ? There->He->Fury() : 0;
			if (Part() == Waits)
			{
				if (Begins())
				{
					GoOverTo(EClassicTeam::Foe);
					SetMeets(PlayersBody, FoesBody);
				}
				bHidden = true;
				if (Her() != nullptr) { Place[0] = static_cast<float>(Draw() & 0x3FF) + (Her()->Speed[0] * AheadOfHer + Her()->Place[0]) + Beside; }
				if (0 < Until)
				{
					--Until;
					return;
				}
				bHidden = false;
				Next();
			}
			if (Part() == Falls)
			{
				Turn += Spin;
				Play(Flying);
				StrikeWith(BlowOf(EBlow::Stone));
				if (bHit || Fall(Gravity, static_cast<float>(Fury * 22 / 3 + 10)))
				{
					Next();
					Sound();
					Calm = CalmAfter;
				}
			}
			if (Part() == Rebounds)
			{
				StrikeWith(BlowOf(EBlow::Stone));
				if (HasRebounded(static_cast<float>(Fury * 7 / 3 + 10))) { Next(); }
			}
			if (Part() == Lies)
			{
				LieAfterRebound();
				HearBreath();
			}
		}

		void FBelialStone::GoIn()
		{
			constexpr float Slowest = 4.0f, Faster = 5.0f, Share = 0.05f, StepsToHim = 3.0f;
			constexpr float SpringsBeyond = 250.0f, Gravity = 0.4f, MostFall = 4.0f, Heard = 2.0f;
			const FClassicBelial* He = There->He;
			if (He == nullptr)
			{
				bGone = true;
				return;
			}
			if (Begins())
			{
				GoOverTo(EClassicTeam::Foe);
				SetMeets(PlayersBody, FoesBody);
			}
			Play(Flying);
			Stance.bHarmless = false;
			StrikeWith(BlowOf(EBlow::StoneDrawn));
			const FPoint Way = WayFrom(Place, He->MarkedPoint().value_or(He->Mouth()));
			const float Off = Length(Way), Fast = DrawnFrom(Off) * Faster + Slowest;
			const float OfWay = NoLength <= Off ? Fast / Off : 0.0f;
			if (SpringsBeyond < Off)
			{
				const float Down = Speed[1];
				if (Fall(Gravity, MostFall))
				{
					if (Heard <= Down) { Sound(); }
					Speed[1] = static_cast<float>(-2 - (Draw() & 0xF));
				}
			}
			for (std::size_t Axis = 0; Axis < Speed.size(); ++Axis) { Speed[Axis] += (Way[Axis] * OfWay - Speed[Axis]) * Share; }
			if (Off <= Fast * StepsToHim) { bGone = true; }
			if (!He->IsDrawingIn()) { SetState(IsLetFall); }
			Turn += Spin;
		}

		void FBelialStone::FlyBack()
		{
			enum : uint8 { Flies, HasStruckHome };
			constexpr float Turns = 0.5235988f, Gravity = 0.4f, GravityAfter = 0.5f, MostFall = 10.0f;
			Turn += Turns;
			if (Part() == Flies)
			{
				StrikeWith(BlowOf(EBlow::StoneBack));
				if (Fall(Gravity, MostFall)) { bGone = true; }
				if (bHit)
				{
					Next();
					SetAcross(0.0f);
				}
			}
			if (Part() == HasStruckHome)
			{
				Stance.bUntouched = Stance.bHarmless = true;
				if (Fall(GravityAfter, MostFall)) { bGone = true; }
			}
		}

		void FBelialStone::DropDown()
		{
			enum : uint8 { Starts, Falls, Rebounds, Lies, Fades };
			constexpr float Gravity = 0.7f, MostFall = 10.0f, Up = 10.0f;
			constexpr int32 FadesIn = 0x1E;
			Stance.bHarmless = true;
			if (Part() == Starts) { Enter(Landed() ? Fades : Falls); }
			if (Part() == Falls)
			{
				Turn += Spin;
				Play(Flying);
				StrikeWith(BlowOf(EBlow::Stone));
				if (Fall(Gravity, MostFall)) { Next(); }
			}
			if (Part() == Rebounds && HasRebounded(Up)) { Next(); }
			if (Part() == Lies)
			{
				LieAfterRebound();
				if (AnimationOver()) { Next(); }
			}
			if (Part() == Fades)
			{
				if (Begins()) { SetTint({1.0f, 1.0f, 1.0f, 0.0f}, FadesIn); }
				if (FadesIn <= Steps()) { bGone = true; }
			}
		}

		void FBelialStone::Struck(FClassicCharacter* By)
		{
			constexpr float Aside = 10.0f, Up = 15.0f;
			if (By != nullptr)
			{
				FClassicActor::Rest();
				Speed[0] += By->Place[0] < Place[0] ? By->Speed[0] + Aside : By->Speed[0] - Aside;
				Lift(-Up, Up);
				Sound();
				Calm = CalmAfter;
				GoOverTo(By->WhoseSide());
			}
			SetState(FliesBack);
		}

		void FBelialShot::Do()
		{
			constexpr float Gravity = 0.3f, MostFall = 30.0f, Across = 4.0f, Up = -15.0f;
			constexpr int32 Flying = 0x30, Bounds = 0x248, Breaks = 0x244, LetsGo = 2;
			Play(Flying);
			StrikeWith(BlowOf(EBlow::Shot));
			Stance.bPassesThrough = true;
			if (!Fall(Gravity, MostFall)) { return; }
			SetAcross(Across);
			Speed[1] = Up;
			if (0 < --LifeLeft)
			{
				Sound(Bounds, LightQuake);
				for (int32 Index = 0; Index < LetsGo; ++Index)
				{
					constexpr float Thrown = 20.0f;
					const int32 Which = Draw() % Looks;
					const float Angle = Radians((Draw() & 7) * 60 / 7 + 60);
					LetStoneGo(Which, {Cosf(Angle) * Thrown, Sinf(Angle) * -Thrown});
				}
				return;
			}
			Sound(Breaks, Quake);
			bGone = true;
			for (int32 Index = 0; Index < BreaksTo; ++Index)
			{
				const float Angle = Radians(Index * 12 + 30);
				LetStoneGo(Index % Looks, {Cosf(Angle) * 10.0f + Speed[0], Sinf(Angle) * -25.0f});
			}
		}

		void FBelialShot::Struck(FClassicCharacter* By)
		{
			constexpr float Kept = 0.5f, Thrown = 10.0f;
			--LifeLeft;
			SetAcross(std::fabs(Speed[0]) * Kept);
			if (0 < LifeLeft || By == nullptr) { return; }
			// Broken by her, its stones are hers.
			for (int32 Index = 0; Index < BreaksTo; ++Index)
			{
				const float Angle = Radians(Index * 12 - 30);
				LetStoneGo(Index % Looks, {Cosf(Angle) * Thrown * By->Side, Sinf(Angle) * -Thrown}).GoOverTo(EClassicTeam::Player);
			}
			bGone = true;
		}
	}

	void FClassicBelial::Do()
	{
		Stance.bHeavy = true;
		bDrawsIn = false;
		if (!std::exchange(bGlows, true))
		{
			for (const bool bLeft : {true, false}) { World.AddTo(*this, std::make_unique<FBelialGlow>(World, *this, bLeft)); }
		}
		if (State() == FallsDead) { return FallDead(); }
		if (Her() == nullptr) { return; }
		switch (State())
		{
			case Rests: return RestAwhile();
			case StrikesWithFists: return StrikeWithFists();
			case RunsAtHer: return RunAtHer();
			case SpitsShot: return SpitShot();
			case LetsStonesRain: return LetStonesRain();
			case DrawsHerIn: return DrawHerIn();
			case HasHer: return SqueezeHer();
			default: return;
		}
	}

	void FClassicBelial::Choose()
	{
		constexpr float Nearby = 800.0f, NotFar = 1600.0f;
		const float Off = OffHer();
		const int32 Left = std::min(Life() * 4 / MostLife(), 3), From = Off < Nearby ? 0 : Off < NotFar ? 4 : 8;
		Mood = Left + From;
		const uint8 Plan = PlanOf(static_cast<std::size_t>(Mood), World.Luck.Next());
		SetState(Plan == StrikesWithFists && 0 < Her()->Ailment(EClassicAilment::Dizzy) ? static_cast<uint8>(DrawsHerIn) : Plan);
	}

	void FClassicBelial::RestAwhile()
	{
		enum : uint8 { Turns, Stays };
		constexpr int32 StaysFor = 0x5A;
		Stance.bHarmless = true;
		FallDown();
		AimsAtHer();
		StandStill();
		if (Part() == Turns && TurnsToGoal(TurnsRound)) { Next(); }
		if (Part() == Stays)
		{
			Play(Standing);
			if (StaysFor < Steps()) { Choose(); }
		}
		FlingHer(FromBefore);
	}

	void FClassicBelial::StrikeWithFists()
	{
		enum : uint8 { Turns, Raises, Strikes, Stays };
		constexpr int32 Fists = 4, ComesDown = 0x41;
		constexpr float Reach = 1200.0f;
		FallDown();
		AimsAtHer();
		StandStill();
		if (Part() == Turns)
		{
			Stance.bHarmless = true;
			if (TurnsToGoal(TurnsRound)) { Next(); }
		}
		if (Part() == Raises)
		{
			Play(RaisesFists);
			Stance.bHarmless = true;
			if (Steps() == ComesDown)
			{
				ShakeView(Quake);
				MarkFist();
			}
			if (AnimationOver()) { Next(); }
		}
		while (Part() == Strikes && HasStruck(FirstFist + Beat()))
		{
			const bool bGoesOn = OffHer() < Reach && Her()->Ailment(EClassicAilment::Dizzy) < 1;
			if (bGoesOn && Beat() + 1 < Fists) { EnterBeat(static_cast<uint8>(Beat() + 1)); }
			else { Next(); }
		}
		if (Part() == Stays && HasStoodLong()) { Choose(); }
	}

	bool FClassicBelial::HasStruck(int32 Which)
	{
		constexpr int32 StrikesFrom = 7, StrikesTo = 10;
		constexpr float Ahead = 30.0f;
		StrikeWith(BlowOf(EBlow::Fist));
		Play(Which);
		const int32 Shows = TrackKey(1);
		if (Shows < StrikesFrom || StrikesTo < Shows) { Stance.bHarmless = true; }
		if (KeyBegins(1))
		{
			ShakeView(Tread);
			Push(Ahead);
		}
		return AnimationOver();
	}

	void FClassicBelial::RunAtHer()
	{
		enum : uint8 { Turns, Announces, BacksOff, Stops, Runs, Halts, Grasps, Has, Missed };
		FallDown();
		AimsAtHer();
		if (Part() == Turns)
		{
			Stance.bHarmless = true;
			StandStill();
			if (TurnsToGoal(TurnsRound)) { Next(); }
		}
		if (Part() == Announces && HasShouted()) { Next(); }
		if (Part() == BacksOff)
		{
			Stance.bHarmless = true;
			Play(BackingOff);
			Push(-1.0f, 2.5f);
			TreadAt(1, 6);
			if (AnimationOver()) { Next(); }
		}
		if (Part() == Stops)
		{
			Stance.bHarmless = true;
			StandStill();
			Play(Standing);
			Next();
		}
		if (Part() == Runs)
		{
			constexpr float Nearby = 800.0f, Fastest = 20.0f, Slowest = 8.0f, Faster = 12.0f;
			StrikeWith(BlowOf(EBlow::Rush));
			Play(Running);
			const float Off = OffHer();
			const float Most = Nearby <= Off ? Fastest : Off * Faster / Nearby * static_cast<float>(Fury()) / 3.0f + Slowest;
			if (bHit) { SetAcross(std::fabs(Speed[0]) * 0.5f); }
			Push(1.0f, Most);
			TreadAt(2, 9);
			if ((Fury() * 0xB4 + 0xB4) >> 2 < Steps())
			{
				Slow(0.1f);
				Next();
			}
		}
		if (Part() == Halts)
		{
			constexpr int32 HaltsFor = 0x1E, SoundOfIt = 0x32;
			Stance.bHarmless = true;
			if (Begins())
			{
				Sounds(SoundOfIt);
				MarkFist();
			}
			Play(Standing);
			if (HaltsFor < Steps()) { Next(); }
		}
		if (Part() == Grasps)
		{
			constexpr int32 GraspsTo = 3;
			if (Begins()) { bHasMetHer = false; }
			Play(Grasping);
			StrikeWith(BlowOf(EBlow::Grasp));
			Slow(0.3f);
			if (GraspsTo < TrackKey()) { Stance.bHarmless = true; }
			if (bHasMetHer)
			{
				StrikeAtOnce(BlowOf(EBlow::Takes), *Her());
				Grip(*Her());
				bHolds = true;
				Enter(Has);
			}
			else if (AnimationOver())
			{
				MoodLasts = 0;
				Mood = (Draw() & 0x80) != 0 ? 3 : 1;
				Enter(Missed);
			}
		}
		if (Part() == Missed && HasStoodLong()) { Choose(); }
		if (Part() == Has)
		{
			Stance.bHarmless = true;
			StandStill();
			if (AnimationOver()) { SetState(HasHer); }
		}
	}

	void FClassicBelial::SpitShot()
	{
		enum : uint8 { Turns, Walks, Spitting, Stays };
		Stance.bHarmless = true;
		FallDown();
		if (Part() == Turns && TurnsToGoal(TurnsRound))
		{
			constexpr int32 StandsFor = 0x64;
			Play(Standing);
			StandStill();
			AimsAtHer();
			if (StandsFor < Steps()) { Next(); }
		}
		if (Part() == Walks)
		{
			constexpr int32 WalksFor = 0xB4;
			constexpr float Reach = 1800.0f;
			AimsAtHer();
			if (TurnsToGoal(TurnsRound))
			{
				Play(Walking);
				Push(2.0f, 4.0f);
			}
			if (IsWithin(Reach, 0.0f) || WalksFor < Steps()) { Next(); }
		}
		if (Part() == Spitting && Slow(0.3f))
		{
			constexpr int32 LetsGo = 0x85;
			Play(Spits);
			if (Steps() == LetsGo)
			{
				const float Fast = static_cast<float>(Fury() * 10) + 20.0f;
				auto Made = std::make_unique<FBelialShot>(World, Flags, There, *this);
				Made->ChooseFirst();
				Made->Place = {Side * 185.0f + Place[0], Place[1] - 322.0f};
				Made->Face(Side);
				Made->Speed = {Fast * 0.34202015f * Side, Fast * 0.9396926f};
				World.Add(std::move(Made));
			}
			if (AnimationOver()) { Next(); }
		}
		if (Part() == Stays && HasStoodLong()) { SetState(DrawsHerIn); }
	}

	void FClassicBelial::LetStonesRain()
	{
		enum : uint8 { Turns, Beats, Stays };
		Stance.bHarmless = true;
		FallDown();
		AimsAtHer();
		StandStill();
		if (Part() == Turns && TurnsToGoal(TurnsRound)) { Next(); }
		if (Part() == Beats)
		{
			constexpr int32 Beaten = 8, Looks = 7;
			constexpr float Apart = 100.0f, Above = -896.0f;
			Play(BeatsDown);
			if (KeyBegins(Beaten, 1))
			{
				const int32 Stones = static_cast<int32>(World.Shared.Next() % 5) + 0x14;
				for (int32 Index = 0; Index < Stones; ++Index)
				{
					auto Made = std::make_unique<FBelialStone>(World, Flags, There, *this, Index % Looks);
					// Two more are drawn for a place, which it then has otherwise.
					World.Shared.Next();
					World.Shared.Next();
					Made->Place = {static_cast<float>(Index) * Side * Apart + Place[0], Above};
					Made->SpinByChance();
					Made->RainAfter(static_cast<int32>(World.Shared.Next() & 7) * 0x3C + 0x78);
					World.Add(std::move(Made));
				}
			}
			if (AnimationOver()) { Next(); }
		}
		if (Part() == Stays && HasStoodLong()) { SetState(DrawsHerIn); }
	}

	void FClassicBelial::DrawHerIn()
	{
		enum : uint8 { Announces, Turns, Waits, Opens, Draws, Takes, Shuts, Stays };
		if (MoodLasts-- < 2)
		{
			switch (Mood)
			{
				case 0: Mood = 1; break;
				case 1:
				case 3:
					MoodLasts = (Draw() & 1) | 2;
					Mood = 2;
					break;
				case 2:
					MoodLasts = (Draw() & 1) + 1;
					Mood = 1;
					break;
				default: break;
			}
		}
		if (Beat() == Announces && HasShouted()) { EnterBeat(Turns); }
		if (Beat() == Turns)
		{
			StandStill();
			if (TurnsToGoal(TurnsRound)) { EnterBeat(Waits); }
		}
		if (Beat() == Waits)
		{
			Play(Standing);
			if (0xB4 - 0x3C * Fury() <= BeatSteps()) { EnterBeat(Opens); }
		}
		if (Beat() == Opens)
		{
			Stance.bHarmless = true;
			Pull = {};
			Play(BreathesIn);
			StrikeWith(BlowOf(EBlow::Opens));
			if (AnimationOver())
			{
				bHasMetHer = false;
				EnterBeat(Draws);
			}
		}
		if (Beat() == Draws)
		{
			constexpr int32 DrawsFor = 0x12C;
			BreathIn();
			if (DrawsFor < BeatSteps() && AnimationOver()) { EnterBeat(Shuts); }
			if (bHasMetHer && bHit)
			{
				Grip(*Her());
				bHolds = true;
				EnterBeat(Takes);
			}
		}
		if (Beat() == Takes)
		{
			Stance.bHarmless = true;
			TakeHerAlong();
			Play(ShutsMouth);
			if (AnimationOver()) { return SetState(HasHer); }
		}
		if (Beat() == Shuts)
		{
			Stance.bHarmless = true;
			Play(ShutsMouth);
			if (AnimationOver()) { EnterBeat(Stays); }
		}
		if (Beat() == Stays && HasStoodLong()) { Choose(); }
	}

	void FClassicBelial::BreathIn()
	{
		constexpr float Least = 3.0f, More = 4.0f;
		FClassicCharacter& She = *Her();
		She.Place[0] += Pull[0];
		if (She.IsOffGround()) { She.Place[1] += Pull[1]; }
		bDrawsIn = true;
		StrikeWith(BlowOf(EBlow::Takes));
		const FPoint Way = WayFrom(She.Place, Mouth());
		const float Most = DrawnFrom(Length(Way)) * More + Least;
		for (std::size_t Axis = 0; Axis < Pull.size(); ++Axis) { Pull[Axis] = std::clamp(Way[Axis] + Pull[Axis], -Most, Most); }
		if ((BeatSteps() & 1) == 0 && World.Fight != nullptr) { World.Fight->TrembleView(2); }
		Play(DrawingIn);
	}

	void FClassicBelial::SqueezeHer()
	{
		enum : uint8 { Squeezes, BeatsHerDown, FlingsHerOff, Follows, Stays };
		Stance.bPassesThrough = Stance.bHarmless = true;
		FallDown();
		StandStill();
		FClassicCharacter& She = *Her();
		const auto StrikesHer = [&](EBlow Which)
		{
			if (!She.bGone && !She.IsDead()) { StrikeGripped(BlowOf(Which), She); }
		};
		const auto Flings = [&](int32 With, int32 AtKey, const FPoint& From)
		{
			TakeHerAlong();
			Play(With);
			if (!KeyBegins(AtKey, 1)) { return; }
			StrikesHer(EBlow::Fling);
			FlingHer(From);
			Enter(Follows);
		};
		if (Part() == Squeezes)
		{
			constexpr int32 Every = 0x14, SqueezesFor = 0x5A;
			Play(Standing);
			if (Steps() % Every == 0) { StrikesHer(EBlow::Squeeze); }
			TakeHerAlong();
			if (SqueezesFor < Steps() || She.bGone) { Enter((World.Shared.Next() & 1) != 0 ? BeatsHerDown : FlingsHerOff); }
		}
		if (Part() == BeatsHerDown) { Flings(BeatsDown, 8, FromAbove); }
		if (Part() == FlingsHerOff) { Flings(FlingsDown, 0xB, FromBefore); }
		if (Part() == Follows && AnimationOver()) { Next(); }
		if (Part() == Stays)
		{
			constexpr int32 StaysFor = 0x5A;
			Play(Standing);
			if (StaysFor < Steps()) { Choose(); }
		}
	}

	void FClassicBelial::FallDead()
	{
		constexpr int32 HitsGround = 0x9A;
		if (Begins()) { FlingHer(FromBefore); }
		StandStill();
		if (AnimationSteps() == HitsGround) { ShakeView({0.0f, 8.0f, 8.0f, 0.9f, 0x1E}); }
		Play(Dying);
		if (AnimationOver()) { SetState(StaysDead); }
	}

	bool FClassicBelial::HasStoodLong()
	{
		Stance.bHarmless = true;
		Play(Standing);
		return 0x1A4 - 0x8C * Fury() < BeatSteps();
	}

	bool FClassicBelial::HasShouted()
	{
		constexpr int32 ComesDown = 0x41;
		Stance.bHarmless = true;
		if (BeatBegins()) { ShakeView({0.0f, 4.0f, 4.0f, 1.0f, 0x4A}); }
		StandStill();
		Play(Shouting);
		if (BeatSteps() == ComesDown) { MarkFist(); }
		if (!AnimationOver()) { return false; }
		if (TrackKey() == 0 || TrackKey() == 6) { ShakeView({0.0f, 8.0f, 8.0f, 0.95f, 0x3C}); }
		SetAcross(0.0f);
		return true;
	}

	void FClassicBelial::MarkFist()
	{
		constexpr float Ahead = 160.0f;
		World.AddTo(*this, std::make_unique<FBelialMark>(World, FPoint{Side * Ahead + Place[0], Place[1]}));
	}

	void FClassicBelial::TakeHerAlong()
	{
		constexpr float ShareOfWay = 0.05f;
		const std::optional<FPoint> Hand = MarkedPoint();
		if (!Hand) { return; }
		Her()->Place = *Hand;
		Her()->Speed = {};
		if (World.Fight != nullptr) { World.Fight->LookTo({.At = *Hand, .Share = ShareOfWay, .bOwnSize = true}); }
	}

	void FClassicBelial::FlingHer(const FPoint& From)
	{
		if (!std::exchange(bHolds, false) || Her() == nullptr) { return; }
		LetGo(*Her(), {Side * From[0] + Place[0], Place[1] + From[1]}, -Side);
	}

	std::unique_ptr<FClassicFoe> MakeClassicBelial(FClassicWorld& World, const FClassicFlags& Flags)
	{
		return std::make_unique<FClassicBelial>(World, Flags);
	}
}
