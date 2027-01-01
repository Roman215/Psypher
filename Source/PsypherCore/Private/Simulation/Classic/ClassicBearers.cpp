#include "Simulation/Classic/ClassicEventActors.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Data/ClassicCastData.h"
#include "Simulation/Math/LibraryMath.h"
#include "Simulation/Math/SingleFloat.h"

#include <algorithm>
#include <cmath>

namespace Psypher::Simulation
{
	namespace
	{
		constexpr float Pi = 3.1415927f;
		constexpr float Degree = 0.017453292f;
		constexpr int32 LightAnimation = 0x1B3;

		/** A colour's part as a key gives it, from 0 to 255. */
		float ColourPart(int32 Value) { return std::clamp(static_cast<float>(Value) / 255.0f, 0.0f, 1.0f); }

		void HideTrack(FSprite& Sprite, std::size_t Number, bool bHide)
		{
			if (Sprite.Tracks.size() <= Number) { return; }
			uint16& Flags = Sprite.Tracks[Number].Flags;
			Flags = static_cast<uint16>(bHide ? Flags | SpriteTrackFlags::Hidden : Flags & ~SpriteTrackFlags::Hidden);
		}

		/** Going round where it is, once or more in its animation. */
		struct FSway
		{
			float Angle = 0.0f;

			void Step(std::array<float, 2>& Place, float Turn, float Across, float Down)
			{
				const float WasAcross = Cosf(Angle * Degree), WasDown = Sinf(Angle * Degree);
				Angle = Turn + Angle;
				Place[0] = Cosf(Angle * Degree) * Across - WasAcross * Across + Place[0];
				Place[1] = Sinf(Angle * Degree) * Down - WasDown * Down + Place[1];
				if (Angle < -180.0f) { Angle = 180.0f; }
				else if (180.0f < Angle) { Angle = -180.0f; }
			}
		};

		int32 AnimationLength(const FClassicPicture& Picture) { return Picture.Sprite.SequenceDuration(Picture.Sprite.Animation); }

		/** A light or such held in a hand: on and off by a scene's keys, off when the scene is over. */
		struct FHeldLight
		{
			FClassicPicture Picture;
			bool bOn = false;
		};

		/** The light of a potion mixed, in the hand. */
		constexpr FClassicArtFiles MemoryArt{"ONMEMORY.MBP", "ONMEMORY.FTP"};
		constexpr FClassicArtFiles MercedesArt{"MERCEDES_EVENT01.MBP", "MERCEDES_EVENT01.FTP"};

		class FBlom final : public FClassicActor
		{
		public:
			using FClassicActor::FClassicActor;
			std::span<const FClassicCommand> Commands() const override { return All; }

		private:
			static constexpr FClassicCommand All[] = {{"FIRE_ON", 1, false, false}, {"FIRE_OFF", 2, false, false}};

			void Act() override
			{
				if (State() == 1 || State() == 2)
				{
					bFire = State() == 1;
					SetState(InScene);
				}
				for (std::size_t Number = 2; Number <= 5; ++Number) { HideTrack(Picture.Sprite, Number, !bFire); }
			}

			bool bFire = true;
		};

		class FBugbear final : public FClassicActor
		{
		public:
			FBugbear(FClassicWorld& InWorld, const FClassicArt& InArt) : FClassicActor(InWorld), Art(InArt) {}

		private:
			static constexpr int32 BreathKey = 23;

			void Act() override
			{
				// One in every step that key lasts.
				if (Animation() != 0 || TrackKey() != BreathKey) { return; }
				FClassicEffect& Breath = World.Effects.emplace_back();
				Breath.Of = this;
				Breath.Place = Place;
				Breath.bMirrored = Side < 0.0f;
				Breath.Picture.Use(Art);
				Breath.Picture.Set(3);
				Breath.Picture.Sprite.DisplayList = static_cast<int16>(Layer + 1);
			}

			FClassicArt Art;
		};

		class FDragon final : public FClassicActor
		{
		public:
			using FClassicActor::FClassicActor;
			std::span<const FClassicCommand> Commands() const override { return All; }

		private:
			static constexpr FClassicCommand All[] = {{"FLASH", 1, true, false}};

			void Act() override
			{
				if (State() != 1) { return; }
				Flash(6);
				SetState(InScene);
			}
		};

		class FEffectActor final : public FClassicActor
		{
		public:
			using FClassicActor::FClassicActor;
			std::span<const FClassicCommand> Commands() const override { return All; }

		private:
			static constexpr FClassicCommand All[] = {{"ALPHA_FADE", 1, false, false}};

			void Act() override
			{
				if (State() == 1)
				{
					SetTint({Tint()[0], Tint()[1], Tint()[2], ColourPart(Key.Integers[0])}, Key.Length);
					SetState(InScene);
				}
				if (!InStory() && Tint()[3] < 1.0f) { SetTint({Tint()[0], Tint()[1], Tint()[2], 1.0f}, 0); }
			}
		};

