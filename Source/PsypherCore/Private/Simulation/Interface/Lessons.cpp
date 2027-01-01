#include "Simulation/Interface/Lessons.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Enemies/EnemyFactory.h"
#include "Simulation/Enemies/RefinedEnemy.h"
#include "Simulation/Interface/LessonKinds.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"
#include "Simulation/Player/Skills.h"
#include "Simulation/StageCamera.h"
#include "Simulation/StageFloors.h"

#include <array>

namespace Psypher
{
	namespace
	{
		/** The manager's steps: none to run, one running. */
		constexpr uint16 NoLesson = 0, InLesson = 1;
		/** The save's lessons done are its first 32 bits. */
		constexpr std::size_t Lessons = 32;
		/** A lesson's asides: the pace of their letters, and their panel's place (higher than the middle). */
		constexpr float AsidePace = 0.7f, AsideUp = -100.0f;
		/** The frames each message of a lesson is up before a button closes it. */
		constexpr uint32 LeastFrames = 50;
		/** The help at the foot stays this long once no longer asked for; read, its words have all been shown this long. */
		constexpr int32 HelpLingers = 10;
		constexpr float HelpReadFrames = 90.0f;
		/** The mark of a thing done: the interface's animation, in front of her. */
		constexpr int32 DoneMark = 0x10C, DoneMarkLayer = 4;
		/** Where a foe to be taught on comes from, where to, and how high above the floor a flier. */
		constexpr float FoeFrom = 800.0f, FoeTo = 400.0f, FoeAloft = 250.0f;
		constexpr int32 WalksIn = 2;
		/** Under a lesson she is made whole below this. */
		constexpr int32 KeptAlive = 2;

		/** The height of the stage's first floor at or below a place (100000: none). */
		float FloorUnder(const FRefinedObjects& Objects, float X, float Y)
		{
			const FStageCameraLayout& Stage = Objects.Stage();
			return Stage.Floors ? Stage.Floors->HeightAt(X, Y) : 100000.0f;
		}
	}

	namespace Lesson
	{
		int32 OfBook(int32 Character)
		{
			constexpr std::array<int32, 5> Firsts{FirstStage, Cornelius, Mercedes, Oswald, Velvet};
			return 0 <= Character && Character < static_cast<int32>(Firsts.size())
				? Firsts[static_cast<std::size_t>(Character)] : -1;
		}

		std::string_view StageOf(int32 Number)
		{
			switch (Number)
			{
			case FirstStage: return "FIRST_STAGE";
			case Cooking: return "MAURY_COOKING";
			case 3: return "MAGIC_MIX_01";
			case 4: return "MAGIC_MIX_02";
			case 5: return "MAGIC_MIX_03";
			case Psypher: return "PSYPHER";
			case Cornelius: return "CORNELIUS";
			case Mercedes: return "MERCEDES";
			case Oswald: return "OSWALD";
			case Velvet: return "VELBET";
			default: return {};
			}
		}

		std::span<const FFoe> FoesOf(int32 Number)
		{
			// The elf knights and the hunter; the frog; the troll's child and the troll.
			static constexpr FFoe Elves[]{{65, 4}, {65, 5}, {64, 1}}, Frogs[]{{85, 0}}, Trolls[]{{81, 0}, {80, 0}};
			switch (Number)
			{
			case FirstStage: return Elves;
			case Mercedes: return Frogs;
			case Oswald: return Trolls;
			default: return {};
			}
		}
	}

	namespace Lesson
	{
		bool Playable(int32 Number)
		{
			return Number == FirstStage || Number == Cooking || (FirstMixing <= Number && Number <= Psypher)
				|| (VillageWay <= Number && Number <= Velvet);
		}
	}

	std::unique_ptr<FLesson> MakeLesson(int32 Number, FRefinedPlayer& Player)
	{
		if (Number == Lesson::FirstStage)
		{
			return MakeFirstStageLesson(Player);
		}
		if (Number == Lesson::Psypher || Number == Lesson::Activation)
		{
			return MakeSkillLesson(Number, Player);
		}
		return Number < Lesson::Psypher ? MakeMapLesson(Number, Player) : MakeBookLesson(Number, Player);
	}

	FLesson::FLesson(int32 Number, FRefinedPlayer& InPlayer)
		: Player(&InPlayer), Taught(Number)
	{
	}

