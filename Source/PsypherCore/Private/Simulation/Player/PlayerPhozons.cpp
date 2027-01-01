#include "Simulation/Player/RefinedPlayer.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Math/TableSine.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Text/GameTables.h"

#include "../Objects/StagePlaces.h"

#include <algorithm>

namespace Psypher
{
	namespace
	{
		/** Each playable character's absorb points: the ids of its body's parts that carry them, and how many sets it
		 * keeps (Gwendolyn, Cornelius, Mercedes, Oswald, Velvet). */
		struct FAbsorbParts
		{
			std::array<uint32, 4> Ids;
			std::size_t Count;
			std::size_t Sets;
		};
		constexpr FAbsorbParts AbsorbParts[] = {
			{{140}, 1, 1}, {{100}, 1, 1}, {{168}, 1, 1}, {{170}, 1, 1}, {{140, 142, 143, 144}, 4, 2},
		};
		/** Cornelius's fourth corner drawn toward his second by a parameter's share. */
		constexpr int32 Cornelius = 1;
		constexpr std::size_t CorneliusPointRate = 429;
		/** The most phozon points anyone holds, whatever bonuses add. */
		constexpr float MostPhozonPoints = 99.0f;

		/** The frame a track's keyframe names, offset as its sprite asks; none outside the set. */
		const FSpriteFrame* KeyFrame(const Simulation::FSprite& Sprite, const Simulation::FSpriteTrack& Track)
		{
			const FSpriteAnimationSet& Set = *Sprite.Set;
			const int64 Key = static_cast<int64>(Set.Sequences[Track.Sequence].FirstKey) + Track.Start + Track.Key;
			if (Key < 0 || static_cast<int64>(Set.Keys.size()) <= Key)
			{
				return nullptr;
			}
			int32 Offset = 0;
			if (Sprite.FrameOffset != -1)
			{
				Offset = Sprite.FrameOffset;
			}
			else if (Track.Index < Sprite.TrackFrameOffsets.size())
			{
				Offset = Sprite.TrackFrameOffsets[Track.Index];
			}
			const int64 Frame = static_cast<int64>(Set.Keys[static_cast<std::size_t>(Key)].Frame) + Offset;
			if (Frame < 0 || static_cast<int64>(Set.Frames.size()) <= Frame)
			{
				return nullptr;
			}
			return &Set.Frames[static_cast<std::size_t>(Frame)];
		}
	}

	void FRefinedPlayer::DrawPass()
	{
		FRefinedObject::DrawPass();
		GatherAbsorbPoints();
	}

	void FRefinedPlayer::GatherAbsorbPoints()
	{
		AbsorbPoints.clear();
		// A frog draws none in, nor does she in her plain form, which has no such parts.
		if (bFrogForm || Variant < 0 || static_cast<int32>(std::size(AbsorbParts)) <= Variant || BodySprite.Set == nullptr)
		{
			return;
		}
		const FAbsorbParts& Parts = AbsorbParts[Variant];
		const FSpriteAnimationSet& Set = *BodySprite.Set;
		// Each id in turn, through every track's frame, each part of it a set: its fan's six vertices by the track's
		// world matrix, until the character's sets are found.
		for (std::size_t Id = 0; Id < Parts.Count && AbsorbPoints.size() < Parts.Sets; ++Id)
		{
			for (const Simulation::FSpriteTrack& Track : BodySprite.Tracks)
			{
				const FSpriteFrame* Frame = KeyFrame(BodySprite, Track);
				if (Frame == nullptr)
				{
					continue;
				}
				const auto& World = Track.World.Rows;
				for (uint32 Part = Frame->FirstPart; Part < Frame->FirstPart + Frame->Parts
					&& AbsorbPoints.size() < Parts.Sets; ++Part)
				{
					if (Set.Parts[Part].Id != Parts.Ids[Id])
					{
						continue;
					}
					const FSpritePointFan& Fan = Set.PositionFans[Set.Parts[Part].Positions];
					std::array<std::array<float, 2>, 6>& Points = AbsorbPoints.emplace_back();
					for (std::size_t Vertex = 0; Vertex < Points.size(); ++Vertex)
					{
						const float X = Fan[Vertex].X, Y = Fan[Vertex].Y;
						Points[Vertex] = {X * World[0][0] + Y * World[1][0] + World[3][0],
							X * World[0][1] + Y * World[1][1] + World[3][1]};
					}
				}
				if (Parts.Sets <= AbsorbPoints.size())
				{
					break;
				}
			}
		}
		if (Variant == Cornelius && !AbsorbPoints.empty())
		{
			const float Rate = Parameters.Float(CorneliusPointRate);
			std::array<std::array<float, 2>, 6>& Points = AbsorbPoints.front();
			for (std::size_t Axis = 0; Axis < 2; ++Axis)
			{
				Points[4][Axis] = Rate * (Points[4][Axis] - Points[2][Axis]) + Points[2][Axis];
			}
		}
		// Each place across within the stage's lap nearest the camera.
		for (std::array<std::array<float, 2>, 6>& Points : AbsorbPoints)
		{
			for (std::array<float, 2>& Point : Points)
			{
				Point[0] = Objects != nullptr ? Objects->NearerTheView(StagePlaces::WrapX(StageLayout(), Point[0]))
					: Point[0];
			}
		}
	}

