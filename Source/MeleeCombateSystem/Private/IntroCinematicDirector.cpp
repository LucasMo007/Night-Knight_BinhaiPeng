#include "IntroCinematicDirector.h"
#include "IntroPromptWidget.h"
#include "Animation/AnimationAsset.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Components/InputComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

AIntroCinematicDirector::AIntroCinematicDirector()
{
	PrimaryActorTick.bCanEverTick = true;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaneMesh(TEXT("/Engine/BasicShapes/Plane.Plane"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> GroundMat(TEXT("/Game/FantasyBundle/Materials/MI_GroundStones.MI_GroundStones"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> LogsMesh(TEXT("/Game/FantasyBundle/Meshes/SM_WoodChunks01.SM_WoodChunks01"));
	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> FireSystem(TEXT("/Game/Assets/Niagara/MainMenuFire/NS_LoopFire.NS_LoopFire"));
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> KnightMesh(TEXT("/Game/ParagonGreystone/Characters/Heroes/Greystone/Meshes/Greystone.Greystone"));
	static ConstructorHelpers::FObjectFinder<UAnimationAsset> KnightIdle(TEXT("/Game/ParagonGreystone/Characters/Heroes/Greystone/Animations/Idle.Idle"));

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	// Ground the fire sits on; fades into darkness outside the firelight
	Ground = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Ground"));
	Ground->SetupAttachment(RootComponent);
	Ground->SetStaticMesh(PlaneMesh.Object);
	Ground->SetRelativeScale3D(FVector(30.f, 30.f, 1.f));
	Ground->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (GroundMat.Object)
	{
		Ground->SetMaterial(0, GroundMat.Object);
	}

	FireLogs = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FireLogs"));
	FireLogs->SetupAttachment(RootComponent);
	FireLogs->SetStaticMesh(LogsMesh.Object);
	FireLogs->SetRelativeScale3D(FVector(0.35f));
	FireLogs->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	FireFX = CreateDefaultSubobject<UNiagaraComponent>(TEXT("FireFX"));
	FireFX->SetupAttachment(RootComponent);
	FireFX->SetAsset(FireSystem.Object);
	FireFX->SetRelativeLocation(FVector(0.f, 0.f, 10.f));
	FireFX->SetRelativeScale3D(FVector(0.4f));

	FireLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("FireLight"));
	FireLight->SetupAttachment(RootComponent);
	FireLight->SetRelativeLocation(FVector(0.f, 0.f, 70.f));
	FireLight->SetIntensityUnits(ELightUnits::Lumens);
	FireLight->SetIntensity(FireLightBaseIntensity);
	FireLight->SetLightColor(FLinearColor(1.f, 0.45f, 0.12f));
	FireLight->SetAttenuationRadius(1500.f);
	FireLight->SetSourceRadius(20.f);

	// Knight beside the fire, facing it (Paragon meshes face +Y)
	Knight = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Knight"));
	Knight->SetupAttachment(RootComponent);
	Knight->SetSkeletalMesh(KnightMesh.Object);
	Knight->SetRelativeLocation(FVector(0.f, -150.f, 0.f));
	Knight->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	KnightAnimation = KnightIdle.Object;

	// Low three-quarter front angle: fire in the foreground, knight's face lit by it
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(RootComponent);
	Camera->SetRelativeLocation(FVector(380.f, 100.f, 130.f));
	Camera->SetRelativeRotation(FRotator(-5.3f, -151.1f, 0.f));
	Camera->SetFieldOfView(60.f);

	FireAudio = CreateDefaultSubobject<UAudioComponent>(TEXT("FireAudio"));
	FireAudio->SetupAttachment(RootComponent);
	FireAudio->bAutoActivate = false;

	FireSound = TSoftObjectPtr<USoundBase>(FSoftObjectPath(TEXT("/Game/Cinematics/A_Campfire.A_Campfire")));
	PromptText = FText::FromString(TEXT("Press any key"));
}

void AIntroCinematicDirector::BeginPlay()
{
	Super::BeginPlay();

	CameraStartLocation = Camera->GetRelativeLocation();

	// Fixed, slightly dark exposure + vignette so the dark stays dark
	FPostProcessSettings& PP = Camera->PostProcessSettings;
	PP.bOverride_AutoExposureMinBrightness = true;
	PP.bOverride_AutoExposureMaxBrightness = true;
	PP.AutoExposureMinBrightness = ExposureEV100;
	PP.AutoExposureMaxBrightness = ExposureEV100;
	PP.bOverride_VignetteIntensity = true;
	PP.VignetteIntensity = 0.7f;

	// Knight pose
	if (KnightAnimation)
	{
		Knight->PlayAnimation(KnightAnimation, bLoopAnimation);
		if (FreezePoseAtTime >= 0.f)
		{
			Knight->SetPosition(FreezePoseAtTime, false);
			Knight->Stop();
		}
	}

	// Fire sound fades in out of the black
	if (USoundBase* Sound = FireSound.LoadSynchronous())
	{
		FireAudio->SetSound(Sound);
		FireAudio->OnAudioFinished.AddDynamic(this, &AIntroCinematicDirector::OnFireAudioFinished);
		FireAudio->FadeIn(SoundFadeInTime, SoundVolume);
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("IntroCinematicDirector: no fire sound (import one as /Game/Cinematics/A_Campfire)."));
	}

	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		PC->SetViewTarget(this);
		PC->SetInputMode(FInputModeGameOnly());
		PC->bShowMouseCursor = false;

		// Start on a black screen
		if (PC->PlayerCameraManager)
		{
			PC->PlayerCameraManager->SetManualCameraFade(1.f, FLinearColor::Black, false);
		}

		EnableInput(PC);
		if (InputComponent)
		{
			InputComponent->BindKey(EKeys::AnyKey, IE_Pressed, this, &AIntroCinematicDirector::OnAnyKey);
		}
	}

	FTimerManager& Timers = GetWorldTimerManager();
	Timers.SetTimer(FadeInTimer, this, &AIntroCinematicDirector::StartPictureFadeIn, FMath::Max(BlackHoldTime, 0.01f), false);
	Timers.SetTimer(PromptTimer, this, &AIntroCinematicDirector::ShowPrompt, FMath::Max(PromptDelay, 0.01f), false);
	if (AutoAdvanceTime > 0.f)
	{
		Timers.SetTimer(AutoAdvanceTimer, this, &AIntroCinematicDirector::BeginLeave, AutoAdvanceTime, false);
	}
}

void AIntroCinematicDirector::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Elapsed += DeltaSeconds;

	// Firelight flicker
	const float Noise = FMath::PerlinNoise1D(Elapsed * 5.f) + 0.5f * FMath::PerlinNoise1D(Elapsed * 13.f + 7.f);
	FireLight->SetIntensity(FireLightBaseIntensity * (1.f + FireFlicker * Noise));

	// Slow dolly forward once the picture starts fading in
	const float PushT = FMath::Clamp((Elapsed - BlackHoldTime) / CameraPushDuration, 0.f, 1.f);
	const float Eased = FMath::InterpEaseInOut(0.f, 1.f, PushT, 2.f);
	const FVector Forward = Camera->GetRelativeRotation().Vector();
	Camera->SetRelativeLocation(CameraStartLocation + Forward * CameraPushDistance * Eased);
}