		class FWagner final : public FClassicActor
		{
		public:
			using FClassicActor::FClassicActor;
			std::span<const FClassicCommand> Commands() const override { return All; }

		private:
			static constexpr FClassicCommand All[] = {{"FADE", 1, true, false}};

			void Act() override
			{
				if (State() == 1)
				{
					SetTint({ColourPart(Key.Integers[0]), ColourPart(Key.Integers[1]), ColourPart(Key.Integers[2]),
						ColourPart(Key.Integers[3])}, Key.Length);
					SetState(InScene);
				}
				if (!InStory() && std::ranges::any_of(Tint(), [](float Share) { return Share < 1.0f; }))
				{
					SetTint({1.0f, 1.0f, 1.0f, 1.0f}, 0);
				}
			}
		};

		/** One that does nothing but sway in some of its animations. */
		class FSwayingActor final : public FClassicActor
		{
		public:
			struct FWay
			{
				int16 First;
				int16 Last;
				/** How often it goes round in its animation, and how far; as parts of its length when `bByLength`. */
				int32 Rounds;
				float Across;
				float Down;
				bool bByLength;
			};

			FSwayingActor(FClassicWorld& InWorld, const FWay& InWay) : FClassicActor(InWorld), Way(InWay) {}

		private:
			void Act() override
			{
				if (Animation() < Way.First || Way.Last < Animation())
				{
					Sway.Angle = 0.0f;
					return;
				}
				const int32 Length = AnimationLength(Picture);
				const float Round = 360.0f / static_cast<float>(Length / Way.Rounds) * Side;
				const float Whole = static_cast<float>(Length);
				Sway.Step(Place, Round, Way.bByLength ? Whole / Way.Across : Way.Across, Way.bByLength ? Whole / Way.Down : Way.Down);
			}

			FWay Way;
			FSway Sway;
		};

		class FFrogger final : public FClassicActor
		{
		public:
			explicit FFrogger(FClassicWorld& InWorld) : FClassicActor(InWorld) { Light.Picture.Use(InWorld.FindArt(MemoryArt)); }
			std::span<const FClassicCommand> Commands() const override { return All; }
			std::span<FClassicPicture* const> Over() override { return Shown; }

		private:
			static constexpr FClassicCommand All[] = {{"MAGICMIX_ON", 1, true, false}, {"MAGICMIX_OFF", 2, true, false}};

			void Act() override
			{
				if (State() == 1 || State() == 2)
				{
					Light.bOn = State() == 1;
					if (Light.bOn) { Light.Picture.Change(LightAnimation); }
					SetState(InScene);
				}
				Hand = MarkedPoint().value_or(Place);
				if (!InStory()) { Light.bOn = false; }
			}

			void Prepare(bool bHeld) override
			{
				ShowAlone(Light.Picture, Hand, false, bHeld);
				Light.Picture.bShown = Light.bOn;
			}

			FHeldLight Light;
			std::array<FClassicPicture*, 1> Shown{&Light.Picture};
			FPoint Hand{};
		};

		/** The arrow she shoots: it is at its goal when its time is over, and bursts there. */
		class FShotArrow final : public FClassicActor
		{
		public:
			using FClassicActor::FClassicActor;

			void Shoot(const FPoint& Goal, uint16 InTime)
			{
				const FPoint Way{Goal[0] - Place[0], Goal[1] - Place[1]};
				const float Angle = -Atan2f(-Way[1], Way[0]);
				Tilt = 0.0f < Side ? Angle : Angle - Pi;
				const float Far = std::sqrt(Way[0] * Way[0] + Way[1] * Way[1]);
				Speed = {Cosf(Angle) * Far / static_cast<float>(InTime), Sinf(Angle) * Far / static_cast<float>(InTime)};
				Time = InTime;
				ChangeAnimation(0x55);
			}

		private:
			void Act() override
			{
				if (Part() == 0)
				{
					if (Steps() <= Time) { return; }
					Next();
				}
				if (Begins())
				{
					ChangeAnimation(0x56);
					Stop();
				}
				if (AnimationOver()) { bGone = true; }
			}

			uint16 Time = 0;
		};

		class FMercedes final : public FClassicActor
		{
		public:
			explicit FMercedes(FClassicWorld& InWorld) : FClassicActor(InWorld), Art(InWorld.FindArt(MercedesArt))
			{
				Heat.Picture.Use(Art);
				Light.Picture.Use(InWorld.FindArt(MemoryArt));
			}
			std::span<const FClassicCommand> Commands() const override { return All; }
			std::span<FClassicPicture* const> Over() override { return Shown; }

