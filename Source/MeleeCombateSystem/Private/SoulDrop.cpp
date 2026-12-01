#include "SoulDrop.h"
#include "MeleeGameMode.h"
#include "Components/PointLightComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Pawn.h"
#include "TimerManager.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

ASoulDrop::ASoulDrop()
{
	PrimaryActorTick.bCanEverTick = false;

	Trigger = CreateDefaultSubobject<USphereComponent>(TEXT("Trigger"));
	RootComponent = Trigger;
	Trigger->SetSphereRadius(120.f);
	Trigger->SetCollisionProfileName(TEXT("Trigger"));

	// A small glowing ball so the player can find it again
	Orb = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Orb"));
	Orb->SetupAttachment(RootComponent);
	Orb->SetRelativeScale3D(FVector(0.3f));
	Orb->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Orb->SetCastShadow(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (SphereMesh.Succeeded())
	{
		Orb->SetStaticMesh(SphereMesh.Object);
	}

	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(RootComponent);
	Glow->SetLightColor(FLinearColor(0.2f, 0.9f, 1.f));
	Glow->SetIntensity(6000.f);
	Glow->SetAttenuationRadius(500.f);
	Glow->SetCastShadows(false);

	static ConstructorHelpers::FObjectFinder<USoundBase> Heal(TEXT("/Game/Assets/Sounds/Character/SC_Character_Heal.SC_Character_Heal"));
	static ConstructorHelpers::FObjectFinder<USoundBase> Hover(TEXT("/Game/Assets/Sounds/UI/A_UI_Hover.A_UI_Hover"));
	PickupSound = Heal.Object;
	DecaySound = Hover.Object;
}

void ASoulDrop::BeginPlay()
{
	Super::BeginPlay();
	Trigger->OnComponentBeginOverlap.AddDynamic(this, &ASoulDrop::OnTriggerBegin);
}

void ASoulDrop::SetSouls(int32 Amount)
{
	Souls = Amount;
	StartSouls = Amount;
	StartGlowIntensity = Glow->Intensity;

	GetWorldTimerManager().SetTimer(DecayTimer, this, &ASoulDrop::Decay, DecayInterval, true);
}

void ASoulDrop::Decay()
{
	const int32 Loss = FMath::Max(1, FMath::RoundToInt(StartSouls * DecayFraction));
	Souls = FMath::Max(0, Souls - Loss);
	OnDecayed(Souls);

	// Warn the player nearby that the souls are slipping away
	if (DecaySound)
	{
		if (const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0))
		{
			const float Distance = FVector::Dist(Player->GetActorLocation(), GetActorLocation());
			if (Distance <= DecayHearingRange)
			{
				const float Volume = FMath::GetMappedRangeValueClamped(FVector2D(0.f, DecayHearingRange), FVector2D(1.f, 0.2f), Distance);
				UGameplayStatics::PlaySound2D(this, DecaySound, Volume);
			}
		}
	}

	if (Souls <= 0)
	{
		Destroy();
		return;
	}

	// The orb dims and shrinks as the souls fade
	const float Left = StartSouls > 0 ? float(Souls) / float(StartSouls) : 0.f;
	Glow->SetIntensity(StartGlowIntensity * Left);
	Orb->SetRelativeScale3D(FVector(FMath::Lerp(0.1f, 0.3f, Left)));
}

void ASoulDrop::OnTriggerBegin(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	APawn* Player = Cast<APawn>(OtherActor);
	if (!Player || !Player->IsPlayerControlled() || Souls <= 0)
	{
		return;
	}

	if (AMeleeGameMode* GameMode = GetWorld()->GetAuthGameMode<AMeleeGameMode>())
	{
		GameMode->OnSoulDropCollected(this);
	}
	if (PickupSound)
	{
		UGameplayStatics::PlaySound2D(this, PickupSound);
	}
	GetWorldTimerManager().ClearTimer(DecayTimer);
	Destroy();
}
