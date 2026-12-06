// Copyright Epic Games, Inc. All Rights Reserved.


#include "Variant_Combat/Player/PlayerStateTaskComponent.h"

#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "GameFramework/PlayerState.h"
#include "TaskFlow/GameTaskFlowTypes.h"
#include "TaskFlowAsset.h"
#include "TaskFlowSystem.h"
#include "TaskFlowTypes.h"
#include "Variant_Combat/Gameplay/GameEvents.h"


UPlayerStateTaskComponent::UPlayerStateTaskComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UPlayerStateTaskComponent::BeginPlay()
{
	Super::BeginPlay();
}

FGameTask* UPlayerStateTaskComponent::FindTaskRow(int32 TaskId) const
{
	UDataTable* TaskTable = TaskDataTable.LoadSynchronous();
	if (TaskTable == nullptr || TaskId <= 0)
	{
		return nullptr;
	}

	// The table's RowName is normally the TaskID. Fall back to scanning the TaskID field so a table
	// configured with descriptive row names still works.
	FGameTask* TaskRow = TaskTable->FindRow<FGameTask>(FName(*FString::FromInt(TaskId)), TEXT("UPlayerStateTaskComponent::FindTaskRow"));
	if (TaskRow != nullptr)
	{
		return TaskRow;
	}

	for (const FName& RowName : TaskTable->GetRowNames())
	{
		FGameTask* Candidate = TaskTable->FindRow<FGameTask>(RowName, TEXT("UPlayerStateTaskComponent::FindTaskRow"));
		if (Candidate != nullptr && Candidate->TaskID == TaskId)
		{
			return Candidate;
		}
	}

	return nullptr;
}

void UPlayerStateTaskComponent::AcceptTask(int32 TaskId)
{
	if (TaskId <= 0 || CompletedTaskIds.Contains(TaskId) || AcceptedTaskIds.Contains(TaskId))
	{
		return;
	}

	FGameTask* TaskRow = FindTaskRow(TaskId);
	if (TaskRow == nullptr)
	{
		UE_LOG(LogTaskFlow, Warning, TEXT("AcceptTask: no FGameTask row for TaskId=%d (or DataTable missing)."), TaskId);
		return;
	}

	UTaskFlowAsset* FlowAsset = TaskRow->TaskFlowAsset.LoadSynchronous();
	if (FlowAsset == nullptr)
	{
		UE_LOG(LogTaskFlow, Warning, TEXT("AcceptTask: TaskId=%d has no TaskFlowAsset."), TaskId);
		return;
	}

	UTaskFlowSystem* TaskFlowSystem = UTaskFlowSystem::Get(this);
	if (TaskFlowSystem == nullptr)
	{
		return;
	}

	// The owning PlayerState is the context, so the flow is treated as a personal task.
	APlayerState* OwnerPlayerState = Cast<APlayerState>(GetOwner());
	UTaskFlowRunner* Runner = TaskFlowSystem->RunTaskFlow(FlowAsset, OwnerPlayerState);
	if (Runner == nullptr)
	{
		UE_LOG(LogTaskFlow, Warning, TEXT("AcceptTask: RunTaskFlow failed for TaskId=%d."), TaskId);
		return;
	}

	AcceptedTaskIds.Add(TaskId);

	// Initialize runtime progress for this player/task; the DataTable row stays untouched.
	TArray<int32>& Progress = ObjectiveProgress.FindOrAdd(TaskId);
	Progress.SetNumZeroed(TaskRow->Objectives.Num());

	if (UGameEvents* GameEvents = UGameEvents::Get(this))
	{
		GameEvents->OnAcceptTaskEvt.Broadcast(TaskId, OwnerPlayerState);
	}

	UE_LOG(LogTaskFlow, Log, TEXT("AcceptTask: TaskId=%d started flow %s for %s."),
		TaskId, *FlowAsset->GetName(), *GetNameSafe(OwnerPlayerState));
}

int32 UPlayerStateTaskComponent::GetObjectiveProgress(int32 TaskId, int32 ObjectiveIndex) const
{
	const TArray<int32>* Progress = ObjectiveProgress.Find(TaskId);
	if (Progress == nullptr || !Progress->IsValidIndex(ObjectiveIndex))
	{
		return 0;
	}
	return (*Progress)[ObjectiveIndex];
}

void UPlayerStateTaskComponent::UpdateObjectiveProgress(int32 TaskId, int32 ObjectiveIndex, int32 Progress)
{
	FGameTask* TaskRow = FindTaskRow(TaskId);
	if (TaskRow == nullptr || !TaskRow->Objectives.IsValidIndex(ObjectiveIndex))
	{
		return;
	}

	TArray<int32>& ProgressArray = ObjectiveProgress.FindOrAdd(TaskId);
	ProgressArray.SetNumZeroed(TaskRow->Objectives.Num());

	const int32 Required = FMath::Max(0, TaskRow->Objectives[ObjectiveIndex].RequiredProgress);
	ProgressArray[ObjectiveIndex] = FMath::Clamp(Progress, 0, Required);

	if (UGameEvents* GameEvents = UGameEvents::Get(this))
	{
		GameEvents->OnTaskObjectiveProgressEvt.Broadcast(
			TaskId, ObjectiveIndex, ProgressArray[ObjectiveIndex], Required);
	}

	// All targets met -> complete the task, which raises the toast and chains the next task.
	bool bAllComplete = true;
	for (int32 Index = 0; Index < TaskRow->Objectives.Num(); ++Index)
	{
		if (ProgressArray[Index] < FMath::Max(0, TaskRow->Objectives[Index].RequiredProgress))
		{
			bAllComplete = false;
			break;
		}
	}

	if (bAllComplete)
	{
		CompleteTask(TaskId);
	}
}

void UPlayerStateTaskComponent::CompleteTask(int32 TaskId)
{
	if (TaskId <= 0 || !AcceptedTaskIds.Contains(TaskId) || CompletedTaskIds.Contains(TaskId))
	{
		return;
	}

	CompletedTaskIds.Add(TaskId);

	APlayerState* OwnerPlayerState = Cast<APlayerState>(GetOwner());
	if (UGameEvents* GameEvents = UGameEvents::Get(this))
	{
		GameEvents->OnCompleteTaskEvt.Broadcast(TaskId, OwnerPlayerState);
	}

	// Auto-chain: accept the configured follow-up task after raising the completion event.
	FGameTask* TaskRow = FindTaskRow(TaskId);
	if (TaskRow != nullptr && TaskRow->NextTaskID > 0)
	{
		AcceptTask(TaskRow->NextTaskID);
	}
}