		private:
			enum : uint8 { Shot = 1, HeatOn = 2, HeatOff = 3, LightOn = 4, LightOff = 5 };
			static constexpr FClassicCommand All[] = {{"SHOT", Shot, false, true}, {"HEAPON", HeatOn, true, false},
				{"HEAPOFF", HeatOff, true, false}, {"MAGICMIX_ON", LightOn, true, false}, {"MAGICMIX_OFF", LightOff, true, false}};

			void Act() override
			{
				switch (State())
				{
					case Shot: StepShot(); break;
					case HeatOn:
						Heat.Picture.Set(0x59);
						Heat.bOn = true;
						SetState(InScene);
						break;
					case HeatOff:
						Heat.bOn = false;
						SetState(InScene);
						break;
					case LightOn:
						Light.Picture.Change(LightAnimation);
						Light.bOn = true;
						SetState(InScene);
						break;
					case LightOff:
						Light.bOn = false;
						SetState(InScene);
						break;
					default: break;
				}
				Hand = MarkedPoint().value_or(Place);
				if (!InStory()) { Light.bOn = false; }
			}

			void StepShot()
			{
				if (Part() != 0) { return; }
				if (Begins())
				{
					SetAnimation(0x49);
					const FPoint From = MarkedPoint().value_or(FPoint{});
					FClassicEffect& Flare = World.Effects.emplace_back();
					Flare.Of = this;
					Flare.Place = From;
					Flare.bMirrored = !(Side < 0.0f);
					Flare.Picture.Use(Art);
					Flare.Picture.Set(0x57);
					Flare.Picture.Sprite.DisplayList = Layer;

					FShotArrow& Arrow = static_cast<FShotArrow&>(World.AddTo(*this, std::make_unique<FShotArrow>(World)));
					Arrow.UseArt(Art);
					Arrow.SetLayer(4);
					Arrow.bOtherWay = true;
					Arrow.Place = From;
					Arrow.Face(Side);
					Arrow.Shoot({Place[0] + Key.Values[2], Place[1] + Key.Values[3]}, Key.Length);
					Heat.bOn = false;
				}
				if (AnimationOver()) { Finish(0x35); }
			}

			void Prepare(bool bHeld) override
			{
				ShowAlone(Heat.Picture, Hand, true, bHeld);
				Heat.Picture.bShown = Heat.bOn;
				ShowAlone(Light.Picture, Hand, false, bHeld);
				Light.Picture.bShown = Light.bOn;
			}

			FClassicArt Art;
			FHeldLight Heat;
			FHeldLight Light;
			std::array<FClassicPicture*, 2> Shown{&Heat.Picture, &Light.Picture};
			FPoint Hand{};
		};

		/** The coin in a child's hand. */
		class FCoin final : public FClassicActor
		{
		public:
			using FClassicActor::FClassicActor;

			int32 Kind = 0;
			bool bOn = false;

		private:
			void Act() override
			{
				const std::optional<FPoint> Hand = bOn ? Parent->MarkedPoint() : std::nullopt;
				if (!Hand)
				{
					bHidden = true;
					return;
				}
				if (std::exchange(bHidden, false)) { SetAnimation(Kind); }
				Place = *Hand;
				Layer = Parent->Layer;
			}
		};

		class FCoinBearer final : public FClassicActor
		{
		public:
			using FClassicActor::FClassicActor;
			std::span<const FClassicCommand> Commands() const override { return All; }

		private:
			static constexpr FClassicCommand All[] = {{"COINON", 1, true, false}, {"COINOFF", 2, true, false}};

			void Act() override
			{
				if (State() == Idle) { ChangeAnimation(0); }
				else if (State() == 1)
				{
					if (Coin == nullptr)
					{
						Coin = static_cast<FCoin*>(&World.AddTo(*this, std::make_unique<FCoin>(World)));
						Coin->UseArt(World.FindArt(MemoryArt));
						Coin->bHidden = true;
					}
					const int32 Type = Key.Integers[0];
					Coin->Kind = 0x263 + (1 <= Type && Type <= 5 ? (Type - 1) * 3 : 0);
					Coin->bOn = true;
					SetState(InScene);
				}
				else if (State() == 2)
				{
					if (Coin != nullptr) { Coin->bOn = false; }
					SetState(InScene);
				}
			}

			/** Hers as long as she is there. */
			FCoin* Coin = nullptr;
		};

		class FSecondGwendolyn final : public FClassicActor
		{
		public:
			FSecondGwendolyn(FClassicWorld& InWorld, const FClassicArt& Art) : FClassicActor(InWorld) { Held.Use(Art); }
			std::span<FClassicPicture* const> Over() override { return Shown; }

