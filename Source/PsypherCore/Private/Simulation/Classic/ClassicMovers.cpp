#include "Simulation/Classic/ClassicEventActors.h"
#include "Simulation/Classic/ClassicFighter.h"
#include "Simulation/Classic/ClassicSwing.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Data/ClassicCastData.h"
#include "Simulation/Math/SingleFloat.h"

#include <algorithm>
#include <iterator>

namespace Psypher::Simulation
{
	namespace
	{
		constexpr float Gravity = 0.7f;
		constexpr float MostFall = 32.0f;

		float Number(int32 Value) { return static_cast<float>(Value); }

		/** An actor let go beside another, facing as it does. */
		template <typename TActor>
		TActor& PutBeside(FClassicWorld& World, FClassicActor& Of, const FClassicArt& Art, uint8 Above, float Ahead, float Down)
		{
			TActor& Actor = static_cast<TActor&>(World.AddTo(Of, std::make_unique<TActor>(World)));
			Actor.UseArt(Art);
			Actor.SetLayer(Above);
			Actor.Face(Of.Side);
			Actor.Place = {Of.Side * Ahead + Of.Place[0], Of.Place[1] + Down};
			return Actor;
		}

		/** The axe the berserker throws: it leaps from the ground, lower each time, until it stays down. */
		class FTomahawk final : public FClassicActor
		{
		public:
			using FClassicActor::FClassicActor;

		private:
			static constexpr uint16 LongestFlight = 299;

			void Act() override
			{
				const float Was = ComparedMagnitude(Speed[1]);
				if (Fall(0.8f, 100.0f))
				{
					const float Back = Was * 0.3f;
					if (1.0f <= Back) { Speed[1] = -Back; }
					else { bGone = true; }
				}
				if (LongestFlight < Steps()) { bGone = true; }
			}
		};

		class FBerserker final : public FClassicFighter
		{
		public:
			FBerserker(FClassicWorld& InWorld, const FClassicArt& InArt) : FClassicFighter(InWorld), Art(InArt) {}
			std::span<const FClassicCommand> Commands() const override { return All; }

		private:
			enum : uint8 { Walk = 1, Throw = 2, Glow = 5 };
			static constexpr FClassicCommand All[] = {
				{"MOVE", Walk, false, true}, {"ATK_TOMAHAWK", Throw, false, true}, {"FLASH", Glow, true, false}};
			static constexpr FClassicMotion Motion{0.5f, 10.0f, 0.2f};

			void Act() override
			{
				if (State() == Walk) { StepWalk(); }
				else if (State() == Throw) { StepThrow(); }
				else if (State() == Glow)
				{
					Flash(static_cast<uint8>(Key.Length));
					SetState(InScene);
				}
			}

			void StepWalk()
			{
				bGrips = true;
				if (Part() == 0)
				{
					if (Begins()) { SetAnimation(3); }
					const bool bAtLast = KeyBegins(13);
					if (PastGoal() && (bAtLast || KeyBegins(7)))
					{
						SetAnimation(bAtLast ? 4 : 5);
						Enter(1);
					}
					else { Stride(ClassicCastData::BerserkerWalk); }
				}
				if (Part() == 1 && AnimationOver()) { Finish(1); }
				MoveAs(Motion);
			}

			void StepThrow()
			{
				MoveAs(Motion);
				if (Begins()) { SetAnimation(0xE); }
				if (KeyBegins(10))
				{
					FTomahawk& Axe = PutBeside<FTomahawk>(World, *this, Art, 5, 215.0f, -157.0f);
					Axe.SetAnimation(0x1A);
					Axe.Speed = {(Number(Key.Integers[0]) + 1.0f) * Side, -18.0f};
				}
				if (AnimationOver()) { Finish(1); }
			}

			FClassicArt Art;
		};

		class FUnicornKnight final : public FClassicFighter
		{
		public:
			using FClassicFighter::FClassicFighter;
			std::span<const FClassicCommand> Commands() const override { return All; }

		private:
			enum : uint8 { Walk = 1, Fell = 3, Glow = 5 };
			static constexpr FClassicCommand All[] = {
				{"MOVE", Walk, false, true}, {"BLOWDOWN", Fell, false, true}, {"FLASH", Glow, true, false}};
			static constexpr FClassicMotion Motion{0.5f, 10.0f, 0.2f};
			static constexpr uint8 Lying = 5;

			void Act() override
			{
				if (State() == Walk) { StepWalk(); }
				else if (State() == Fell) { StepFall(); }
				else if (State() == Glow)
				{
					Flash(static_cast<uint8>(Key.Length));
					SetState(InScene);
				}
			}