	bool FLesson::MayUse(const FInventoryItem&) const { return true; }
	bool FLesson::MayMix(const FInventoryItem&) const { return true; }
	bool FLesson::MayDiscard(const FInventoryItem&) const { return true; }
	bool FLesson::MayMixWith(const FInventoryItem*) const { return true; }
	bool FLesson::TakeBack(const FInventoryItem*, bool) { return true; }
	bool FLesson::MayLay(const FInventoryItem*) const { return true; }
	void FLesson::Laid(const FInventoryItem*) {}
	bool FLesson::KeepsLying(int32) const { return true; }
	void FLesson::TookItem(const FInventoryItem&) {}
	void FLesson::EnteredStage(std::string_view) {}
	void FLesson::Ate(int32) {}
	void FLesson::Mixed(int32) {}
	void FLesson::CookCame() {}
	void FLesson::LearnedSkill(int32) {}

	void FLesson::SetHold(int32 Bit, bool bOn)
	{
		Flags = bOn ? Flags | (1u << Bit) : Flags & ~(1u << Bit);
	}

	void FLesson::Add(const FMessage& Said)
	{
		if (bJoins && !Rows.empty())
		{
			Rows.back().push_back(Said);
		}
		else
		{
			Rows.push_back({Said});
		}
	}

	void FLesson::Aside(int32 Message, int32 Frames, int32 Wait)
	{
		FMessage Said;
		Said.Message = Message;
		Said.Frames = Frames;
		Said.Wait = Wait;
		Said.How.bWaits = true;
		Said.bAside = true;
		Add(Said);
	}

	void FLesson::Say(int32 Message, int32 Frames, int32 Wait, FSaying How)
	{
		FMessage Said;
		Said.Message = Message;
		Said.Frames = Frames;
		Said.Wait = Wait;
		Said.How = How;
		Add(Said);
	}

	void FLesson::SayOne(FRefinedObjects& Objects, FMessage& Said)
	{
		FMessageDialog& Dialog = Objects.Screens.Message;
		bool bStands = !Dialog.Gone();
		if (static_cast<int32>(Said.Age) < Said.Wait)
		{
			return;
		}
		if (!Said.bShown)
		{
			// A message up already takes it as its next page.
			if (bStands)
			{
				Dialog.Follow(Said.Message, 0);
			}
			else
			{
				if (Said.bAside)
				{
					const FLessons& Manager = Objects.Lessons;
					Dialog.ShowAside(Said.Message, Said.Frames, AsidePace,
						Manager.RevealEnd ? Manager.RevealEnd(Said.Message) : 0.0f, AsideUp);
				}
				else if (Said.How.bTitle)
				{
					Dialog.ShowTitle(Said.Message, Said.How.bButton, Said.Frames);
				}
				else if (Said.How.bButton)
				{
					Dialog.Show(Said.Message);
				}
				else
				{
					Dialog.ShowFor(Said.Message, Said.Frames);
					Dialog.LetStagePlay();
				}
				Dialog.SetLeastFrames(LeastFrames);
				if (Said.How.bGlow)
				{
					Dialog.LetGlow();
				}
				bStands = true;
			}
			Said.bShown = true;
		}
		Said.bThrough = !Said.How.bWaits || !bStands;
	}

	void FLesson::SayRows(FRefinedObjects& Objects, bool bFreshOnly)
	{
		for (std::size_t Index = 0; Index < Rows.size();)
		{
			FRow& Row = Rows[Index];
			if (bFreshOnly && Row.front().Age != 0)
			{
				++Index;
				continue;
			}
			SayOne(Objects, Row.front());
			++Row.front().Age;
			// One through gives way to the next of its row, said at once.
			while (Row.front().bThrough)
			{
				Row.erase(Row.begin());
				if (Row.empty())
				{
					break;
				}
				SayOne(Objects, Row.front());
				++Row.front().Age;
			}
			if (Row.empty())
			{
				Rows.erase(Rows.begin() + static_cast<std::ptrdiff_t>(Index));
				continue;
			}
			++Index;
		}
	}

	void FLesson::AskHelp(int32 Message, int32 Weight)
	{
		// The weightier of two asked in a frame is shown.
		if (Asked.Message == -1 || Asked.Weight <= Weight)
		{
			Asked.Message = Message;
			Asked.Weight = Weight;
		}
	}

	bool FLesson::HelpRead() const
	{
		return Last.Message == -1 || HelpEnd + HelpReadFrames < Last.Clock;
	}

	void FLesson::RefuseMost()
	{
		using enum ELogicalInput;
		for (const ELogicalInput Input : {Square, Cross, Talk, Guard, Triangle, L1Held, Tap, Jump, Charge, DownSquare,
			DownSquareAfter, Skill, KeepEating, Pause})
		{
			Refused.set(static_cast<std::size_t>(Input));
		}
		RefuseSkillCalls();
		bNoPickUp = true;
	}