		private:
			void ShowOver(bool bHeld) override
			{
				const bool bWas = std::exchange(bHolds, Animation() == 0x99);
				if (bHolds && !bWas) { Held.Set(0x9B); }
				const std::optional<FPoint> Hand = MarkedPoint();
				if (bHolds && Hand) { ShowWith(Held, Hand, bHeld); }
			}

			FClassicPicture Held;
			std::array<FClassicPicture*, 1> Shown{&Held};
			bool bHolds = false;
		};

		class FHindel final : public FClassicActor
		{
		public:
			FHindel(FClassicWorld& InWorld, const FClassicArt& Art) : FClassicActor(InWorld)
			{
				Mouth.Use(Art);
				Eyes.Use(Art);
			}
			std::span<const FClassicCommand> Commands() const override { return All; }
			std::span<FClassicPicture* const> Over() override { return Shown; }

		private:
			enum : uint8 { TalkOn = 1, TalkOff = 2, FirstLook = 3, LastLook = 6 };
			static constexpr FClassicCommand All[] = {{"TALK_START", TalkOn, true, false}, {"TALK_END", TalkOff, true, false},
				{"BLINK_OFF", 3, true, false}, {"BLINK", 4, true, false}, {"BLINK_CLOSE", 5, true, false}, {"BLINK_OPEN", 6, true, false}};
			static constexpr int32 None = -1;

			void Act() override
			{
				if (State() == TalkOn || State() == TalkOff)
				{
					bTalks = State() == TalkOn;
					SetState(InScene);
				}
				else if (FirstLook <= State() && State() <= LastLook)
				{
					Look = static_cast<uint8>(State() - FirstLook);
					SetState(InScene);
				}
				if (!InStory())
				{
					bTalks = false;
					Look = 0;
				}
				static constexpr int32 EyesAwake[] = {3, 4, 5, 6};
				static constexpr int32 EyesLying[] = {0xB, None, 0xD, 0xC};
				switch (Animation())
				{
					case 0:
						Mouth.Change(bTalks ? 2 : 1);
						Eyes.Change(EyesAwake[Look]);
						break;
					case 8:
						Mouth.Change(bTalks ? 0xA : 9);
						Eyes.Change(EyesLying[Look]);
						break;
					case 0x10:
						Mouth.Change(bTalks ? 0x12 : 0x11);
						Eyes.Change(None);
						break;
					default:
						Mouth.Change(None);
						Eyes.Change(None);
						Look = 0;
						break;
				}
			}

			void ShowOver(bool bHeld) override
			{
				if (Mouth.Sprite.Animation != None) { ShowWith(Mouth, {}, bHeld); }
				if (Eyes.Sprite.Animation != None) { ShowWith(Eyes, {}, bHeld); }
			}

			FClassicPicture Mouth;
			FClassicPicture Eyes;
			std::array<FClassicPicture*, 2> Shown{&Mouth, &Eyes};
			bool bTalks = false;
			/** How the eyes look: open, blinking, closing, opening. */
			uint8 Look = 0;
		};

		class FOdette final : public FClassicActor
		{
		public:
			FOdette(FClassicWorld& InWorld, const FClassicArt& Art) : FClassicActor(InWorld)
			{
				Throne.Use(Art);
				Throne.Set(5);
				Mouth.Use(Art);
				Mouth.Set(0x46);
			}
			std::span<const FClassicCommand> Commands() const override { return All; }
			std::span<FClassicPicture* const> Under() override { return Below; }
			std::span<FClassicPicture* const> Over() override { return Above; }

		private:
			enum : uint8 { TalkOn = 1, TalkOff = 2, Glow = 3 };
			static constexpr FClassicCommand All[] = {
				{"TALK_START", TalkOn, true, false}, {"TALK_END", TalkOff, true, false}, {"FLASH", Glow, true, false}};

			/** The closed mouth over each of her animations that has one; the talking one is the next. */
			static int32 ClosedMouth(int32 Body)
			{
				switch (Body)
				{
					case 0x45: return 0x46;
					case 0x4E: return 0x4F;
					case 0x53: return 0x54;
					case 0x58: return 0x59;
					case 0x5D: return 0x5E;
					case 0x62: return 0x63;
					case 0x67: return 0x68;
					case 0x6D: return 0x6E;
					case 0x72: return 0x73;
					default: return -1;
				}
			}

			void Act() override
			{
				if (!InStory()) { bTalks = false; }
				if (State() <= Glow)
				{
					if (State() == Idle) { ChangeAnimation(0x45); }
					else if (State() == TalkOn)
					{
						ChangeAnimation(FindAnimation(Key.Animation));
						bTalks = true;
					}
					else if (State() == TalkOff) { bTalks = false; }
					else { Flash(4); }
					SetState(InScene);
				}
				const int32 Closed = ClosedMouth(Animation());
				if (0 <= Closed) { Mouth.Change(bTalks ? Closed + 1 : Closed); }
				if (Animation() == 0x5D || Animation() == 0x62)
				{
					Mouth.Set(Mouth.Sprite.Animation, static_cast<float>(TruncateToInt32(Picture.Sprite.Time)));
				}
				bMouth = 0 <= Closed && Story != nullptr;
			}

