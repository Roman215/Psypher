#include "CockpitGauges.h"

#include "Games/RefinedSpriteResource.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Objects/StageExits.h"
#include "Simulation/Player/RefinedPlayer.h"

#include "../../Simulation/Objects/StagePlaces.h"

#include <algorithm>
#include <cmath>

namespace Psypher::Presentation
{
	namespace
	{
		/** A row's plate, and a tall row's; the next of each where the foe outlevels her. */
		constexpr int32 RowPicture = 0xE9, TallPicture = 0xED;
		constexpr float WordsScale = 0.5f, NameShare = 0.8f;
		constexpr std::array<uint8, 4> Outlevelling{0xFF, 0, 0, 0xFF};
		constexpr int32 FadesInOver = 10;
		/** A row swells no further than this as another joins it; a row that joins one rises this near to it. */
		constexpr float Largest = 1.5f, Joins = 3.0f;
		constexpr float RisesBy = 1.0f, ClosesBy = 3.0f;
		/** The one of the five books' rounds whose boss is told of too. */
		constexpr int32 LastRound = 10;

		namespace Parameter
		{
			constexpr std::size_t LeftX = 5996, RightX = 5997, Y = 5998, Size = 5999, TallSize = 6000, OffsetX = 6001,
				TallOffsetX = 6002, Stays = 6003, Waits = 6004, FadesOutOver = 6005, Swells = 6007, Settles = 6008, WordsX = 6009,
				WordsY = 6010, LevelX = 6011, LevelY = 6012, NameWidth = 6014, NameX = 6015, NameY = 6016, CountX = 6017,
				CountY = 6018, TallFrom = 6019;
		}

		/** A level as each language writes it. */
		std::string LevelText(int32 Level, ELanguage Language)
		{
			const char* Sign = Language == ELanguage::French || Language == ELanguage::Spanish ? "Nv"
				: Language == ELanguage::German ? "St" : Language == ELanguage::Italian ? "Liv" : "Lv";
			return "@v" + std::string(Sign) + std::to_string(Level);
		}

		bool IsLeft(const FRefinedObject& Foe) { return Foe.HitPoints != 0 && Foe.Action() != ObjectAction::Death; }
	}

	class FFoeLists::FRow final : public FWidget
	{
	public:
		FRow(const FInterfaceArtwork& Artwork, const FRefinedObject& Foe, bool bLeft, FRow* InFirst, const FCockpitFrame& Frame,
			uint32 Clock)
			: Type(Foe.ObjectType), Variant(Foe.Variant), FoeLevel(Foe.Level()), First(InFirst), bFollows(InFirst != nullptr),
			bAtLeft(bLeft), Met(Foe.Arrival), Foes{Foe.Arrival}, Woken(Clock),
			Plate(Carry<FSpriteWidget>(Artwork, RowPicture)), Words(Carry<FWidget>()),
			Level(Words.Carry<FTextWidget>(Artwork, EGameFont::C)), Name(Words.Carry<FTextWidget>(Artwork, EGameFont::A)),
			Count(Words.Carry<FTextWidget>(Artwork, EGameFont::A))
		{
			const FRefinedParameters& Parameters = Frame.Objects.Parameters();
			Layer = bFollows ? 0 : 1;
			Plate.Mirror(bAtLeft);
			Words.SetScale(WordsScale);
			for (FTextWidget* Text : {&Level, &Name, &Count})
			{
				Text->Down = ETextAlignment::Centre;
				Text->bShadow = true;
			}
			Name.Across = ETextAlignment::Centre;
			Count.bHidden = true;
			Level.SetText(LevelText(FoeLevel + 1, Artwork.Language));
			if (const FActorSpawnProperties* Row = RefinedActorSpawnProperties(Type, Variant);
				Row != nullptr && static_cast<std::size_t>(Row->Name) < Artwork.EnemyNames.size())
			{
				Name.SetText(Artwork.EnemyNames[static_cast<std::size_t>(Row->Name)]);
			}
			Name.MostWidth = Parameters.Float(Parameter::NameWidth) * NameShare;
			Size = Parameters.Float(Parameter::Size);
			Wish = static_cast<float>(static_cast<int32>(Size));
			Offset = bAtLeft ? 0.0f : static_cast<float>(static_cast<int32>(Parameters.Float(Parameter::OffsetX)));
			bOutlevels = Frame.Player.Level() < FoeLevel;
			Plate.Change(RowPicture + bOutlevels);
		}

		const int32 Type, Variant, FoeLevel;
		/** The first row of its kind, which it goes to join; none once that is gone. */
		FRow* First;
		const bool bFollows;
		/** How much of the list it takes up, and how far it has risen over its place there. */
		float Size = 0.0f, Raised = 0.0f;

