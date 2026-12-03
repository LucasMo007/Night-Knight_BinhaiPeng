#include "AssassinComponent.h"
#include "AIController.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

UAssassinComponent::UAssassinComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.1f;

	static ConstructorHelpers::FObjectFinder<USoundBase> Shriek(TEXT("/Game/Assets/Sounds/Creatures/Guardian/SC_Guardian_Roar.SC_Guardian_Roar"));
	static ConstructorHelpers::FObjectFinder<USoundBase> Whoosh(TEXT("/Game/Assets/Sounds/Abilities/SC_Ability_MeteorWhoosh.SC_Ability_MeteorWhoosh"));
	ScareSound = Shriek.Object;
	DashSound = Whoosh.Object;
}

void UAssassinComponent::BeginPlay()
{
	Super::BeginPlay();

	if (const ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		NormalSpeed = Character->GetCharacterMovement()->MaxWalkSpeed;
	}
	GetOwner()->OnTakeAnyDamage.AddUniqueDynamic(this, &UAssassinComponent::OnOwnerDamaged);

	// The sword is spawned by the Blueprint a moment after the skeleton; boost it once it exists
	GetWorld()->GetTimerManager().SetTimer(DamageTimer, this, &UAssassinComponent::BoostDamage, 0.5f, false);
}

void UAssassinComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (bAmbushed)
	{
		return;
	}

	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (Player && FVector::Dist(Player->GetActorLocation(), GetOwner()->GetActorLocation()) <= TriggerRadius
		&& (!bRequireLineOfSight || CanSeePlayer(Player)))
	{
		Ambush();
		return;
	}

	KeepLurking();
}

void UAssassinComponent::KeepLurking()
{
	// Stay put even if pawn sensing already spotted the player from far away
	const APawn* Pawn = Cast<APawn>(GetOwner());
	AAIController* AI = Pawn ? Cast<AAIController>(Pawn->GetController()) : nullptr;
	if (!AI)
	{
		return;
	}
	if (UBlackboardComponent* BB = AI->GetBlackboardComponent())
	{
		if (BB->GetValueAsEnum(BehaviourKey) != IdleValue)
		{
			BB->SetValueAsEnum(BehaviourKey, IdleValue);
			AI->StopMovement();
		}
	}
}

bool UAssassinComponent::CanSeePlayer(const APawn* Player) const
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	if (!Pawn)
	{
		return false;
	}
	FCollisionQueryParams Params(SCENE_QUERY_STAT(AssassinSight), false, Pawn);
	Params.AddIgnoredActor(Player);
	const FVector From = Pawn->GetPawnViewLocation();
	const FVector To = Player->GetPawnViewLocation();
	return !GetWorld()->LineTraceTestByChannel(From, To, ECC_Visibility, Params);
}

void UAssassinComponent::OnOwnerDamaged(AActor* DamagedActor, float Damage, const UDamageType* DamageType, AController* InstigatedBy, AActor* DamageCauser)
{
	// Hit before it sprang: it springs now
	if (!bAmbushed)
	{
		Ambush();
	}
}

void UAssassinComponent::Ambush()
{
	if (bAmbushed)
	{
		return;
	}
	bAmbushed = true;

	APawn* Pawn = Cast<APawn>(GetOwner());
	APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Pawn)
	{
		return;
	}
	BoostDamage();

	// Make sure the skeleton knows who to attack
	if (Player)
	{
		if (const FObjectPropertyBase* RefProp = CastField<FObjectPropertyBase>(Pawn->GetClass()->FindPropertyByName(PlayerRefVariable)))
		{
			if (Player->IsA(RefProp->PropertyClass))
			{
				RefProp->SetObjectPropertyValue_InContainer(Pawn, Player);
			}
		}
	}
	SetBehaviour(CombatValue);

	if (ACharacter* Character = Cast<ACharacter>(Pawn))
	{
		UCharacterMovementComponent* Move = Character->GetCharacterMovement();
		Move->MaxWalkSpeed = SprintSpeed;
		Move->MaxAcceleration = FMath::Max(Move->MaxAcceleration, 6000.f);
	}
	if (AAIController* AI = Cast<AAIController>(Pawn->GetController()))
	{
		if (Player)
		{
			AI->MoveToActor(Player, 60.f);
		}
	}

	if (ScareSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, ScareSound, Pawn->GetActorLocation(), ScareVolume, ScarePitch);
	}
	if (DashSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, DashSound, Pawn->GetActorLocation(), 1.2f);
	}
	UE_LOG(LogTemp, Display, TEXT("Assassin: %s ambushes the player (sprint %.0f for %.1fs, damage x%.1f)"),
		*Pawn->GetName(), SprintSpeed, SprintDuration, DamageMultiplier);

	GetWorld()->GetTimerManager().SetTimer(SprintTimer, this, &UAssassinComponent::EndSprint, SprintDuration, false);
}

void UAssassinComponent::EndSprint()
{
	if (ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		if (NormalSpeed > 0.f)
		{
			Character->GetCharacterMovement()->MaxWalkSpeed = NormalSpeed * ChaseSpeedMultiplier;
		}
	}
}

void UAssassinComponent::SetBehaviour(uint8 Value) const
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	AAIController* AI = Pawn ? Cast<AAIController>(Pawn->GetController()) : nullptr;
	if (UBlackboardComponent* BB = AI ? AI->GetBlackboardComponent() : nullptr)
	{
		BB->SetValueAsEnum(BehaviourKey, Value);
	}
}

void UAssassinComponent::BoostDamage()
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	// The sword actor(s) the skeleton holds: referenced by a variable or attached to it
	TArray<AActor*> Candidates;
	Owner->GetAttachedActors(Candidates, true, true);
	for (TFieldIterator<FObjectPropertyBase> It(Owner->GetClass()); It; ++It)
	{
		if (AActor* Actor = Cast<AActor>(It->GetObjectPropertyValue_InContainer(Owner)))
		{
			if (!Actor->IsA<APawn>() && !Actor->IsA<AController>())
			{
				Candidates.AddUnique(Actor);
			}
		}
	}
	for (AActor* Actor : Candidates)
	{
		BoostDamageOn(Actor);
	}
	// Components that keep their own copy of the damage (e.g. the trace component)
	TArray<UActorComponent*> Components;
	Owner->GetComponents(Components);
	for (UActorComponent* Component : Components)
	{
		if (Component != this)
		{
			BoostDamageOn(Component);
		}
	}
}

void UAssassinComponent::BoostDamageOn(UObject* Object)
{
	if (!Object || BoostedObjects.Contains(Object))
	{
		return;
	}
	const FNumericProperty* Prop = CastField<FNumericProperty>(Object->GetClass()->FindPropertyByName(SwordDamageVariable));
	if (!Prop)
	{
		return;
	}
	void* Value = Prop->ContainerPtrToValuePtr<void>(Object);
	if (Prop->IsFloatingPoint())
	{
		Prop->SetFloatingPointPropertyValue(Value, Prop->GetFloatingPointPropertyValue(Value) * DamageMultiplier);
	}
	else
	{
		Prop->SetIntPropertyValue(Value, int64(FMath::RoundToInt(double(Prop->GetSignedIntPropertyValue(Value)) * DamageMultiplier)));
	}
	BoostedObjects.Add(Object);
	UE_LOG(LogTemp, Display, TEXT("Assassin: %s %s damage x%.1f on %s"), *GetOwner()->GetName(), *SwordDamageVariable.ToString(), DamageMultiplier, *Object->GetName());
}
