#include "Simulation/Objects/RefinedObjects.h"

#include "Presentation/StageConversations.h"
#include "Simulation/Combat/CombatTables.h"
#include "Simulation/Enemies/StageEncounter.h"
#include "Simulation/Items/WorldItem.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/ObjectGroups.h"
#include "Simulation/Objects/StageFixtures.h"
#include "Simulation/Player/RefinedPlayer.h"
#include "Simulation/Shots/RefinedShot.h"
#include "Simulation/Sprites/ActorStageCollision.h"
#include "Simulation/StageCamera.h"

#include "StagePlaces.h"
#include "StageSteps.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	namespace
	{
		/** Rounded down to a multiple of 32, as the grid's origin is (a truncating division). */
		int32 Down32(float Value)
		{
			return (static_cast<int32>(Value) / 32) * 32;
		}

		/** The cell a coordinate falls in, rounding toward the lower cell below the origin. */
		int32 CellOf(int32 Offset, int32 Size)
		{
			if (Offset < 0)
			{
				Offset = Offset + 1 - Size;
			}
			return Offset / Size;
		}

		/** The push's weights by weight class (0-7), the parameters 0x1A03 on, each a whole number. */
		int32 ClassWeight(const FRefinedParameters& Parameters, int32 WeightClass)
		{
			constexpr std::size_t FirstWeight = 0x1A03;
			if (WeightClass < 0 || WeightClass > 7)
			{
				return 0;
			}
			return static_cast<int32>(Parameters.Float(FirstWeight + static_cast<std::size_t>(WeightClass)));
		}
	}

	FRefinedObjects::FRefinedObjects(FStageCameraLayout& Stage, const FRefinedParameters& StageParameters,
		Simulation::FMersenneTwister& Random, Simulation::FLibraryRand& LibraryRandom)
		: Layout(Stage), Registry(StageParameters), Generator(Random), Library(LibraryRandom), CameraTask(Stage),
		StageEffects(EffectSerials, Stage, Random),
		HitSparks(EffectSerials, Stage, Random), PhozonPool(Stage, StageParameters, LibraryRandom, Random),
		PhozonSparkles(StageParameters, Random), BossGauges(StageParameters)
	{
		StageMenu.Sequence.SetStep(0, StageStep::Play);
		PhozonPool.SetTrails(LightTrails);
		StageEffects.SetCamera(CameraTask.Sequence);
		HitSparks.SetCamera(CameraTask.Sequence);
		// The pause's branches: the camera, the effects and the pooled objects, which hit stop holds.
		Branches = {Tree.Create(Tree.Root()), Tree.Create(Tree.Root()), Tree.Create(Tree.Root())};
		SetUpGrid();
	}

	void FRefinedObjects::SetUpGrid()
	{
		// The grid spans the stage's camera limits: its left rounded down to 32 (the stage's width from 0 on a looping
		// stage), its top to 32 less a row of 32.
		const FStageCameraBounds& Limits = Layout.Bounds;
		int32 Left = 0, Width = 0;
		if (Layout.Loop)
		{
			Width = static_cast<int32>(Layout.StageWidth);
		}
		else
		{
			Left = Down32(Limits.Left);
			Width = static_cast<int32>(Limits.Right - static_cast<float>(Left));
		}
		const int32 Top = Down32(Limits.Top) - 32;
		const int32 Height = static_cast<int32>(Limits.Bottom - static_cast<float>(Top));
		GridX = static_cast<float>(Left);
		GridY = static_cast<float>(Top);
		Columns = std::max(1, (Width - 1 + CellSize) / CellSize);
		Rows = std::max(1, (Height - 1 + CellSize) / CellSize);
		Cells.assign(static_cast<std::size_t>(Columns) * static_cast<std::size_t>(Rows), {});
	}

	float FRefinedObjects::NearerTheView(float X) const
	{
		return StagePlaces::NearerX(&Layout, CameraTask.Pose().X, X);
	}

	void FRefinedObjects::Add(FRefinedObject& Object)
	{
		Object.Objects = this;
		Object.Arrival = ++Arrivals;
		ThinLyingItems(Object);
		List.push_back(&Object);
		Object.Body.Collider.Owner = -1;
		int32 Number = NextOwnerNumber;
		for (std::size_t Tried = 0; Tried < OwnerNumbers.size(); ++Tried, Number = (Number + 1) & 511)
		{
			if (!OwnerNumbers.test(static_cast<std::size_t>(Number)))
			{
				OwnerNumbers.set(static_cast<std::size_t>(Number));
				Object.Body.Collider.Owner = static_cast<int16>(Number);
				NextOwnerNumber = (Number + 1) & 511;
				return;
			}
		}
	}

	void FRefinedObjects::GatherMovingCollision()
	{
		Layout.BeginMovingCollision();
		for (FRefinedObject* Object : List)
		{
			if (!Object->bAppeared || !Object->bSuppliesStageCollision)
			{
				continue;
			}
			// Held from it as last frame left it, or while it turns.
			Simulation::FActorStageCollider& Collider = Object->Body.Collider;
			Collider.ObjectType = Object->ObjectType;
			Collider.Side = Object->Group;
			Collider.Action = Object->Action();
			Collider.InhibitCollision = (Object->ObjectFlags[2] & ObjectFlags::Object2::Hidden) != 0;
			Collider.InhibitPose = (Object->ObjectFlags[1] & ObjectFlags::Object1::PlatformsUnposed) != 0;
			Collider.SolidPlatforms = Object->AsShot() != nullptr;
			Collider.PlatformMask = Object->PlatformsLeftOut();
			Simulation::SubmitActorStageCollision(Layout, Object->BodySprite, Collider);
		}
		if (Fixtures != nullptr)
		{
			Fixtures->SubmitFloors();
		}
	}

	FRefinedObject& FRefinedObjects::Adopt(std::unique_ptr<FRefinedObject> Object)
	{
		FRefinedObject& Kept = *Object;
		Made.push_back(std::move(Object));
		Add(Kept);
		return Kept;
	}

	uint16 FRefinedObjects::TakeShotSerial(int32 Kind)
	{
		if (Kind < 0)
		{
			return 0xFFFF;
		}
		if (ShotSerials.size() <= static_cast<std::size_t>(Kind))
		{
			ShotSerials.resize(static_cast<std::size_t>(Kind) + 1, 0);
		}
		uint16& Count = ShotSerials[static_cast<std::size_t>(Kind)];
		Count = static_cast<uint16>((Count + 1u) & 0x7FFFu);
		return Count;
	}

	int32 FRefinedObjects::ShotsSince(int32 Kind, uint16 Serial) const
	{
		if (Kind < 0 || Serial == 0xFFFF || ShotSerials.size() <= static_cast<std::size_t>(Kind))
		{
			return -1;
		}
		const int32 Count = ShotSerials[static_cast<std::size_t>(Kind)];
		return Count < Serial ? 0x8000 - Serial + Count : Count - Serial;
	}

	void FRefinedObjects::RequestHitStop(int32 Count)
	{
		StagePause.RequestHitStop(Count, StageType());
	}

	void FRefinedObjects::Advance()
	{
		Screens.Numbers.BeginFrame();
		// The framework lets go of last frame's branch holds; the stage task's first pass routes the pause before its
		// children run.
		Tree.ReleaseFramePauses();
		bPaused = StagePause.Apply(Tree, Branches, std::nullopt, std::nullopt).ObjectsPaused;
		if (FRefinedPlayer* Hers = Player() != nullptr ? Player()->AsPlayer() : nullptr)
		{
			Hers->Inventory.MostTogether = Settings.Balance.ItemsTogether;
			for (FPlayerInventory& Box : Hers->ItemBoxes)
			{
				Box.MostTogether = Settings.Balance.ItemsTogether;
			}
		}
		// The director is the manager's first child; the stage's effect managers and its phozon pool follow the object
		// manager in every pass, the first manager and the pool held with the objects' branch, the second manager (the
		// hits' sparks) never; the pause follows them, then the sparkles of the phozons taken, which nothing holds.
		// While the stage is held for a menu, the player alone goes through her passes (her attached effects held too);
		// every other task of the stage's stands, drawn as it is.
		const auto Runs = [](const FRefinedObject& Object) { return !Object.bHeldForMenu; };
		if (!StageMenu.bHeld)
		{
			Director.Step(*this);
		}
		ForEachRunning([&Runs](FRefinedObject& Object)
		{
			if (Runs(Object))
			{
				Object.FirstPass();
			}
		});
		if (!EffectsHeld() && !StageMenu.bHeld)
		{
			PhozonPool.SetInLesson(InLesson());
			PhozonPool.FirstPass();
		}
		PhozonSparkles.FirstPass();
		// The stage manager's logic comes first among the stage's tasks.
		StageMenuLogic();
		// The stage's tasks before the object manager run their logic first, held by no pause: its own items', then the
		// enemy arrangement's.
		if (Fixtures != nullptr && !StageMenu.bHeld)
		{
			const FRefinedObject* Found = Player();
			Fixtures->Logic(Found != nullptr ? static_cast<const FRefinedPlayer*>(Found) : nullptr,
				Encounter != nullptr ? Encounter->Progress() : Fixtures->Progress());
		}
		if (Encounter != nullptr && !StageMenu.bHeld)
		{
			Encounter->Logic();
		}
		if (!StageMenu.bHeld)
		{
			StepRunOut();
		}
		// The manager's logic pass gathers the moving collision the bodies stand on, paused or not, but not held.
		if (!StageMenu.bHeld)
		{
			GatherMovingCollision();
		}
		// Each object's attached effects (its children) run after it.
		ForEachRunning([&Runs](FRefinedObject& Object)
		{
			if (Runs(Object))
			{
				Object.LogicPass();
				Object.RunEffects();
			}
		});
		if (!EffectsHeld() && !StageMenu.bHeld)
		{
			PhozonPool.LogicPass();
		}
		if (!StageMenu.bHeld)
		{
			StagePause.Tick();
		}
		// The interface's branch after the pause's: the scenes' balloons, the item menu and its views, then what it
		// brings up.
		if (Conversations != nullptr)
		{
			Conversations->UpdateBalloons();
		}
		if (MenuInputs != nullptr)
		{
			if (FRefinedObject* Found = Player())
			{
				Screens.Logic(*this, static_cast<FRefinedPlayer&>(*Found), *MenuInputs);
				if (!Left())
				{
					Lessons.Logic(*this);
					Tips.Logic(*this);
					Hints.Logic({Screens, *this, static_cast<FRefinedPlayer&>(*Found), *MenuInputs});
				}
			}
		}
		PhozonSparkles.LogicPass();
		// The in-stage interface's branch, after the pause's: the boss gauges' update and their screens' fades.
		BossGauges.Update();
		if (!HeldWhole())
		{
			ManagerThirdPass();
		}
		ForEachRunning([&Runs](FRefinedObject& Object)
		{
			if (Runs(Object))
			{
				Object.ThirdPass();
			}
		});
		Lessons.ThirdPass(*this);
		if (!EffectsHeld())
		{
			StageEffects.ThirdPass();
		}
		if (!StageMenu.bHeld)
		{
			HitSparks.ThirdPass();
		}
		DrawCamera();
		Lane = MeasureLane ? MeasureLane(CameraTask.Views()) : std::nullopt;
		ForEachRunning([](FRefinedObject& Object) { Object.DrawPass(); });
		ForEachRunning([](FRefinedObject& Object) { Object.PoseAcross(); });
		StageEffects.DrawPass();
		// The hits' sparks are not even drawn while the stage is held, but under a question.
		if (!StageMenu.bHeld || StageMenu.bWhole)
		{
			HitSparks.DrawPass();
		}
		PhozonPool.DrawPass();
		Screens.PosePictures();
	}

	void FRefinedObjects::AdvanceAway()
	{
		FRefinedObject* Found = Player();
		if (Found == nullptr || MenuInputs == nullptr)
		{
			return;
		}
		Screens.LogicAway(*this, static_cast<FRefinedPlayer&>(*Found), *MenuInputs);
		Lessons.Logic(*this);
		Lessons.ThirdPass(*this);
		Screens.PosePictures();
	}

	void FRefinedObjects::ManagerThirdPass()
	{
		// The force zones (held with the objects), the bodies pushed apart, the ground walk, the strikes.
		if (!bPaused)
		{
			ApplyForceZones();
		}
		PushBodies();
		if (Layout.Floors)
		{
			Layout.Floors->ClearOccupancy();
		}
		for (FRefinedObject* Object : List)
		{
			if (!bPaused || Object->RunsThroughPause())
			{
				// A body whose class keeps its speed through the floors (its second frame word's bit 26) has it back
				// after.
				const std::array<float, 2> Speed{Object->VelocityX, Object->Body.Ground.VerticalVelocity};
				constexpr uint32 KeepsSpeed = 1u << 26;
				// A rising body is not stepped down onto a floor below it, and one keeping to the floor is set on it;
				// the floors its flags leave out are passed through: all of them, or the ride-through ones near a
				// fall's start, or the moving ones.
				const uint32 Flags = Object->ObjectFlags[0];
				Object->Body.GroundRules.DisableStepDown = (Flags & ObjectFlags::Object::Rising) != 0;
				Object->Body.GroundRules.SnapToContact = (Flags & ObjectFlags::Object::KeepsToFloor) != 0;
				SetStageRules(*Object);
				FActorStageMotionRules& Rules = Object->Body.MotionRules;
				Rules.SkipFloors = (Flags & ObjectFlags::Object::PassesFloors) != 0;
				Rules.IgnoreRideThrough = Object->PassesRideThrough();
				Rules.IgnoreMovingFloors = (Flags & ObjectFlags::Object::PassesMovingFloors) != 0;
				// The walls: none met at all, or no ceilings, or no pushing walls.
				Rules.SkipMotion = (Flags & ObjectFlags::Object::PassesWalls) != 0;
				Rules.IgnoreCeilings = (Flags & ObjectFlags::Object::PassesCeilings) != 0;
				Rules.IgnorePushingWalls = (Flags & ObjectFlags::Object::PassesPushingWalls) != 0;
				Rules.IgnoreCameraWalls = (Object->ObjectFlags[1] & ObjectFlags::Object1::PassesViewWalls) != 0;
				// Thrown off the Last Dragon's coil, she meets the walls below the stage as at its bottom.
				Rules.LimitPlayerBottom = AgainstLastDragon();
				if (Layout.Floors)
				{
					SettleOnStage(*Object, Object->IsPlayer()
						? Presentation::FActorLapChange([this](std::size_t, float Shift) { PlayerLapped(Shift); })
						: Presentation::FActorLapChange{});
					HoldInView(*Object);
				}
				if ((Object->ObjectFlags[1] & KeepsSpeed) != 0)
				{
					Object->VelocityX = Speed[0];
					Object->Body.Ground.VerticalVelocity = Speed[1];
				}
			}
		}
		HitPass();
		ShineOnShields();
		TickCamera();
	}

	void FRefinedObjects::TickCamera()
	{
		FRefinedObject* Found = Player();
		if (Found == nullptr)
		{
			return;
		}
		auto& StagePlayer = static_cast<FRefinedPlayer&>(*Found);
		constexpr uint32 TracksCameraThroughStop = 1u << 6;
		const FStagePausePlayer State{StagePlayer.Action(), false,
			(StagePlayer.ObjectFlags[1] & TracksCameraThroughStop) != 0};
		if (!CanPublishPlayerCamera(Tree, Branches.Camera, State))
		{
			return;
		}
		StagePlayer.UpdateCameraTracking(CameraTask.Sequence);
		FStageCameraInputs Inputs;
		Inputs.Player = StagePlayer.CameraTarget();
		Inputs.InterruptFocus = Found->InFinishingArt();
		Inputs.Subject = FocusSubject();
		Inputs.EndScroll = bScrollEnded;
		// A frozen camera stays so while the objects are paused or hit stop lasts.
		Inputs.KeepFrozen = bPaused || StagePause.HitStopTicks() != 0;
		CameraTask.Tick(Generator, Inputs);
		CameraMoved();
	}

	void FRefinedObjects::TickCameraAgain()
	{
		FRefinedObject* Found = Player();
		if (Found == nullptr)
		{
			return;
		}
		FStageCameraInputs Inputs;
		Inputs.Player = static_cast<FRefinedPlayer&>(*Found).CameraTarget();
		Inputs.InterruptFocus = Found->InFinishingArt();
		Inputs.EndScroll = bScrollEnded;
		Inputs.KeepFrozen = bPaused || StagePause.HitStopTicks() != 0;
		CameraTask.Tick(Generator, Inputs);
		CameraMoved();
	}

	void FRefinedObjects::RequestPointFocus(std::array<float, 2> Point, float Zoom, int32 MoveFrames, int32 HoldFrames,
		bool bLocked)
	{
		FRefinedObject* Found = Player();
		if (Found == nullptr)
		{
			return;
		}
		FStageCameraInputs Inputs;
		Inputs.Player = static_cast<FRefinedPlayer&>(*Found).CameraTarget();
		Inputs.InterruptFocus = Found->InFinishingArt();
		FCameraFocusTaskRequest Request;
		Request.Position = Point;
		Request.Zoom = Zoom;
		Request.MoveTicks = MoveFrames;
		Request.HoldTicks = HoldFrames;
		Request.RequestPause = bLocked;
		CameraTask.Sequence.StartFocusTask(Request, EFocusUiState::Ready, Inputs, StagePause.Objects);
	}

	std::optional<uint64> FRefinedObjects::RequestObjectFocus(const FRefinedObject& Object, std::array<float, 2> Offset,
		float Zoom, int32 MoveFrames, int32 HoldFrames, bool bLocked)
	{
		FRefinedObject* Found = Player();
		if (Found == nullptr || Object.Body.Collider.Owner < 0)
		{
			return std::nullopt;
		}
		FocusedBody = static_cast<uint32>(Object.Body.Collider.Owner);
		FStageCameraInputs Inputs;
		Inputs.Player = static_cast<FRefinedPlayer&>(*Found).CameraTarget();
		Inputs.InterruptFocus = Found->InFinishingArt();
		Inputs.Subject = FocusSubject();
		FCameraFocusTaskRequest Request;
		Request.Subject = FocusedBody;
		Request.Position = Offset;
		Request.Zoom = Zoom;
		Request.MoveTicks = MoveFrames;
		Request.HoldTicks = HoldFrames;
		Request.RequestPause = bLocked;
		return CameraTask.Sequence.StartFocusTask(Request, EFocusUiState::Ready, Inputs, StagePause.Objects);
	}

	std::optional<uint64> FRefinedObjects::RequestActionFocus(const FRefinedObject& Object, std::array<float, 2> Offset,
		float Zoom, uint16 Action, int32 MoveFrames, bool bLocked)
	{
		FRefinedObject* Found = Player();
		if (Found == nullptr || Object.Body.Collider.Owner < 0)
		{
			return std::nullopt;
		}
		FocusedBody = static_cast<uint32>(Object.Body.Collider.Owner);
		FStageCameraInputs Inputs;
		Inputs.Player = static_cast<FRefinedPlayer&>(*Found).CameraTarget();
		Inputs.InterruptFocus = Found->InFinishingArt();
		Inputs.Subject = FocusSubject();
		FCameraFocusTaskRequest Request;
		Request.Subject = FocusedBody;
		Request.Position = Offset;
		Request.Zoom = Zoom;
		Request.MoveTicks = MoveFrames;
		Request.ExpectedAction = Action;
		Request.RequestPause = bLocked;
		return CameraTask.Sequence.StartFocusTask(Request, EFocusUiState::Ready, Inputs, StagePause.Objects);
	}

	std::optional<FStageCameraSubject> FRefinedObjects::FocusSubject() const
	{
		if (!FocusedBody)
		{
			return std::nullopt;
		}
		for (const FRefinedObject* Object : List)
		{
			if (Object->Body.Collider.Owner >= 0 && static_cast<uint32>(Object->Body.Collider.Owner) == *FocusedBody)
			{
				return FStageCameraSubject{*FocusedBody, Object->Body.Motion.Position, Object->DamageCentre(),
					Object->Action()};
			}
		}
		return std::nullopt;
	}

	void FRefinedObjects::DrawCamera()
	{
		// The camera's focus task, its child, takes its draw pass after the camera has been published, and ages through a
		// hit stop too (the camera it lets go of then stays frozen until the stop is over).
		if (!Tree.BranchPausedForFrame(Branches.Camera))
		{
			CameraTask.Sequence.StepFocusTask(FocusSubject(), StagePause.Objects);
			return;
		}
		const FRefinedObject* Found = Player();
		CameraTask.TickDrawing(Generator,
			Found != nullptr ? std::optional{Found->Body.Motion.Position} : std::nullopt);
		CameraMoved();
		CameraTask.Sequence.StepFocusTask(FocusSubject(), StagePause.Objects);
	}

	void FRefinedObjects::SetSounds(const FStageSounds* InSounds, FStageMusic* InMusic)
	{
		Heard = InSounds;
		Played = InMusic;
		StageEffects.SetSounds(Heard);
		HitSparks.SetSounds(Heard);
	}

	FEncounterScore* FRefinedObjects::Score() const { return Encounter != nullptr ? &Encounter->Score() : nullptr; }

	FStageMusicBattle FRefinedObjects::MusicBattle() const
	{
		constexpr uint32 Underway = 1;
		return Encounter != nullptr ? FStageMusicBattle{Encounter->State().Step == Underway, Encounter->State().BossType}
			: FStageMusicBattle{};
	}

	void FRefinedObjects::PlaySound(int32 Number) const
	{
		if (Heard != nullptr)
		{
			Heard->Play(Number);
		}
	}

	bool FRefinedObjects::HeldForItem() const
	{
		const FRefinedObject* Found = Player();
		return Found != nullptr && Found->Action() == PlayerAction::ItemAction && StagePause.SlowTicks < 1;
	}

	bool FRefinedObjects::HeldForArt() const
	{
		const FRefinedObject* Found = Player();
		return Found != nullptr && static_cast<const FRefinedPlayer*>(Found)->HoldsForArt();
	}

	bool FRefinedObjects::Mutes(const FRefinedObject& Body) const
	{
		if (HeldForItem())
		{
			return true;
		}
		if (!HeldForArt() || Body.bHeardThroughArt || 1 <= StagePause.SlowTicks)
		{
			return false;
		}
		const FRefinedShot* Shot = Body.AsShot();
		const bool bHers = Shot != nullptr && Shot->Owner() != nullptr && Shot->Owner()->IsPlayer();
		return !bHers && ObjectGroups::Hostile(Body.SideStruck(), Player()->SideStruck());
	}

	bool FRefinedObjects::EffectsHeld() const
	{
		// The pause holds the effects' branch whenever it holds the objects (no scene plays on a combat stage).
		return bPaused;
	}

	void FRefinedObjects::Finish()
	{
		++Frames;
		ForEachRunning([](FRefinedObject& Object)
		{
			if (!Object.bHeldForMenu)
			{
				Object.FinalPass();
			}
		});
		if (!EffectsHeld())
		{
			StageEffects.FinalPass();
		}
		else if (HeldForItem() || HeldForArt())
		{
			StageEffects.MuteSounds();
		}
		if (!StageMenu.bHeld)
		{
			HitSparks.FinalPass();
			LightTrails.FinalPass(Layout, EffectsHeld());
		}
		Screens.Finish();
		Hints.Finish();
		if (Conversations != nullptr)
		{
			Conversations->AdvanceBalloons();
		}
		StageEffects.Collect();
		HitSparks.Collect();
		PhozonSparkles.Collect();
		DropEnded();
	}

	void FRefinedObjects::DropEnded()
	{
		for (FRefinedObject* Object : List)
		{
			if (Object->Ended())
			{
				Object->LeaveRipple();
			}
			else
			{
				Object->FreeEndedEffects();
			}
		}
		for (const FRefinedObject* Gone : List)
		{
			if (Gone->Ended())
			{
				for (FRefinedObject* Object : List)
				{
					Object->Forget(*Gone);
				}
				StageEffects.Forget(*Gone);
				HitSparks.Forget(*Gone);
				PhozonPool.Forget(*Gone);
				Hints.Forget(*Gone);
				std::erase_if(Planted, [Gone](const FWorldItem* Item)
				{
					return static_cast<const FRefinedObject*>(Item) == Gone;
				});
				BossGauges.Forget(*Gone);
				Director.Forget(*Gone);
				if (Conversations != nullptr)
				{
					Conversations->Forget(*Gone);
				}
				for (FForceZone& Zone : Zones)
				{
					if (Zone.Owner == Gone)
					{
						Zone.Owner = nullptr;
					}
				}
			}
		}
		for (std::vector<FRefinedObject*>& Bodies : Cells)
		{
			std::erase_if(Bodies, [](const FRefinedObject* Object) { return Object->Ended(); });
		}
		// A body gone gives its stage collision's number back (the cursor left where it is).
		for (const FRefinedObject* Object : List)
		{
			if (Object->Ended() && 0 <= Object->Body.Collider.Owner)
			{
				OwnerNumbers.reset(static_cast<std::size_t>(Object->Body.Collider.Owner));
			}
		}
		std::erase_if(List, [](const FRefinedObject* Object) { return Object->Ended(); });
		RefundSummons();
		std::erase_if(Made, [](const std::unique_ptr<FRefinedObject>& Object) { return Object->Ended(); });
	}

	std::optional<std::size_t> FRefinedObjects::CellIndex(int32 Column, int32 Row) const
	{
		int32 Across = Columns;
		if (!Layout.Loop)
		{
			if (Column < 0 || Row < 0 || Column >= Columns || Row >= Rows)
			{
				return std::nullopt;
			}
		}
		else
		{
			// A looping stage's columns wrap around its width; its rows are held within the grid.
			const int32 Lap = static_cast<int32>((static_cast<float>(CellSize - 1) + Layout.StageWidth)
				/ static_cast<float>(CellSize));
			const int32 Wrap = 0 < Lap ? Lap : Columns;
			Column = ((Column % Wrap) + Wrap) % Wrap;
			Row = std::min(std::max(Row, 0), Rows - 1);
			Across = Columns;
		}
		const int32 Index = Row * Across + Column;
		if (Index < 0 || Index >= Columns * Rows)
		{
			return std::nullopt;
		}
		return static_cast<std::size_t>(Index);
	}

	void FRefinedObjects::SetStageRules(FRefinedObject& Object)
	{
		// Its side, which chooses the walls of other bodies that stop it, and how wide it is to the stage: a player's
		// width and a shot's their own, any other's its row's; a lying item meets the floor at a point.
		FActorStageMotionRules& Rules = Object.Body.MotionRules;
		Rules.Side = Object.Group;
		Rules.ObjectType = Object.ObjectType;
		Rules.Player = Object.IsPlayer();
		Rules.SmallCollider = Object.AsShot() != nullptr;
		Rules.ColliderRadius.reset();
		if (const FCharacterCombat* Row = FindCharacterCombat(Object.ObjectType, Object.Variant))
		{
			Rules.ColliderRadius = Row->Width();
		}
		Object.Body.GroundRules.PointProbe = Object.IsWorldItem();
		Object.Body.IgnoreMirror = !Object.MeetsMirrorFloors();
	}

	void FRefinedObjects::SettleOnStage(FRefinedObject& Object, const Presentation::FActorLapChange& OnLapChange)
	{
		std::optional<uint8>& Opacity = Object.Body.Mirror.SpriteAlpha;
		Opacity.reset();
		if (Object.Ripple != nullptr)
		{
			Opacity = Object.Ripple->Sprite().Colours[0].A;
		}
		Object.Body.ResolveStageContact(Layout, 0, OnLapChange);
		if (Opacity)
		{
			Object.ShowRipple(*Opacity);
		}
	}

	void FRefinedObjects::SettleAppearing(FRefinedObject& Object, std::array<float, 2> From)
	{
		if (!Layout.Floors)
		{
			return;
		}
		auto& Body = Object.Body;
		Body.Motion.Previous = From;
		SetStageRules(Object);
		Body.GroundRules.DisableStepDown = Object.AsShot() != nullptr;
		Body.GroundRules.SnapToContact = false;
		Body.MotionRules.SkipFloors = false;
		Body.MotionRules.IgnoreRideThrough = false;
		Body.MotionRules.IgnoreMovingFloors = false;
		SettleOnStage(Object);
		Object.SettleRipple();
		// Set against the stage as it appears, its contact is the last frame's as well: it neither lands nor leaves.
		Body.Ground.PreviouslyGrounded = (Body.Motion.ContactFlags & 1u) != 0;
	}

	void FRefinedObjects::Register(FRefinedObject& Object)
	{
		FStrikeBox Bounds = Object.Boxes().Kinds[StrikeKind::Bounds];
		Bounds = Bounds.At(Object.Body.Motion.Position[0], Object.Body.Motion.Position[1]);
		const FCellRange New = CellsOf(Bounds);
		std::array<int32, 4>& Held = Object.GridCells;
		const FCellRange Old{Held[0], Held[1], Held[2], Held[3]};
		if (Old.Left == New.Left && Old.Top == New.Top && Old.Right == New.Right && Old.Bottom == New.Bottom
			&& !Object.bGridRenewed)
		{
			return;
		}
		const auto Visit = [this](const FCellRange& Range, const auto& Act)
		{
			for (int32 Row = Range.Top; Row <= Range.Bottom; ++Row)
			{
				for (int32 Column = Range.Left; Column <= Range.Right; ++Column)
				{
					if (const std::optional<std::size_t> Index = CellIndex(Column, Row))
					{
						Act(Cells[*Index], Column, Row);
					}
				}
			}
		};
		const auto Within = [](const FCellRange& Range, int32 Column, int32 Row)
		{
			return Range.Left <= Column && Column <= Range.Right && Range.Top <= Row && Row <= Range.Bottom;
		};
		const bool bWhole = New.Left == New.Right || Old.Top == Old.Bottom || Old.Left == Old.Right
			|| Old.Bottom < New.Top || New.Bottom < Old.Top || Old.Right < New.Left || New.Right < Old.Left
			|| Old.Left == -1 || New.Top == New.Bottom || Object.bGridRenewed;
		if (bWhole)
		{
			Object.bGridRenewed = false;
		}
		Visit(Old, [&](std::vector<FRefinedObject*>& Bodies, int32 Column, int32 Row)
		{
			if (bWhole || !Within(New, Column, Row))
			{
				std::erase(Bodies, &Object);
			}
		});
		Visit(New, [&](std::vector<FRefinedObject*>& Bodies, int32 Column, int32 Row)
		{
			if (bWhole || !Within(Old, Column, Row))
			{
				Bodies.push_back(&Object);
			}
		});
		Held = {New.Left, New.Top, New.Right, New.Bottom};
	}

	FRefinedObjects::FCellRange FRefinedObjects::CellsOf(const FStrikeBox& Box) const
	{
		const auto Column = [this](float Value)
		{
			const int32 Offset = static_cast<int32>(Value) - static_cast<int32>(GridX);
			if (!Layout.Loop)
			{
				// On a stage that does not loop (taken as 100000 wide), a column past the grid's width is its last,
				// and past that width they count on beyond the grid's columns.
				constexpr int32 UnloopedWidth = 100000;
				const int32 Width = CellSize * Columns;
				if (Width < UnloopedWidth ? Width <= Offset : UnloopedWidth <= Offset)
				{
					return Offset < std::max(Width, UnloopedWidth) ? Columns - 1
						: Columns + (Offset - UnloopedWidth) / CellSize;
				}
			}
			return CellOf(Offset, CellSize);
		};
		// Its rows are counted toward the origin, and its far side is never short of its near one.
		const auto Row = [this](float Value)
		{
			return (static_cast<int32>(Value) - static_cast<int32>(GridY)) / CellSize;
		};
		const int32 Left = Column(Box.X0), Top = Row(Box.Y0);
		return {Left, Top, std::max(Left, Column(Box.X1)), std::max(Top, Row(Box.Y1))};
	}

	const std::vector<FRefinedObject*>& FRefinedObjects::BodiesIn(int32 Column, int32 Row) const
	{
		static const std::vector<FRefinedObject*> None;
		const std::optional<std::size_t> Index = CellIndex(Column, Row);
		return Index ? Cells[*Index] : None;
	}

	namespace
	{
		/** A body an evasion passes through: of no row, or of a rank -1, 0, 1, 4 or 5. */
		bool PassedEvading(const FRefinedObject& Body)
		{
			const FCharacterCombat* Row = FindCharacterCombat(Body.ObjectType, Body.Variant);
			const uint32 Class = static_cast<uint32>((Row != nullptr ? Row->Rank() : -1) + 1);
			return Class < 7u && ((0x67u >> Class) & 1u) != 0;
		}
	}

	void FRefinedObjects::PushBodies()
	{
		// A body whose task ended earlier in the frame still pushes and is pushed: it is listed until the frame's end.
		for (FRefinedObject* Object : List)
		{
			if ((Object->ObjectFlags[0] & (1u << 9)) != 0)
			{
				continue;
			}
			// The cells it meets others in are those of its placed body box.
			const auto& Place = Object->Body.Motion.Position;
			const FStrikeBox Box = Object->Boxes().Kinds[StrikeKind::Body].At(Place[0], Place[1]);
			if (Box.Empty())
			{
				continue;
			}
			const FCellRange Range = CellsOf(Box);
			for (int32 Column = Range.Left; Column <= Range.Right; ++Column)
			{
				for (int32 Row = Range.Top; Row <= Range.Bottom; ++Row)
				{
					for (FRefinedObject* Other : BodiesIn(Column, Row))
					{
						if (Other == Object || (Other->ObjectFlags[0] & (1u << 9)) != 0)
						{
							continue;
						}
						// Two walking bodies of a kind pass each other; bodies of one side do not push.
						constexpr uint32 Walking = 1u << 10;
						if ((Object->ObjectFlags[0] & Walking) != 0 && (Other->ObjectFlags[0] & Walking) != 0)
						{
							continue;
						}
						// With either evading (a dash), they pass each other when either carries bit 12, or when both
						// are of the ranks an evasion passes through.
						constexpr uint32 Evading = 1u << 11, Twelve = 1u << 12;
						const uint32 Either = Object->ObjectFlags[0] | Other->ObjectFlags[0];
						if ((Either & Evading) != 0
							&& ((Either & Twelve) != 0 || (PassedEvading(*Object) && PassedEvading(*Other))))
						{
							continue;
						}
						if (Object->Group != Other->Group)
						{
							Object->PushAgainst(*Other, ClassWeight(Object->Parameters, Object->WeightClass()),
								ClassWeight(Object->Parameters, Other->WeightClass()));
						}
					}
				}
			}
		}
	}

	void FRefinedObjects::HitPass()
	{
		// The attackers are those about as the pass begins: what a strike makes (a felled body's drops, a shot turned
		// back) joins the list meanwhile, which may move it.
		const std::size_t Attackers = List.size();
		for (std::size_t Index = 0; Index < Attackers; ++Index)
		{
			FRefinedObject* Attacker = List[Index];
			if (Attacker->bTaskEnded || (Attacker->ObjectFlags[0] & (1u << 17)) != 0)
			{
				continue;
			}
			const FAttackRecord* Record = FindAttack(Attacker->Attack());
			if (Record == nullptr)
			{
				continue;
			}
			const FStrikeBox Strike = Attacker->Boxes().Kinds[StrikeKind::Attack].At(Attacker->Body.Motion.Position[0],
				Attacker->Body.Motion.Position[1]);
			if (Strike.Empty())
			{
				continue;
			}
			const FCellRange Range = CellsOf(Strike);
			for (int32 Column = Range.Left; Column <= Range.Right; ++Column)
			{
				for (int32 Row = Range.Top; Row <= Range.Bottom; ++Row)
				{
					for (FRefinedObject* Target : BodiesIn(Column, Row))
					{
						// A target whose task ended earlier in the frame may still be struck (a spent shot as it goes).
						if (((Attacker->ObjectFlags[0] & ObjectFlags::Object::PassesShots) != 0 && Target->AsShot() != nullptr)
							|| !Target->CanBeStruck(Attacker, nullptr))
						{
							continue;
						}
						if (!Attacker->SpritesMeet(*Target, 1, 2))
						{
							continue;
						}
						const FStrikeBox Body = Target->Boxes().Kinds[StrikeKind::Body].At(
							Target->Body.Motion.Position[0], Target->Body.Motion.Position[1]);
						FHitRecord Hit;
						if (!FStrikeBox::Overlap(Strike, Body, Hit.Box))
						{
							Hit.Box = Body;
						}
						Hit.Attack = Attacker->Attack();
						Hit.Record = Record;
						Hit.Attacker = Attacker;
						Hit.Target = Target;
						const std::array<int32, 2> Posture = Attacker->Posture();
						Hit.AttackerPosture = Posture[0];
						Hit.AttackerPosture2 = Posture[1];
						if (Target->AdmitsStrike(Hit) && Attacker->StrikesTarget(*Target))
						{
							Target->TakeHit(Hit);
						}
					}
				}
			}
		}
	}
}
