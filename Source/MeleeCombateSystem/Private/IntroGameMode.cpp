#include "IntroGameMode.h"
#include "IntroCinematicDirector.h"
#include "EngineUtils.h"
#include "Engine/World.h"

AIntroGameMode::AIntroGameMode()
{
	// Pure cinematic: no character, no HUD
	DefaultPawnClass = nullptr;
}

void AIntroGameMode::StartPlay()
{
	UWorld* World = GetWorld();
	if (World && !TActorIterator<AIntroCinematicDirector>(World))
	{
		World->SpawnActor<AIntroCinematicDirector>(AIntroCinematicDirector::StaticClass(), FTransform::Identity);
	}

	Super::StartPlay();
}
