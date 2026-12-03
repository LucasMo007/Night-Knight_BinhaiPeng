#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "AssassinComponent.generated.h"

class USoundBase;
class AController;
class UDamageType;

// Turns one placed BP_Skeleton into an ambusher.
// Select the skeleton in the level -> Details -> + Add -> "Assassin".
// It waits motionless (ignores the player even if it sees them) until the player comes close
// with a clear line of sight, or hits it. Then it shrieks, sprints at the player and hits much harder.
UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent, DisplayName = "Assassin"))
class MELEECOMBATESYSTEM_API UAssassinComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UAssassinComponent();

	UFUNCTION(BlueprintPure, Category = "Assassin")
	bool HasAmbushed() const { return bAmbushed; }

	// Springs the ambush now (also called automatically)
	UFUNCTION(BlueprintCallable, Category = "Assassin")
	void Ambush();

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// --- Trigger ---

	// The ambush springs when the player is this close (cm)
	UPROPERTY(EditAnywhere, Category = "Assassin|Trigger", meta = (ClampMin = "100"))
	float TriggerRadius = 700.f;

	// Only spring when the skeleton can actually see the player (so it stays hidden behind its wall)
	UPROPERTY(EditAnywhere, Category = "Assassin|Trigger")
	bool bRequireLineOfSight = true;

	// --- Sprint ---

	// Run speed during the dash (a normal skeleton walks at a few hundred)
	UPROPERTY(EditAnywhere, Category = "Assassin|Sprint", meta = (ClampMin = "100"))
	float SprintSpeed = 1100.f;

	UPROPERTY(EditAnywhere, Category = "Assassin|Sprint", meta = (ClampMin = "0.1"))
	float SprintDuration = 2.5f;

	// Speed after the dash, as a multiple of its normal speed
	UPROPERTY(EditAnywhere, Category = "Assassin|Sprint", meta = (ClampMin = "0.1"))
	float ChaseSpeedMultiplier = 1.4f;

	// --- Damage ---

	// 3 = three times a normal skeleton's sword damage
	UPROPERTY(EditAnywhere, Category = "Assassin|Damage", meta = (ClampMin = "0.1"))
	float DamageMultiplier = 3.f;

	// --- Scare ---

	UPROPERTY(EditAnywhere, Category = "Assassin|Scare")
	TObjectPtr<USoundBase> ScareSound;

	// Above 1 = a thinner, shriek-like scream
	UPROPERTY(EditAnywhere, Category = "Assassin|Scare")
	float ScarePitch = 1.5f;

	UPROPERTY(EditAnywhere, Category = "Assassin|Scare")
	float ScareVolume = 1.6f;

	UPROPERTY(EditAnywhere, Category = "Assassin|Scare")
	TObjectPtr<USoundBase> DashSound;

	// --- Names of the BP_Skeleton / behaviour tree values this uses ---

	UPROPERTY(EditAnywhere, Category = "Assassin|Variables")
	FName BehaviourKey = TEXT("EBehaviour");

	// Behaviour enum: 0 Damaged, 1 Idle, 2 Patrol, 3 Combat
	UPROPERTY(EditAnywhere, Category = "Assassin|Variables")
	uint8 IdleValue = 1;

	UPROPERTY(EditAnywhere, Category = "Assassin|Variables")
	uint8 CombatValue = 3;

	UPROPERTY(EditAnywhere, Category = "Assassin|Variables")
	FName PlayerRefVariable = TEXT("PlayerRef");

	UPROPERTY(EditAnywhere, Category = "Assassin|Variables")
	FName SwordDamageVariable = TEXT("SwordDamage");

private:
	bool bAmbushed = false;
	float NormalSpeed = 0.f;
	FTimerHandle SprintTimer;
	FTimerHandle DamageTimer;
	TSet<TWeakObjectPtr<UObject>> BoostedObjects;

	UFUNCTION()
	void OnOwnerDamaged(AActor* DamagedActor, float Damage, const UDamageType* DamageType, AController* InstigatedBy, AActor* DamageCauser);

	void KeepLurking();
	bool CanSeePlayer(const APawn* Player) const;
	void BoostDamage();
	void BoostDamageOn(UObject* Object);
	void EndSprint();
	void SetBehaviour(uint8 Value) const;
};