			void StepWalk()
			{
				bGrips = true;
				if (Part() == 0)
				{
					if (Begins()) { SetAnimation(3); }
					const bool bAtLast = KeyBegins(13);
					if (PastGoal() && (bAtLast || KeyBegins(2)))
					{
						SetAnimation(bAtLast ? 5 : 4);
						Enter(1);
					}
					else { Stride(ClassicCastData::UnicornWalk); }
				}
				if (Part() == 1 && AnimationOver()) { Finish(2); }
				MoveAs(Motion);
			}

			void StepFall()
			{
				if (Part() == 0)
				{
					if (Begins())
					{
						Stop();
						Push(Number(Key.Integers[0]) * -2.0f);
						Lift(Number(Key.Integers[1]) * -2.0f);
					}
					Next();
				}
				if (Part() == 1)
				{
					if (Begins()) { SetAnimation(0x11); }
					else if (7 <= TrackKey() && bDown) { Next(); }
				}
				if (Part() == 2)
				{
					if (Begins()) { ChangeAnimation(0x12); }
					if (AnimationOver()) { Enter(Lying); }
				}
				if (Part() == Lying)
				{
					if (Begins())
					{
						Stop();
						ChangeAnimation(0x15);
					}
					if (AnimationOver())
					{
						ChangeAnimation(0x13);
						SetState(InScene);
					}
				}
				MoveAs(Motion);
			}
		};

		/** Thrown off its feet: up until its animation is over, down to the ground, then through the animations left. */
		class FThrownActor : public FClassicActor
		{
		public:
			std::span<const FClassicCommand> Commands() const override { return All; }

		protected:
			using FClassicActor::FClassicActor;
			static constexpr uint8 Thrown = 1;

			/** True once the last animation is over. */
			bool StepThrown(std::span<const int32> Animations, float Share, float Slowing)
			{
				Fall(Gravity, MostFall);
				if (Part() == 0)
				{
					if (Begins())
					{
						ChangeAnimation(Animations[0]);
						Push(Number(Key.Integers[0]) * -Share);
						Lift(Number(Key.Integers[1]) * -Share);
					}
					if (!AnimationOver()) { return false; }
					Next();
				}
				if (Part() == 1)
				{
					if (Begins()) { ChangeAnimation(Animations[1]); }
					if (!Landed()) { return false; }
					Next();
				}
				while (true)
				{
					Slow(Slowing);
					if (Begins()) { ChangeAnimation(Animations[Part()]); }
					if (!AnimationOver()) { return false; }
					if (Animations.size() <= Part() + std::size_t{1}) { return true; }
					Next();
				}
			}

		private:
			static constexpr FClassicCommand All[] = {{"BLOWDOWN", Thrown, false, true}};
		};

		class FCornelius final : public FThrownActor
		{
		public:
			using FThrownActor::FThrownActor;

		private:
			void Act() override
			{
				static constexpr int32 Animations[] = {0xEA, 0xEB, 0xEC, 0xED};
				if (State() == Thrown && StepThrown(Animations, 2.0f, 0.5f)) { SetState(InScene); }
			}
		};

		class FGoblin final : public FThrownActor
		{
		public:
			using FThrownActor::FThrownActor;

		private:
			void Act() override
			{
				static constexpr int32 Animations[] = {0xE, 0xF, 0x10, 0x11, 0x15};
				if (State() != Thrown || !StepThrown(Animations, 1.0f, 0.2f)) { return; }
				Finish(0x16);
				Stop();
			}
		};

		class FGwendolyn final : public FThrownActor
		{
		public:
			using FThrownActor::FThrownActor;

		private:
			void Act() override
			{
				if (State() != Thrown) { return; }
				const int32 Animations[] = {FindAnimation("BLOWDOWN_1"), FindAnimation("BLOWDOWN_2"), FindAnimation("BLOWDOWN_3"),
					FindAnimation("BLOWDOWN_4")};
				// Already in the first one, she begins it anew.
				if (Part() == 0 && Steps() == 0) { SetAnimation(Animations[0]); }
				if (StepThrown(Animations, 2.0f, 0.3f)) { SetState(InScene); }
			}
		};

		/** The dwarf's bomb: it falls, and lies where it came down. */
		class FBomb final : public FClassicActor
		{
		public:
			using FClassicActor::FClassicActor;

		private:
			static constexpr uint8 Lying = 1;

			void Act() override
			{
				bNear = State() == Idle;
				const bool bFirst = Begins();
				if (State() == Lying)
				{
					if (bFirst) { SetAcross(0.0f); }
					Fall(Gravity, MostFall);
				}
				else if (State() == Idle && !bFirst && Fall(Gravity, MostFall))
				{
					SetAcross(ComparedMagnitude(Speed[0]) * 0.5f);
					SetState(Lying);
				}
			}
		};

