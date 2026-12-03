#include "TrapDamageComponent.h"

#include "GameFramework/Character.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"

namespace
{
	// Big trigger boxes made traps hurt from far away. Only count a pawn when its body
	// actually touches the trap's visible mesh (if the trap has one).
	bool TouchesTrapMesh(const AActor* Owner, const APawn* Pawn, float Tolerance = 5.f)
	{
		TArray<UStaticMeshComponent*> Meshes;
		Owner->GetComponents<UStaticMeshComponent>(Meshes);
		FBox PawnBox = Pawn->GetComponentsBoundingBox(false);
		if (const ACharacter* Char = Cast<ACharacter>(Pawn))
		{
			const UCapsuleComponent* Cap = Char->GetCapsuleComponent();
			const FVector Ext(Cap->GetScaledCapsuleRadius(), Cap->GetScaledCapsuleRadius(), Cap->GetScaledCapsuleHalfHeight());
			PawnBox = FBox(Char->GetActorLocation() - Ext, Char->GetActorLocation() + Ext);
		}
		bool bAnyMesh = false;
		for (const UStaticMeshComponent* Mesh : Meshes)
		{
			if (!Mesh || !Mesh->GetStaticMesh() || !Mesh->IsVisible())
			{
				continue;
			}
			// Rails / tracks / bases do not hurt, only the moving blade part
			const FString Name = Mesh->GetName();
			if (Name.Contains(TEXT("Track")) || Name.Contains(TEXT("Rail")) || Name.Contains(TEXT("Base")) || Name.Contains(TEXT("Floor")))
			{
				continue;
			}
			bAnyMesh = true;
			if (Mesh->Bounds.GetBox().ExpandBy(Tolerance).Intersect(PawnBox))
			{
				return true;
			}
		}
		return !bAnyMesh;
	}
}

UTrapDamageComponent::UTrapDamageComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.1f;
}

void UTrapDamageComponent::BeginPlay()
{
	Super::BeginPlay();
	if (AActor* Owner = GetOwner())
	{
		Owner->OnActorBeginOverlap.AddUniqueDynamic(this, &UTrapDamageComponent::OnOverlap);
		Owner->OnActorHit.AddUniqueDynamic(this, &UTrapDamageComponent::OnHit);
	}
}

void UTrapDamageComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// Keep hurting pawns that stand inside the trap
	if (AActor* Owner = GetOwner())
	{
		TArray<AActor*> Overlapping;
		Owner->GetOverlappingActors(Overlapping, APawn::StaticClass());
		for (AActor* Actor : Overlapping)
		{
			if (const APawn* P = Cast<APawn>(Actor); P && TouchesTrapMesh(Owner, P))
			{
				TryDamage(Actor);
			}
		}
	}
}

void UTrapDamageComponent::OnOverlap(AActor* OverlappedActor, AActor* OtherActor)
{
	const APawn* P = Cast<APawn>(OtherActor);
	if (P && GetOwner() && TouchesTrapMesh(GetOwner(), P))
	{
		TryDamage(OtherActor);
	}
}

void UTrapDamageComponent::OnHit(AActor* SelfActor, AActor* OtherActor, FVector NormalImpulse, const FHitResult& Hit)
{
	// Bumping into the rail / base must not hurt, only the dangerous mesh
	const APawn* P = Cast<APawn>(OtherActor);
	if (P && SelfActor && TouchesTrapMesh(SelfActor, P, 20.f))
	{
		TryDamage(OtherActor);
	}
}

void UTrapDamageComponent::TryDamage(AActor* Target)
{
	APawn* Pawn = Cast<APawn>(Target);
	AActor* Owner = GetOwner();
	if (!Pawn || !Owner || Pawn == Owner || Damage <= 0.f || !IsValid(Pawn))
	{
		return;
	}
	// Skip dead / unpossessed pawns (controller detached) to avoid BP errors after death
	if (!Pawn->GetController()) return;
	// Pawns with a "Trap Immune" component are tagged TrapImmune
	if (Pawn->ActorHasTag(TEXT("TrapImmune"))) return;
	const bool bIsPlayer = Pawn->IsPlayerControlled();
	if (!bIsPlayer && !bDamageEnemies)
	{
		return;
	}

	const float Now = GetWorld()->GetTimeSeconds();
	if (const float* Last = LastHitTime.Find(Pawn))
	{
		if (Now - *Last < DamageInterval)
		{
			return;
		}
	}
	LastHitTime.Add(Pawn, Now);

	UGameplayStatics::ApplyDamage(Pawn, Damage, nullptr, Owner, nullptr);

	if (HitSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, HitSound, Pawn->GetActorLocation());
	}
	if (Knockback > 0.f)
	{
		if (ACharacter* Character = Cast<ACharacter>(Pawn))
		{
			FVector Dir = Character->GetActorLocation() - Owner->GetActorLocation();
			Dir.Z = 0.f;
			Dir = Dir.GetSafeNormal();
			Character->LaunchCharacter(Dir * Knockback + FVector(0.f, 0.f, Knockback * 0.3f), true, true);
		}
	}
	if (bDestroyOwnerOnHit)
	{
		Owner->Destroy();
	}
}
