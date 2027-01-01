#include "Simulation/Player/RefinedPlayer.h"

#include "Games/RefinedSpriteResource.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/PlayerFlags.h"
#include "Simulation/StageCameraTask.h"

#include <algorithm>

namespace Psypher
{
	using namespace PlayerFlags;

	namespace
	{
		/** How far about her the camera looks for bodies to frame (PLAYER.CAMERA_TARGET_ENEMY_MAX_RANGE). */
		constexpr std::size_t TargetRange = 343;
		/** Her contacts with a wall on her left and on her right, which stop the landing's prediction across. */
		constexpr uint32 WallLeft = 1u << 1, WallRight = 1u << 2;
		/** A body as the camera's framing sees it. */
		FPlayerCameraEnemy Framed(FRefinedObject& Body)
		{
			FPlayerCameraEnemy Seen;
			Seen.Position = Body.Body.Motion.Position;
			Seen.Anchor = Body.DamageCentre();
			Seen.ObjectType = Body.ObjectType;
			const FActorSpawnProperties* Row = RefinedActorSpawnProperties(Body.ObjectType, Body.Variant);
			Seen.ZoomClass = Row != nullptr ? Row->CameraClass : 0;
			// An enemy or a shot is framed; a world item is passed over.
			Seen.Eligible = Body.AsEnemy() != nullptr || Body.AsShot() != nullptr;
			Seen.Excluded = Body.IsWorldItem();
			// A boss, of the round or a middle one, is framed first.
			Seen.Priority = Body.BossRank() != EBossRank::None;
			Seen.ForceBaseZoom = Body.KeepsCameraZoom();
			return Seen;
		}
	}

	FStageCameraPlayer FRefinedPlayer::CameraTarget() const
	{
		return {Body.Motion.Position, CameraTracking.Pose, CameraTracking.Offset};
	}

	void FRefinedPlayer::EnterCamera(FStageCameraTask& Camera)
	{
		FStageCameraPlayer Target{Body.Motion.Position, std::nullopt, {}};
		// PLAN.SHOOTING_AUTO_MOVE_X: the scroll of a stage flown through.
		constexpr std::size_t AutoScroll = 6626;
		Camera.Enter(&Target, Objects != nullptr && Objects->Flown() ? std::optional(Parameters.Float(AutoScroll))
			: std::nullopt);
		CameraTracking.Reset(Target);
	}

	void FRefinedPlayer::UpdateCameraTracking(const FStageCameraSequence& Camera)
	{
		const FStageCameraLayout* Stage = StageLayout();
		if ((ActionFlags & Action::HoldsCamera) != 0 || Stage == nullptr)
		{
			return;
		}
		FPlayerCameraMotion Motion;
		Motion.Position = Body.Motion.Position;
		Motion.Velocity = Velocity();
		Motion.Facing = {FacingX, 1.0f};
		Motion.PreviousX = RegisteredPlace[0];
		Motion.Character = Character;
		Motion.Action = Action();
		Motion.Grounded = Grounded();
		Motion.BlockLeft = (Body.Motion.ContactFlags & WallLeft) != 0;
		Motion.BlockRight = (Body.Motion.ContactFlags & WallRight) != 0;
		// An attack under way, or one of a few actions, starts the look ahead without waiting for her to move.
		Motion.StartLead = AttackId != -1 || StartsCameraLead();
		// A frog leads as a melee fighter does (only Mercedes leads otherwise).
		Motion.UseMeleeLead = bFrogForm;
		std::vector<FPlayerCameraEnemy> Bodies;
		Bodies.reserve(StageTargets.size());
		for (FRefinedObject* Target : StageTargets)
		{
			Bodies.push_back(Framed(*Target));
		}
		const FGameOptions& Options = Settings().Options;
		CameraTracking.Advance(*Stage, Camera, Motion, Bodies, {}, CameraStyle, {Options.bCameraFixed, Options.BossZoom});
	}

	void FRefinedPlayer::RefreshStageTargets()
	{
		StageTargets.clear();
		if (Objects == nullptr)
		{
			return;
		}
		// The hostile bodies across her camera's reach, nearest first: shots, the dead and the unseen left out, those in
		// the air, down, held, encased or under the other statuses taken.
		FActorQuery Query;
		Query.Source = this;
		Query.Radius = Parameters.Float(TargetRange);
		Query.Admits = FActorQuery::Airborne | FActorQuery::Down | FActorQuery::OffView | FActorQuery::Status5
			| FActorQuery::Attached | FActorQuery::Status3;
		Objects->Query(Query, &StageTargets);
		RefreshInteractions();
	}

	void FRefinedPlayer::ClassThirdPass()
	{
		RefreshStageTargets();
		ActionHistory = ActionFlags;
		ActionFlags = 0;
		bFinishingArtBefore = bFinishingArt;
	}
}