		class FDwarf final : public FClassicActor
		{
		public:
			FDwarf(FClassicWorld& InWorld, const FClassicArt& InArt) : FClassicActor(InWorld), Art(InArt) {}
			std::span<const FClassicCommand> Commands() const override { return All; }

		private:
			static constexpr uint8 Thrown = 2;
			static constexpr FClassicCommand All[] = {{"BLOWDOWN", Thrown, false, true}};
			static constexpr uint16 LetsGoAt = 6;
			static constexpr uint16 LongestRoll = 0x3D;

			void Act() override
			{
				if (State() != Thrown) { return; }
				if (Part() == 0)
				{
					if (Begins())
					{
						Push(Number(-Key.Integers[0]), 7.0f);
						Lift(-10.0f - Number(Key.Integers[1] * 2), 23.0f);
						ChangeAnimation(0x29);
					}
					else if (Fall(Gravity, MostFall)) { Enter(2); }
					if (Steps() == LetsGoAt) { DropBomb(); }
					if (AnimationOver()) { Enter(1); }
				}
				if (Part() == 1)
				{
					ChangeAnimation(0x2A);
					if (Fall(Gravity, MostFall)) { Next(); }
				}
				if (Part() == 2)
				{
					Slow(0.1f);
					if (Begins()) { ChangeAnimation(0x2B); }
					else
					{
						Fall(Gravity, MostFall);
						if (AnimationOver()) { Next(); }
					}
				}
				if (Part() == 3)
				{
					Slow(0.2f);
					if (Begins()) { ChangeAnimation(0x2C); }
					if (Fall(Gravity, MostFall) && LongestRoll <= Steps()) { SetState(InScene); }
				}
			}

			void DropBomb()
			{
				FClassicActor& Bomb = World.Add(std::make_unique<FBomb>(World));
				Bomb.Story = Story;
				Bomb.UseArt(Art);
				Bomb.ChangeAnimation(0x2F);
				Bomb.SetLayer(6);
				Bomb.Face(Side);
				Bomb.Place = {Side * 32.0f + Place[0], Place[1] - 47.0f};
			}

			FClassicArt Art;
		};

		/** What comes off the egg: it goes before the egg as it rolls, until the egg lies still. */
		class FEggShell final : public FClassicFighter
		{
		public:
			using FClassicFighter::FClassicFighter;

			bool bRolls = true;

		private:
			static constexpr int16 Animations[] = {0, 0x11, 0x11, 0x14};
			static constexpr uint16 Ahead = 0x2E;

			void Act() override
			{
				if (!bRolls)
				{
					bGone = true;
					return;
				}
				if (Part() == 0)
				{
					Face(Parent->Side);
					Place = {Parent->Place[0], Parent->Place[1] - 200.0f};
					Stop();
					SetLayer(3);
					Next();
				}
				if (Part() < 4) { Blown(Animations); }
				const float From = Age < Ahead ? (Number(Age) * 2.7777777f - 45.0f) * Side : Side * 80.0f;
				Place[0] = Parent->Place[0] + From;
				Speed[0] = 0.0f;
				MoveAs({0.8f, 25.0f, 0.0f});
				++Age;
			}

			uint16 Age = 0;
		};

		class FEgg final : public FClassicFighter
		{
		public:
			FEgg(FClassicWorld& InWorld, const FClassicArt& InArt) : FClassicFighter(InWorld), Art(InArt) {}
			std::span<const FClassicCommand> Commands() const override { return All; }

		private:
			static constexpr uint8 Thrown = 1;
			static constexpr uint8 Lying = 4;
			static constexpr FClassicCommand All[] = {{"BLOWDOWN", Thrown, false, true}};
			static constexpr int16 Animations[] = {0, 0x10, 0x10, 0x15};

			void Act() override
			{
				if (State() != Thrown) { return; }
				bThrown = true;
				if (Part() == 0)
				{
					Push(Number(Key.Integers[0]) * -2.0f);
					Lift(Number(Key.Integers[1]) * -2.0f);
					Next();
					FEggShell& Broken = PutBeside<FEggShell>(World, *this, Art, 4, 0.0f, 0.0f);
					Broken.bNoShadow = true;
					Shell = &Broken;
				}
				if (Part() < Lying && Blown(Animations))
				{
					if (Shell != nullptr) { std::exchange(Shell, nullptr)->bRolls = false; }
					SetAnimation(0x3D);
					Enter(Lying);
				}
				MoveAs({0.4f, 15.0f, 0.2f});
			}

