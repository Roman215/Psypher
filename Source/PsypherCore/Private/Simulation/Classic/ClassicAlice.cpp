#include "Simulation/Classic/ClassicFlags.h"
#include "Simulation/Classic/ClassicPad.h"
#include "Simulation/Classic/ClassicRoom.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Math/SingleFloat.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace Psypher::Simulation
{
	namespace
	{
		constexpr std::array<FClassicArtFiles, 2> Arts{{{"ALICE.MBS", "ALICE.FTX"}, {"AREA30_2.MBS", "AREA30_2.FTX"}}};

		/** The messages of the room. */
		namespace Says
		{
			constexpr int32 BookName = 0x48D, CatName = 0x494, TakesBook = 0x496, HoldsBook = 0x497, TakesCat = 0x498, HoldsCat = 0x499;
			constexpr int32 ReadsBook = 0x49A, SeesArchive = 0x4A1;
			constexpr int32 AsksDifficulty = 0x52F, Difficulty = 0x52B, AsksVoices = 0x822, EnglishVoices = 0x823, OwnVoices = 0x824;
		}

		constexpr float Gravity = 0.7f, MostFall = 32.0f, Slowing = 1.0f;
		/** The ends of where one walks in the room, and what the cat walks to at the far one. */
		constexpr float LeftEnd = 520.0f, RightEnd = 1020.0f;

		/** The chair, a book, or what else only stands there. */
		class FThing : public FClassicActor
		{
		public:
			FThing(FClassicWorld& InWorld, const FClassicArtFiles& Art, int32 InLook, float X, float Y) : FClassicActor(InWorld), Look(InLook)
			{
				UseArt(World.FindArt(Art));
				Place = {X, Y};
				bNoShadow = true;
				bUnlit = true;
				SetAnimation(Look);
			}

			/** The picture of the room itself, that is no body. */
			void BePicture() { bBody = false; }

		protected:
			void Act() override
			{
				if (!bBody) { return; }
				ChangeAnimation(Look);
				Fall(Gravity, MostFall);
				Slow(Slowing);
			}

		private:
			int32 Look;
		};

		class FRoomCat;

		/** Her walk to a place, as the cat and she do it. */
		class FWalker : public FClassicActor
		{
		protected:
			using FClassicActor::FClassicActor;

			/** Faces a side, a turn begun when it has to; true once it does, its turn over. */
			bool TurnsTo(float To, int32 Turning)
			{
				if (Side != To)
				{
					Face(To);
					SetAnimation(Turning);
					return false;
				}
				return Animation() != Turning || AnimationOver();
			}

			bool TurnsToGoal(int32 Turning)
			{
				const float Off = Goal - Place[0];
				return TurnsTo(std::fabs(Off) <= 1.0f ? Side : 0.0f < Off ? 1.0f : -1.0f, Turning);
			}

			/** Pushed on towards its goal, no faster than it is far; true when this step takes it there. */
			bool WalksToGoal(int32 Walking, float By, float Most)
			{
				const float Off = Goal - Place[0];
				ChangeAnimation(Walking);
				Push((0.0f <= Off ? 1.0f : -1.0f) == Side ? By : -By, std::min(Most, std::fabs(Off)));
				return Place[0] + Speed[0] == Goal;
			}

			float Away(const FClassicActor& From) const { return std::fabs(From.Place[0] - Place[0]); }

			float Goal = 0.0f;
		};

		class FAlice final : public FWalker
		{
		public:
			FAlice(FClassicWorld& InWorld, IClassicRoom& InRoom, bool bOutOfArchive);

			std::span<FThing* const> BooksThere() const { return {Books.data(), static_cast<std::size_t>(BookCount)}; }

		protected:
			void Act() override;

		private:
			enum class ECarries : uint8 { Nothing, Cat, Book };
			/** The parts of what she does while she is free. */
			enum EFree : uint8 { Stands, Stirs, TurnsRound, Walks, Falls };

			void AskFirst();
			void Furnish();
			void ComeIn();
			void BeFree();
			void Crouch();
			void GoToChair();
			void Sit();
			void SitIdle();
			void Rise();
			void GoToCat();
			void PutCatDown();
			void GoToBook();
			void PutBookBack();
			void OpenBook();
			void SeeArchive();

			/** The cat or a book that is by her (none: null), and what is said of it. */
			FClassicActor* ByHer();
			/** She leaves what she is at for the button that does, or for a way. */
			bool Leaves() const;
			void BeFreeNext();

			/** Her animation for what she does with what she carries: another than the one she has. */
			void Animate(int32 Number);
			int32 OfBook(int32 Number) const;
			int32 With(int32 Nothing, int32 TheCat, int32 ABook) const;
			int32 Turning() const { return With(6, 0x17, 0x23); }
			int32 Walking() const { return With(5, 0x15, 0x21); }
			void PushOn() { Push(Pace(), MostPace()); }
			float Pace() const { return Carries == ECarries::Nothing ? 0.5f : 0.25f; }
			float MostPace() const { return Carries == ECarries::Nothing ? 3.0f : 2.0f; }

			IClassicRoom& Room;
			FThing* Chair = nullptr;
			FRoomCat* Cat = nullptr;
			std::array<FThing*, IClassicRoom::Books> Books{};
			int32 BookCount = 0;
			/** The book she is at or carries. */
			int32 Meant = -1;
			ECarries Carries = ECarries::Nothing;
			int32 Heard = 0;
			/** In her chair with nothing: whether she stirs or how long she has sat still, and how often she stirs yet. */
			bool bStirs = false;
			int32 Waited = 0;
			int32 Stirrings = 0;
		};

		class FRoomCat final : public FWalker
		{
		public:
			enum EDoing : uint8 { Rests, Wanders, IsCarried };

			FRoomCat(FClassicWorld& InWorld, const FAlice& InOwner) : FWalker(InWorld), Owner(InOwner)
			{
				UseArt(World.FindArt(Arts[0]));
				Name = "cat";
				Place = {900.0f, 0.0f};
				bOtherWay = true;
				bNoShadow = true;
				bUnlit = true;
				SetLayer(5);
				Shade.Use(World.FindArt(Arts[0]));
				Shade.Set(CatShade);
			}

			std::span<FClassicPicture* const> Over() override { return ShadeShown; }

			/** Let go: it sits where it is, stretching first. */
			void LetGo(float X, float Towards)
			{
				bHidden = false;
				Place[0] = X;
				SetState(Rests);
				Enter(1);
				Face(Towards);
			}

		protected:
			void Act() override;
			void ShowOver(bool bHeld) override { ShowWith(Shade, std::nullopt, bHeld); }

		private:
			static constexpr int32 Sitting = 0xC, Stretching = 0xD, Walking = 0xE, Turning = 0xF, CatShade = 0x10;

			void Rest();
			void Wander();
			void ChooseGoal();

			const FAlice& Owner;
			FClassicPicture Shade;
			std::array<FClassicPicture*, 1> ShadeShown{&Shade};
			int32 BesideHer = 0;
		};

		FAlice::FAlice(FClassicWorld& InWorld, IClassicRoom& InRoom, bool bOutOfArchive) : FWalker(InWorld), Room(InRoom)
		{
			UseArt(World.FindArt(Arts[0]));
			bOtherWay = true;
			bNoShadow = true;
			SetLayer(4);
			if (!bOutOfArchive) { return; }
			Furnish();
			Carries = ECarries::Cat;
			Cat->bHidden = true;
			Cat->SetState(FRoomCat::IsCarried);
			Place[0] = Chair->Place[0];
			Chair->bHidden = true;
			Face(-1.0f);
			SetState(AliceDoes::SeesArchive);
		}

		void FAlice::Act()
		{
			bGrips = true;
			switch (State())
			{
			case AliceDoes::Questions: AskFirst(); break;
			case AliceDoes::ComesIn: ComeIn(); break;
			case AliceDoes::Free: BeFree(); break;
			case AliceDoes::Crouches: Crouch(); break;
			case AliceDoes::GoesToChair: GoToChair(); break;
			case AliceDoes::Sits: Sit(); break;
			case AliceDoes::GoesToCat: GoToCat(); break;
			case AliceDoes::PutsCatDown: PutCatDown(); break;
			case AliceDoes::GoesToBook: GoToBook(); break;
			case AliceDoes::PutsBookBack: PutBookBack(); break;
			case AliceDoes::OpensBook: OpenBook(); break;
			case AliceDoes::SeesArchive: SeeArchive(); break;
			default: break;
			}
		}

		void FAlice::AskFirst()
		{
			constexpr int32 LongLine = 240, ShortLine = 120;
			enum EPart : uint8 { Starts, AwaitsSign, AsksDifficulty, ChoosesDifficulty, SaysDifficulty, AsksVoices, ChoosesVoices, SaysVoices, Done };
			FClassicFlags& Flags = Room.Flags();
			if (Part() == Starts) { Enter(Flags.Bit(ClassicBit::Asked) ? Done : AwaitsSign); }
			if (Part() == AwaitsSign && !Room.ShowsSign()) { Next(); }
			if (Part() == AsksDifficulty)
			{
				Room.Say(Says::AsksDifficulty);
				if (LongLine <= Steps()) { Next(); }
			}
			if (Part() == ChoosesDifficulty)
			{
				if (Begins()) { Room.Choose(IClassicRoom::EChoice::Difficulty, Flags.Word(ClassicWord::Difficulty)); }
				if (const std::optional<int32> Chosen = Room.Chosen())
				{
					Flags.SetWord(ClassicWord::Difficulty, *Chosen);
					Next();
				}
			}
			if (Part() == SaysDifficulty)
			{
				Room.Say(Says::Difficulty + Flags.Word(ClassicWord::Difficulty));
				if (ShortLine <= Steps())
				{
					Flags.SetBit(ClassicBit::Asked, true);
					Enter(Room.HasEnglishVoices() ? AsksVoices : Done);
				}
			}
			if (Part() == AsksVoices)
			{
				Room.Say(Says::AsksVoices);
				if (LongLine <= Steps()) { Next(); }
			}
			if (Part() == ChoosesVoices)
			{
				if (Begins()) { Room.Choose(IClassicRoom::EChoice::Voices, 0); }
				if (const std::optional<int32> Chosen = Room.Chosen())
				{
					Flags.SetWord(ClassicWord::EnglishVoices, *Chosen != 1 ? 1 : 0);
					Next();
				}
			}
			if (Part() == SaysVoices)
			{
				Room.Say(Flags.Word(ClassicWord::EnglishVoices) != 0 ? Says::EnglishVoices : Says::OwnVoices);
				if (ShortLine <= Steps()) { Next(); }
			}
			if (Part() != Done) { return; }
			Furnish();
			SetState(AliceDoes::ComesIn);
		}

		void FAlice::Furnish()
		{
			constexpr int32 ChairLook = 0x6B, PictureLook = 2;
			constexpr std::array<int32, IClassicRoom::Books> BookLooks{0x6C, 0x6D, 0x6E, 0x6F, 0x70, 0x72, 0x71};
			constexpr int32 BooksAbout = 800, BooksSpan = 500, MostApart = 100;

			auto& Painted = static_cast<FThing&>(World.Add(std::make_unique<FThing>(World, Arts[1], PictureLook, 1137.0f, -20.0f)));
			Painted.BePicture();
			Painted.Layer = static_cast<uint8>(Layer + 3);
			Chair = &static_cast<FThing&>(World.Add(std::make_unique<FThing>(World, Arts[0], ChairLook, 956.0f, 160.0f)));
			Chair->Name = "chair";
			Chair->bOtherWay = true;
			Chair->Face(-1.0f);
			Chair->SetLayer(0);
			Cat = &static_cast<FRoomCat&>(World.Add(std::make_unique<FRoomCat>(World, *this)));

			BookCount = Room.Flags().Bit(ClassicBit::AllBooks) ? IClassicRoom::Books : std::min(Room.BooksTold() + 1, IClassicRoom::Books);
			const int32 Apart = std::min(BooksSpan / BookCount, MostApart);
			for (int32 Index = 0; Index < BookCount; ++Index)
			{
				const auto At = static_cast<std::size_t>(Index);
				const int32 X = Apart * Index - (BookCount - 1) * Apart / 2 + BooksAbout;
				Books[At] = &static_cast<FThing&>(World.Add(std::make_unique<FThing>(World, Arts[0], BookLooks[At], static_cast<float>(X), 0.0f)));
				Books[At]->bOtherWay = true;
				Books[At]->Face(-1.0f);
				Books[At]->SetLayer(6);
			}
		}

		void FAlice::ComeIn()
		{
			constexpr int32 DoorOpens = 0xE9, DoorCloses = 0xEA, WhileOpening = 81, WhileClosing = 21;
			constexpr float ComesFrom = 370.0f, ComesTo = 600.0f;
			if (Part() == 0)
			{
				if (Begins()) { Heard = Room.Play(DoorOpens); }
				if (WhileOpening <= Steps() && !Room.IsHeard(Heard)) { Next(); }
			}
			if (Part() == 1)
			{
				if (Begins()) { Heard = Room.Play(DoorCloses); }
				if (WhileClosing <= Steps() && !Room.IsHeard(Heard)) { Next(); }
			}
			if (Part() != 2) { return; }
			if (Begins())
			{
				bLeavesArea = true;
				Place[0] = ComesFrom;
				Speed[0] = MostPace();
				Animate(5);
			}
			if (Place[0] < ComesTo) { return; }
			bLeavesArea = false;
			SetState(AliceDoes::Free);
		}

		FClassicActor* FAlice::ByHer()
		{
			constexpr float CatReach = 16.0f, BookBefore = 48.0f, BookBehind = 20.0f, NameAside = -13.0f;
			if (Cat != nullptr && Away(*Cat) < CatReach)
			{
				if (Carries == ECarries::Nothing)
				{
					Room.Hint(Says::TakesCat);
					Room.Name(Says::CatName, *Cat, 0.0f);
					Room.ShowPlate(std::nullopt);
				}
				return Cat;
			}
			if (Carries == ECarries::Book)
			{
				Room.ShowPlate(Meant);
				return Books[static_cast<std::size_t>(Meant)];
			}
			for (int32 Index = 0; Index < BookCount; ++Index)
			{
				FThing* const Book = Books[static_cast<std::size_t>(Index)];
				if (Place[0] < Book->Place[0] - BookBefore || Book->Place[0] + BookBehind <= Place[0]) { continue; }
				if (Carries == ECarries::Nothing)
				{
					Room.ShowPlate(Index);
					Room.Hint(Says::TakesBook);
					Room.Name(Says::BookName + Index, *Book, NameAside);
				}
				return Book;
			}
			Room.ShowPlate(std::nullopt);
			return nullptr;
		}

		void FAlice::BeFree()
		{
			constexpr int32 StandsStill = 301, RoundAt = 4;
			constexpr std::size_t OfTurn = 1;
			const FClassicPad& Pad = Room.Pad();
			const bool bLeft = Pad.Held(EClassicButton::Left), bRight = Pad.Held(EClassicButton::Right);
			const bool bDown = Pad.Held(EClassicButton::Down), bTakes = Pad.Pressed(EClassicButton::Take);
			if (Pad.Held(EClassicButton::Up) || (Carries != ECarries::Nothing && bTakes))
			{
				SetState(AliceDoes::GoesToChair);
				return;
			}
			if (Carries == ECarries::Book)
			{
				Room.ShowPlate(Meant);
				Room.Hint(Says::HoldsBook);
			}
			if (Carries == ECarries::Cat) { Room.Hint(Says::HoldsCat); }

			FClassicActor* const Near = ByHer();
			if (Carries == ECarries::Nothing)
			{
				if (bDown || bTakes)
				{
					Speed[0] = 0.0f;
					if (Near == Cat) { SetState(AliceDoes::GoesToCat); }
					else if (Near != nullptr)
					{
						Meant = static_cast<int32>(std::find(Books.begin(), Books.end(), Near) - Books.begin());
						SetState(AliceDoes::GoesToBook);
					}
					else if (bDown) { SetState(AliceDoes::Crouches); }
					return;
				}
			}
			else if (bDown || (Pad.Pressed(EClassicButton::Cancel) && !bLeft && !bRight))
			{
				Speed[0] = 0.0f;
				SetState(Carries == ECarries::Cat ? AliceDoes::PutsCatDown : AliceDoes::PutsBookBack);
				Wait();
				return;
			}

			const auto Ahead = [&] { return 0.0f <= Side ? bRight : bLeft; };
			const auto Behind = [&] { return 0.0f <= Side ? bLeft : bRight; };
			const auto Asked = [&]
			{
				if (Ahead()) { Enter(Walks); }
				if (Behind()) { Enter(TurnsRound); }
				return Ahead() || Behind();
			};
			const auto Keep = [this] { Place[0] = std::max(LeftEnd, Place[0]); };

			if (Part() == Stands)
			{
				if (!Landed()) { Enter(Falls); }
				else
				{
					Animate(0);
					Slow(Slowing);
					if (!Asked() && StandsStill <= Steps()) { Enter(Stirs); }
				}
			}
			if (Part() == TurnsRound)
			{
				if (Begins())
				{
					Face(-Side);
					SetAnimation(With(7, 0x16, 0x22));
				}
				if (TrackKey(OfTurn) < RoundAt) { Push(0.1f, 1.0f); }
				else if (Ahead()) { PushOn(); }
				else
				{
					Slow(Slowing);
					Enter(Stands);
				}
				Keep();
				return;
			}
			if (Part() == Stirs)
			{
				Asked();
				Slow(Slowing);
				Animate(1);
				if (AnimationOver())
				{
					Enter(Stands);
					Keep();
					return;
				}
			}
			if (Part() == Walks)
			{
				if (Begins()) { Speed[0] = 0.0f; }
				if (!Ahead())
				{
					Enter(Stands);
					Keep();
					return;
				}
				Animate(5);
				PushOn();
			}
			if (Part() == Falls && Fall(Gravity, MostFall)) { Enter(Stands); }
			Keep();
		}

		void FAlice::Crouch()
		{
			if (Part() == 0)
			{
				Animate(2);
				if (AnimationOver()) { Next(); }
			}
			if (Part() == 1)
			{
				Animate(4);
				if (!Room.Pad().Held(EClassicButton::Down)) { Next(); }
			}
			if (Part() != 2) { return; }
			Animate(3);
			if (AnimationOver()) { SetState(AliceDoes::Free); }
		}

		bool FAlice::Leaves() const
		{
			const FClassicPad& Pad = Room.Pad();
			return Pad.Pressed(EClassicButton::Cancel) || Pad.Pressed(EClassicButton::Left) || Pad.Pressed(EClassicButton::Right);
		}

		void FAlice::BeFreeNext()
		{
			SetState(AliceDoes::Free);
			Speed[0] = 0.0f;
			Wait();
		}

		void FAlice::GoToChair()
		{
			if (Part() == 0)
			{
				if (Begins())
				{
					if (Carries != ECarries::Book) { Room.ShowPlate(std::nullopt); }
					Goal = Chair->Place[0];
				}
				if (Leaves())
				{
					BeFreeNext();
					return;
				}
				if (!TurnsToGoal(Turning())) { Slow(Slowing); }
				else if (WalksToGoal(Walking(), Pace(), MostPace()))
				{
					Place[0] = Chair->Place[0];
					Next();
				}
			}
			if (Part() != 1) { return; }
			Speed[0] = 0.0f;
			if (!TurnsTo(Chair->Side, Turning())) { return; }
			if (Begins())
			{
				Chair->bHidden = true;
				Face(-1.0f);
				Animate(8);
			}
			if (AnimationOver()) { SetState(AliceDoes::Sits); }
		}

		void FAlice::Sit()
		{
			enum EPart : uint8 { SitsDown, Rises, RisesAlone, Asks, Idles };
			if (Part() == SitsDown)
			{
				Animate(10);
				Speed[0] = 0.0f;
				Chair->bHidden = true;
				Place[0] = Chair->Place[0];
				Face(Chair->Side);
				Enter(Carries == ECarries::Nothing ? Idles : Asks);
				bStirs = false;
				Waited = 0;
			}
			if (Part() == Idles)
			{
				SitIdle();
				const FClassicPad& Pad = Room.Pad();
				if (Pad.Pressed(EClassicButton::Cancel) || Pad.Pressed(EClassicButton::Down)) { Enter(Rises); }
				return;
			}
			if (Part() == Asks)
			{
				if (Begins())
				{
					Animate(10);
					Room.Ask(Carries == ECarries::Book ? Says::ReadsBook + Meant : Says::SeesArchive);
				}
				switch (Room.Answer())
				{
				case IClassicRoom::EAnswer::None: break;
				case IClassicRoom::EAnswer::Yes:
					SetState(Carries == ECarries::Book ? AliceDoes::OpensBook : AliceDoes::SeesArchive);
					break;
				case IClassicRoom::EAnswer::No: Enter(Rises); break;
				}
				return;
			}
			if (Part() == Rises)
			{
				if (Begins())
				{
					Place[0] = Chair->Place[0];
					Chair->bHidden = true;
					Speed[0] = 0.0f;
					Face(-1.0f);
				}
				Animate(9);
				if (!AnimationOver()) { return; }
				if (Carries != ECarries::Cat)
				{
					Rise();
					return;
				}
				Cat->LetGo(Place[0], Side);
				Carries = ECarries::Nothing;
				Next();
			}
			if (Part() != RisesAlone) { return; }
			Animate(9);
			if (AnimationOver()) { Rise(); }
		}

		void FAlice::SitIdle()
		{
			constexpr int32 SitsStill = 181;
			if (!bStirs)
			{
				Animate(10);
				if (Waited++ < SitsStill) { return; }
				bStirs = true;
				Stirrings = (World.Random.Next() & 3) + 2;
			}
			Animate(11);
			if (!AnimationOver()) { return; }
			if (0 < --Stirrings)
			{
				SetAnimation(11);
				return;
			}
			bStirs = false;
			Waited = 1;
		}

		void FAlice::Rise()
		{
			Chair->bHidden = false;
			SetState(AliceDoes::Free);
		}

		void FAlice::GoToCat()
		{
			constexpr float Reach = 32.0f, Left = 0.05f;
			if (Part() == 0)
			{
				Cat->SetState(FRoomCat::IsCarried);
				Goal = Cat->Place[0];
				Enter(Away(*Cat) < Reach ? 1 : 2);
			}
			if (Part() == 1)
			{
				Place[0] = Place[0] * Left + Goal * (1.0f - Left);
				if (std::fabs(Place[0] - Goal) < 1.0f) { Next(); }
			}
			if (Part() == 2 && TurnsToGoal(Turning()) && WalksToGoal(Walking(), Pace(), MostPace()))
			{
				Speed[0] = 0.0f;
				Next();
			}
			if (Part() != 3) { return; }
			Speed[0] = 0.0f;
			if (!TurnsTo(Cat->Side, Turning())) { return; }
			if (Begins())
			{
				Cat->bHidden = true;
				Cat->SetState(FRoomCat::IsCarried);
			}
			Animate(0x11);
			if (!AnimationOver()) { return; }
			Carries = ECarries::Cat;
			SetState(AliceDoes::Free);
		}

		void FAlice::PutCatDown()
		{
			constexpr float Before = 40.0f;
			Speed[0] = 0.0f;
			Animate(0x12);
			if (!AnimationOver()) { return; }
			Cat->LetGo(Side * Before + Place[0], Side);
			Carries = ECarries::Nothing;
			SetState(AliceDoes::Free);
		}

		void FAlice::GoToBook()
		{
			constexpr float Reach = 16.0f, Nearer = 0.2f;
			FThing& Book = *Books[static_cast<std::size_t>(Meant)];
			enum EPart : uint8 { Measures, SlidesTurning, Slides, WalksThere, TakesIt };
			if (Part() == Measures) { Enter(Reach <= Away(Book) ? WalksThere : 0.0f < Side ? SlidesTurning : Slides); }
			if (Part() == SlidesTurning || Part() == Slides)
			{
				if (Begins())
				{
					Face(-1.0f);
					if (Part() == SlidesTurning) { SetAnimation(6); }
					else { Animate(0); }
				}
				if (Part() == SlidesTurning && AnimationOver()) { Animate(0); }
				if (1.0f < Away(Book)) { Place[0] = Place[0] * (1.0f - Nearer) + Book.Place[0] * Nearer; }
				else
				{
					Place[0] = Book.Place[0];
					Enter(TakesIt);
				}
			}
			if (Part() == WalksThere)
			{
				if (Begins()) { Goal = Book.Place[0]; }
				if (TurnsToGoal(Turning()) && WalksToGoal(Walking(), Pace(), MostPace())) { Next(); }
			}
			if (Part() != TakesIt) { return; }
			Speed[0] = 0.0f;
			if (!TurnsTo(Book.Side, Turning())) { return; }
			if (Begins()) { Book.bHidden = true; }
			Animate(0x1E);
			if (!AnimationOver()) { return; }
			Carries = ECarries::Book;
			SetState(AliceDoes::Free);
		}

		void FAlice::PutBookBack()
		{
			FThing& Book = *Books[static_cast<std::size_t>(Meant)];
			if (Part() == 0)
			{
				if (Begins()) { Goal = Book.Place[0]; }
				if (Leaves())
				{
					BeFreeNext();
					return;
				}
				if (TurnsToGoal(Turning()) && WalksToGoal(Walking(), Pace(), MostPace())) { Next(); }
			}
			if (Part() != 1) { return; }
			Speed[0] = 0.0f;
			if (!TurnsTo(-1.0f, Turning())) { return; }
			Animate(0x1F);
			if (!AnimationOver()) { return; }
			Book.bHidden = false;
			Book.Face(Side);
			Carries = ECarries::Nothing;
			Meant = -1;
			SetState(AliceDoes::Free);
		}

		void FAlice::OpenBook()
		{
			if (!Begins()) { return; }
			Room.ShowPlate(std::nullopt);
			Room.OpenBook(Meant);
		}

		void FAlice::SeeArchive()
		{
			if (Begins())
			{
				Room.ShowPlate(std::nullopt);
				Room.OpenArchive();
			}
			if (Room.ShowsArchive()) { return; }
			SetState(AliceDoes::Sits);
			Enter(1);
		}

		int32 FAlice::OfBook(int32 Number) const
		{
			// The last two books changed places in her art.
			constexpr int32 Each = 11;
			constexpr std::array<int32, IClassicRoom::Books> Order{0, 1, 2, 3, 4, 6, 5};
			return Number + Each * Order[static_cast<std::size_t>(Meant)];
		}

		int32 FAlice::With(int32 Nothing, int32 TheCat, int32 ABook) const
		{
			return Carries == ECarries::Nothing ? Nothing : Carries == ECarries::Cat ? TheCat : OfBook(ABook);
		}

		void FAlice::Animate(int32 Number)
		{
			constexpr int32 Picks = 0x1E, PutsBack = 0x1F;
			/** The numbers with nothing in her hands, with the cat and with the first book; those of the crouch know neither. */
			constexpr std::array<std::array<int32, 2>, 12> Carrying{{{0x13, 0x20}, {0x14, 0x20}, {2, -1}, {3, -1}, {4, -1}, {0x15, 0x21},
				{0x17, 0x23}, {0x16, 0x22}, {0x18, 0x24}, {0x19, 0x25}, {0x1A, 0x26}, {0xB, 0x27}}};
			const auto At = static_cast<std::size_t>(Number);
			if (Carries == ECarries::Nothing) { Number = Number == Picks ? OfBook(Picks) : Number; }
			else if (Carries == ECarries::Cat) { Number = At < Carrying.size() ? Carrying[At][0] : Number; }
			else if (Number == PutsBack) { Number = OfBook(PutsBack); }
			else if (At < Carrying.size() && 0 <= Carrying[At][1]) { Number = OfBook(Carrying[At][1]); }
			ChangeAnimation(Number);
		}

		void FRoomCat::Act()
		{
			bGrips = true;
			switch (State())
			{
			case Rests: Rest(); break;
			case Wanders: Wander(); break;
			case IsCarried:
				ChangeAnimation(Sitting);
				Slow(Slowing);
				break;
			default: break;
			}
		}

		void FRoomCat::Rest()
		{
			constexpr int32 SitsFor = 181, Beside = 61, Each = 60;
			constexpr float ByHer = 32.0f;
			Fall(Gravity, MostFall);
			Slow(Slowing);
			if (Part() == 0)
			{
				if (Begins()) { BesideHer = 0; }
				ChangeAnimation(Sitting);
				bool bGoes = SitsFor <= Steps();
				if (Away(Owner) < ByHer) { bGoes = Beside <= ++BesideHer || bGoes; }
				if (!bGoes && Each < Steps() && Steps() % Each == 0)
				{
					const int32 Chance = World.Random.Next() & 0x7F;
					bGoes = Chance < 33;
					if (!bGoes && Chance < 49) { Next(); }
				}
				if (bGoes)
				{
					SetState(Wanders);
					return;
				}
			}
			if (Part() != 1) { return; }
			if (Begins()) { SetAnimation(Stretching); }
			if (AnimationOver()) { SetState(Wanders); }
		}

		void FRoomCat::ChooseGoal()
		{
			constexpr float BookBefore = 48.0f, BookBehind = 20.0f, Beside = 40.0f, LeftOfBook = -48.0f, RightOfBook = 24.0f;
			const auto Whole = [](float X) { return static_cast<float>(TruncateToInt32(X)); };
			switch (World.Random.Next() & 3)
			{
			case 0:
			{
				const float Way = (World.Random.Next() & 1) != 0 ? -1.0f : 1.0f;
				const auto Far = static_cast<float>(World.Random.Next() % 300 + 100);
				Goal = std::clamp(Whole(Far * Way + Place[0]), LeftEnd, RightEnd);
				break;
			}
			case 1: Goal = std::clamp(Whole(Owner.Side * Beside + Owner.Place[0]), LeftEnd, RightEnd); break;
			case 2: Goal = LeftEnd; break;
			default: Goal = RightEnd; break;
			}
			for (const FThing* Book : Owner.BooksThere())
			{
				if (Goal < Book->Place[0] - BookBefore || Book->Place[0] + BookBehind <= Goal) { continue; }
				Goal = Whole(Book->Place[0] + ((World.Random.Next() & 1) == 0 ? LeftOfBook : RightOfBook));
				break;
			}
		}

		void FRoomCat::Wander()
		{
			constexpr float Pace = 1.0f, MostPace = 2.0f;
			Fall(Gravity, MostFall);
			if (Part() == 0)
			{
				ChooseGoal();
				Next();
			}
			if (Part() == 1 && TurnsToGoal(Turning)) { Next(); }
			if (Part() == 2 && WalksToGoal(Walking, Pace, MostPace)) { SetState(Rests); }
		}
	}

	std::unique_ptr<FClassicActor> MakeClassicAlice(FClassicWorld& World, IClassicRoom& Room, bool bOutOfArchive)
	{
		return std::make_unique<FAlice>(World, Room, bOutOfArchive);
	}

	std::span<const FClassicArtFiles> ClassicRoomArts() { return Arts; }
}