	void FLesson::RefuseMany()
	{
		using enum ELogicalInput;
		for (const ELogicalInput Input : {Square, Talk, Triangle, L1Held, Tap, DownSquare, DownSquareAfter, Skill,
			KeepEating, Pause})
		{
			Refused.set(static_cast<std::size_t>(Input));
		}
		RefuseSkillCalls();
	}

	void FLesson::RefuseFew(bool bPause)
	{
		Refused.set(static_cast<std::size_t>(ELogicalInput::Triangle));
		Refused.set(static_cast<std::size_t>(ELogicalInput::L1Held));
		if (bPause)
		{
			Refused.set(static_cast<std::size_t>(ELogicalInput::Pause));
		}
		RefuseSkillCalls();
	}

	void FLesson::RefuseSkillCalls()
	{
		for (auto Input = static_cast<std::size_t>(ELogicalInput::FirstSkillCall);
			Input <= static_cast<std::size_t>(ELogicalInput::LastSkillCall); ++Input)
		{
			Refused.set(Input);
		}
	}

	FRefinedEnemy* FLesson::MakeFoe(FRefinedObjects& Objects, int32 Type, int32 Variant, bool bFromLeft, bool bAloft)
	{
		if (!Objects.Playing || Player == nullptr)
		{
			return nullptr;
		}
		const FSpriteAnimationSet* Body = Objects.BodyAnimations(Type, Variant);
		if (Body == nullptr)
		{
			return nullptr;
		}
		std::unique_ptr<FRefinedEnemy> Fresh = MakeRefinedEnemy(Type, Variant, *Body, Objects.Parameters(), Objects.Random());
		if (!Fresh)
		{
			return nullptr;
		}
		FRefinedEnemy& Foe = *Fresh;
		Objects.Adopt(std::move(Fresh));
		// From 800 on one side, to 400 on that side, each on the floor under her height (or 250 above it).
		const float Side = bFromLeft ? -1.0f : 1.0f;
		const std::array<float, 2> Hers = Player->Body.Motion.Position;
		const float FromX = Hers[0] + Side * FoeFrom, ToX = Hers[0] + Side * FoeTo;
		const float Lift = bAloft ? -FoeAloft : 0.0f;
		const std::array<float, 2> From{FromX, FloorUnder(Objects, FromX, Hers[1]) + Lift};
		const std::array<float, 2> To{ToX, FloorUnder(Objects, ToX, Hers[1]) + Lift};
		FEnemyEntrance Entrance;
		Entrance.Mode = WalksIn;
		Entrance.Destination = To;
		Foe.Enter(From[0], From[1], -1.0f, 0, Objects.Settings.Difficulty, Entrance);
		return &Foe;
	}

	FRefinedEnemy* FLesson::MakeFoeAnySide(FRefinedObjects& Objects, int32 Type, int32 Variant, bool bAloft)
	{
		const bool bFromLeft = 0 < Combat::RandomInt(Objects.Random(), 0, 2) % 2;
		return MakeFoe(Objects, Type, Variant, bFromLeft, bAloft);
	}

	FRefinedObject* FLesson::FirstOf(FRefinedObjects& Objects, int32 Type, int32 Variant)
	{
		FActorQuery Query;
		Query.Type = Type;
		Query.Variant = Variant;
		Query.Side = EQuerySide::Any;
		Query.Admits = FActorQuery::Dead | FActorQuery::Hidden | FActorQuery::Airborne | FActorQuery::Down
			| FActorQuery::OffView | FActorQuery::Status5 | FActorQuery::Attached | FActorQuery::Status3;
		return Objects.Query(Query);
	}

	void FLesson::HangHint(FRefinedObjects& Objects, int32 Type, int32 Number)
	{
		constexpr float Above = -80.0f;
		if (const FRefinedObject* Body = FirstOf(Objects, Type))
		{
			Objects.Hints.HangOver(Objects, *Body, Number, Above);
		}
	}

	void FLesson::MarkDone(FRefinedObjects& Objects)
	{
		const FSpriteAnimationSet* Interface = Objects.Screens.InterfaceAnimations();
		if (Player == nullptr || Interface == nullptr)
		{
			return;
		}
		FStageEffect& Mark = Objects.Effects().Make(StageEffectKind::Plain);
		Mark.SetAnimation(*Interface, DoneMark);
		Mark.View = static_cast<int32>(Player->Sprite().DisplayList);
		Mark.Layer = DoneMarkLayer;
		Mark.AttachAtCentre(*Player, false, -1);
	}

