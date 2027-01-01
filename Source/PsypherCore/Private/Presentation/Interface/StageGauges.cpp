#include "CockpitGauges.h"

#include "Presentation/Classic/ClassicGauges.h"
#include "Presentation/Interface/InterfaceLines.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Objects/StageExits.h"
#include "Simulation/Objects/StagePlaces.h"
#include "Simulation/Player/RefinedPlayer.h"
#include "Simulation/Items/WorldItem.h"

#include <algorithm>
#include <cmath>

namespace Psypher::Presentation
{
	namespace
	{
		constexpr int32 HerPicture = 0xF9, FoePicture = 0xFA, GuardPicture = 0xFB;
		/** The tracks of hers: her POW, her hit points and the alarm of few of them. */
		constexpr int32 PowerTrack = 0, PointsTrack = 1, AlarmTrack = 2;
		constexpr int32 Whole = 100, Few = 40;

		/** The player's choice of these gauges. */
		namespace Choice
		{
			constexpr uint8 HersAlone = 1, FoesAlone = 2, None = 3;
		}

		constexpr int32 GuardWaits = 20, GuardComesOver = 30;
		constexpr float GuardAbove = 32.0f;
		/** The box of a foe's pose whose corner its guard's gauge stands at. */
		constexpr uint32 FoeGuardBox = 12;

		/** How much of an item's name is seen while she has yet to come to it. */
		constexpr uint8 OutOfReach = 0x96;

		/** A rose's count in the interface's lines, and how high over it that stands. */
		constexpr std::size_t RoseLine = 0x9E;
		constexpr float OverRose = -250.0f;

		namespace Parameter
		{
			/** Her guard gauge's place beside her, by who she is, across then down; then as a frog. */
			constexpr std::size_t GuardBeside = 6583, GuardBesideFrog = 6593;
			constexpr std::size_t NameOverItem = 5867;
			constexpr std::size_t RoseReach = 5875;
		}

		/** A foe that waits unseen beside the original's picture: a wider one would show its gauge by itself. */
		bool WaitsBeside(const FRefinedObjects& Objects, const FRefinedObject& Body)
		{
			constexpr float HalfView = 400.0f, HalfGauge = 60.0f;
			const FStageCameraPose& Camera = Objects.Camera().Pose();
			const float Away = std::abs(Objects.NearerTheView(Body.GaugeStandsBy().Body.Motion.Position[0]) - Camera.X);
			return Body.HiddenFromView() && HalfView + HalfGauge < Away * Camera.Zoom;
		}

		bool IsGone(const FRefinedObject& Body) { return Body.HitPoints == 0 || Body.Action() == ObjectAction::Death; }

		int32 Hundredths(float Share) { return static_cast<int32>(Share * static_cast<float>(Whole)); }
	}

	FFeetGauge::FFeetGauge(const FInterfaceArtwork& Artwork, bool bInHers) : FSpriteWidget(Artwork, bInHers ? HerPicture : FoePicture), bHers(bInHers) {}

	void FFeetGauge::Show(float Points, float InPower)
	{
		PointsShare = Points;
		PowerShare = InPower;
		if (!bHers)
		{
			StandAt(Points);
			return;
		}
		SetTrackShare(PowerTrack, Hundredths(InPower));
		SetTrackShare(PointsTrack, Hundredths(Points));
		ShowTrack(AlarmTrack, Hundredths(Points) < Few);
	}

	void FFeetGauge::DrawOwn(FDisplayList& List, const FPlaced& At)
	{
		if (!bDrawnElsewhere)
		{
			FSpriteWidget::DrawOwn(List, At);
		}
	}

	FSmallGauges::FSmallGauges(const FInterfaceArtwork& InArtwork)
		: Artwork(InArtwork), HerWindow(Carry<FStageWindow>()), FoeWindow(Carry<FStageWindow>()),
		Hers(HerWindow.Carry<FFeetGauge>(InArtwork, true))
	{
	}

	void FSmallGauges::ShowHers(const FRefinedPlayer& Player)
	{
		const int32 Most = static_cast<int32>(Player.Gauge.MaxPower), Has = static_cast<int32>(Player.Gauge.Power);
		Hers.Show(Player.HitPointShare(), 0 < Most ? static_cast<float>(Has) / static_cast<float>(Most) : 1.0f);
	}

	void FSmallGauges::DrawOwn(FDisplayList& List, const FPlaced& At)
	{
		if (!bOfClassic)
		{
			return;
		}
		const auto Draw = [&](const FFeetGauge& Gauge, const FStageWindow& Within)
		{
			if (!Gauge.bHidden && Within.Colour.Now[3] != 0)
			{
				DrawClassicLifeGauge(List, static_cast<uint32>(At.View), Gauge.Position, Gauge.PointsShare,
					Gauge.bHers ? std::optional(Gauge.PowerShare) : std::nullopt, true, Within.Colour.Now[3]);
			}
		};
		for (const FFeetGauge* Foe : Foes)
		{
			Draw(*Foe, FoeWindow);
		}
		Draw(Hers, HerWindow);
	}

