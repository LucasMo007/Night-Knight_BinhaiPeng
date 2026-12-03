#include "CombatMemoryComponent.h"

#include "AIController.h"
#include "Animation/AnimInstance.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BrainComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"

UCombatMemoryComponent::UCombatMemoryComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.1f;
}

void UCombatMemoryComponent::BeginPlay()
{
	Super::BeginPlay();
}

bool UCombatMemoryComponent::IsDead(const AActor* Actor)
{
	if (!IsValid(Actor))
	{
		return true;
	}
	// Health variable of the Blueprint (BP_Skeleton's is called "Health " with a space)
	for (TFieldIterator<FNumericProperty> It(Actor->GetClass()); It; ++It)
	{
		if (It->GetName().TrimStartAndEnd() == TEXT("Health"))
		{
			const void* Value = It->ContainerPtrToValuePtr<void>(Actor);
			const double Health = It->IsFloatingPoint() ? It->GetFloatingPointPropertyValue(Value) : double(It->GetSignedIntPropertyValue(Value));
			return Health <= 0.0;
		}
	}
	return false;
}

bool UCombatMemoryComponent::HasLineOfSight(const APawn* Player) const
{
	// Any direction counts (it may be facing away), but not through walls
	const AActor* Owner = GetOwner();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(CombatMemory), false, Owner);
	Params.AddIgnoredActor(Player);
	TArray<AActor*> Attached;
	Owner->GetAttachedActors(Attached, true, true);
	Params.AddIgnoredActors(Attached);
	return !GetWorld()->LineTraceTestByChannel(Owner->GetActorLocation(), Player->GetActorLocation(), ECC_Visibility, Params);
}

void UCombatMemoryComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	APawn* Pawn = Cast<APawn>(GetOwner());
	if (!Pawn || IsDead(Pawn))
	{
		SetComponentTickEnabled(false);
		return;
	}
	AAIController* AI = Cast<AAIController>(Pawn->GetController());
	UBlackboardComponent* BB = AI ? AI->GetBlackboardComponent() : nullptr;
	APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!BB || !Player || IsDead(Player))
	{
		// Player dead: wait for the respawned body (hunters keep hunting it)
		bEngaged = bAlwaysHunt;
		StuckFor = 0.f;
		return;
	}

	const float Now = GetWorld()->GetTimeSeconds();
	const uint8 State = BB->GetValueAsEnum(BehaviourKey);
	const float Dist = FVector::Dist(Pawn->GetActorLocation(), Player->GetActorLocation());

	if ((State == CombatValue || bAlwaysHunt) && !bEngaged)
	{
		bEngaged = true;
		LastSeenTime = Now;
	}
	if (!bEngaged)
	{
		return;
	}

	// After the player respawns, PlayerRef still points at the old (destroyed) body
	if (const FObjectPropertyBase* RefProp = CastField<FObjectPropertyBase>(Pawn->GetClass()->FindPropertyByName(PlayerRefVariable)))
	{
		if (RefProp->GetObjectPropertyValue_InContainer(Pawn) != Player && Player->IsA(RefProp->PropertyClass))
		{
			RefProp->SetObjectPropertyValue_InContainer(Pawn, Player);
		}
	}

	const bool bSees = bAlwaysHunt || (Dist <= LeashRange && HasLineOfSight(Player));
	if (bSees)
	{
		LastSeenTime = Now;
	}

	// The player really got away: let the skeleton go back to its normal behaviour
	if (!bAlwaysHunt && (Dist > LeashRange || Now - LastSeenTime > MemoryTime))
	{
		bEngaged = false;
		StuckFor = 0.f;
		UE_LOG(LogTemp, Display, TEXT("CombatMemory: %s lost the player (%.0f cm away)"), *Pawn->GetName(), Dist);
		return;
	}

	// It turned away or the player stepped out of its small sphere, and it dropped out of the fight
	if (State != CombatValue && State != DamagedValue)
	{
		if (const FObjectPropertyBase* RefProp = CastField<FObjectPropertyBase>(Pawn->GetClass()->FindPropertyByName(PlayerRefVariable)))
		{
			if (Player->IsA(RefProp->PropertyClass))
			{
				RefProp->SetObjectPropertyValue_InContainer(Pawn, Player);
			}
		}
		BB->SetValueAsEnum(BehaviourKey, CombatValue);
		StuckFor = 0.f;
		UE_LOG(LogTemp, Display, TEXT("CombatMemory: %s keeps chasing the player (%.0f cm away)"), *Pawn->GetName(), Dist);
		return;
	}

	// In Combat but standing still, not swinging, and the player is out of reach: the attack task stalled
	const ACharacter* Character = Cast<ACharacter>(Pawn);
	const UAnimInstance* Anim = Character && Character->GetMesh() ? Character->GetMesh()->GetAnimInstance() : nullptr;
	const bool bSwinging = Anim && Anim->IsAnyMontagePlaying();
	const bool bStill = Pawn->GetVelocity().Size2D() < 10.f;
	const bool bOutOfReach = FVector::Dist2D(Pawn->GetActorLocation(), Player->GetActorLocation()) > AttackReach;

	if (State == CombatValue && bStill && !bSwinging && bOutOfReach)
	{
		StuckFor += DeltaTime;
		if (StuckFor >= StuckTime)
		{
			StuckFor = 0.f;
			if (UBrainComponent* Brain = AI->GetBrainComponent())
			{
				Brain->RestartLogic();
				UE_LOG(LogTemp, Display, TEXT("CombatMemory: %s was standing still in combat - restarting its attack"), *Pawn->GetName());
			}
		}
	}
	else
	{
		StuckFor = 0.f;
	}
}