			FClassicArt Art;
			/** It stays until the egg tells it that it lies. */
			FEggShell* Shell = nullptr;
		};

		class FElfKnight final : public FClassicFighter
		{
		public:
			using FClassicFighter::FClassicFighter;
			std::span<const FClassicCommand> Commands() const override { return All; }

		private:
			static constexpr FClassicCommand All[] = {
				{"BLOWDOWN_A", 3, false, true}, {"BLOWDOWN_B", 4, false, true}, {"SP_DOWN_A", 5, false, true},
				{"SP_DOWN_B", 6, false, true}, {"SP_DOWN_C", 7, false, true}};
			static constexpr int16 FirstThrow[] = {0x10, 0x11, 0x11};
			static constexpr int16 SecondThrow[] = {0x10, 0x15, 0x15, 0x17};

			void Act() override
			{
				switch (State())
				{
					case 3: StepBlow(FirstThrow, 0x13); break;
					case 4: StepBlow(SecondThrow, 0x17); break;
					case 5: StepDown(0x19, ClassicCastData::ElfDownFirst, 0x17); break;
					case 6: StepDown(0x1A, ClassicCastData::ElfDownSecond, 0x13); break;
					case 7: StepDown(0x1B, ClassicCastData::ElfDownThird, 0x1C); break;
					default: break;
				}
			}

			void StepBlow(std::span<const int16> Animations, int32 End)
			{
				if (Blown(Animations))
				{
					SetAnimation(End);
					Next();
				}
				else
				{
					if (Part() == 1 && Begins())
					{
						Push(Number(Key.Integers[0] + 1) * -2.0f);
						Lift(Number(Key.Integers[1] + 1) * -2.0f);
					}
					bThrown = Part() == 1 || Part() == 2;
				}
				MoveAs({0.5f, 20.0f, 0.2f});
			}

			void StepDown(int32 Index, std::span<const FClassicStride> Table, int32 End)
			{
				if (Part() != 0) { return; }
				if (Begins()) { ChangeAnimation(Index); }
				if (!AnimationOver())
				{
					Stride(Table);
					return;
				}
				SetAnimation(End);
				Next();
			}
		};

		class FGeist final : public FClassicFighter
		{
		public:
			using FClassicFighter::FClassicFighter;
			std::span<const FClassicCommand> Commands() const override { return All; }

		private:
			static constexpr uint8 Walk = 1;
			static constexpr FClassicCommand All[] = {{"MOVE", Walk, false, false}};

			void Act() override
			{
				if (State() != Walk) { return; }
				if (Part() == 0)
				{
					if (Begins()) { SetAnimation(7); }
					if ((KeyBegins(0xB) || KeyBegins(0x13)) && PastGoal()) { Next(); }
					Stride(ClassicCastData::GeistWalk);
				}
				if (Part() == 1)
				{
					if (Begins()) { SetAnimation(5); }
					else if (AnimationOver()) { Finish(0); }
				}
				MoveAs({1.0f, 999.0f, 0.75f});
			}
		};

		class FOrdyne final : public FClassicFighter
		{
		public:
			using FClassicFighter::FClassicFighter;
			std::span<const FClassicCommand> Commands() const override { return All; }

		private:
			static constexpr uint8 Walk = 1;
			static constexpr FClassicCommand All[] = {{"MOVE", Walk, false, true}};

			void Act() override
			{
				if (State() != Walk) { return; }
				bGrips = true;
				if (Begins()) { SetAnimation(FindAnimation("MOVE")); }
				Stride(ClassicCastData::OrdyneWalk);
				if (PastGoal())
				{
					const int32 Kept = TrackKey();
					ChangeAnimation(FindAnimation("MOVE_END"));
					Picture.Sprite.RestoreTrackKey(Kept);
					SetState(InScene);
				}
				MoveAs({0.3f, 10.0f, 1.0f});
			}
		};

		class FGalon final : public FClassicActor
		{
		public:
			using FClassicActor::FClassicActor;
			std::span<const FClassicCommand> Commands() const override { return All; }

		private:
			static constexpr uint8 Walk = 1;
			static constexpr FClassicCommand All[] = {{"MOVE", Walk, false, true}};
			/** How far each key of its walk takes it, and the one at which the walk can end. */
			static constexpr uint8 Distances[] = {20, 35, 15, 2, 3, 25, 35, 15, 2, 3, 35};
			static constexpr int32 LastKey = 9;

			void Act() override
			{
				if (State() != Walk) { return; }
				Fall(Gravity, MostFall);
				if (Part() == 0)
				{
					if (Begins())
					{
						SetAnimation(0x11);
						From = Place[0];
						Along = 0.0f;
					}
					StepDistance();
					if (TrackKey() == LastKey && PastGoal()) { Next(); }
				}
				if (Part() == 1)
				{
					if (Begins()) { SetAnimation(0x12); }
					if (AnimationOver()) { Finish(8); }
				}
			}

