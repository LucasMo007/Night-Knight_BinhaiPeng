#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "IntroCinematicDirector.generated.h"

class UAnimationAsset;
class UAudioComponent;
class UCameraComponent;
class UIntroPromptWidget;
class UNiagaraComponent;
class UPointLightComponent;
class USkeletalMeshComponent;
class USoundBase;
class UStaticMeshComponent;

// Self-contained intro shot: a knight resting by a campfire in the dark.
// Black screen -> fire sound fades in -> picture fades in -> slow camera push-in ->
// "Press any key" -> any key (or the timer) fades out and opens the main menu.
// Drop one into an "Intro_" level; move the Knight / Camera components in the viewport to frame the shot.
UCLASS()
class MELEECOMBATESYSTEM_API AIntroCinematicDirector : public AActor
{
	GENERATED_BODY()

public:
	AIntroCinematicDirector();

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

	// --- Scene ---------------------------------------------------------------

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Intro|Scene")
	TObjectPtr<UStaticMeshComponent> Ground;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Intro|Scene")
	TObjectPtr<UStaticMeshComponent> FireLogs;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Intro|Scene")
	TObjectPtr<UNiagaraComponent> FireFX;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Intro|Scene")
	TObjectPtr<UPointLightComponent> FireLight;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Intro|Scene")
	TObjectPtr<USkeletalMeshComponent> Knight;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Intro|Scene")
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Intro|Scene")
	TObjectPtr<UAudioComponent> FireAudio;

	// --- Knight pose ---------------------------------------------------------

	// Animation the knight plays (try Idle, Recall, Stun_Idle)
	UPROPERTY(EditAnywhere, Category = "Intro|Knight")
	TObjectPtr<UAnimationAsset> KnightAnimation;

	UPROPERTY(EditAnywhere, Category = "Intro|Knight")
	bool bLoopAnimation = true;

	// >= 0: freeze the animation on this time (seconds) instead of playing it
	UPROPERTY(EditAnywhere, Category = "Intro|Knight")
	float FreezePoseAtTime = -1.f;

	// --- Sound ---------------------------------------------------------------

	// Campfire crackle loop. Import a sound as Content/Cinematics/A_Campfire and it is picked up automatically.
	UPROPERTY(EditAnywhere, Category = "Intro|Sound")
	TSoftObjectPtr<USoundBase> FireSound;

	UPROPERTY(EditAnywhere, Category = "Intro|Sound", meta = (ClampMin = "0"))
	float SoundFadeInTime = 3.f;

	UPROPERTY(EditAnywhere, Category = "Intro|Sound", meta = (ClampMin = "0"))
	float SoundVolume = 1.f;

	// --- Timing --------------------------------------------------------------

	// Seconds of pure black (only the fire sound) before the picture fades in
	UPROPERTY(EditAnywhere, Category = "Intro|Timing", meta = (ClampMin = "0"))
	float BlackHoldTime = 2.f;

	UPROPERTY(EditAnywhere, Category = "Intro|Timing", meta = (ClampMin = "0"))
	float PictureFadeInTime = 3.f;

	// How far (cm) the camera dollies forward, and over how many seconds
	UPROPERTY(EditAnywhere, Category = "Intro|Timing")
	float CameraPushDistance = 150.f;

	UPROPERTY(EditAnywhere, Category = "Intro|Timing", meta = (ClampMin = "0.1"))
	float CameraPushDuration = 12.f;

	// When "Press any key" appears (seconds from start)
	UPROPERTY(EditAnywhere, Category = "Intro|Timing", meta = (ClampMin = "0"))
	float PromptDelay = 5.f;

	// Go to the menu automatically after this many seconds (0 = wait for a key forever)
	UPROPERTY(EditAnywhere, Category = "Intro|Timing", meta = (ClampMin = "0"))
	float AutoAdvanceTime = 0.f;

	UPROPERTY(EditAnywhere, Category = "Intro|Timing", meta = (ClampMin = "0"))
	float FadeOutTime = 1.f;

	// --- Look ----------------------------------------------------------------

	// Fixed exposure (EV100). Lower = brighter picture.
	UPROPERTY(EditAnywhere, Category = "Intro|Look")
	float ExposureEV100 = 4.5f;

	UPROPERTY(EditAnywhere, Category = "Intro|Look")
	float FireLightBaseIntensity = 4000.f;

	// 0 = steady light, 0.3 = strong flicker
	UPROPERTY(EditAnywhere, Category = "Intro|Look", meta = (ClampMin = "0", ClampMax = "1"))
	float FireFlicker = 0.18f;

	// --- Flow ----------------------------------------------------------------

	UPROPERTY(EditAnywhere, Category = "Intro|Flow")
	FName NextLevel = TEXT("/Game/UI/Mainmenu");

	UPROPERTY(EditAnywhere, Category = "Intro|Flow")
	FText PromptText;

private:
	void StartPictureFadeIn();
	void ShowPrompt();
	void OnAnyKey();
	void BeginLeave();
	void OpenNextLevel();

	UFUNCTION()
	void OnFireAudioFinished();

	UPROPERTY()
	TObjectPtr<UIntroPromptWidget> PromptWidget;

	FVector CameraStartLocation = FVector::ZeroVector;
	float Elapsed = 0.f;
	bool bLeaving = false;

	FTimerHandle FadeInTimer;
	FTimerHandle PromptTimer;
	FTimerHandle AutoAdvanceTimer;
	FTimerHandle LeaveTimer;
};
