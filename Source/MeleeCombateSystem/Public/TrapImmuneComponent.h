#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TrapImmuneComponent.generated.h"

class UPrimitiveComponent;

// Add to one placed enemy (Details -> + Add -> "Trap Immune") so traps do not hurt or launch it.
// Works with any trap, including Blueprint traps that call Apply Damage themselves:
// while the pawn is touching / right next to a trap it cannot be damaged and trap launches are cancelled.
// Survives enemy respawns (MeleeGameMode re-adds instance components).
UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent, DisplayName = "Trap Immune"))
class MELEECOMBATESYSTEM_API UTrapImmuneComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UTrapImmuneComponent();

	static const FName ImmuneTag;

	// How close (cm) to a trap's collision the pawn counts as "in the trap"
	UPROPERTY(EditAnywhere, Category = "Trap Immune", meta = (ClampMin = "0"))
	float SafetyMargin = 150.f;

	// Cancel the knock-up some trap Blueprints give (Launch Character)
	UPROPERTY(EditAnywhere, Category = "Trap Immune")
	bool bCancelTrapLaunch = true;

	virtual void OnRegister() override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	void FindTraps();
	bool IsNearTrap() const;
	void SetProtected(bool bProtect);

	// Trap collision that touches pawns (damage boxes, spike meshes)
	TArray<TWeakObjectPtr<UPrimitiveComponent>> TrapParts;
	bool bProtected = false;
	bool bOwnerCouldBeDamaged = true;
};