	void FLesson::Logic(FRefinedObjects& Objects)
	{
		Refused.reset();
		bNoPickUp = false;
		Asked = {};
		Sequence.Update([this, &Objects](ESequencePhase Phase)
		{
			switch (Phase)
			{
			case ESequencePhase::Before:
				SayRows(Objects, false);
				return true;
			case ESequencePhase::After:
				SayRows(Objects, true);
				return true;
			case ESequencePhase::Step:
				if (Player == nullptr)
				{
					End();
					return false;
				}
				Step(Objects, *Player);
				return !bEnded;
			}
			return true;
		});
		// Its help's letters are counted from the frame its words were set; unasked, it lingers a moment.
		if (Asked.Message != -1)
		{
			Asked.Clock = Asked.Message == Last.Message ? Last.Clock + 1.0f : 0.0f;
			Last = Asked;
			Unasked = 0;
			const FLessons& Manager = Objects.Lessons;
			HelpEnd = Manager.HelpRevealEnd ? Manager.HelpRevealEnd(Asked.Message) : 0.0f;
		}
		else if (Last.Message != -1 && HelpLingers <= ++Unasked)
		{
			Last = {};
		}
	}

	void FLesson::ThirdPass(FRefinedObjects&)
	{
		if (Player != nullptr && Player->HitPoints < KeptAlive)
		{
			Player->HitPoints = Player->MostHitPoints();
		}
	}

	FLessons::FLessons() = default;
	FLessons::~FLessons() = default;

	void FLessons::LearnedSkill(FRefinedObjects& Objects, int32 Skill)
	{
		if (const FSkillRecord* Record = Skills::LevelRecord(Skill, 1); Record != nullptr && 0 < Record->PowCost)
		{
			Objects.Tips.Ask(Objects, Tip::Pow);
		}
		if (Current)
		{
			Current->LearnedSkill(Skill);
		}
	}

	bool FLessons::Done(const FRefinedPlayer& Player, int32 Number)
	{
		return 0 <= Number && static_cast<std::size_t>(Number) < Lessons
			&& Player.Progress.TutorialsDone.test(static_cast<std::size_t>(Number));
	}

	FLesson* FLessons::Start(FRefinedObjects& Objects, int32 Number, bool bOnOwnRound)
	{
		FRefinedObject* Found = Objects.Player();
		FRefinedPlayer* Player = Found != nullptr ? Found->AsPlayer() : nullptr;
		if (Current || Player == nullptr)
		{
			return nullptr;
		}
		Current = MakeLesson(Number, *Player);
		bOwnRound = Current != nullptr && bOnOwnRound;
		bLeaves = false;
		return Current.get();
	}

	void FLessons::Stop()
	{
		Current.reset();
		Sequence.SetStep(0, NoLesson);
		bOwnRound = bLeaves = false;
	}

	void FLessons::Logic(FRefinedObjects& Objects)
	{
		Sequence.Update([this](ESequencePhase Phase)
		{
			if (Phase != ESequencePhase::Step)
			{
				return true;
			}
			switch (Sequence.Steps()[0])
			{
			case NoLesson:
				if (Current)
				{
					Sequence.SetStep(0, InLesson);
				}
				break;
			case InLesson:
				if (!Current || Current->Ended())
				{
					Current.reset();
					Sequence.SetStep(0, NoLesson);
				}
				else if (Current->Finished())
				{
					// Done in her save, and let go; on a round of its own, that round is left.
					Current->Player->Progress.TutorialsDone.set(static_cast<std::size_t>(Current->Number()));
					Current.reset();
					Sequence.SetStep(0, NoLesson);
					bLeaves = std::exchange(bOwnRound, false);
				}
				break;
			}
			return true;
		});
		if (Current)
		{
			Current->Logic(Objects);
			Refused |= Current->RefusedInputs();
		}
		if (bLeaves && Objects.LeaveLesson())
		{
			bLeaves = false;
		}
	}

	void FLessons::ThirdPass(FRefinedObjects& Objects)
	{
		if (Current && !Current->Ended())
		{
			Current->ThirdPass(Objects);
		}
	}

	FLessonHelp FLessons::Help() const
	{
		return Current ? Current->Help() : FLessonHelp{};
	}

	std::bitset<128> FLessons::TakeRefused()
	{
		return std::exchange(Refused, std::bitset<128>{});
	}
}