			void StepDistance()
			{
				const int32 Now = TrackKey();
				if (Now < 0 || static_cast<int32>(std::size(Distances)) <= Now) { return; }
				if ((Picture.Sprite.Flags & SpriteFlags::KeyEnded) != 0)
				{
					Place[0] = From + Along;
					From = Place[0];
					Along = Number(Distances[Now]) * Side;
				}
				const int32 Length = Picture.Sprite.Tracks.front().Duration;
				const int32 Gone = Length - Picture.Sprite.Tracks.front().Remaining / 1000;
				Place[0] = Number(Gone / 3 * 3) / Number(Length) * Along + From;
			}

			/** Where the key began, and how far it goes. */
			float From = 0.0f;
			float Along = 0.0f;
		};

		/** The elf hunter's own flight, as an arrow's. */
		class FElfHunter final : public FClassicActor
		{
		public:
			using FClassicActor::FClassicActor;
			std::span<const FClassicCommand> Commands() const override { return All; }

		private:
			static constexpr uint8 Flies = 1;
			static constexpr FClassicCommand All[] = {{"ARROW", Flies, false, true}};

			void Act() override
			{
				if (State() != Flies || Part() != 0) { return; }
				if (Begins())
				{
					SetAcross(Number(Key.Integers[0]));
					SetDown(Number(Key.Integers[1]));
				}
				AddForward(-0.1f);
				const bool bHits = Fall(0.2f, MostFall);
				if (Speed[1] != 0.0f) { TurnToFlight(); }
				if (bHits)
				{
					Stop();
					Next();
				}
			}
		};

		class FValkyrie final : public FClassicFighter
		{
		public:
			using FClassicFighter::FClassicFighter;
			std::span<const FClassicCommand> Commands() const override { return All; }

		private:
			static constexpr FClassicCommand All[] = {
				{"ATK_A1", 1, false, true}, {"ATK_A2", 2, false, true}, {"ATK_B1", 3, false, true}, {"ATK_B2", 4, false, true},
				{"KNOCKBACK_A", 5, false, true}, {"KNOCKBACK_B", 6, false, true}, {"BLOWDOWN_A1", 7, false, true},
				{"BLOWDOWN_A2", 8, false, true}, {"BLOWDOWN_B1", 9, false, true}, {"BLOWDOWN_B2", 10, false, true},
				{"DOWN_A1", 11, false, true}, {"DOWN_A2", 12, false, true}, {"DOWN_B", 13, false, true}, {"DOWN_C", 14, false, true}};
			static constexpr FClassicMotion Motion{0.2f, 10.0f, 0.3f};

			void Act() override
			{
				switch (State())
				{
					case 1: StepAttack(8, 2, 3, 0); break;
					case 2: StepAttack(9, 2, 3, 4); break;
					case 3: StepAttack(0xB, 3, 5, 0); break;
					case 4: StepAttack(0xA, 3, 5, 4); break;
					case 5: StepKnock(0x29); break;
					case 6: StepKnock(0x2A); break;
					case 7: StepBlow(0x2C, 0x2D, 0x2E); break;
					case 8: StepBlow(0x2C, 0x31, 0x32); break;
					case 9: StepBlow(0x35, 0x36, 0x37); break;
					case 10: StepBlow(0x35, 0x39, 0x3A); break;
					case 11: StepDown(0x3B, ClassicCastData::ValkyrieDownFirst, 0x37); break;
					case 12: StepDown(0x3C, ClassicCastData::ValkyrieDownSecond, 0x3A); break;
					case 13: StepDown(0x3D, ClassicCastData::ValkyrieDownThird, 0x32); break;
					case 14: StepDown(0x3E, ClassicCastData::ValkyrieDownFourth, 0x3A); break;
					default: break;
				}
			}

			void StepAttack(int32 Index, int32 FirstKey, int32 LastKey, int32 End)
			{
				if (Begins()) { SetAnimation(Index); }
				const int32 Now = TrackKey();
				if (FirstKey <= Now && Now <= LastKey) { Push(Number(Key.Integers[0]) * 0.2f, 8.0f); }
				if (AnimationOver())
				{
					SetAnimation(End);
					SetState(InScene);
				}
				MoveAs(Motion);
			}

			void StepKnock(int32 Index)
			{
				if (Begins())
				{
					SetAnimation(Index);
					Push(Number(-Key.Integers[0]));
				}
				else if (AnimationOver()) { Finish(0); }
				MoveAs(Motion);
			}

