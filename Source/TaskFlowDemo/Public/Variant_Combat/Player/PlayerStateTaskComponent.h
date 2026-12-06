// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/DataTable.h"
#include "PlayerStateTaskComponent.generated.h"

struct FGameTask;

UCLASS(Blueprintable)
class UPlayerStateTaskComponent : public UActorComponent
{
	GENERATED_BODY()

public:	
	UPlayerStateTaskComponent();

	virtual void BeginPlay() override;

public:
	UFUNCTION()
	void AcceptTask(int32 TaskId);

	/** Mark a task completed, broadcast the completion event and accept the next task if configured. */
	UFUNCTION(BlueprintCallable, Category = "Task")
	void CompleteTask(int32 TaskId);

	/** Look up the FGameTask row for TaskID in the configured DataTable (nullptr when missing). */
	FGameTask* FindTaskRow(int32 TaskId) const;

	/** Set an objective's runtime progress; broadcasts the update and auto-completes the task when all objectives are met. */
	UFUNCTION(BlueprintCallable, Category = "Task")
	void UpdateObjectiveProgress(int32 TaskId, int32 ObjectiveIndex, int32 Progress);

	/** Get an objective's runtime progress (0 when not started). */
	UFUNCTION(BlueprintPure, Category = "Task")
	int32 GetObjectiveProgress(int32 TaskId, int32 ObjectiveIndex) const;

public:
	UPROPERTY(BlueprintReadOnly)
	TArray<int32> AcceptedTaskIds;
	UPROPERTY(BlueprintReadWrite)
	TArray<int32> CompletedTaskIds;
	/** Task table whose rows use FGameTask as the row struct; looked up by TaskID on accept. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TSoftObjectPtr<UDataTable> TaskDataTable;

	/**
	 * Per-player runtime progress, keyed by TaskID then objective index (never written into the shared DataTable).
	 * Not a UPROPERTY: UHT disallows TArray as a TMap value, and Blueprint access goes through
	 * GetObjectiveProgress() / UpdateObjectiveProgress() instead.
	 */
	TMap<int32, TArray<int32>> ObjectiveProgress;
};
