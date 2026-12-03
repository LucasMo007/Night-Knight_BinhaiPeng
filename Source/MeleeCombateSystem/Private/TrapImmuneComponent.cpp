#include "TrapImmuneComponent.h"

#include "TrapDamageComponent.h"
#include "Components/PrimitiveComponent.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Pawn.h"

const FName UTrapImmuneComponent::ImmuneTag(TEXT("TrapImmune"));

UTrapImmuneComponent::UTrapImmuneComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	// Run after the character moved this frame, so a launch a trap just queued can be cancelled
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

void UTrapImmuneComponent::OnRegister()
{
	Super::OnRegister();
	if (AActor* Owner = GetOwner())
	{
		Owner->Tags.AddUnique(ImmuneTag);
	}
}

void UTrapImmuneComponent::BeginPlay()
{
	Super::BeginPlay();
	bOwnerCouldBeDamaged = GetOwner()->CanBeDamaged();
	FindTraps();
	UE_LOG(LogTemp, Display, TEXT("TrapImmune: %s watches %d trap parts"), *GetOwner()->GetName(), TrapParts.Num());
	if (const ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		AddTickPrerequisiteComponent(Character->GetCharacterMovement());
	}
	// Protect right away in case the pawn starts inside a trap
	SetProtected(IsNearTrap());
}

void UTrapImmuneComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	SetProtected(false);
	Super::EndPlay(EndPlayReason);
}

void UTrapImmuneComponent::FindTraps()
{
	TrapParts.Reset();
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		AActor* Actor = *It;
		if (Actor == GetOwner() || Actor->IsA<APawn>())
		{
			continue;
		}
		const bool bIsTrap = Actor->FindComponentByClass<UTrapDamageComponent>() != nullptr
			|| Actor->GetClass()->GetName().Contains(TEXT("trap"));
		if (!bIsTrap)
		{
			continue;
		}
		TArray<UPrimitiveComponent*> Parts;
		Actor->GetComponents<UPrimitiveComponent>(Parts);
		for (UPrimitiveComponent* Part : Parts)
		{
			// Only the parts that can touch a pawn (skip big "player is near" trigger spheres)
			if (Part && Part->IsCollisionEnabled() && Part->GetCollisionResponseToChannel(ECC_Pawn) != ECR_Ignore)
			{
				TrapParts.Add(Part);
			}
		}
	}
}

bool UTrapImmuneComponent::IsNearTrap() const
{
	// Use only the body (capsule), not sensing spheres / widgets that make the actor look huge
	const USceneComponent* Root = GetOwner()->GetRootComponent();
	const UPrimitiveComponent* Body = Cast<UPrimitiveComponent>(Root);
	const FBox Mine = (Body ? Body->Bounds.GetBox() : FBox(GetOwner()->GetActorLocation(), GetOwner()->GetActorLocation()))
		.ExpandBy(SafetyMargin);
	for (const TWeakObjectPtr<UPrimitiveComponent>& Part : TrapParts)
	{
		if (Part.IsValid() && Part->Bounds.GetBox().Intersect(Mine))
		{
			return true;
		}
	}
	return false;
}

void UTrapImmuneComponent::SetProtected(bool bProtect)
{
	AActor* Owner = GetOwner();
	if (!Owner || bProtect == bProtected)
	{
		return;
	}
	bProtected = bProtect;
	// Apply Damage does nothing to an actor that cannot be damaged
	Owner->SetCanBeDamaged(bProtect ? false : bOwnerCouldBeDamaged);
	UE_LOG(LogTemp, Display, TEXT("TrapImmune: %s %s"), *Owner->GetName(), bProtect ? TEXT("is in a trap - trap damage blocked") : TEXT("left the trap"));
}

void UTrapImmuneComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const bool bNear = IsNearTrap();
	SetProtected(bNear);

	if (bNear && bCancelTrapLaunch)
	{
		if (ACharacter* Character = Cast<ACharacter>(GetOwner()))
		{
			Character->GetCharacterMovement()->PendingLaunchVelocity = FVector::ZeroVector;
		}
	}
}