			void StepBlow(int32 Falling, int32 Fallen, int32 Still)
			{
				if (Part() == 0)
				{
					if (Begins())
					{
						SetAnimation(0x2B);
						Push(Number(-Key.Integers[0]));
						Lift(Number(-Key.Integers[1]));
					}
					if (AnimationOver())
					{
						SetAnimation(Falling);
						Next();
					}
					bThrown = true;
				}
				if (Part() == 1)
				{
					if (Landed())
					{
						SetAnimation(Fallen);
						Next();
					}
					bThrown = true;
				}
				if (Part() == 2 && AnimationOver())
				{
					SetAnimation(Still);
					Next();
				}
				if (Part() == 3 && AnimationOver()) { SetState(InScene); }
				MoveAs(Motion);
			}

			void StepDown(int32 Index, std::span<const FClassicStride> Table, int32 End)
			{
				if (Part() == 0)
				{
					if (Begins()) { SetAnimation(Index); }
					Stride(Table);
					if (!AnimationOver()) { return; }
					SetAnimation(End);
					Next();
				}
				if (AnimationOver()) { SetState(InScene); }
			}
		};

		class FOswaldWalk final : public FClassicActor
		{
		public:
			using FClassicActor::FClassicActor;
			std::span<const FClassicCommand> Commands() const override { return All; }

		private:
			static constexpr FClassicCommand All[] = {{"MOVE1", 1, false, true}, {"MOVE2", 2, false, true},
				{"MOVE1TALK", 3, false, true}, {"MOVE2TALK", 4, false, true}, {"MOVEBACK", 5, false, true}};
			/** From this key on he comes to the walk's last speed. */
			static constexpr int32 SlowsAt = 5;

			/** A walk: its three animations, and the speeds it nears as he sets out, goes and comes to its end. */
			struct FWalk
			{
				int32 SetsOut;
				int32 Goes;
				int32 Stops;
				float First;
				float Full;
				float Last;
				float Slowness;
				float Way;
				/** The keys before this one still go at the first speed. */
				int32 FirstKeys;
			};

			void Act() override
			{
				switch (State())
				{
					case 1: StepWalk({0x42, 0x43, 0x48, 1.2f, 2.7f, 1.2f, 8.0f, 1.0f, 0}); break;
					case 2: StepWalk({0x45, 0x46, 0x48, 1.4f, 2.8f, 1.4f, 8.0f, 1.0f, 1}); break;
					case 3: StepWalk({0x42, 0x44, 0x48, 1.2f, 2.7f, 1.2f, 8.0f, 1.0f, 0}); break;
					case 4: StepWalk({0x45, 0x47, 0x48, 1.4f, 2.8f, 1.4f, 8.0f, 1.0f, 1}); break;
					case 5: StepWalk({0x49, 0x4A, 0x4B, 2.0f, 2.0f, 1.0f, 12.0f, -1.0f, 0}); break;
					default: break;
				}
			}

			void StepWalk(const FWalk& Walk)
			{
				const auto Near = [&](float Goal)
				{
					AddForward((Goal - ComparedMagnitude(Speed[0])) * Walk.Way / Walk.Slowness);
				};
				if (Part() == 0)
				{
					if (Begins())
					{
						ChangeAnimation(Walk.SetsOut);
						Stop();
					}
					Near(Walk.First);
					if (!AnimationOver()) { return; }
					Next();
				}
				if (Part() == 1)
				{
					if (Begins()) { ChangeAnimation(Walk.Goes); }
					const int32 Now = TrackKey();
					Near(SlowsAt <= Now ? Walk.Last : Now < Walk.FirstKeys ? Walk.First : Walk.Full);
					if (Steps() <= Key.Length) { return; }
					Next();
				}
				if (Begins()) { ChangeAnimation(Walk.Stops); }
				Near(0.0f);
				if (!AnimationOver()) { return; }
				Finish(1);
				Stop();
			}
		};

		class FVelvet final : public FClassicActor
		{
		public:
			FVelvet(FClassicWorld& InWorld, const FClassicArt& InArt) : FClassicActor(InWorld) { Chain.Picture.Use(InArt); }
			std::span<const FClassicCommand> Commands() const override { return All; }
			std::span<FClassicPicture* const> Over() override { return Shown; }

		private:
			enum : uint8 { Jump = Idle, Swing = 1 };
			static constexpr FClassicCommand All[] = {{"JUMP", Jump, false, true}, {"TARZAN_JUMP", Swing, false, true}};

			void Act() override
			{
				if (State() == Jump) { StepJump(); }
				else if (State() == Swing) { StepSwing(); }
			}

