#include "Variant_Combat/UI/TaskHudWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/World.h"
#include "GameFramework/PlayerState.h"
#include "TaskFlow/GameTaskFlowTypes.h"
#include "TimerManager.h"
#include "Variant_Combat/Gameplay/GameEvents.h"
#include "Variant_Combat/Player/PlayerStateTaskComponent.h"

namespace
{
	UTextBlock* MakeTextBlock(UWidgetTree* Tree, const FString& Name, int32 FontSize, const FLinearColor& Color)
	{
		UTextBlock* Text = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), FName(*Name));
		Text->SetVisibility(ESlateVisibility::SelfHitTestInvisible);

		FSlateFontInfo Font = Text->GetFont();
		Font.Size = FontSize;
		Text->SetFont(Font);
		Text->SetColorAndOpacity(FSlateColor(Color));
		Text->SetShadowOffset(FVector2D(1.f, 1.f));
		Text->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.8f));
		return Text;
	}
}

void UTaskHudWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	// Must be before RebuildWidget(): that is where UUserWidget reads WidgetTree->RootWidget to
	// build the Slate tree. Building it in NativeConstruct would be too late and render nothing.
	if (WidgetTree == nullptr)
	{
		return;
	}

	// Root canvas with a right-middle anchored panel.
	RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("TaskRoot"));
	WidgetTree->RootWidget = RootCanvas;

	TaskPanel = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("TaskPanel"));
	TaskPanel->SetVisibility(ESlateVisibility::Collapsed);

	TitleText = MakeTextBlock(WidgetTree, TEXT("TaskTitle"), 24, FLinearColor(1.f, 0.85f, 0.25f));
	ContentText = MakeTextBlock(WidgetTree, TEXT("TaskContent"), 16, FLinearColor::White);
	ObjectivesText = MakeTextBlock(WidgetTree, TEXT("TaskObjectives"), 15, FLinearColor(0.85f, 0.9f, 1.f));

	UVerticalBoxSlot* TitleSlot = TaskPanel->AddChildToVerticalBox(TitleText);
	UVerticalBoxSlot* ContentSlot = TaskPanel->AddChildToVerticalBox(ContentText);
	UVerticalBoxSlot* ObjectivesSlot = TaskPanel->AddChildToVerticalBox(ObjectivesText);
	if (TitleSlot) { TitleSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f)); }
	if (ContentSlot) { ContentSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f)); }
	if (ObjectivesSlot) { ObjectivesSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f)); }

	UCanvasPanelSlot* PanelSlot = RootCanvas->AddChildToCanvas(TaskPanel);
	if (PanelSlot != nullptr)
	{
		PanelSlot->SetAnchors(FAnchors(1.f, 0.5f, 1.f, 0.5f));
		PanelSlot->SetAlignment(FVector2D(1.f, 0.5f));
		PanelSlot->SetPosition(FVector2D(-24.f, 0.f));
		PanelSlot->SetAutoSize(true);
	}

	// Completion toast, centered above the task panel.
	CompletionToast = MakeTextBlock(WidgetTree, TEXT("CompletionToast"), 22, FLinearColor(0.35f, 1.f, 0.45f));
	CompletionToast->SetText(FText::FromString(TEXT("任务完成")));
	CompletionToast->SetVisibility(ESlateVisibility::Collapsed);

	UCanvasPanelSlot* ToastSlot = RootCanvas->AddChildToCanvas(CompletionToast);
	if (ToastSlot != nullptr)
	{
		ToastSlot->SetAnchors(FAnchors(1.f, 0.5f, 1.f, 0.5f));
		ToastSlot->SetAlignment(FVector2D(0.5f, 1.f));
		ToastSlot->SetPosition(FVector2D(-140.f, -130.f));
		ToastSlot->SetAutoSize(true);
	}
}

void UTaskHudWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (UGameEvents* GameEvents = UGameEvents::Get(this))
	{
		GameEvents->OnAcceptTaskEvt.AddDynamic(this, &UTaskHudWidget::HandleTaskAccepted);
		GameEvents->OnCompleteTaskEvt.AddDynamic(this, &UTaskHudWidget::HandleTaskCompleted);
		GameEvents->OnTaskObjectiveProgressEvt.AddDynamic(this, &UTaskHudWidget::HandleObjectiveProgress);
	}
}

void UTaskHudWidget::NativeDestruct()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ToastTimerHandle);
	}

	if (UGameEvents* GameEvents = UGameEvents::Get(this))
	{
		GameEvents->OnAcceptTaskEvt.RemoveAll(this);
		GameEvents->OnCompleteTaskEvt.RemoveAll(this);
		GameEvents->OnTaskObjectiveProgressEvt.RemoveAll(this);
	}

	Super::NativeDestruct();
}

