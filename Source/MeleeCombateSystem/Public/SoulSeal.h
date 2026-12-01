#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SoulSeal.generated.h"

class USphereComponent;
class UStaticMeshComponent;
class UPointLightComponent;
class UTextRenderComponent;

// An altar that blocks a doorway. Walk up to it to offer the souls you carry.
// Offered souls are safe; once it has enough, the barrier disappears.
UCLASS()
class MELEECOMBATESYSTEM_API ASoulSeal : public AActor
{
	GENERATED_BODY()

public:
	ASoulSeal();

	UFUNCTION(BlueprintPure, Category = "Seal")
	bool IsOpen() const { return bOpen; }

protected:
	virtual void BeginPlay() override;

	// Stand in here to offer souls
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Seal")
	TObjectPtr<USphereComponent> Trigger;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Seal")
	TObjectPtr<UStaticMeshComponent> Altar;

	// The wall that blocks the way; move and scale it in the level to fill the doorway
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Seal")
	TObjectPtr<UStaticMeshComponent> Barrier;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Seal")
	TObjectPtr<UPointLightComponent> Glow;

	// Big floating number above the pillar: souls offered / souls needed. Always turns to face the player
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Seal")
	TObjectPtr<UTextRenderComponent> CountText;

	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Seal")
	bool bOpen = false;

	// Hook for a sound/effect in a Blueprint child
	UFUNCTION(BlueprintImplementableEvent, Category = "Seal")
	void OnSoulsOffered(int32 Offered, int32 Total, int32 Needed);

	UFUNCTION(BlueprintImplementableEvent, Category = "Seal")
	void OnSealOpened();

private:
	UFUNCTION()
	void OnTriggerBegin(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	void Open();
	void UpdateGlow(int32 Total, int32 Needed);
	void UpdateText(int32 Total, int32 Needed);
};
