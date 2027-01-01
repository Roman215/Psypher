#include "Simulation/Objects/RefinedObject.h"

#include "Simulation/StageCamera.h"
#include "Simulation/Shots/RefinedShot.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	namespace
	{
		/** A ground shot looks for its floor from this far above its place. */
		constexpr float FloorProbe = 128.0f;
		constexpr float None = 100000.0f;
	}

	float FRefinedObject::FloorHeightAt(std::array<float, 2> Place) const
	{
		const FStageCameraLayout* Stage = StageLayout();
		return Stage != nullptr && Stage->Floors ? Stage->Floors->HeightAt(Place[0], Place[1]) : None;
	}

	void FRefinedObject::SettleOnFloor()
	{
		std::array<float, 2>& Place = Body.Motion.Position;
		const FStageCameraLayout* Stage = StageLayout();
		if (Stage != nullptr && Stage->Floors)
		{
			const std::array<float, 2> Nearest = Stage->Floors->NearestFloorPlace(Place[0], Place[1], Stage->Bounds.Bottom);
			if (Nearest[0] != Place[0])
			{
				Place = Nearest;
			}
		}
		Body.Motion.Previous = Place;
	}

	FRefinedShot* FRefinedObject::LaunchGroundShot(int32 Kind, std::array<float, 2> Place,
		std::array<float, 2> Direction, int32 Delay, float Scale, float FromHeight, float Step, float* Floor)
	{
		const FStageCameraLayout* Stage = StageLayout();
		const auto FloorAt = [Stage](float X, float Y)
		{
			return Stage != nullptr && Stage->Floors ? Stage->Floors->HeightAt(X, Y - FloorProbe) : None;
		};
		float X = Place[0];
		float Height = FloorAt(X, Place[1]);
		if (None <= Height)
		{
			// Without a floor there, the place is held within the floor its owner stands on.
			const FStageFloorContact& Contact = Body.Ground.Contact;
			const float Left = Contact.LeftDistance != None ? Contact.Position[0] - Contact.LeftDistance + 1.0f : -None;
			const float Right = Contact.RightDistance != None ? Contact.RightDistance + Contact.Position[0] - 1.0f
				: None;
			X = Left <= X ? std::min(Right, X) : Left;
			Height = FloorAt(X, Place[1]);
		}
		if (FromHeight < None && Step < None && Step < std::fabs(FromHeight - Height))
		{
			return nullptr;
		}
		FRefinedShot* Shot = LaunchShot(Kind, {X, Height}, Direction, Delay);
		if (Shot == nullptr)
		{
			return nullptr;
		}
		Shot->DrawScale = {Scale, Scale};
		if (Floor != nullptr)
		{
			*Floor = Height;
		}
		return Shot;
	}

	void FRefinedObject::LaunchGroundRow(int32 Kind, std::array<float, 2> Start, float Across, float Step,
		float Scale, float ScaleStep, int32 Count, int32 Delay, int32 DelayStep, int32 First,
		std::vector<FRefinedShot*>* Made, int32 Kinds)
	{
		const std::array<float, 2> Direction{Across < 0.0f ? -1.0f : 1.0f, 0.0f};
		float Height = Start[1];
		for (int32 Index = First; Index <= Count - 1 + First; ++Index)
		{
			const float At = static_cast<float>(Index);
			const float Grown = std::max(0.0f, At * ScaleStep + Scale);
			const int32 Turn = 1 < Kinds ? Index % Kinds : 0;
			FRefinedShot* Shot = LaunchGroundShot(Kind + Turn, {At * Across + Start[0], Height}, Direction,
				DelayStep * Index + Delay, Grown, Height, Step, &Height);
			if (Shot == nullptr)
			{
				return;
			}
			if (Made != nullptr)
			{
				Made->push_back(Shot);
			}
		}
	}
}
