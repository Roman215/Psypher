#include "CockpitGauges.h"

#include "Presentation/Interface/RefinedInClassic.h"
#include "Presentation/Interface/SmallMap.h"
#include "Presentation/Interface/StageRadar.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Objects/StageExits.h"
#include "Simulation/Player/RefinedPlayer.h"

#include <algorithm>

namespace Psypher::Presentation
{
	namespace
	{
		/** The view of the fixed picture, and the one that moves with the stage. */
		constexpr int32 PictureView = 49, StageView = 46;
		constexpr int32 ShowsAfter = 60;
		namespace Parameter
		{
			constexpr std::size_t TopGroupY = 5992, BottomGroupY = 5993;
			/** Each a place across, then down. */
			constexpr std::size_t MainGauge = 6027, States = 6031, Phozons = 6036, Purse = 6041, Bag = 6046, PowerUp = 6050,
				Radar = 6052, Bosses = 6057, SmallMap = 6342;
		}
	}

	template <typename T>
	T& FStageCockpit::Make(FWidget& Group, const FInterfaceArtwork& Artwork, std::size_t Place, ESide Side)
	{
		T& Made = Group.Carry<T>(Artwork);
		Gauges.push_back({&Made, &Made, Place, Side});
		return Made;
	}

	FStageCockpit::FStageCockpit(const FInterfaceArtwork& Artwork)
		: Top(Root.Carry<FWidget>()), Bottom(Root.Carry<FWidget>()),
		Radar(Make<FStageRadar>(Root, Artwork, Parameter::Radar, ESide::Middle)),
		RoundMap(Make<FSmallMap>(Root, Artwork, Parameter::SmallMap, ESide::Right)), Waits(ShowsAfter)
	{
		Root.View = PictureView;
		Root.SetScale(Magnified);
		Stage.View = StageView;
		Make<FPhozonWindow>(Root, Artwork, Parameter::Phozons, ESide::Right);
		Make<FPowerUpGauge>(Root, Artwork, Parameter::PowerUp, ESide::Left);
		States = &Make<FStateIcons>(Top, Artwork, Parameter::States, ESide::Left);
		Make<FBlessingIcons>(Top, Artwork, Parameter::States, ESide::Left);
		Bosses = &Make<FBossBars>(Bottom, Artwork, Parameter::Bosses, ESide::Middle);
		Foes = &Root.Carry<FFoeLists>(Artwork);
		Hers = &Make<FMainGauge>(Root, Artwork, Parameter::MainGauge, ESide::Left);
		Make<FPurseWindow>(Root, Artwork, Parameter::Purse, ESide::Right);
		Make<FBagWindow>(Root, Artwork, Parameter::Bag, ESide::Right);
		const auto Stand = [](auto& Made) { return FGauge{&Made, &Made, 0}; };
		Small = &Stage.Carry<FSmallGauges>(Artwork);
		OnStage.push_back(Stand(*Small));
		Guards = Stand(Stage.Carry<FGuardGauges>(Artwork));
		ItemName = Stand(Stage.Carry<FReachedItemName>(Artwork));
		OnStage.push_back(Stand(Stage.Carry<FRoseCounts>(Artwork)));
		OnStage.push_back(Stand(Stage.Carry<FExperienceWindow>(Artwork)));
		Hints = &Stage.Carry<FHintBubbles>(Artwork);
		OnStage.push_back(Stand(*Hints));
	}

	FStageCockpit::~FStageCockpit() = default;

	void FStageCockpit::GiveWay(bool bToClassic)
	{
		Hers->Hide(bToClassic);
		Bosses->bHidden = bToClassic;
		Small->bOfClassic = bToClassic;
		for (int32 State = 0; State < StatusNumber::Count; ++State)
		{
			States->LeftOut.set(static_cast<std::size_t>(State), bToClassic && FRefinedInClassic::HasRow(State));
		}
	}

	uint8 FStageCockpit::HerOpacity() const { return Hers->Colour.Now[3]; }

	void FStageCockpit::EnterStage()
	{
		Waits = ShowsAfter;
		Foes->Clear();
	}

	void FStageCockpit::Update(const FRefinedPlayer& Player, const FRefinedObjects& Objects, const FStageScreens& Screens,
		float Beside)
	{
		const FRefinedParameters& Parameters = Objects.Parameters();
		// The groups stand at the picture's own heights, whatever the cockpit's scale.
		Top.Position[1] = Parameters.Float(Parameter::TopGroupY) / Magnified;
		Bottom.Position[1] = Parameters.Float(Parameter::BottomGroupY) / Magnified;
		// Away while a banner crosses the picture, and through a finishing art.
		const bool bAway = Screens.CockpitAway();
		Root.bHidden = 0 < Waits || 0 <= Screens.Banner.Playing() || bAway || Screens.bCockpitAwayNow || Player.InFinishingArt();
		Waits = std::max(Waits - 1, 0);
		const FCockpitFrame Frame(Player, Objects, Screens);
		for (const FGauge& Made : Gauges)
		{
			// The round's map alone is placed on the picture itself.
			const float Unit = Made.Part == &RoundMap ? 1.0f : Magnified;
			Made.Part->Position = {Parameters.Float(Made.Place) + static_cast<float>(Made.Side) * Beside / Unit,
				Parameters.Float(Made.Place + 1)};
			Made.Gauge->Follow(Frame);
		}
		// Neither the radar nor the map in no round or on a stage joined to its home; the map alone not on a stage flown
		// through, nor before the Last Dragon.
		Radar.bHidden = Objects.Exits == nullptr || Objects.Exits->MapStage().bJoinsHome;
		RoundMap.bHidden = Radar.bHidden || Objects.Flown() || Objects.AgainstLastDragon();
		Foes->Follow(Frame);
		Foes->StandApart(Beside / Magnified);
		for (const FGauge& Made : OnStage)
		{
			Made.Part->bHidden = Root.bHidden;
			Made.Gauge->Follow(Frame);
		}
		Guards.Part->bHidden = bAway;
		ItemName.Part->bHidden = Root.bHidden;
		if (!bAway)
		{
			Guards.Gauge->Follow(Frame);
			ItemName.Gauge->Follow(Frame);
		}
	}

	void FStageCockpit::Hide(bool bStage, bool bMaps)
	{
		Stage.bUnseen = bStage;
		Radar.bUnseen = RoundMap.bUnseen = bStage || bMaps;
		ItemName.Part->bUnseen = Hints->bUnseen = bMaps;
	}

	void FStageCockpit::Draw(FDisplayList& List)
	{
		Root.Draw(List);
		Stage.Draw(List);
	}

	void FStageCockpit::SetRoundMap(FRoundMapView* Map) { RoundMap.SetRound(Map); }

	void FStageCockpit::Step()
	{
		Root.Step();
		Stage.Step();
	}
}