			void Leap(std::string_view Called, float Ahead, float Up)
			{
				ChangeAnimation(FindAnimation(Called));
				Push(Ahead);
				Lift(-Up);
			}

			void StepJump()
			{
				const bool bLands = Fall(Gravity, MostFall);
				if (Part() == 0)
				{
					if (Begins()) { ChangeAnimation(FindAnimation("JUMP_1")); }
					if (!AnimationOver()) { return; }
					Next();
				}
				if (Part() == 1)
				{
					if (Begins()) { Leap("JUMP_2", Number(Key.Integers[0]), Number(Key.Integers[1])); }
					if (Speed[1] <= 0.0f) { return; }
					Next();
				}
				if (Part() == 2)
				{
					if (Begins()) { ChangeAnimation(FindAnimation("JUMP_FALL_A")); }
					if (!bLands) { return; }
					Stop();
					Next();
				}
				if (Begins()) { ChangeAnimation(FindAnimation("JUMP_STAND")); }
				if (AnimationOver()) { Finish(FindAnimation("E_STAND")); }
			}

			void StepSwing()
			{
				if (Part() == 0)
				{
					if (Begins()) { ChangeAnimation(FindAnimation("JUMP_1")); }
					if (!AnimationOver()) { return; }
					Next();
				}
				if (Part() == 1)
				{
					if (Begins()) { Leap("JUMP_2", Number(Key.Integers[0]), Number(Key.Integers[1])); }
					Fall(Gravity, MostFall);
					if (Speed[1] <= 0.0f) { return; }
					Next();
				}
				if (Part() == 2)
				{
					if (Begins()) { Leap("TWO_JUMP", Number(Key.Integers[2]), Number(Key.Integers[3])); }
					Fall(Gravity, MostFall);
					if (!AnimationOver()) { return; }
					Next();
				}
				if (Part() == 3)
				{
					if (Begins())
					{
						ChangeAnimation(FindAnimation("THREE_JUMP_1"));
						Stop();
						Chain.Begin(*this, Chain.Picture.Sprite.FindAnimation("THREE_JUMP_1_ANCHOR"));
					}
					if (!AnimationOver()) { return; }
					Next();
				}
				if (Part() == 4)
				{
					if (Begins())
					{
						Stop();
						Leap("THREE_JUMP_2", 10.0f, 10.0f);
					}
					Fall(Gravity, MostFall);
					if (!AnimationOver()) { return; }
					Next();
				}
				if (Part() == 5)
				{
					if (Begins()) { ChangeAnimation(FindAnimation("JUMP_FALL_B")); }
					if (!Fall(Gravity, MostFall)) { return; }
					Next();
				}
				if (Begins()) { ChangeAnimation(FindAnimation("JUMP_STAND")); }
				if (AnimationOver())
				{
					Finish(FindAnimation("E_STAND"));
					SetAcross(0.0f);
				}
				Slow(1.0f);
			}

			void Move() override
			{
				FClassicActor::Move();
				Chain.Carry(*this);
			}

			void Prepare(bool bHeld) override
			{
				if (Chain.bOn) { ShowAlone(Chain.Ready(), Chain.Hook, Side < 0.0f, bHeld); }
			}

			FClassicSwing Chain;
			std::array<FClassicPicture*, 1> Shown{&Chain.Picture};
		};

		/** The axe that flies from the warrior's hand, and lies where it falls while the scene plays. */
		class FDroppedAxe final : public FClassicActor
		{
		public:
			using FClassicActor::FClassicActor;

		private:
			void Act() override
			{
				if (Part() == 0)
				{
					if (Begins()) { ChangeAnimation(0x22); }
					if (Fall(Gravity, MostFall)) { Next(); }
				}
				if (Part() == 1 && Begins())
				{
					ChangeAnimation(0x23);
					Stop();
				}
				bGone = !InStory();
			}
		};

		class FWarrior final : public FClassicActor
		{
		public:
			FWarrior(FClassicWorld& InWorld, const FClassicArt& InArt) : FClassicActor(InWorld), Art(InArt) {}
			std::span<const FClassicCommand> Commands() const override { return All; }

		private:
			static constexpr uint8 Thrown = 1;
			static constexpr FClassicCommand All[] = {{"BLOWDOWN", Thrown, false, true}};