			void ShowUnder(bool bHeld) override
			{
				const int16 Now = Animation();
				if ((0x42 <= Now && Now <= 0x44) || Now == 5 || Now == 0x65) { return; }
				ShowWith(Throne, {}, bHeld, true);
			}

			void ShowOver(bool bHeld) override
			{
				if (bMouth) { ShowWith(Mouth, {}, bHeld); }
			}

			FClassicPicture Throne;
			FClassicPicture Mouth;
			std::array<FClassicPicture*, 1> Below{&Throne};
			std::array<FClassicPicture*, 1> Above{&Mouth};
			bool bTalks = false;
			bool bMouth = false;
		};

		class FOnyx final : public FClassicActor
		{
		public:
			FOnyx(FClassicWorld& InWorld, const FClassicArt& Art, std::span<const std::array<int16, 2>> InPairs)
				: FClassicActor(InWorld), Pairs(InPairs)
			{
				Mouth.Use(Art);
			}
			std::span<const FClassicCommand> Commands() const override { return All; }
			std::span<FClassicPicture* const> Over() override { return Shown; }

		private:
			enum : uint8 { TalkOn = 1, TalkOff = 2, Walk = 3 };
			static constexpr FClassicCommand All[] = {
				{"TALK_START", TalkOn, true, false}, {"TALK_END", TalkOff, true, false}, {"MOVE_Z", Walk, false, true}};

			void Act() override
			{
				if (State() == Walk) { StepWalk(); }
				else if (State() == TalkOn || State() == TalkOff)
				{
					bTalks = State() == TalkOn;
					if (bTalks) { ChangeAnimation(FindAnimation(Key.Animation)); }
					SetState(InScene);
				}
				if (!InStory()) { bTalks = false; }
				if (!bTalks) { return; }
				for (const auto& [Body, Over] : Pairs)
				{
					if (Body != Animation()) { continue; }
					if (0 <= Over) { Mouth.Change(Over); }
					return;
				}
			}

			void StepWalk()
			{
				if (Part() == 0)
				{
					if (Begins())
					{
						SetAnimation(FindAnimation("MOVE_Z"));
						Speed[0] = 0.0f;
					}
					const int32 Now = TrackKey();
					const float Goal = Now < 1 ? 2.7f : Now == 2 ? 1.3f : 0.0f;
					const float Along = ComparedMagnitude(Speed[0]);
					Speed[0] = (Along + (Goal - Along) * 0.1f) * Side;
					if (!PastGoal()) { return; }
					if (!TakeAnimation(Key)) { ChangeAnimation(FindAnimation("IDLE_Z")); }
					Next();
				}
				if (Slow(0.1f)) { SetState(InScene); }
			}

			void Prepare(bool bHeld) override
			{
				ShowWith(Mouth, {}, bHeld);
				Mouth.bShown = bTalks && !bHidden;
			}

			std::span<const std::array<int16, 2>> Pairs;
			FClassicPicture Mouth;
			std::array<FClassicPicture*, 1> Shown{&Mouth};
			bool bTalks = false;
		};

		class FOswald final : public FClassicActor
		{
		public:
			FOswald(FClassicWorld& InWorld, const FClassicArt& Art) : FClassicActor(InWorld)
			{
				Trail.emplace();
				Trail->Colour = {255, 0, 0};
				Trail->Interval = 3;
				Aura.Use(Art);
			}
			std::span<const FClassicCommand> Commands() const override { return All; }
			std::span<FClassicPicture* const> Under() override { return Shown; }

		private:
			enum : uint8 { TrailOn = 1, TrailOff = 2, AuraOn = 3, AuraOff = 4 };
			static constexpr FClassicCommand All[] = {{"ZANZOUON", TrailOn, true, false}, {"ZANZOUOFF", TrailOff, true, false},
				{"AURAON", AuraOn, true, false}, {"AURAOFF", AuraOff, true, false}};

			void Act() override
			{
				if (TrailOn <= State() && State() <= AuraOff)
				{
					if (State() <= TrailOff) { bTrails = State() == TrailOn; }
					else
					{
						AuraGoal = State() == AuraOn ? 255 : 0;
						AuraSteps = Key.Length;
						if (State() == AuraOn) { Aura.Set(FindAnimation("AURA")); }
					}
					SetState(InScene);
				}
				if (AuraSteps < 1) { AuraNow = static_cast<uint8>(AuraGoal); }
				else
				{
					AuraNow = static_cast<uint8>((AuraGoal - AuraNow) / AuraSteps + AuraNow);
					--AuraSteps;
				}
			}