void UTaskHudWidget::BindToPlayerState(APlayerState* PlayerState)
{
	BoundTaskComponent = IsValid(PlayerState)
		? PlayerState->FindComponentByClass<UPlayerStateTaskComponent>()
		: nullptr;
}

void UTaskHudWidget::ShowTask(const FGameTask& Task)
{
	if (TaskPanel == nullptr)
	{
		return;
	}

	TitleText->SetText(Task.Title);
	ContentText->SetText(Task.Content);
	RefreshObjectivesDisplay(Task);
	TaskPanel->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
}

void UTaskHudWidget::RefreshObjectivesDisplay(const FGameTask& Task)
{
	if (ObjectivesText == nullptr)
	{
		return;
	}

	FString Objectives;
	for (int32 Index = 0; Index < Task.Objectives.Num(); ++Index)
	{
		const FGameTaskObjective& Objective = Task.Objectives[Index];

		// Runtime progress lives on the player component, never on the shared DataTable row.
		const int32 Progress = BoundTaskComponent != nullptr
			? BoundTaskComponent->GetObjectiveProgress(DisplayedTaskId, Index)
			: 0;
		const bool bDone = Progress >= Objective.RequiredProgress;

		Objectives += FString::Printf(TEXT("%s %d. %s (%d/%d)\n"),
			bDone ? TEXT("v") : TEXT("-"),
			Index + 1, *Objective.Content.ToString(), Progress, Objective.RequiredProgress);
	}
	ObjectivesText->SetText(FText::FromString(Objectives.TrimEnd()));
}

void UTaskHudWidget::HideTaskPanel()
{
	if (TaskPanel != nullptr)
	{
		TaskPanel->SetVisibility(ESlateVisibility::Collapsed);
	}
	DisplayedTaskId = 0;
}

void UTaskHudWidget::HandleTaskAccepted(int32 TaskId, APlayerState* PlayerState)
{
	// This is a local player HUD: ignore events raised for another player.
	APlayerState* LocalPlayerState = GetOwningPlayer() != nullptr ? GetOwningPlayer()->GetPlayerState<APlayerState>() : nullptr;
	if (LocalPlayerState == nullptr || PlayerState != LocalPlayerState)
	{
		return;
	}

	if (BoundTaskComponent == nullptr)
	{
		BindToPlayerState(LocalPlayerState);
	}
	if (BoundTaskComponent == nullptr)
	{
		return;
	}

	FGameTask* TaskRow = BoundTaskComponent->FindTaskRow(TaskId);
	if (TaskRow == nullptr)
	{
		return;
	}

	DisplayedTaskId = TaskId;
	ShowTask(*TaskRow);
}

void UTaskHudWidget::HandleObjectiveProgress(int32 TaskId, int32 ObjectiveIndex, int32 CurrentProgress, int32 RequiredProgress)
{
	if (TaskId != DisplayedTaskId || BoundTaskComponent == nullptr)
	{
		return;
	}

	FGameTask* TaskRow = BoundTaskComponent->FindTaskRow(TaskId);
	if (TaskRow != nullptr)
	{
		RefreshObjectivesDisplay(*TaskRow);
	}
}

void UTaskHudWidget::HandleTaskCompleted(int32 TaskId, APlayerState* PlayerState)
{
	if (TaskId != DisplayedTaskId || CompletionToast == nullptr)
	{
		return;
	}

	APlayerState* LocalPlayerState = GetOwningPlayer() != nullptr ? GetOwningPlayer()->GetPlayerState<APlayerState>() : nullptr;
	if (LocalPlayerState == nullptr || PlayerState != LocalPlayerState)
	{
		return;
	}

	CompletionToast->SetVisibility(ESlateVisibility::SelfHitTestInvisible);

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ToastTimerHandle);
		World->GetTimerManager().SetTimer(
			ToastTimerHandle, this, &UTaskHudWidget::HideCompletionToast, 3.0f, false);
	}
}

void UTaskHudWidget::HideCompletionToast()
{
	if (CompletionToast != nullptr)
	{
		CompletionToast->SetVisibility(ESlateVisibility::Collapsed);
	}

	// The follow-up task (if any) is accepted during CompleteTask and raises OnAcceptTaskEvt
	// immediately; it has already refreshed the panel by the time this timer fires.
	if (BoundTaskComponent != nullptr && DisplayedTaskId > 0 &&
		!BoundTaskComponent->AcceptedTaskIds.Contains(DisplayedTaskId))
	{
		HideTaskPanel();
	}
}
