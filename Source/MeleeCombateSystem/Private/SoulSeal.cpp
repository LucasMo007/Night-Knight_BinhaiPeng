#include "SoulSeal.h"
#include "MeleeGameMode.h"
#include "Components/PointLightComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Pawn.h"
#include "Kismet/KismetSystemLibrary.h"
#include "UObject/ConstructorHelpers.h"

ASoulSeal::ASoulSeal()
{
	PrimaryActorTick.bCanEverTick = false;

	Trigger = CreateDefaultSubobject<USphereComponent>(TEXT("Trigger"));
	RootComponent = Trigger;
	Trigger->SetSphereRadius(200.f);
	Trigger->SetCollisionProfileName(TEXT("Trigger"));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));

	// Placeholder altar: a short pillar
	Altar = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Altar"));
	Altar->SetupAttachment(RootComponent);
	Altar->SetRelativeLocation(FVector(0.f, 0.f, -50.f));
	Altar->SetRelativeScale3D(FVector(0.8f, 0.8f, 1.f));
	if (CylinderMesh.Succeeded())
	{
		Altar->SetStaticMesh(CylinderMesh.Object);
	}

	// Placeholder wall in front of the altar, 4m wide and 4m high
	Barrier = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Barrier"));
	Barrier->SetupAttachment(RootComponent);
	Barrier->SetRelativeLocation(FVector(300.f, 0.f, 100.f));
	Barrier->SetRelativeScale3D(FVector(0.5f, 4.f, 4.f));
	Barrier->SetCollisionProfileName(TEXT("BlockAll"));
	if (CubeMesh.Succeeded())
	{
		Barrier->SetStaticMesh(CubeMesh.Object);
	}

	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(RootComponent);
	Glow->SetRelativeLocation(FVector(0.f, 0.f, 80.f));
	Glow->SetLightColor(FLinearColor(0.2f, 0.9f, 1.f));
	Glow->SetIntensity(500.f);
	Glow->SetAttenuationRadius(600.f);
	Glow->SetCastShadows(false);
}

void ASoulSeal::BeginPlay()
{
	Super::BeginPlay();
	Trigger->OnComponentBeginOverlap.AddDynamic(this, &ASoulSeal::OnTriggerBegin);

	if (AMeleeGameMode* GameMode = GetWorld()->GetAuthGameMode<AMeleeGameMode>())
	{
		UpdateGlow(GameMode->GetSealedSouls(), GameMode->GetSoulsToOpenSeal());
		if (GameMode->IsSealOpen())
		{
			Open();
		}
	}
}

void ASoulSeal::OnTriggerBegin(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	APawn* Player = Cast<APawn>(OtherActor);
	if (bOpen || !Player || !Player->IsPlayerControlled())
	{
		return;
	}

	AMeleeGameMode* GameMode = GetWorld()->GetAuthGameMode<AMeleeGameMode>();
	if (!GameMode)
	{
		return;
	}

	const int32 Offered = GameMode->DepositSouls();
	const int32 Total = GameMode->GetSealedSouls();
	const int32 Needed = GameMode->GetSoulsToOpenSeal();

	if (Offered > 0)
	{
		UpdateGlow(Total, Needed);
		OnSoulsOffered(Offered, Total, Needed);
	}

	if (GameMode->IsSealOpen())
	{
		UKismetSystemLibrary::PrintString(this, TEXT("The seal is broken. The way is open."), true, false, FLinearColor(0.2f, 0.9f, 1.f), 4.f);
		Open();
	}
	else
	{
		const FString Message = Offered > 0
			? FString::Printf(TEXT("Offered %d souls. Seal: %d / %d"), Offered, Total, Needed)
			: FString::Printf(TEXT("The seal needs souls. Seal: %d / %d"), Total, Needed);
		UKismetSystemLibrary::PrintString(this, Message, true, false, FLinearColor(0.2f, 0.9f, 1.f), 3.f);
	}
}

void ASoulSeal::Open()
{
	if (bOpen)
	{
		return;
	}
	bOpen = true;

	Barrier->SetVisibility(false);
	Barrier->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	OnSealOpened();
}

void ASoulSeal::UpdateGlow(int32 Total, int32 Needed)
{
	// Brighter the closer it is to opening
	const float Progress = Needed > 0 ? FMath::Clamp(float(Total) / float(Needed), 0.f, 1.f) : 1.f;
	Glow->SetIntensity(FMath::Lerp(500.f, 20000.f, Progress));
}
