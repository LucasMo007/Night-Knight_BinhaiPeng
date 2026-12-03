#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TrapSpeedComponent.generated.h"

// Add to one placed trap (Details -> + Add -> "Trap Speed") to make its movement faster or slower
// without changing the trap Blueprint (so other copies of the same trap keep their speed).
// It scales the play rate of every Timeline in the trap, e.g. Bp_WallTrap's wall movement.
UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent, DisplayName = "Trap Speed"))
class MELEECOMBATESYSTEM_API UTrapSpeedComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	// 1 = normal, 2 = twice as fast, 0.5 = half speed
	UPROPERTY(EditAnywhere, Category = "Trap Speed", meta = (ClampMin = "0.1", ClampMax = "10"))
	float SpeedMultiplier = 2.f;

protected:
	virtual void BeginPlay() override;
};