		void Wake(uint32 Clock) { Woken = Clock; }

		/** A frame of it, the row over it in its list given; false once it is gone. */
		bool Follow(const FCockpitFrame& Frame, const std::map<uint32, const FRefinedObject*>& Here, FRow* Above, uint32 Clock)
		{
			const FRefinedParameters& Parameters = Frame.Objects.Parameters();
			float Swollen = Scale[0];
			if (Largest < Swollen)
			{
				Swollen = Largest;
				Growth = Parameters.Float(Parameter::Settles);
			}
			SetScale(std::max(Swollen + Growth, 1.0f));
			const auto Foe = Here.find(Met);
			Arrange(Parameters, Above, Foe != Here.end() && Frame.Player.Level() < Foe->second->Level());
			if (bOutlevels)
			{
				Level.Colour.FadeTo(Outlevelling, 0);
			}
			const uint32 Age = Clock - Woken, Stays = static_cast<uint32>(Parameters.Float(Parameter::Stays));
			if (bFollows)
			{
				return First != nullptr && Foe != Here.end() && IsLeft(*Foe->second) && Rise(Parameters, Age, Stays, Clock);
			}
			std::erase_if(Foes, [&Here](uint32 Each)
			{
				const auto Found = Here.find(Each);
				return Found == Here.end() || !IsLeft(*Found->second);
			});
			Count.SetText("x" + std::to_string(Foes.size()));
			if (Foes.empty() || Stays <= Age)
			{
				FadeOut(static_cast<int32>(Parameters.Float(Parameter::FadesOutOver)));
				if (Colour.Fading())
				{
					return true;
				}
				Size -= 1.0f;
				return 0.0f <= Size;
			}
			if (Wish <= Size)
			{
				FadeIn(FadesInOver);
			}
			else
			{
				Size += 1.0f;
			}
			return true;
		}

	private:
		/** Its words in their places; a row whose name is a long one stands tall. */
		void Arrange(const FRefinedParameters& Parameters, FRow* Above, bool bOver)
		{
			if (Parameters.Float(Parameter::TallFrom) < Name.Width() * Name.Scale[0])
			{
				bTall = true;
				Plate.Change(TallPicture + bOver);
				Offset = Offset != 0.0f ? static_cast<float>(static_cast<int32>(Parameters.Float(Parameter::TallOffsetX))) : 0.0f;
				Wish = Parameters.Float(Parameter::TallSize);
				if (Above != nullptr)
				{
					// It stands from the one over it by half of what either takes up.
					Wish = (Wish + Parameters.Float(Above->bTall ? Parameter::TallSize : Parameter::Size)) * 0.5f;
					Above->Size = Wish;
				}
				Wish = static_cast<float>(static_cast<int32>(Wish));
			}
			Words.Position = {(Parameters.Float(Parameter::WordsX) + Offset) * (bAtLeft ? -1.0f : 1.0f),
				Parameters.Float(Parameter::WordsY)};
			Level.Position = {Parameters.Float(Parameter::LevelX), Parameters.Float(Parameter::LevelY)};
			Name.Position = {Parameters.Float(Parameter::NameX), Parameters.Float(Parameter::NameY)};
			Count.Position = {Parameters.Float(Parameter::CountX), Parameters.Float(Parameter::CountY)};
		}

		/** It goes up to the first of its kind, and is gone as it joins it. */
		bool Rise(const FRefinedParameters& Parameters, uint32 Age, uint32 Stays, uint32 Clock)
		{
			if (Age <= static_cast<uint32>(Parameters.Float(Parameter::Waits)))
			{
				return true;
			}
			if (Joins < std::fabs(First->Position[1] - Position[1]) * FStageCockpit::Magnified)
			{
				Raised -= RisesBy;
				if (0.0f < Size)
				{
					Size -= ClosesBy;
				}
				if (Age <= Stays)
				{
					return true;
				}
			}
			First->Foes.push_back(Met);
			First->Growth = Parameters.Float(Parameter::Swells);
			First->Woken = Clock;
			First->Count.SetText("x" + std::to_string(First->Foes.size()));
			First->Count.bHidden = First->Count.bHidden && First->Foes.size() < 2;
			return false;
		}

		const bool bAtLeft;
		/** The foe it was made for, and those it stands for, by their arrivals. */
		const uint32 Met;
		std::vector<uint32> Foes;
		uint32 Woken;
		float Wish = 0.0f, Offset = 0.0f, Growth = 0.0f;
		bool bTall = false, bOutlevels = false;
		FSpriteWidget& Plate;
		FWidget& Words;
		FTextWidget &Level, &Name, &Count;
	};