void AIntroCinematicDirector::StartPictureFadeIn()
{
	if (bLeaving)
	{
		return;
	}
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		if (PC->PlayerCameraManager)
		{
			PC->PlayerCameraManager->StartCameraFade(1.f, 0.f, PictureFadeInTime, FLinearColor::Black, false, false);
		}
	}
}

void AIntroCinematicDirector::ShowPrompt()
{
	if (bLeaving || PromptWidget)
	{
		return;
	}
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		PromptWidget = CreateWidget<UIntroPromptWidget>(PC, UIntroPromptWidget::StaticClass());
		if (PromptWidget)
		{
			PromptWidget->SetPromptText(PromptText);
			PromptWidget->AddToViewport();
		}
	}
}

void AIntroCinematicDirector::OnAnyKey()
{
	// Ignore keys held from launching the game
	if (Elapsed < 0.5f)
	{
		return;
	}
	BeginLeave();
}

void AIntroCinematicDirector::BeginLeave()
{
	if (bLeaving)
	{
		return;
	}
	bLeaving = true;

	GetWorldTimerManager().ClearTimer(FadeInTimer);
	GetWorldTimerManager().ClearTimer(PromptTimer);
	GetWorldTimerManager().ClearTimer(AutoAdvanceTimer);

	if (PromptWidget)
	{
		PromptWidget->RemoveFromParent();
		PromptWidget = nullptr;
	}

	if (FireAudio->IsPlaying())
	{
		FireAudio->FadeOut(FadeOutTime, 0.f);
	}

	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		if (PC->PlayerCameraManager)
		{
			const float From = PC->PlayerCameraManager->FadeAmount;
			PC->PlayerCameraManager->StartCameraFade(From, 1.f, FadeOutTime, FLinearColor::Black, false, true);
		}
	}

	GetWorldTimerManager().SetTimer(LeaveTimer, this, &AIntroCinematicDirector::OpenNextLevel, FMath::Max(FadeOutTime, 0.01f), false);
}

void AIntroCinematicDirector::OpenNextLevel()
{
	UGameplayStatics::OpenLevel(this, NextLevel);
}

void AIntroCinematicDirector::OnFireAudioFinished()
{
	// Keep the crackle looping even if the imported wave is not set to loop
	if (!bLeaving && FireAudio->Sound)
	{
		FireAudio->Play();
	}
}
