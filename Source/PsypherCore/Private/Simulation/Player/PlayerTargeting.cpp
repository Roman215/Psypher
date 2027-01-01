#include "Simulation/Player/Cornelius.h"
#include "Simulation/Player/Gwendolyn.h"

#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Objects/StagePlaces.h"
#include "Simulation/Player/PlayerMotion.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	namespace
	{
		namespace Parameter
		{
			/** The homing's reach ahead and behind, the share of the way it moves a frame and its top speed. */
			constexpr std::size_t HomingFront = 384, HomingBack = 385, HomingRate = 382, HomingTopSpeed = 383;
			/** The running charge's band of heights about her centre, and its reach ahead across. */
			constexpr std::size_t ChaseAbove = 289, ChaseBelow = 290, ChaseAhead = 291;
			/** The plunge's chase: its reach across about his centre, and down. */
			constexpr std::size_t PlungeChaseAcross = 292, PlungeChaseDown = 293;
		}

		constexpr float None = 100000.0f;

		/** A box's left and right edges, or both none (0) when the box is empty. */
		std::array<float, 2> Edges(const FStrikeBox& Box)
		{
			return Box.Empty() ? std::array<float, 2>{0.0f, 0.0f} : std::array<float, 2>{Box.X0, Box.X1};
		}

		/** How far apart two bodies stand across, less half of each one's width at its scale (none when they meet). */
		float DistanceBetween(const FRefinedObject& From, const FRefinedObject& To, const FStageCameraLayout* Stage)
		{
			const auto& A = From.Body.Motion.Position;
			const std::array<float, 2> B{StagePlaces::NearerX(Stage, A[0], To.Body.Motion.Position[0]),
				To.Body.Motion.Position[1]};
			const float Distance = StagePlaces::Distance(A, B, StagePlaces::EMeasure::Across);
			return std::max(0.0f, Distance + From.ScaledWidth() * -0.5f
				+ To.ScaledWidth() * -0.5f);
		}
	}

	float FRefinedPlayer::TargetX(float Front, float Back, float Rate, bool bBoxes)
	{
		// Homing on an enemy above is the easy difficulties' alone.
		const EDifficulty Difficulty = Settings().Difficulty;
		if (Rate < 0.0f && static_cast<uint32>(Difficulty) < 4u && ((3u >> static_cast<uint32>(Difficulty)) & 1u) == 0)
		{
			return None;
		}
		if (Objects == nullptr)
		{
			return None;
		}
		const float X = Body.Motion.Position[0];
		float LeftOffset = 0.0f, RightOffset = 0.0f;
		if (bBoxes)
		{
			// Her reach: the inner edges of her attack's box and her body's (either alone when the other is missing).
			const auto [BodyLeft, BodyRight] = Edges(LocalBoxes.Kinds[StrikeKind::Body]);
			LeftOffset = BodyLeft;
			RightOffset = BodyRight;
			const FStrikeBox& Strike = LocalBoxes.Kinds[StrikeKind::Attack];
			if (!Strike.Empty())
			{
				LeftOffset = BodyLeft == 0.0f || BodyLeft < Strike.X0 ? Strike.X0 : BodyLeft;
				RightOffset = BodyRight == 0.0f || Strike.X1 < BodyRight ? Strike.X1 : BodyRight;
			}
		}
		const float Left = X + LeftOffset, Right = X + RightOffset;

		// The enemies about her within the farther reach, nearest first: of those above her (or below), the nearest
		// in height.
		FActorQuery Query;
		Query.Source = this;
		Query.Radius = std::max(Front, Back);
		Query.Admits = FActorQuery::Airborne | FActorQuery::Down | FActorQuery::OffView | FActorQuery::Status5
			| FActorQuery::Attached | FActorQuery::Status3;
		std::vector<FRefinedObject*> Found;
		Objects->Query(Query, &Found);
		const float Y = Body.Motion.Position[1];
		float BestY = Rate * 100000.0f;
		const FRefinedObject* Best = nullptr;
		for (const FRefinedObject* Candidate : Found)
		{
			if (Candidate->HitPoints == 0)
			{
				continue;
			}
			const float CandidateY = Candidate->Body.Motion.Position[1];
			if (0.0f <= Rate ? CandidateY < Y : Y < CandidateY)
			{
				continue;
			}
			if (Candidate->AsShot() != nullptr || const_cast<FRefinedObject*>(Candidate)->AsEnemy() == nullptr
				|| Candidate->Group != 0)
			{
				continue;
			}
			if (0.0f <= Rate ? CandidateY < BestY : BestY < CandidateY)
			{
				BestY = CandidateY;
				Best = Candidate;
			}
		}
		if (Best == nullptr)
		{
			return None;
		}

		// The place across that brings her reach to the enemy's body, and how far she is from it.
		const float TargetX = NearerX(X, Best->Body.Motion.Position[0]);
		const FStrikeBox& Its = Best->Boxes().Kinds[StrikeKind::Body];
		const float TargetLeft = TargetX + std::min(0.0f, Its.X0);
		float Place = 0.0f, Gap = 0.0f;
		if (Right < TargetLeft)
		{
			Gap = TargetLeft - Right;
			Place = TargetLeft - std::fabs(RightOffset);
		}
		else
		{
			const float TargetRight = TargetX + std::max(0.0f, Its.X1);
			if (TargetRight < Left)
			{
				Gap = Left - TargetRight;
				Place = TargetRight + std::fabs(LeftOffset);
			}
			else
			{
				uint32 Sides = 0;
				if (Left < TargetLeft)
				{
					Gap = Left - TargetLeft;
					Place = TargetLeft - std::fabs(RightOffset);
					Sides = 1;
				}
				if (TargetRight < Right)
				{
					Gap = TargetRight - Right;
					Place = TargetRight + std::fabs(LeftOffset);
					Sides |= 2;
				}
				if (Sides == 0 || Sides == 3)
				{
					Gap = 0.0f;
					if (!bBoxes)
					{
						Place = TargetX;
					}
					else if (std::fabs(TargetRight - Right) <= std::fabs(Left - TargetLeft))
					{
						Place = TargetRight + std::fabs(LeftOffset);
					}
					else
					{
						Place = TargetLeft - std::fabs(RightOffset);
					}
				}
			}
		}
		const bool bAhead = (0.0f < FacingX && 0.0f < SideOf(X, Place)) || (FacingX < 0.0f && SideOf(X, Place) < 0.0f);
		return (bAhead && Gap <= Front) || (!bAhead && Gap <= Back) ? Place : None;
	}

	bool FRefinedPlayer::HomeOnTarget(float Rate, bool bTurn, bool bBoxes)
	{
		const float Front = Parameters.Float(Parameter::HomingFront), Back = Parameters.Float(Parameter::HomingBack);
		const float Share = Parameters.Float(Parameter::HomingRate);
		const float TopSpeed = Parameters.Float(Parameter::HomingTopSpeed);
		const float Place = TargetX(Front, Back, Rate, bBoxes);
		if (Place == None)
		{
			return false;
		}
		VelocityX = PlayerMotion::ClampMagnitude((Place - Body.Motion.Position[0]) * Share, TopSpeed);
		const float X = Body.Motion.Position[0];
		const bool bAhead = (0.0f < FacingX && 0.0f < SideOf(X, Place)) || (FacingX < 0.0f && SideOf(X, Place) < 0.0f);
		if (bTurn && !bAhead)
		{
			FacingX = -FacingX;
		}
		return true;
	}

	FRefinedObject* FRefinedPlayer::ChargeTarget() const
	{
		if (Objects == nullptr)
		{
			return nullptr;
		}
		const std::array<float, 2> Centre = DamageCentre();
		const float Above = Parameters.Float(Parameter::ChaseAbove), Below = Parameters.Float(Parameter::ChaseBelow);
		const float Ahead = Parameters.Float(Parameter::ChaseAhead);
		FRefinedObject* Best = nullptr;
		uint32 BestStanding = 3;
		float BestDistance = 100000.0f;
		const float X = Body.Motion.Position[0];
		for (FRefinedObject* Candidate : Objects->Objects())
		{
			if (Candidate == this || Candidate->AsShot() != nullptr || Candidate->AsEnemy() == nullptr
				|| Candidate->Group != 0)
			{
				continue;
			}
			const float BodyX = Candidate->Body.Motion.Position[0];
			const bool bAhead = (0.0f < FacingX && 0.0f < SideOf(X, BodyX)) || (FacingX < 0.0f && SideOf(X, BodyX) < 0.0f);
			if (!bAhead)
			{
				continue;
			}
			const float BodyY = Candidate->Body.Motion.Position[1];
			if (BodyY < Centre[1] + Above || Centre[1] + Below < BodyY)
			{
				continue;
			}
			if (Ahead < DistanceBetween(*this, *Candidate, StageLayout()))
			{
				continue;
			}
			const std::array<float, 2> Its = Candidate->DamageCentre();
			const float Distance = std::sqrt((Its[0] - Centre[0]) * (Its[0] - Centre[0])
				+ (Its[1] - Centre[1]) * (Its[1] - Centre[1]));
			// Down ones first, then standing ones, then the dead; in the original a later one of the same standing (or a
			// nearer one of any) takes the place of the one found before it, the fix the nearest of the best standing.
			const uint32 Standing = Candidate->Action() == ObjectAction::Down ? 0u : (Candidate->HitPoints != 0 ? 1u : 2u);
			const bool bTaken = Settings().ChargeTarget == EChargeTarget::Original
				? Standing <= BestStanding || Distance < BestDistance
				: Standing < BestStanding || (Standing == BestStanding && Distance < BestDistance);
			if (bTaken)
			{
				Best = Candidate;
				BestStanding = Standing;
				BestDistance = Distance;
			}
		}
		return Best;
	}

	bool FCornelius::FindPlungeTarget(bool bAhead)
	{
		PlungeTarget = nullptr;
		if (Objects == nullptr)
		{
			return false;
		}
		const std::array<float, 2> Centre = DamageCentre();
		const float Down = Parameters.Float(Parameter::PlungeChaseDown);
		const float Across = Parameters.Float(Parameter::PlungeChaseAcross);
		const float X = Body.Motion.Position[0];
		float BestDistance = 100000.0f;
		bool bFound = false;
		for (FRefinedObject* Candidate : Objects->Objects())
		{
			if (Candidate == this || Candidate->AsShot() != nullptr || Candidate->AsEnemy() == nullptr
				|| Candidate->Group != 0)
			{
				continue;
			}
			const float BodyX = Candidate->Body.Motion.Position[0];
			const bool bIsAhead = (0.0f < SideOf(X, BodyX) && 0.0f < FacingX) || (SideOf(X, BodyX) < 0.0f && FacingX < 0.0f);
			if ((bAhead && !bIsAhead) || Candidate->Body.Motion.Position[1] < Body.Motion.Position[1])
			{
				continue;
			}
			if (Down < DistanceDown(*Candidate, true) || BodyX < Centre[0] - Across || Across + Centre[0] < BodyX)
			{
				continue;
			}
			const std::array<float, 2> Its = Candidate->DamageCentre();
			const float Distance = std::sqrt((Its[0] - Centre[0]) * (Its[0] - Centre[0])
				+ (Its[1] - Centre[1]) * (Its[1] - Centre[1]));
			if (Distance < BestDistance)
			{
				PlungeTarget = Candidate;
				BestDistance = Distance;
				bFound = true;
			}
		}
		return bFound;
	}
}