	class FFoeLists::FList final : public FWidget
	{
	public:
		std::vector<std::unique_ptr<FRow>> Rows;

		FRow* FirstOf(const FRefinedObject& Foe) const
		{
			const auto Found = std::ranges::find_if(Rows, [&Foe](const std::unique_ptr<FRow>& Row)
			{
				return !Row->bFollows && Row->Type == Foe.ObjectType && Row->Variant == Foe.Variant && Row->FoeLevel == Foe.Level();
			});
			return Found != Rows.end() ? Found->get() : nullptr;
		}

		void Follow(const FCockpitFrame& Frame, const std::map<uint32, const FRefinedObject*>& Here, uint32 Clock)
		{
			for (std::size_t Each = 0; Each < Rows.size();)
			{
				if (Rows[Each]->Follow(Frame, Here, Each != 0 ? Rows[Each - 1].get() : nullptr, Clock))
				{
					++Each;
					continue;
				}
				for (const std::unique_ptr<FRow>& Row : Rows)
				{
					Row->First = Row->First != Rows[Each].get() ? Row->First : nullptr;
				}
				Rows.erase(Rows.begin() + static_cast<std::ptrdiff_t>(Each));
			}
			float Down = 0.0f;
			for (const std::unique_ptr<FRow>& Row : Rows)
			{
				Row->Position = {0.0f, Down + Row->Raised};
				Down += Row->Size;
			}
		}

	protected:
		void DrawOwn(FDisplayList& List, const FPlaced&) override
		{
			for (const std::unique_ptr<FRow>& Row : Rows)
			{
				Row->Draw(List, this);
			}
		}

		void StepOwn() override
		{
			for (const std::unique_ptr<FRow>& Row : Rows)
			{
				Row->Step();
			}
		}
	};

	FFoeLists::FFoeLists(const FInterfaceArtwork& InArtwork)
		: Artwork(InArtwork), Left(Carry<FList>()), Right(Carry<FList>())
	{
	}

	FFoeLists::~FFoeLists() = default;

	void FFoeLists::Clear()
	{
		Left.Rows.clear();
		Right.Rows.clear();
		Told.clear();
	}

	void FFoeLists::StandApart(float By)
	{
		Left.Position[0] -= By;
		Right.Position[0] += By;
	}

	void FFoeLists::Follow(const FCockpitFrame& Frame)
	{
		const FRefinedObjects& Objects = Frame.Objects;
		const FRefinedParameters& Parameters = Objects.Parameters();
		// Their places across are the picture's own, whatever the cockpit's scale.
		Left.Position = {Parameters.Float(Parameter::LeftX) / FStageCockpit::Magnified, Parameters.Float(Parameter::Y)};
		Right.Position = {Parameters.Float(Parameter::RightX) / FStageCockpit::Magnified, Parameters.Float(Parameter::Y)};
		++Clock;

		std::map<uint32, const FRefinedObject*> Here;
		for (const FRefinedObject* Body : Objects.Objects())
		{
			if (Body->IsEnemy())
			{
				Here.emplace(Body->Arrival, Body);
			}
		}
		std::erase_if(Told, [&Here](uint32 Each) { return !Here.contains(Each); });
		const bool bFlies = Objects.Exits != nullptr && Objects.Exits->MapStage().Fields->StageType == MapStageType::Shooting;
		for (const auto& [Arrival, Foe] : Here)
		{
			const FActorSpawnProperties* Row = RefinedActorSpawnProperties(Foe->ObjectType, Foe->Variant);
			if (bFlies || Foe->bToldBefore || Foe->bAlternateGrowth || Row == nullptr || !Row->bTold || !Foe->Appeared()
				|| (Foe->BossRank() == EBossRank::Round && Objects.Settings.Round != LastRound)
				|| std::ranges::find(Told, Arrival) != Told.end())
			{
				continue;
			}
			Told.push_back(Arrival);
			const bool bAtLeft = StagePlaces::SideOf(&Objects.Stage(), Frame.Player.Body.Motion.Position[0],
				Foe->Body.Motion.Position[0]) < 0.0f;
			FList& List = bAtLeft ? Left : Right;
			FRow* First = List.FirstOf(*Foe);
			if (First != nullptr)
			{
				First->Wake(Clock);
			}
			List.Rows.push_back(std::make_unique<FRow>(Artwork, *Foe, bAtLeft, First, Frame, Clock));
		}
		Left.Follow(Frame, Here, Clock);
		Right.Follow(Frame, Here, Clock);
	}
}