			void Prepare(bool) override
			{
				if (AuraNow == 0) { return; }
				SetAlpha(Aura, AuraNow);
				ShowAlone(Aura, Place, false, false);
			}

			void ShowOver(bool) override { Trail->Follow(bTrails, MarkedPoint(), Layer); }

			static void SetAlpha(FClassicPicture& Of, uint8 Alpha)
			{
				Of.Sprite.Colours[0].A = Of.Sprite.ColourTargets[0].A = Alpha;
			}

			FClassicPicture Aura;
			std::array<FClassicPicture*, 1> Shown{&Aura};
			bool bTrails = false;
			int32 AuraGoal = 0;
			int32 AuraSteps = 0;
			uint8 AuraNow = 0;
		};

		/** Where phozons go: nothing is seen of it. */
		class FPhozonWell final : public FClassicActor
		{
		public:
			explicit FPhozonWell(FClassicWorld& InWorld) : FClassicActor(InWorld) { bBody = false; }
			std::span<const FClassicCommand> Commands() const override { return All; }

		private:
			static constexpr FClassicCommand All[] = {{"ABSORB_ON", 1, false, false}, {"ABSORB_OFF", 2, false, false}};

			void Act() override
			{
				if (State() == 1 || State() == 2)
				{
					bOpen = State() == 1;
					SetState(InScene);
				}
				bOpen = bOpen && InStory();
				bDrawsPhozons = bOpen;
			}

			bool bOpen = false;
		};

		/** Two who talk in one picture: their mouths are its second and third tracks. */
		class FPookaPair final : public FClassicActor
		{
		public:
			using FClassicActor::FClassicActor;
			std::span<const FClassicCommand> Commands() const override { return All; }

		private:
			static constexpr FClassicCommand All[] = {{"TALK1_START", 1, true, false}, {"TALK1_END", 2, true, false},
				{"TALK2_START", 3, true, false}, {"TALK2_END", 4, true, false}};

			void Act() override
			{
				if (1 <= State() && State() <= 4)
				{
					bTalks[(State() - 1) / 2] = State() % 2 == 1;
					SetState(InScene);
				}
				if (Story == nullptr) { bTalks = {}; }
				// The animations, from this one on, that have a mouth to be hidden.
				const int32 From = Animation() - 0x12;
				const bool bHides = 0 <= From && From < 0xF && ((0x54A9u >> From) & 1) != 0;
				HideTrack(Picture.Sprite, 1, bHides && !bTalks[0]);
				HideTrack(Picture.Sprite, 2, bHides && !bTalks[1]);
			}

			std::array<bool, 2> bTalks{};
		};

		/** The bird that flies along with what is seen. */
		class FRobin final : public FClassicActor
		{
		public:
			FRobin(FClassicWorld& InWorld, const FClassicArt& Art) : FClassicActor(InWorld) { Light.Use(Art); }
			std::span<const FClassicCommand> Commands() const override { return All; }
			std::span<FClassicPicture* const> Under() override { return Shown; }

		private:
			enum : uint8 { Follows = 1, LightOn = 2, LightOff = 3 };
			static constexpr FClassicCommand All[] = {
				{"FOLLOWCAMERA", Follows, false, false}, {"BACKLIGHT_ON", LightOn, false, false}, {"BACKLIGHT_OFF", LightOff, false, false}};
			static constexpr float Ease = 0.0625f;

			void Act() override
			{
				if (State() == Follows) { StepFollow(); }
				else if (State() == LightOn || State() == LightOff)
				{
					bLight = State() == LightOn;
					if (bLight) { Light.Change(7); }
					SetState(InScene);
				}
				if (Story != nullptr) { return; }
				bLight = false;
				Off = Goal = Drift = Wish = {};
			}

			void StepFollow()
			{
				const int32 Time = Key.Length != 0 ? Key.Length : 1;
				if (Part() == 0)
				{
					if (Begins())
					{
						Goal = {Key.Values[2], Key.Values[3]};
						const float Share = 1.0f / static_cast<float>(Time);
						Wish = {(Goal[0] - Off[0]) * Share, (Goal[1] - Off[1]) * Share};
					}
					for (std::size_t I = 0; I < 2; ++I) { Drift[I] += (Wish[I] - Drift[I]) * Ease; }
					if (Time <= Steps()) { Next(); }
				}
				if (Part() == 1)
				{
					for (float& Along : Drift) { Along += (0.0f - Along) * Ease; }
				}
				for (std::size_t I = 0; I < 2; ++I) { Off[I] += Drift[I]; }
				const FPoint Rest{Goal[0] - Off[0], Goal[1] - Off[1]};
				if (std::sqrt(Rest[0] * Rest[0] + Rest[1] * Rest[1]) < std::sqrt(Drift[0] * Drift[0] + Drift[1] * Drift[1])) { Off = Goal; }
				Place = {Off[0] + World.Camera[0], Off[1] + World.Camera[1]};
			}

