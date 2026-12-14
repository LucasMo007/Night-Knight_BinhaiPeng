#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "IntroGameMode.generated.h"

// Game mode for the intro cinematic level (any map whose name starts with "Intro_").
// No player pawn is spawned; the AIntroCinematicDirector in the level owns the camera.
// If the level has no director, one is spawned at the world origin.
UCLASS()
class MELEECOMBATESYSTEM_API AIntroGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AIntroGameMode();

	virtual void StartPlay() override;
};
