#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TrapDamageComponent.generated.h"

class USoundBase;

// Add to any trap Blueprint (saw blade, arrow, wall spikes, a box under a pit...).
// Whenever a pawn touches or is hit by the trap's collision, it takes Damage.
// A pawn that stays inside keeps taking damage every DamageInterval seconds.
// Works on the player and on enemies (lure skeletons into traps).
UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class MELEECOMBATESYSTEM_API UTrapDamageComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UTrapDamageComponent();

	// Damage per hit. Use a big number (e.g. 9999) for an instant-kill pit.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trap")
	float Damage = 20.f;

	// Seconds between hits on the same pawn
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trap", meta = (ClampMin = "0.05"))
	float DamageInterval = 1.f;

	// Also hurt enemies (skeletons, boss)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trap")
	bool bDamageEnemies = true;

	// Push the pawn away from the trap when it hits (0 = off)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trap", meta = (ClampMin = "0"))
	float Knockback = 0.f;

	// Destroy the trap actor after it damages something (for arrows / projectiles)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trap")
	bool bDestroyOwnerOnHit = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trap")
	TObjectPtr<USoundBase> HitSound;

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	UFUNCTION()
	void OnOverlap(AActor* OverlappedActor, AActor* OtherActor);

	UFUNCTION()
	void OnHit(AActor* SelfActor, AActor* OtherActor, FVector NormalImpulse, const FHitResult& Hit);

	void TryDamage(AActor* Target);

	TMap<TWeakObjectPtr<AActor>, float> LastHitTime;
	float NextOverlapCheck = 0.f;
};
