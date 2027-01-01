#pragma once

#include "Formats/ItemTree.h"
#include "Simulation/StageRuleInputs.h"

#include <bitset>
#include <functional>

namespace Psypher
{
	struct FStageCameraLayout;
	/** Runtime state for a numbered stage item. Layer selection and map display groups are independent. */
	struct FStageItemState
	{
		bool LayerHidden = false;
		bool GroupHidden = false;
		int16 State = -1;
		int16 Branch = -1;
		bool Selected = false;
		int32 CameraEventLayer = 0;
		uint16 SaveFlag = 0xffff;
		bool EndPose = false;
		int32 Animation = 0;
		bool StepOffscreen = false;
		bool PortalHidden = false;
		bool Destroyed = false;
		uint32 RuleStep = 0;
		uint32 RuleTicks = 0;
		bool InteractionRequested = false;
		std::array<float, 2> InteractionPoint{};
		bool PlacementDirty = true;
		/** How far it stands from where it was authored: moved across the stage with its layer. */
		std::array<float, 2> Offset{};

		bool Active() const { return !LayerHidden && !GroupHidden; }
	};

	enum class EStageLayerEvent { Rebind, Refresh, RebuildStage };

	struct FStageLayerEvent
	{
		int32 ItemIndex;
		EStageLayerEvent Event;
		int32 Animation;
		bool EndPose;
	};
	using FStageLayerNotify = std::function<void(FStageLayerEvent)>;

	struct FStageLayerChange
	{
		uint16 SaveFlag = 0xffff;
		int32 RememberKey = 0;
	};

	/** The save flags visible to this stage and its round's ordered item memory. */
	struct PSYPHERCORE_API FStageProgress
	{
		std::bitset<65536> Flags;
		/** The one flag each character has her own of: the treasure of the tenth round's battles. */
		static constexpr std::size_t OwnFlag = 30000;
		std::array<int32, 64> RoundItems{};
		std::array<uint8,512> RoundCharacterCounts{};
		/** The save bits before the numbered stage flags include the tenth round's visits. */
		std::bitset<512> PrefixFlags;
		bool HasVisited(int32 Player, int32 Round, std::size_t Sibling) const;
		void VisitStage(int32 Player, int32 Round, std::size_t Sibling);
		uint8 CharacterCount(uint16 Index) const
		{
			return Index < RoundCharacterCounts.size() ? RoundCharacterCounts[Index] : 0;
		}
		void SetCharacterCount(uint16 Index, uint32 Value)
		{
			if (Index < RoundCharacterCounts.size()) { RoundCharacterCounts[Index] = static_cast<uint8>(Value); }
		}
		bool Remembers(int32 Key) const;
		void Remember(const FStageLayerChange& Change);
	};

	/** The tree stays alive and unmodified while the stage is bound. Copies have independent selection state. */
	class PSYPHERCORE_API FStageLayers
	{
	public:
		explicit FStageLayers(const FItemTree& Stage, const FMapStageFields* Map = nullptr, uint32 MapSibling = 0);
		FStageLayers(FItemTree&&, const FMapStageFields* = nullptr, uint32 = 0) = delete;
		const FItemTree& Tree() const { return *StageTree; }
		int32 ItemCount() const { return static_cast<int32>(Nodes.size()) - 2; }
		const FStageItemState* Item(int32 Index) const;
		/** What an item was authored as. */
		const FItem* Definition(int32 Index) const;
		/** What a rule's item was authored with; none for any other item. */
		const FAIFields* Rule(int32 Index) const;
		int32 Find(std::string_view StageLabel) const;
		std::optional<std::array<float,2>> PortalPosition(std::string_view StageLabel) const;
		/** A layer's floors, limits, mirror floors, scenery and portals moved across the stage by an offset, each placed
		 * again; the item its subtree ends before. */
		int32 Move(int32 Index, std::array<float, 2> By);
		int32 PersistedKey(int32 Index) const;
		void SetDisplayGroups(uint16 Mask);

		/** Apply a direct layer request, including notifications when the requested state is already current. */
		FStageLayerChange Select(int32 Index, int32 State, bool Restoring = false, const FStageLayerNotify& OnChange = {});
		/** A scenery item shown in another of its animations, placed again on its next pass (nothing for another kind). */
		void Animate(int32 Index, int32 Animation);
		/** Relative requests stop at the first and last child layer. */
		FStageLayerChange Advance(int32 Index, int32 Delta, bool Restoring = false, const FStageLayerNotify& OnChange = {});
		/** Replay remembered rules on stage entry. A cycle leaves the stage and progress as they were. */
		TResult<std::vector<FStageLayerEvent>> Restore(FStageProgress& Progress);
		/** Run ready stage rules in tree order. Timer advancement belongs to the separate end-of-step pass. */
		void StepRules(const FStageRuleInputs& Inputs, FStageProgress& Progress, const FStageLayerNotify& OnChange = {});
		void AdvanceRuleTimers();
		void RequestInteraction(int32 Index);
		void RefreshInteractionPoints(const FStageCameraLayout& Layout, const FStageSceneryBoundsReader& ReadBounds);
		int32 InteractionRule(std::array<float,2> Position, int32 Trigger, const FStageCameraLayout& Layout) const;
		/** The player looks for a keyed interaction first, then an ordinary one. Zero means neither was in reach. */
		int32 PlayerInteractionRule(std::array<float,2> Position, const FStageCameraLayout& Layout) const;
		void SceneryPrepared(int32 Index);
		float BeltSpeed() const { return BeltVelocity; }
		bool BeltActive() const { return BeltOn; }

	private:
		struct FNode
		{
			const FItem* Definition = nullptr;
			int32 End = 0;
			int32 Parent = 0;
			int32 Previous = 0;
			int32 BranchCount = 0;
			int32 ActionTarget = 0;
			int32 TriggerTarget = 0;
			bool Triggered = false;
			FStageItemState Runtime;
		};
		const FItemTree* StageTree;
		uint32 MapBase;
		float BeltVelocity = 0;
		bool BeltOn = false;
		std::vector<FNode> Nodes;
		std::vector<int32> Rules;
		void Add(const FItem& Item, int32 Parent);
		void BindRule(int32 Index);
		void ApplyBranches(int32 Index, const FStageLayerNotify& OnChange);
		void Propagate(int32 Index, bool Enabled);
		void Notify(int32 Index, EStageLayerEvent Event, const FStageLayerNotify& OnChange);
		int32 RuleSibling(int32 Index, bool Forward) const;
		void FireRule(int32 Index, bool Restoring, FStageProgress& Progress, const FStageLayerNotify& OnChange);
		bool RuleReady(int32 Index) const;
		bool RuleCondition(int32 Index, const FStageRuleInputs& Inputs) const;
		void CheckRule(int32 Index, bool Condition, bool Restoring, FStageProgress& Progress, const FStageLayerNotify& OnChange);
		bool ReplayLayer(int32 Index, FStageProgress& Progress, const FStageLayerNotify& OnChange);
	};
}