	void FSmallGauges::Follow(const FCockpitFrame& Frame)
	{
		const FRefinedPlayer& Player = Frame.Player;
		const FRefinedObjects& Objects = Frame.Objects;
		const uint8 Choice = Objects.Settings.Options.SmallGauges;
		const bool bMay = !AtHerItems(Player) && !Player.AtRestaurant();
		const bool bPeaceful = Objects.Exits != nullptr && Objects.Exits->MapStage().IsPeaceful();
		const bool bWhole = Player.HitPoints == Player.MostHitPoints()
			&& static_cast<int32>(Player.Gauge.Power) == static_cast<int32>(Player.Gauge.MaxPower);
		HerWindow.FollowPlay(Frame, bMay && !bPeaceful && !bWhole && Choice != Choice::FoesAlone && Choice != Choice::None);
		FoeWindow.FollowPlay(Frame, bMay && Choice != Choice::HersAlone && Choice != Choice::None);

		const auto Stand = [&Objects, this](FFeetGauge& Gauge, const FRefinedObject& Body)
		{
			const std::array<float, 2>& Place = Body.GaugeStandsBy().Body.Motion.Position;
			Gauge.bHidden = false;
			Gauge.bDrawnElsewhere = bOfClassic;
			Gauge.Position = {Objects.NearerTheView(Place[0]), Place[1]};
		};
		Hers.bHidden = true;
		if (Player.Character != PlayerCharacter::Alice && Player.ShowsSmallGauge())
		{
			Stand(Hers, Player);
			ShowHers(Player);
		}
		std::size_t Used = 0;
		for (const FRefinedObject* Body : Objects.Objects())
		{
			if (Body == &Player || !Body->IsEnemy() || !Body->Appeared() || IsGone(*Body) || !Body->HasSmallGauge()
				|| !Body->ShowsSmallGauge() || WaitsBeside(Objects, *Body))
			{
				continue;
			}
			if (Used == Foes.size())
			{
				Foes.push_back(&FoeWindow.Carry<FFeetGauge>(Artwork, false));
			}
			FFeetGauge& Gauge = *Foes[Used++];
			Stand(Gauge, *Body);
			Gauge.Show(Body->HitPointShare());
		}
		for (; Used < Foes.size(); ++Used)
		{
			Foes[Used]->bHidden = true;
		}
	}

	FGuardGauges::FOne::FOne(const FInterfaceArtwork& Artwork) : Picture(Artwork, GuardPicture), Waits(GuardWaits)
	{
		Picture.Colour.FadeAlphaTo(0, 0);
	}

	void FGuardGauges::Follow(const FCockpitFrame& Frame)
	{
		const FRefinedObjects& Objects = Frame.Objects;
		const FRefinedParameters& Parameters = Objects.Parameters();
		for (const auto& [Arrival, Guard] : Guards)
		{
			Guard->bKept = false;
		}
		for (const FRefinedObject* Body : Objects.Objects())
		{
			const bool bHers = Body == &Frame.Player;
			if (!(bHers || Body->IsEnemy()) || !Body->Appeared() || !Body->OnGuard())
			{
				continue;
			}
			const auto [Found, bNew] = Guards.try_emplace(Body->Arrival);
			if (bNew)
			{
				Found->second = std::make_unique<FOne>(Artwork);
			}
			FOne& Guard = *Found->second;
			Guard.bKept = true;
			if (!bNew && 0 <= Guard.Waits && Guard.Waits-- == 0)
			{
				Guard.Picture.Colour.FadeAlphaTo(0xFF, GuardComesOver);
			}

			std::array<float, 2> Place = Body->Body.Motion.Position;
			Place[1] -= Body->ScaledWidth() * 2.0f + GuardAbove;
			if (bHers)
			{
				const int32 Who = Frame.Player.Character;
				constexpr int32 FirstWithout = PlayerCharacter::Alice;
				if (Frame.Player.InFrogForm() || Who < FirstWithout)
				{
					const std::size_t Beside = Frame.Player.InFrogForm() ? Parameter::GuardBesideFrog
						: Parameter::GuardBeside + 2 * static_cast<std::size_t>(Who);
					Place[0] += Parameters.Float(Beside) * Frame.Player.Facing();
					Place[1] += Parameters.Float(Beside + 1);
				}
			}
			else if (const std::optional<std::array<float, 2>> Corner = Body->BoxCorner(FoeGuardBox, 0))
			{
				Place = *Corner;
			}
			Guard.Picture.Position = {Objects.NearerTheView(Place[0]), Place[1]};
			Guard.Picture.SetScale(1.0f / Objects.Camera().Pose().Zoom);
			Guard.Picture.StandAt(Body->GuardShare());
		}
		std::erase_if(Guards, [](const auto& Each) { return !Each.second->bKept; });
	}

