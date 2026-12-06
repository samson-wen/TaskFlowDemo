#include "TaskFlowBlackboardFactory.h"

#include "TaskFlowBlackboard.h"

#if ENGINE_MAJOR_VERSION > 5 || (ENGINE_MAJOR_VERSION == 5 && ENGINE_MINOR_VERSION >= 1)
#include UE_INLINE_GENERATED_CPP_BY_NAME(TaskFlowBlackboardFactory)
#else
#include "TaskFlowBlackboardFactory.gen.cpp"
#endif

#define LOCTEXT_NAMESPACE "TaskFlowBlackboardFactory"

UTaskFlowBlackboardFactory::UTaskFlowBlackboardFactory()
{
	bCreateNew = true;
	bEditAfterNew = true;
	SupportedClass = UTaskFlowBlackboard::StaticClass();
}

UObject* UTaskFlowBlackboardFactory::FactoryCreateNew(UClass* InClass, UObject* InParent, FName InName, EObjectFlags Flags, UObject* Context, FFeedbackContext* Warn)
{
	return NewObject<UTaskFlowBlackboard>(InParent, InClass, InName, Flags | RF_Transactional);
}

FText UTaskFlowBlackboardFactory::GetDisplayName() const
{
	return LOCTEXT("TaskFlowBlackboardFactory_DisplayName", "Task Flow Blackboard");
}

bool UTaskFlowBlackboardFactory::ShouldShowInNewMenu() const
{
	return true;
}

#undef LOCTEXT_NAMESPACE
