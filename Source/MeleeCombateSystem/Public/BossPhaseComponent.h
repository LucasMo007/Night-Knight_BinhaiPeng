#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "BossPhaseComponent.generated.h"

class UAnimMontage;
class USoundBase;
class UParticleSystem;
class APawn;

// Add to Boss_BP. Picks which attacks the boss may use, by writing into its "attackanimations" array:
//  - Phase 1 (health above PhaseTwoHealthFraction): only the Phase 1 attacks
//  - Phase 2: Phase 1 + Phase 2 attacks, the boss moves and swings faster, and roars once
//  - Player too close: only the close attacks (wide swings pass over a player hugging the boss)
UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class MELEECOMBATESYSTEM_API UBossPhaseComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UBossPhaseComponent();

	UFUNCTION(BlueprintPure, Category = "Boss")
	int32 GetPhase() const { return Phase; }

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	UPROPERTY(EditAnywhere, Category = "Boss|Attacks")
	TArray<TObjectPtr<UAnimMontage>> PhaseOneAttacks;

	// Added on top of the Phase 1 attacks
	UPROPERTY(EditAnywhere, Category = "Boss|Attacks")
	TArray<TObjectPtr<UAnimMontage>> PhaseTwoAttacks;

	// Used instead when the player is closer than CloseRange
	UPROPERTY(EditAnywhere, Category = "Boss|Attacks")
	TArray<TObjectPtr<UAnimMontage>> CloseAttacks;

	// "Too close" = the gap between the boss's body and the player's body is smaller than this
	UPROPERTY(EditAnywhere, Category = "Boss|Attacks")
	float CloseGap = 40.f;

	// Shows on screen which attack list the boss is using (turn off when done testing)
	UPROPERTY(EditAnywhere, Category = "Boss|Debug")
	bool bShowDebug = true;

	// 0.5 = Phase 2 starts at half health
	UPROPERTY(EditAnywhere, Category = "Boss|Phase 2", meta = (ClampMin = "0", ClampMax = "1"))
	float PhaseTwoHealthFraction = 0.5f;

	// Animation speed in Phase 2 (1.2 = 20% faster swings)
	UPROPERTY(EditAnywhere, Category = "Boss|Phase 2")
	float PhaseTwoAnimSpeed = 1.2f;

	UPROPERTY(EditAnywhere, Category = "Boss|Phase 2")
	float PhaseTwoMoveSpeedMultiplier = 1.3f;

	UPROPERTY(EditAnywhere, Category = "Boss|Phase 2")
	TObjectPtr<USoundBase> PhaseTwoSound;

	// Below 1 makes the roar deeper and longer
	UPROPERTY(EditAnywhere, Category = "Boss|Phase 2")
	float PhaseTwoSoundPitch = 0.7f;

	// Played with the roar
	UPROPERTY(EditAnywhere, Category = "Boss|Phase 2")
	TObjectPtr<USoundBase> PhaseTwoStinger;

	// Names of the Boss_BP variables this reads and writes
	UPROPERTY(EditAnywhere, Category = "Boss|Variables")
	FName AttackListVariable = TEXT("attackanimations");

	UPROPERTY(EditAnywhere, Category = "Boss|Variables")
	FName HealthVariable = TEXT("health");

	UPROPERTY(EditAnywhere, Category = "Boss|Variables")
	FName MaxHealthVariable = TEXT("maxhealth");

	// --- Smash shockwave: the overhead smash knocks a nearby player back to mid range ---

	UPROPERTY(EditAnywhere, Category = "Boss|Shockwave")
	TObjectPtr<UAnimMontage> SmashMontage;

	UPROPERTY(EditAnywhere, Category = "Boss|Shockwave")
	float ShockwaveRadius = 450.f;

	// Radius multiplier in Phase 2
	UPROPERTY(EditAnywhere, Category = "Boss|Shockwave")
	float PhaseTwoShockwaveScale = 1.4f;

	// How far in front of the boss the hammer lands
	UPROPERTY(EditAnywhere, Category = "Boss|Shockwave")
	float ShockwaveForwardOffset = 180.f;

	UPROPERTY(EditAnywhere, Category = "Boss|Shockwave")
	float KnockbackStrength = 1200.f;

	UPROPERTY(EditAnywhere, Category = "Boss|Shockwave")
	float KnockbackUp = 350.f;

	// Seconds into the smash when the hammer lands; 0 = work it out from the TraceNotify in the montage
	UPROPERTY(EditAnywhere, Category = "Boss|Shockwave")
	float ShockwaveDelay = 0.f;

	UPROPERTY(EditAnywhere, Category = "Boss|Shockwave")
	TObjectPtr<UParticleSystem> ShockwaveEffect;

	UPROPERTY(EditAnywhere, Category = "Boss|Shockwave")
	TObjectPtr<USoundBase> ShockwaveSound;

	// --- Phase 2 minions ---

	// Spawned next to the boss when Phase 2 starts (set to BP_Skeleton)
	UPROPERTY(EditAnywhere, Category = "Boss|Phase 2")
	TSubclassOf<APawn> MinionClass;

	UPROPERTY(EditAnywhere, Category = "Boss|Phase 2", meta = (ClampMin = "0", ClampMax = "6"))
	int32 MinionCount = 2;

	// Hook for an effect in Blueprint when Phase 2 starts
	UFUNCTION(BlueprintImplementableEvent, Category = "Boss")
	void OnPhaseTwo();

private:
	int32 Phase = 1;
	bool bCloseSet = false;
	bool bListSet = false;

	void EnterPhaseTwo();
	void SpawnMinions();
	void DoShockwave();
	float GetSmashImpactTime() const;

	// Writes every boss attack to the Output Log (LogTemp "BossAttack:") with phase, health, distance and the attack pool
	void LogAttack(const UAnimMontage* Montage) const;

	UFUNCTION()
	void OnMontageStarted(UAnimMontage* Montage);

	FTimerHandle ShockwaveTimer;
	void SetAttackList(const TArray<TObjectPtr<UAnimMontage>>& Attacks);
	bool ReadNumber(FName Name, double& Out) const;
};