			void Act() override
			{
				if (State() != Thrown) { return; }
				if (Part() == 0)
				{
					if (Begins())
					{
						ChangeAnimation(0x1F);
						Push(Number(-Key.Integers[0]));
						Lift(Number(-Key.Integers[1]));
						FDroppedAxe& Axe = PutBeside<FDroppedAxe>(World, *this, Art, 4, 40.0f, -80.0f);
						Axe.bOtherWay = true;
						Axe.Throw(Number(-Key.Integers[2]), Number(-Key.Integers[3]));
					}
					if (!Fall(Gravity, MostFall)) { return; }
					Next();
				}
				Slow(0.25f);
				if (Begins()) { ChangeAnimation(0x20); }
				if (ComparedMagnitude(Speed[0]) < 0.125f) { SetState(InScene); }
			}

			FClassicArt Art;
		};

		class FRing final : public FClassicActor
		{
		public:
			explicit FRing(FClassicWorld& InWorld) : FClassicActor(InWorld)
			{
				Trail.emplace();
				Trail->Colour = {255, 0, 0};
				Trail->Interval = 3;
			}
			std::span<const FClassicCommand> Commands() const override { return All; }

		private:
			enum : uint8 { Thrown = 1, TrailsOn = 2, TrailsOff = 3 };
			static constexpr FClassicCommand All[] = {
				{"BLOWDOWN", Thrown, false, true}, {"ZANZOU_ON", TrailsOn, false, false}, {"ZANZOU_OFF", TrailsOff, false, false}};

			void Act() override
			{
				if (State() == Thrown) { StepThrown(); }
				else if (State() == TrailsOn)
				{
					for (std::size_t Index = 0; Index < 3; ++Index)
					{
						Trail->Colour[Index] = static_cast<uint8>(std::clamp(Key.Integers[Index], 0, 255));
					}
					Trail->Interval = Key.Integers[3];
					bTrails = true;
					SetState(InScene);
				}
				else if (State() == TrailsOff)
				{
					bTrails = false;
					SetState(InScene);
				}
			}

			void StepThrown()
			{
				const float Was = Speed[1];
				const float Back = ComparedMagnitude(Was * FloatFromBits(static_cast<uint32>(Key.Integers[2])));
				const bool bLands = Fall(1.0f, MostFall) && 0.0f <= Was;
				if (Part() == 0)
				{
					if (Begins())
					{
						Push(Number(-Key.Integers[0]));
						Lift(Number(-Key.Integers[1]));
						SetAnimation(4);
					}
					if (Speed[1] <= 0.0f) { return; }
					Next();
				}
				if (Part() == 1)
				{
					if (Begins()) { ChangeAnimation(5); }
					if (!bLands) { return; }
					Next();
				}
				if (Part() == 2)
				{
					if (Begins()) { ChangeAnimation(6); }
					if (!bLands) { return; }
					if (FloatFromBits(static_cast<uint32>(Key.Integers[3])) <= ComparedMagnitude(Was))
					{
						Speed[1] = -Back;
						return;
					}
					Next();
				}
				if (Begins())
				{
					Stop();
					ChangeAnimation(7);
				}
				if (AnimationOver()) { SetState(InScene); }
			}

			void ShowOver(bool) override { Trail->Follow(bTrails, Place, Layer); }

			bool bTrails = false;
		};
	}

	std::unique_ptr<FClassicActor> MakeClassicMover(FClassicWorld& World, const FClassicCastEntry& Entry, const FClassicArt& Art)
	{
		switch (Entry.Part)
		{
			case EClassicPart::Berserker: return std::make_unique<FBerserker>(World, Art);
			case EClassicPart::Cornelius: return std::make_unique<FCornelius>(World);
			case EClassicPart::Dwarf: return std::make_unique<FDwarf>(World, Art);
			case EClassicPart::Egg: return std::make_unique<FEgg>(World, Art);
			case EClassicPart::ElfHunter: return std::make_unique<FElfHunter>(World);
			case EClassicPart::ElfKnight: return std::make_unique<FElfKnight>(World);
			case EClassicPart::Galon: return std::make_unique<FGalon>(World);
			case EClassicPart::Geist: return std::make_unique<FGeist>(World);
			case EClassicPart::Goblin: return std::make_unique<FGoblin>(World);
			case EClassicPart::Gwendolyn: return std::make_unique<FGwendolyn>(World);
			case EClassicPart::Ordyne: return std::make_unique<FOrdyne>(World);
			case EClassicPart::OswaldWalk: return std::make_unique<FOswaldWalk>(World);
			case EClassicPart::Ring: return std::make_unique<FRing>(World);
			case EClassicPart::UnicornKnight: return std::make_unique<FUnicornKnight>(World);
			case EClassicPart::Valkyrie: return std::make_unique<FValkyrie>(World);
			case EClassicPart::Velvet: return std::make_unique<FVelvet>(World, Art);
			case EClassicPart::Warrior: return std::make_unique<FWarrior>(World, Art);
			default: return nullptr;
		}
	}
}