			void ShowUnder(bool) override
			{
				if (bLight) { ShowAlone(Light, Place, false, false); }
			}

			FClassicPicture Light;
			std::array<FClassicPicture*, 1> Shown{&Light};
			bool bLight = false;
			/** From the camera: where it is, where it goes; its speed there, and the one it nears. */
			FPoint Off{};
			FPoint Goal{};
			FPoint Drift{};
			FPoint Wish{};
		};

		/** A king held in another's hand. */
		class FValentineKing final : public FClassicActor
		{
		public:
			using FClassicActor::FClassicActor;
			std::span<const FClassicCommand> Commands() const override { return All; }

		private:
			static constexpr FClassicCommand All[] = {{"ANCHOR_ON", 1, false, false}, {"ANCHOR_OFF", 2, false, false}};

			void Act() override
			{
				if (State() == 1) { Holder = Key.Integers[0]; }
				else if (State() == 2) { Holder.reset(); }
				if (!InStory()) { Holder.reset(); }
				const FClassicActor* Of = Holder ? Story->TrackActor(*Holder) : nullptr;
				if (Of == nullptr) { return; }
				if (const std::optional<FPoint> Hand = Of->MarkedPoint()) { Place = *Hand; }
			}

			std::optional<int32> Holder;
		};

		class FVendor final : public FClassicActor
		{
		public:
			explicit FVendor(FClassicWorld& InWorld) : FClassicActor(InWorld) { Apple.Use(InWorld.FindArt(MemoryArt)); }
			std::span<const FClassicCommand> Commands() const override { return All; }
			std::span<FClassicPicture* const> Over() override { return Shown; }

		private:
			static constexpr FClassicCommand All[] = {{"NAPPLE_ON", 1, false, false}, {"NAPPLE_OFF", 2, false, false}};
			static constexpr int16 GivesCoin = 0x40;

			void Act() override
			{
				if (State() == 1 || State() == 2)
				{
					bHolds = State() == 1;
					SetState(InScene);
				}
				bHolds = bHolds && InStory();
				const std::optional<FPoint> Was = Hand;
				Hand = bHolds ? MarkedPoint() : std::nullopt;
				if (Hand && !Was) { Apple.Set(0xD3); }
				World.bGivesCoin = World.bGivesCoin || Animation() == GivesCoin;
			}

			void ShowOver(bool) override
			{
				// It keeps the look it has at first.
				if (Hand) { ShowAlone(Apple, *Hand, false, true); }
			}

			FClassicPicture Apple;
			std::array<FClassicPicture*, 1> Shown{&Apple};
			std::optional<FPoint> Hand;
			bool bHolds = false;
		};

		class FVulcan final : public FClassicActor
		{
		public:
			FVulcan(FClassicWorld& InWorld, const FClassicArt& Art) : FClassicActor(InWorld)
			{
				Mouth.Use(Art);
				Eyes.Use(Art);
			}
			std::span<const FClassicCommand> Commands() const override { return All; }
			std::span<FClassicPicture* const> Over() override { return Shown; }

		private:
			enum : uint8 { TalkOn = 1, TalkOff = 2 };
			/** Her animations: awake, turned, floating, and the one she talks in from its end on. */
			enum : int16 { Awake = 0, Turned = 7, Floating = 0xC, Rising = 0x2E };
			static constexpr FClassicCommand All[] = {{"TALK_START", TalkOn, true, false}, {"TALK_END", TalkOff, true, false}};

			void Act() override
			{
				if (State() == TalkOff)
				{
					bTalks = false;
					SetState(InScene);
				}
				else if (State() == TalkOn) { BeginTalk(); }
				if (Animation() == Floating)
				{
					Sway.Step(Place, 360.0f / static_cast<float>(AnimationLength(Picture)) * Side, 3.0f, 5.0f);
				}
				else { Sway.Angle = 0.0f; }

				bEyes = Animation() == Rising || Animation() == Floating;
				if (bEyes) { Eyes.Change(Animation() == Rising ? 0x2F : 0xE); }
				if (!InStory()) { bTalks = false; }
				bMouth = bTalks;
				switch (Animation())
				{
					case Awake: Mouth.Change(1); break;
					case Turned: Mouth.Change(8); break;
					case Floating: Mouth.Change(0xD); break;
					case Rising: Mouth.Change(0x30); break;
					default: bMouth = false; break;
				}
				Head = Place;
			}

