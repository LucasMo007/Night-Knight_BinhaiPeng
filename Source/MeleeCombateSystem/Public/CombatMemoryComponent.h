#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CombatMemoryComponent.generated.h"

// Keeps a skeleton fighting once it has engaged the player.
// BP_Skeleton only "sees" the player in front of it (Pawn Sensing, 600 cm) and gives up as soon as the player
// leaves its 500 cm SphereCollision, so once it turned away or the player stepped back it just stood there.
// After it has engaged, this keeps it in Combat (whichever way it faces) until the player is beyond
// LeashRange or has been out of sight for MemoryTime, and restarts its behaviour tree if it gets stuck.
// MeleeGameMode adds it to every placed BP_Skeleton automatically.
UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent, DisplayName = "Combat Memory"))
class MELEECOMBATESYSTEM_API UCombatMemoryComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UCombatMemoryComponent();

	// Always hunts the player, no leash, and goes after the new body when the player respawns
	// (the boss's summoned skeletons: they spawn behind the boss and would never "see" the player)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat Memory")
	bool bAlwaysHunt = false;

	// Once in a fight it keeps chasing until the player is this far away (cm).
	// BP_Skeleton's own SphereCollision (500) gave up far too early.
	UPROPERTY(EditAnywhere, Category = "Combat Memory", meta = (ClampMin = "100"))
	float LeashRange = 2500.f;

	// Seconds it keeps hunting after losing line of sight (player behind a wall or corner)
	UPROPERTY(EditAnywhere, Category = "Combat Memory", meta = (ClampMin = "0.5"))
	float MemoryTime = 5.f;

	// Standing still in Combat (not attacking, player out of reach) this long counts as stuck
	UPROPERTY(EditAnywhere, Category = "Combat Memory", meta = (ClampMin = "0.3"))
	float StuckTime = 1.2f;

	// Closer than this the skeleton is allowed to stand and swing
	UPROPERTY(EditAnywhere, Category = "Combat Memory", meta = (ClampMin = "50"))
	float AttackReach = 180.f;

	UPROPERTY(EditAnywhere, Category = "Combat Memory|Variables")
	FName BehaviourKey = TEXT("EBehaviour");

	UPROPERTY(EditAnywhere, Category = "Combat Memory|Variables")
	uint8 CombatValue = 3;

	UPROPERTY(EditAnywhere, Category = "Combat Memory|Variables")
	uint8 DamagedValue = 0;

	UPROPERTY(EditAnywhere, Category = "Combat Memory|Variables")
	FName PlayerRefVariable = TEXT("PlayerRef");

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	bool bEngaged = false;
	float LastSeenTime = -1000.f;
	float StuckFor = 0.f;

	bool HasLineOfSight(const APawn* Player) const;
	static bool IsDead(const AActor* Actor);
};