	std::array<float, 2> FRefinedPlayer::AbsorbCentre() const
	{
		return AbsorbPoints.empty() ? DamageCentre() : AbsorbPoints.front()[0];
	}

	std::array<float, 2> FRefinedPlayer::AbsorbPoint(const FPhozon& Phozon) const
	{
		if (AbsorbPoints.empty())
		{
			return DamageCentre();
		}
		// The corner of any set nearest the phozon, or the first set's centre.
		std::array<float, 2> Nearest{};
		float Least = 100000.0f;
		for (const std::array<std::array<float, 2>, 6>& Points : AbsorbPoints)
		{
			for (std::size_t Corner = 1; Corner <= 4; ++Corner)
			{
				const float X = Phozon.Place[0] - Points[Corner][0], Y = Phozon.Place[1] - Points[Corner][1];
				const float Squared = X * X + Y * Y;
				if (Squared < Least)
				{
					Nearest = Points[Corner];
					Least = Squared;
				}
			}
		}
		return Least != 100000.0f ? Nearest : AbsorbPoints.front()[0];
	}

	void FRefinedPlayer::TakePhozon(FPhozon& Phozon)
	{
		FRefinedObject::TakePhozon(Phozon);
		// Its worth to her phozon points (raised by her accessories), one more in her stock.
		float Worth = Phozon.Worth;
		if (Inventory.HasBonus(EquipmentBonus::PhozonWorth))
		{
			Worth = Worth * (EquipmentBonus(EquipmentBonus::PhozonWorth) * 0.01f + 1.0f);
		}
		SetPhozonPoints(PhozonPoints + Worth);
		// One of her own, given out of her stock, comes back as it went.
		const ERewardRate Rate = Phozon.Owner == EPhozonOwner::Enemy ? Settings().Options.Port.Rewards.Of(EReward::Phozons)
			: ERewardRate::Original;
		Stock = std::min(Stock + StockTaken.Of(1, Rate), StockLimit);
		// A phozon carries no experience of its own, but its take checks her level against what she has.
		GainExperience(0);
		if (Phozon.Owner == EPhozonOwner::Enemy)
		{
			if (const int32 Healed = PhozonHeal(); Healed != 0)
			{
				Heal(Healed, false);
			}
			if (Objects != nullptr)
			{
				Objects->Trophies.TakePhozon(Progress);
			}
		}
		BoostGauge();
	}

	float FRefinedPlayer::MostOfPhozonPoints() const
	{
		// Her status's most, and what her learned skills' second bonuses and her accessories add.
		float Raised = CurrentStatus.PhozonPointsMax + static_cast<float>(Gauge.Bonuses[1]);
		if (Inventory.HasBonus(EquipmentBonus::MostPhozonPoints))
		{
			Raised = Raised + EquipmentBonus(EquipmentBonus::MostPhozonPoints);
		}
		return std::min(MostPhozonPoints, Raised);
	}

	void FRefinedPlayer::SetPhozonPoints(float Points)
	{
		const float Most = MostOfPhozonPoints();
		const float Held = Most > Points ? Points : Most;
		PhozonPoints = 0.0f > Held ? 0.0f : Held;
	}

	bool FRefinedPlayer::EmitPhozon(int32 Age, int32 Interval, int32 Wait)
	{
		constexpr int32 FirstFrame = 9;
		if (Age < FirstFrame || Age % Interval != 0 || Stock == 0 || Objects == nullptr)
		{
			return false;
		}
		FPhozon* Phozon = Objects->Phozons().Take(EPhozonOwner::Player, true);
		Stock = std::min(Stock - 1, StockLimit);
		if (Phozon == nullptr)
		{
			return false;
		}
		Phozon->AbsorbWait = Wait;
		std::size_t Set = 0;
		if (!AbsorbPoints.empty())
		{
			Set = Random.Next() % static_cast<uint32>(AbsorbPoints.size());
		}
		const std::array<float, 2> From = AbsorbPoints.empty() ? std::array<float, 2>{} : AbsorbPoints[Set][0];
		Phozon->Place = From;
		// Thrown up ahead of her, at a drawn angle up to a right angle.
		float Angle = Combat::RandomBetween(Random, 0.0f, -90.0f);
		if (FacingX < 0.0f)
		{
			Angle = -180.0f - Angle;
		}
		std::array<float, 2> Way{1.0f, 0.0f};
		Simulation::TurnPoint(GameQuarterSine(), Angle * 0.017453292f, Way[0], Way[1]);
		Phozon->Speed = {3.0f * Way[0], 3.0f * Way[1]};
		if (Objects->Sparkles().Request(From))
		{
			RaisePhozonGlow(From);
		}
		return true;
	}
}
