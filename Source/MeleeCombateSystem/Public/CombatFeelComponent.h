#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CombatFeelComponent.generated.h"

class UInputAction;
class UAnimMontage;
class UCameraComponent;
class UDamageType;
class AController;
struct FInputActionInstance;

// Add to BP_ThirdPersonCharacter. Makes combat feel snappier and hits feel heavier:
//  - Input buffer: an Attack / Dodge pressed slightly too early is remembered and fired as soon as it is allowed
//  - Faster attack / roll montages (play rate)
//  - Hit feedback when the player's weapon hits an enemy: hit-stop (short freeze), camera shake, controller rumble
//  - Smaller camera shake when the player gets hit
UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class MELEECOMBATESYSTEM_API UCombatFeelComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UCombatFeelComponent();

	// ---------- Input buffer ----------
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feel|Input")
	TObjectPtr<UInputAction> AttackAction;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feel|Input")
	TObjectPtr<UInputAction> DodgeAction;

	// How long (seconds) an early press is remembered
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feel|Input", meta = (ClampMin = "0"))
	float InputBufferTime = 0.4f;

	// ---------- Animation speed ----------
	// Play rate for montages whose name contains "Attack"
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feel|Speed", meta = (ClampMin = "0.1"))
	float AttackPlayRate = 1.2f;

	// Play rate for montages whose name contains "Roll"
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feel|Speed", meta = (ClampMin = "0.1"))
	float RollPlayRate = 1.15f;

	// ---------- Hit feedback ----------
	// Freeze time when the player hits an enemy (seconds). 0 = off
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feel|Hit", meta = (ClampMin = "0"))
	float HitStopDuration = 0.07f;

	// Camera shake when the player hits an enemy (cm). 0 = off
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feel|Hit", meta = (ClampMin = "0"))
	float HitShakeStrength = 7.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feel|Hit", meta = (ClampMin = "0"))
	float HitShakeDuration = 0.18f;

	// Camera shake when the player gets hit (cm). 0 = off
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feel|Hit", meta = (ClampMin = "0"))
	float HurtShakeStrength = 5.f;

	// Gamepad rumble on hit (0..1). 0 = off
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feel|Hit", meta = (ClampMin = "0", ClampMax = "1"))
	float RumbleIntensity = 0.6f;

	// ---------- Sword hit assist ----------
	// Helps the sword hit enemies that are very close or that the blade skips past between frames.
	// Works with the existing TraceComponent (reads WeaponActive / SwordRef / Enemy from it).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feel|Sword Assist")
	bool bSwordAssist = true;

	// Extra in-between traces per frame along the swing (fills gaps when the blade moves fast)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feel|Sword Assist", meta = (ClampMin = "0", ClampMax = "10"))
	int32 SwingSubSteps = 4;

	// Enemies whose body is closer than this (cm, edge to edge) and in front of the player get hit during a swing. 0 = off
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feel|Sword Assist", meta = (ClampMin = "0"))
	float CloseHitGap = 60.f;

	// Half-angle in front of the player for the close hit (degrees)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feel|Sword Assist", meta = (ClampMin = "0", ClampMax = "180"))
	float CloseHitAngle = 70.f;

	// Call from Blueprint to shake the camera yourself
	UFUNCTION(BlueprintCallable, Category = "Feel")
	void ShakeCamera(float Strength, float Duration);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	void TryBindInput();
	void OnAttackPressed(const FInputActionInstance& Instance);
	void OnDodgePressed(const FInputActionInstance& Instance);
	void BufferPress(UInputAction* Action);
	void UpdateBuffer();

	UFUNCTION()
	void OnMontageStarted(UAnimMontage* Montage);

	void WatchActor(AActor* Actor);
	void OnActorSpawned(AActor* Actor);

	UFUNCTION()
	void OnEnemyDamaged(AActor* DamagedActor, float Damage, const UDamageType* DamageType, AController* InstigatedBy, AActor* DamageCauser);

	UFUNCTION()
	void OnOwnerDamaged(AActor* DamagedActor, float Damage, const UDamageType* DamageType, AController* InstigatedBy, AActor* DamageCauser);

	void UpdateSwordAssist();
	void AssistHit(AActor* Victim, UObject* TraceComp, AActor* Sword);

	void StartHitStop(AActor* Victim);
	void EndHitStop();
	void UpdateShake(float DeltaTime);

	bool bInputBound = false;
	bool bInjecting = false;

	UPROPERTY()
	TObjectPtr<UInputAction> PendingAction;
	float PendingTime = 0.f;
	int32 PendingMontageCount = 0;
	uint64 PendingFrame = 0;

	int32 MontageStartCount = 0;
	uint64 LastMontageStartFrame = 0;

	TWeakObjectPtr<AActor> HitStopVictim;
	FTimerHandle HitStopTimer;
	bool bInHitStop = false;

	UPROPERTY()
	TObjectPtr<UCameraComponent> Camera;
	FVector CameraBaseLocation = FVector::ZeroVector;
	float ShakeTimeLeft = 0.f;
	float ShakeTotalTime = 0.f;
	float ShakeAmount = 0.f;

	FDelegateHandle SpawnHandle;

	TWeakObjectPtr<UActorComponent> TraceComp;
	bool bWasWeaponActive = false;
	FVector PrevBladeStart = FVector::ZeroVector;
	FVector PrevBladeEnd = FVector::ZeroVector;
};
