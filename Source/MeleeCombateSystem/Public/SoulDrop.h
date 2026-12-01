#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SoulDrop.generated.h"

class USphereComponent;
class UStaticMeshComponent;
class UPointLightComponent;
class USoundBase;

// The souls left where the player died; walk into it to get them back.
// The souls fade away over time, so the player has to hurry back.
UCLASS()
class MELEECOMBATESYSTEM_API ASoulDrop : public AActor
{
	GENERATED_BODY()

public:
	ASoulDrop();

	// Also starts the fading
	void SetSouls(int32 Amount);

	UFUNCTION(BlueprintPure, Category = "Souls")
	int32 GetSouls() const { return Souls; }

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Souls")
	TObjectPtr<USphereComponent> Trigger;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Souls")
	TObjectPtr<UStaticMeshComponent> Orb;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Souls")
	TObjectPtr<UPointLightComponent> Glow;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Souls")
	int32 Souls = 0;

	// Souls the drop started with (fading is a share of this)
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Souls|Decay")
	int32 StartSouls = 0;

	// Seconds between two fade steps
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Souls|Decay", meta = (ClampMin = "0.5"))
	float DecayInterval = 6.f;

	// Share of the starting souls lost each step (0.1 = 10%, so gone after 10 steps)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Souls|Decay", meta = (ClampMin = "0.01", ClampMax = "1"))
	float DecayFraction = 0.1f;

	// Played when the player takes the souls back
	UPROPERTY(EditDefaultsOnly, Category = "Souls|Sound")
	TObjectPtr<USoundBase> PickupSound;

	// Soft sound on each fade step, heard only near the orb
	UPROPERTY(EditDefaultsOnly, Category = "Souls|Sound")
	TObjectPtr<USoundBase> DecaySound;

	// How close the player must be to hear the fading
	UPROPERTY(EditDefaultsOnly, Category = "Souls|Sound")
	float DecayHearingRange = 2500.f;

	// Called after each fade step; use it for a sound or effect in a Blueprint child
	UFUNCTION(BlueprintImplementableEvent, Category = "Souls|Decay")
	void OnDecayed(int32 SoulsLeft);

private:
	FTimerHandle DecayTimer;
	float StartGlowIntensity = 0.f;

	void Decay();

	UFUNCTION()
	void OnTriggerBegin(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);
};
