#include "Presentation/Classic/ClassicCard.h"

#include "Presentation/Interface/SceneCardView.h"
#include "Presentation/SpriteSubmission.h"
#include "Simulation/Math/Matrix44.h"

#include <algorithm>
#include <array>

namespace Psypher::Presentation
{
	using namespace Simulation;

	namespace
	{
		constexpr std::string_view Reading = "LOADING_A_00", Ground = "L_BASE_A_00", Between = "L_0_0";
		constexpr std::array<std::string_view, 3> Befores{"L_BATTLE", "L_HOME", "L_DRAMA"};
		constexpr std::array<std::string_view, 7> Books{"L_VALKYRIE", "L_POOKA", "L_FAERIE", "L_BLACK", "L_FATE", "L_ENDING", "L_REEL"};
		constexpr std::string_view Prologue = "L_A_A", LastChapter = "L_A_B";
		constexpr int32 ChapterOfEnd = 7;

		constexpr int32 FirstCaption = 0x84D;
		constexpr float CaptionY = 140.0f;

		/** The steps a place's card stands at least, those it goes over, and those the sign over one who goes by comes and goes over. */
		constexpr int32 Stays = 240, Going = 45, GoingOfPasser = 20;
		constexpr float PasserFrom = -500.0f, PasserTo = 400.0f, PasserY = 80.0f, PasserSpeed = 10.0f;

		std::string Numbered(std::string_view Name, int32 Number) { return std::string(Name) + std::to_string(Number); }
		std::string ChapterSign(int32 Chapter)
		{
			return Chapter == 0 ? std::string(Prologue) : Chapter == ChapterOfEnd ? std::string(LastChapter) : Numbered("L_A_", Chapter);
		}
	}

	FClassicCard::FClassicCard(const FClassicPen& InPen) : Pen(InPen), Kind(EKind::Sign), Part(EPart::Stands)
	{
		Signs.push_back(Pen.Sprite(Reading));
	}

	FClassicCard::FClassicCard(const FClassicPen& InPen, const FGoesBy& Who) : Pen(InPen), Kind(EKind::GoesBy), PasserX(PasserFrom)
	{
		Signs.push_back(Pen.Sprite(Reading));
		Passer.Use(Who.Art);
		Passer.Set(Who.Animation);
		Passer.Sprite.DisplayList = static_cast<uint16>(ClassicViews::OverInterface);
	}

	FClassicCard::FClassicCard(const FClassicPen& InPen, const FPlace& Place, const FSpriteSheet& Art, bool bNamed)
		: Pen(InPen), Kind(EKind::Place), OwnPicture(Art.Picture)
	{
		const std::size_t Book = static_cast<std::size_t>(std::clamp(Place.Book, 0, static_cast<int32>(Books.size()) - 1));
		for (const std::string_view Name : {Ground, Befores[static_cast<std::size_t>(Place.Before)]}) { Signs.push_back(Pen.Sprite(Name)); }
		// The signs of the western releases stand beside the Japanese ones.
		const std::string Western = Place.Language == ELanguage::Japanese ? "" : "_00";
		for (const std::string& Name : {std::string(Books[Book]), std::string(Between), ChapterSign(Place.Chapter), Numbered("L_B_", Place.Act)})
		{
			Signs.push_back(Pen.Sprite(Name + Western));
		}
		Own.emplace();
		Own->Set = Art.Sprites;
		Own->Flags |= SpriteFlags::Playing;
		Own->DisplayList = static_cast<uint16>(ClassicViews::Interface);
		Own->SetAnimation(Own->FindAnimation(TitleAnimation), 0.0f, nullptr);
		if (!bNamed) { return; }
		Caption = Pen.Letter(Pen.Message(FirstCaption + CardPlaceNumber(Place.Name)), ClassicViews::Interface, true);
	}

	bool FClassicCard::Leave()
	{
		if (Part == EPart::Stands) { Enter(EPart::Leaves); }
		return Part == EPart::Gone;
	}

	void FClassicCard::Step(bool bPasses)
	{
		++Age;
		++Steps;
		if (Kind == EKind::Place && bPasses) { Enter(EPart::Gone); }
		switch (Part)
		{
		case EPart::Comes:
			if (Kind == EKind::GoesBy) { Enter(EPart::Passes); }
			else if (Stays < Steps) { Enter(EPart::Stands); }
			break;
		case EPart::Passes:
			PasserX += PasserSpeed;
			if (PasserTo < PasserX) { Enter(EPart::Stands); }
			break;
		case EPart::Leaves:
			if ((Kind == EKind::GoesBy ? GoingOfPasser : Going) < Steps) { Enter(EPart::Gone); }
			break;
		default: break;
		}
	}

	uint8 FClassicCard::Light() const
	{
		constexpr int32 Whole = 255;
		const int32 Over = Kind == EKind::GoesBy ? GoingOfPasser : Going;
		if (Part == EPart::Leaves) { return static_cast<uint8>(Whole - Steps * Whole / Over); }
		return static_cast<uint8>(Kind == EKind::GoesBy && Age < Over ? Age * Whole / Over : Whole);
	}

	void FClassicCard::Draw(FDisplayList& List)
	{
		if (Part == EPart::Gone) { return; }
		constexpr std::array<uint8, 4> Black{0, 0, 0, 255};
		const FSpriteColour Lit{Light(), Light(), Light(), 255};
		if (Kind == EKind::GoesBy) { DrawClassicFade(List, ClassicViews::Interface, Black); }
		for (FSprite& Sign : Signs)
		{
			Sign.Colours[0] = Lit;
			Pen.Draw(List, Sign);
		}
		if (Own)
		{
			Own->Colours[0] = Lit;
			Own->Pose();
			QueueSpriteDraws(List, *Own, {}, OwnPicture);
			Own->Step(nullptr);
		}
		if (Caption) { Pen.DrawMiddle(List, *Caption, 0.0f, CaptionY); }
		if (Kind != EKind::GoesBy || Part == EPart::Comes) { return; }
		Passer.Sprite.Matrix = ScaleRotateZXY({1.0f, 1.0f}, {});
		Passer.Sprite.Matrix.Rows[3] = {PasserX, PasserY, 0.0f, 1.0f};
		Passer.Pose(false);
		QueueSpriteDraws(List, Passer.Sprite, Passer.Look, Passer.Picture);
	}
}
