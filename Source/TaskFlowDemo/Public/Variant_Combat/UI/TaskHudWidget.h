#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TaskHudWidget.generated.h"

class APlayerState;
class UCanvasPanel;
class UVerticalBox;
class UTextBlock;
class UPlayerStateTaskComponent;
struct FGameTask;

/**
 * Lightweight task HUD built entirely in C++ (no Blueprint widget asset required).
 *
 * Shows the currently accepted task on the right-middle of the screen. When the task completes,
 * a short "task completed" toast appears for 3 seconds; after that the HUD switches to the next
 * task (announced by OnAcceptTaskEvt via auto-chaining) or hides when there is none.
 */
UCLASS()
class TASKFLOWDEMO_API UTaskHudWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	// Build the widget tree before RebuildWidget() snapshots RootWidget into Slate.
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	/** Manually attach to a specific player's task component; called automatically from the owning PlayerController. */
	void BindToPlayerState(APlayerState* PlayerState);

private:
	/** Show the given task definition. */
	void ShowTask(const FGameTask& Task);

	/** Rebuild the objectives text from the player's runtime progress. */
	void RefreshObjectivesDisplay(const FGameTask& Task);

	/** Hide the whole task panel. */
	void HideTaskPanel();

	UFUNCTION()
	void HandleTaskAccepted(int32 TaskId, APlayerState* PlayerState);

	UFUNCTION()
	void HandleObjectiveProgress(int32 TaskId, int32 ObjectiveIndex, int32 CurrentProgress, int32 RequiredProgress);

	UFUNCTION()
	void HandleTaskCompleted(int32 TaskId, APlayerState* PlayerState);

	UFUNCTION()
	void HideCompletionToast();

	UPROPERTY()
	TObjectPtr<UPlayerStateTaskComponent> BoundTaskComponent;

	UPROPERTY()
	TObjectPtr<UCanvasPanel> RootCanvas;

	UPROPERTY()
	TObjectPtr<UVerticalBox> TaskPanel;

	UPROPERTY()
	TObjectPtr<UTextBlock> TitleText;

	UPROPERTY()
	TObjectPtr<UTextBlock> ContentText;

	UPROPERTY()
	TObjectPtr<UTextBlock> ObjectivesText;

	UPROPERTY()
	TObjectPtr<UTextBlock> CompletionToast;

	FTimerHandle ToastTimerHandle;
	int32 DisplayedTaskId = 0;
};
