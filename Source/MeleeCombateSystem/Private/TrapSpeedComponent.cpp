#include "TrapSpeedComponent.h"

#include "Components/TimelineComponent.h"

void UTrapSpeedComponent::BeginPlay()
{
	Super::BeginPlay();

	TArray<UTimelineComponent*> Timelines;
	GetOwner()->GetComponents<UTimelineComponent>(Timelines);
	for (UTimelineComponent* Timeline : Timelines)
	{
		Timeline->SetPlayRate(Timeline->GetPlayRate() * SpeedMultiplier);
	}
	UE_LOG(LogTemp, Display, TEXT("TrapSpeed: %s x%.2f on %d timeline(s)"), *GetOwner()->GetName(), SpeedMultiplier, Timelines.Num());
}