	void FGuardGauges::DrawOwn(FDisplayList& List, const FPlaced&)
	{
		for (const auto& [Arrival, Guard] : Guards)
		{
			Guard->Picture.Draw(List, this);
		}
	}

	void FGuardGauges::StepOwn()
	{
		for (const auto& [Arrival, Guard] : Guards)
		{
			Guard->Picture.Step();
		}
	}

	FReachedItemName::FReachedItemName(const FInterfaceArtwork& InArtwork)
		: Artwork(InArtwork), Window(Carry<FStageWindow>()), Plate(Window.Carry<FNamePlate>(InArtwork))
	{
		Plate.View = CarriersView;
		Plate.bHidden = true;
	}

	void FReachedItemName::Follow(const FCockpitFrame& Frame)
	{
		Window.FollowPlay(Frame);
		const FRefinedObject* Item = Frame.Player.ItemInReach();
		if (Item == nullptr || !Item->IsWorldItem() || !static_cast<const FWorldItem*>(Item)->MayBeTaken())
		{
			Plate.bHidden = true;
			Named = 0;
			return;
		}
		Plate.bHidden = false;
		if (std::exchange(Named, Item->Arrival) != Item->Arrival)
		{
			Plate.SetName(ItemLabel(static_cast<const FWorldItem*>(Item)->Item(), Artwork), false);
			Plate.Unfold(OutOfReach);
		}
		else if (Plate.StandsOpen())
		{
			Plate.SetNameOpacity(Frame.Player.ReachesItem() ? 0xFF : OutOfReach);
		}
		const std::array<float, 2>& Place = Item->Body.Motion.Position;
		Plate.Position = {Frame.Objects.NearerTheView(Place[0]), Place[1] + Frame.Objects.Parameters().Float(Parameter::NameOverItem)};
	}

	FRoseCounts::FRoseCounts(const FInterfaceArtwork& InArtwork) : Artwork(InArtwork), Window(Carry<FStageWindow>()) {}

	FRoseCounts::FOne& FRoseCounts::CountOf(uint32 Rose)
	{
		if (const auto Found = std::ranges::find(Counts, Rose, &FOne::Rose); Found != Counts.end())
		{
			return *Found;
		}
		auto Free = std::ranges::find(Counts, 0u, &FOne::Rose);
		if (Free == Counts.end())
		{
			Free = Counts.insert(Free, {&Window.Carry<FNamePlate>(Artwork)});
			Free->Plate->View = CarriersView;
			Free->Plate->bHidden = true;
		}
		Free->Rose = Rose;
		return *Free;
	}

	void FRoseCounts::Follow(const FCockpitFrame& Frame)
	{
		Window.FollowPlay(Frame);
		for (FOne& One : Counts)
		{
			One.bKept = false;
		}
		const FRefinedObjects& Objects = Frame.Objects;
		const float Hers = Frame.Player.Body.Motion.Position[0], Reach = Objects.Parameters().Float(Parameter::RoseReach);
		for (const FRefinedObject* Body : Objects.Objects())
		{
			const std::optional<std::array<int32, 2>> Phozons = Body->PhozonsToGive();
			if (!Phozons)
			{
				continue;
			}
			const std::array<FLineFilling, 2> Figures{(*Phozons)[0], (*Phozons)[1]};
			const std::string Line = FillLine(Artwork.Line(RoseLine), Figures);
			const bool bNew = std::ranges::find(Counts, Body->Arrival, &FOne::Rose) == Counts.end();
			FOne& One = CountOf(Body->Arrival);
			FNamePlate& Plate = *One.Plate;
			One.bKept = true;
			if (bNew)
			{
				Plate.SetName(Line, false);
			}
			Plate.Reword(Line);
			const std::array<float, 2>& Place = Body->Body.Motion.Position;
			const float Away = std::fabs(StagePlaces::NearerX(&Objects.Stage(), Hers, Place[0]) - Hers);
			if (Plate.bHidden && Away < Reach && !Objects.Hints.HangsOver(*Body))
			{
				Plate.bHidden = false;
				Plate.Unfold();
			}
			Plate.bHidden |= Reach < Away;
			Plate.Position = {Objects.NearerTheView(Place[0]), Place[1] + OverRose};
		}
		for (FOne& One : Counts)
		{
			if (!One.bKept)
			{
				One.Plate->bHidden = true;
				One.Rose = 0;
			}
		}
	}
}