			void BeginTalk()
			{
				if (Part() == 0)
				{
					const int32 Asked = FindAnimation(Key.Animation);
					ChangeAnimation(Asked);
					bTalks = Asked == Awake || Asked == Turned || Asked == Floating || Asked == Rising;
					if (Asked == Rising) { Next(); }
				}
				if (Part() == 1 && !AnimationOver()) { return; }
				SetState(InScene);
			}

			void Prepare(bool bHeld) override
			{
				ShowWith(Mouth, Head, bHeld);
				Mouth.bShown = bMouth;
				ShowWith(Eyes, Head, bHeld);
				Eyes.bShown = bEyes;
			}

			FClassicPicture Mouth;
			FClassicPicture Eyes;
			std::array<FClassicPicture*, 2> Shown{&Mouth, &Eyes};
			FSway Sway;
			/** Where she was when her step began. */
			FPoint Head{};
			bool bTalks = false;
			bool bMouth = false;
			bool bEyes = false;
		};

		/** Words on a black ground: its animation keys name the sheet they are from. */
		class FWordActor final : public FClassicActor
		{
		public:
			using FClassicActor::FClassicActor;

			bool TakeAnimation(const FSceneKey& From) override
			{
				if (From.Animation.empty()) { return false; }
				Sheet = From.Animation + ".TXT";
				return true;
			}
		};

		/** The word to press a button, over the scenes that show the game. */
		class FPressStart final : public FClassicActor
		{
		public:
			FPressStart(FClassicWorld& InWorld, const FClassicArt& Art) : FClassicActor(InWorld)
			{
				bNoShadow = true;
				UseArt(Art);
				SetAnimation(0);
				// Where its art has two words, the second has taken the first's place.
				HideTrack(Picture.Sprite, 0, 1 < Picture.Sprite.Tracks.size());
			}
		};
	}

	std::unique_ptr<FClassicActor> MakeClassicBearer(FClassicWorld& World, const FClassicCastEntry& Entry, const FClassicArt& Art,
		int32 Variant)
	{
		switch (Entry.Part)
		{
			case EClassicPart::Blom: return std::make_unique<FBlom>(World);
			case EClassicPart::Bugbear: return std::make_unique<FBugbear>(World, Art);
			case EClassicPart::CoinBearer: return std::make_unique<FCoinBearer>(World);
			case EClassicPart::Dragon: return std::make_unique<FDragon>(World);
			case EClassicPart::Effect: return std::make_unique<FEffectActor>(World);
			case EClassicPart::Elfaria: return std::make_unique<FSwayingActor>(World, FSwayingActor::FWay{0x1E, 0x1F, 1, 2.0f, 4.0f, false});
			case EClassicPart::Frogger: return std::make_unique<FFrogger>(World);
			case EClassicPart::GwendolynDress:
				return std::make_unique<FSwayingActor>(World, FSwayingActor::FWay{0x37, 0x37, 2, 2.0f, 3.0f, false});
			case EClassicPart::GwendolynSecond: return std::make_unique<FSecondGwendolyn>(World, Art);
			// Only the second variant has a face of its own.
			case EClassicPart::Hindel: return Variant != 0 ? std::make_unique<FHindel>(World, Art) : nullptr;
			case EClassicPart::Mercedes: return std::make_unique<FMercedes>(World);
			case EClassicPart::Odette: return std::make_unique<FOdette>(World, Art);
			case EClassicPart::Onyx:
			{
				std::span<const std::array<int16, 2>> Pairs = ClassicCastData::OnyxFirstTalk;
				if (Entry.Art.Animations == "ONYX_EVENT02.MBP") { Pairs = ClassicCastData::OnyxSecondTalk; }
				else if (Entry.Art.Animations == "ONYX_GW.MBP") { Pairs = ClassicCastData::OnyxDressedTalk; }
				return std::make_unique<FOnyx>(World, Art, Pairs);
			}
			case EClassicPart::Oswald: return std::make_unique<FOswald>(World, Art);
			case EClassicPart::PhozonWell: return std::make_unique<FPhozonWell>(World);
			case EClassicPart::PookaPair: return std::make_unique<FPookaPair>(World);
			case EClassicPart::PressStart: return std::make_unique<FPressStart>(World, Art);
			case EClassicPart::Robin: return std::make_unique<FRobin>(World, Art);
			case EClassicPart::ValentineKing: return std::make_unique<FValentineKing>(World);
			case EClassicPart::Vendor: return std::make_unique<FVendor>(World);
			case EClassicPart::Verdo:
				return std::make_unique<FSwayingActor>(World, FSwayingActor::FWay{0x4A, 0x4C, 1, 20.0f, 15.0f, true});
			case EClassicPart::Vulcan: return std::make_unique<FVulcan>(World, Art);
			case EClassicPart::Wagner: return std::make_unique<FWagner>(World);
			case EClassicPart::Word: return std::make_unique<FWordActor>(World);
			default: return nullptr;
		}
	}
}
