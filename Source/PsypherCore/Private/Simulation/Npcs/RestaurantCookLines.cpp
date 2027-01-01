#include "Simulation/Npcs/RestaurantCook.h"

#include "Presentation/StageConversations.h"
#include "RestaurantCookPoses.h"
#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Interface/StageScreens.h"
#include "Simulation/Items/Restaurant.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"

#include <iterator>

namespace Psypher
{
	namespace
	{
		/** His lines in the game's sheet, and their voices' numbers below them. */
		constexpr int32 FirstLine = 1002, LastLine = 1049, VoicesBelow = 239;
		/** The pose each of his lines is said in. */
		constexpr int32 LinePoses[] = {9, 9, 8, 8, 8, 8, 9, 9, 8, 8, 10, 8, 8, 10, 10, 8, 9, 9, 9, 9, 9, 8, 11, 8, 9, 10, 11,
			11, 11, 8, 8, 9, 9, 8, 8, 9, 9, 9, 9, 8, 8, 9, 9, 9, 9, 9, 9, 9};
		static_assert(std::size(LinePoses) == LastLine - FirstLine + 1);

		/** The lines each occasion draws one of: the first, and how many follow on from it. */
		struct FOccasion { int32 First, Count; };
		constexpr FOccasion Occasions[] = {{1018, 4}, {1022, 4}, {1033, 2}, {1039, 2}, {1031, 2}, {1035, 2}, {1037, 2},
			{1037, 1}, {1041, 2}, {1043, 2}};
		/** A town's host's one line on each occasion (none on the second), and its voice (those of the second to the
		 * fourth he never says). */
		constexpr int32 HostLines[] = {977, -1, 978, 980, 981, 983, 984, 984, 985, 986};
		constexpr int32 HostVoices[] = {464, -1, -1, -1, 465, 466, 467, 467, 471, 468};
		static_assert(std::size(HostLines) == std::size(Occasions) && std::size(HostVoices) == std::size(Occasions));

		/** Where a balloon of his stands, from his place; of a host's. */
		constexpr std::array<float, 2> BalloonOffset{-100.0f, -250.0f}, HostsBalloonOffset{-50.0f, -220.0f};
		/** How long a line without a voice stands. */
		constexpr int32 SilentLength = 240;

		/** A button of the menus' is pressed, or held long enough to repeat. */
		bool Asks(const FRefinedObjects* Objects, ELogicalInput Button)
		{
			const FLogicalInputs* Inputs = Objects != nullptr ? Objects->MenuInputs : nullptr;
			return Inputs != nullptr && (Inputs->Pressed(Button) || Inputs->Repeated(Button));
		}
	}

	bool FRestaurantCook::Confirms() const { return Asks(Objects, ELogicalInput::MenuConfirm); }
	bool FRestaurantCook::Cancels() const { return Asks(Objects, ELogicalInput::MenuCancel); }

	void FRestaurantCook::Say(int32 Number)
	{
		Say(Number, FirstLine <= Number && Number <= LastLine ? Number - VoicesBelow : -1);
	}

	void FRestaurantCook::SayOf(int32 Occasion)
	{
		if (Hosts())
		{
			Say(HostLines[Occasion], HostVoices[Occasion]);
		}
		else
		{
			Say(DrawLine(Occasion));
		}
	}

	void FRestaurantCook::Say(int32 Number, int32 Voice)
	{
		if (Objects != nullptr && Objects->Conversations != nullptr)
		{
			Objects->Conversations->BeginLine(*this, Voice);
		}
		Line = {Number, Voice, 0, 0, true, true};
	}

	void FRestaurantCook::StepLine()
	{
		Presentation::FStageConversations* Talks = Objects != nullptr ? Objects->Conversations : nullptr;
		if (bSkips || Confirms())
		{
			if (Talks != nullptr)
			{
				Talks->EndLines(true);
			}
			Line.bWaits = Line.bStands = false;
			return;
		}
		if (Sequence.Repeats() != 0)
		{
			return;
		}
		if (!Line.bWaits)
		{
			if ((Talks == nullptr || !Talks->LineSounds()) && Line.Length <= Line.Shown)
			{
				Line.bStands = false;
				return;
			}
			++Line.Shown;
			return;
		}
		if (Talks != nullptr)
		{
			const std::optional<int32> Voiced = Talks->OpenLine(*this, Hosts() ? HostsBalloonOffset : BalloonOffset,
				Line.Line, Line.Voice, SilentLength);
			if (!Voiced)
			{
				return;
			}
			Line.Length = *Voiced;
		}
		Line.bWaits = false;
		Line.Shown = 0;
	}

	bool FRestaurantCook::LineDone()
	{
		if (Line.bStands && !Confirms())
		{
			return false;
		}
		if (Objects != nullptr && Objects->Conversations != nullptr)
		{
			Objects->Conversations->EndLines(false);
		}
		Sequence.StopRepeating = true;
		return true;
	}

	int32 FRestaurantCook::DrawLine(int32 Occasion)
	{
		const FOccasion& Lines = Occasions[Occasion];
		return Combat::RandomInt(Random, 0, Lines.Count) + Lines.First;
	}

	int32 FRestaurantCook::KeptLine(uint32 Level, int32 Occasion)
	{
		if (Sequence.OnEntry(Level, true))
		{
			Kept = DrawLine(Occasion);
		}
		return Kept;
	}

	void FRestaurantCook::ChangeStance(int32 Pose)
	{
		using namespace CookPose;
		const bool bKeeps = IsStance(Pose) && IsStance(BodySprite.Animation);
		PlayAnimation(Pose, bKeeps ? BodySprite.Time : 0.0f, true);
	}

	bool FRestaurantCook::SayPosed(int32 Number)
	{
		using namespace CookPose;
		constexpr uint32 Level = 3;
		int32 Pose = FirstLine <= Number && Number <= LastLine ? LinePoses[Number - FirstLine] : -1;
		if (bCarries)
		{
			Pose = Pose == SpeakingStraight ? TraySpeakingStraight : Pose;
		}
		if (Sequence.Steps()[Level] == 1)
		{
			if (Sequence.OnEntry(Level, true))
			{
				Say(Number);
				ChangeStance(Pose);
				return false;
			}
			return LineDone();
		}
		if (Sequence.Steps()[Level] != 0)
		{
			return false;
		}
		// From a stance into a bow or a gesture, or from one of those back, he goes through the pose between.
		const int32 Before = BodySprite.Animation;
		if (!Sequence.OnEntry(Level, true))
		{
			if (!PoseTurnsOver())
			{
				return false;
			}
		}
		else if ((Pose == Bowing || Pose == Gesturing) && IsStance(Before))
		{
			ChangeAnimation(Pose == Bowing ? IntoBow : IntoGesture);
			return false;
		}
		else if ((Pose == Speaking || Pose == SpeakingStraight) && (Before == Bowing || Before == Gesturing))
		{
			ChangeAnimation(Before == Bowing ? OutOfBow : OutOfGesture);
			return false;
		}
		Sequence.SetStep(Level, 1);
		return false;
	}
}
