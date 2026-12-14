#include "BossPhaseComponent.h"
#include "CombatMemoryComponent.h"
#include "Animation/AnimMontage.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Animation/AnimInstance.h"
#include "Particles/ParticleSystem.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

UBossPhaseComponent::UBossPhaseComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.1f;

	static ConstructorHelpers::FObjectFinder<UAnimMontage> Swing(TEXT("/Game/Troll/Enemy/Enemy_Troll/Enemy_Troll_Poison_Animation/ExoGame_Troll_Attack_Montage.ExoGame_Troll_Attack_Montage"));
	static ConstructorHelpers::FObjectFinder<UAnimMontage> Overhead(TEXT("/Game/Troll/Enemy/Enemy_Troll/Enemy_Troll_Poison_Animation/ExoGame_Troll_Attack_Overhead_Montage.ExoGame_Troll_Attack_Overhead_Montage"));
	static ConstructorHelpers::FObjectFinder<UAnimMontage> SwingC(TEXT("/Game/Troll/Enemy/Enemy_Troll/Enemy_Troll_Poison_Animation/ExoGame_Troll_Attack_C_Montage.ExoGame_Troll_Attack_C_Montage"));
	static ConstructorHelpers::FObjectFinder<UAnimMontage> Charge(TEXT("/Game/Troll/Enemy/Enemy_Troll/Enemy_Troll_Poison_Animation/ExoGame_Troll_Attack_Charge_Montage.ExoGame_Troll_Attack_Charge_Montage"));
	static ConstructorHelpers::FObjectFinder<USoundBase> Roar(TEXT("/Game/Soundeffects/Trollcry_cue.Trollcry_cue"));
	static ConstructorHelpers::FObjectFinder<USoundBase> Stinger(TEXT("/Game/Assets/Sounds/Music/Stingers/A_Music_Stinger02_Cue.A_Music_Stinger02_Cue"));

	// Phase 1: one sweep + the overhead smash
	PhaseOneAttacks = { Swing.Object, Overhead.Object };
	// Phase 2 adds the second sweep and the charge
	PhaseTwoAttacks = { SwingC.Object, Charge.Object };
	// Point blank: only the smash reaches
	CloseAttacks = { Overhead.Object };
	PhaseTwoSound = Roar.Object;
	PhaseTwoStinger = Stinger.Object;

	static ConstructorHelpers::FObjectFinder<UParticleSystem> Blast(TEXT("/Game/MarketplaceAssets/FXVarietyPack/Particles/P_ky_ThunderBallHit.P_ky_ThunderBallHit"));
	static ConstructorHelpers::FObjectFinder<USoundBase> Slam(TEXT("/Game/Assets/Sounds/Weapons/Hammer/SC_Hammer_Impact.SC_Hammer_Impact"));
	SmashMontage = Overhead.Object;
	ShockwaveEffect = Blast.Object;
	ShockwaveSound = Slam.Object;
}

void UBossPhaseComponent::BeginPlay()
{
	Super::BeginPlay();
	SetAttackList(PhaseOneAttacks);

	// Loaded here, not in the constructor: loading a Blueprint class while the editor starts up hangs it
	if (!MinionClass)
	{
		MinionClass = LoadClass<APawn>(nullptr, TEXT("/Game/Enemy/Blueprint/BP_Skeleton.BP_Skeleton_C"));
	}

	if (const ACharacter* Boss = Cast<ACharacter>(GetOwner()))
	{
		if (UAnimInstance* Anim = Boss->GetMesh() ? Boss->GetMesh()->GetAnimInstance() : nullptr)
		{
			Anim->OnMontageStarted.AddDynamic(this, &UBossPhaseComponent::OnMontageStarted);
		}
	}
}

float UBossPhaseComponent::GetSmashImpactTime() const
{
	if (ShockwaveDelay > 0.f || !SmashMontage)
	{
		return ShockwaveDelay > 0.f ? ShockwaveDelay : 1.f;
	}
	// The middle of the damage window is when the hammer meets the ground
	for (const FAnimNotifyEvent& Notify : SmashMontage->Notifies)
	{
		if (Notify.NotifyStateClass && Notify.NotifyStateClass->GetClass()->GetName().Contains(TEXT("Trace")))
		{
			return Notify.GetTriggerTime() + Notify.GetDuration() * 0.5f;
		}
	}
	return 1.f;
}

void UBossPhaseComponent::OnMontageStarted(UAnimMontage* Montage)
{
	if (!Montage)
	{
		return;
	}
	LogAttack(Montage);
	if (Montage != SmashMontage)
	{
		return;
	}
	const ACharacter* Boss = Cast<ACharacter>(GetOwner());
	const float Rate = (Boss && Boss->GetMesh()) ? FMath::Max(0.1f, Boss->GetMesh()->GlobalAnimRateScale) : 1.f;
	GetWorld()->GetTimerManager().SetTimer(ShockwaveTimer, this, &UBossPhaseComponent::DoShockwave, GetSmashImpactTime() / Rate, false);
}

void UBossPhaseComponent::LogAttack(const UAnimMontage* Montage) const
{
	const ACharacter* Boss = Cast<ACharacter>(GetOwner());
	const ACharacter* Player = Cast<ACharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!Boss)
	{
		return;
	}

	// Health share, gap between the two bodies, and the attacks the boss could pick from right now
	double Health = 0.0, MaxHealth = 0.0;
	const bool bHasHealth = ReadNumber(HealthVariable, Health) && ReadNumber(MaxHealthVariable, MaxHealth) && MaxHealth > 0.0;
	float Gap = -1.f;
	if (Player)
	{
		const float Bodies = Boss->GetCapsuleComponent()->GetScaledCapsuleRadius() + Player->GetCapsuleComponent()->GetScaledCapsuleRadius();
		Gap = FVector::Dist2D(Player->GetActorLocation(), Boss->GetActorLocation()) - Bodies;
	}

	FString Pool;
	if (const FArrayProperty* ArrayProp = CastField<FArrayProperty>(Boss->GetClass()->FindPropertyByName(AttackListVariable)))
	{
		if (const FObjectProperty* Inner = CastField<FObjectProperty>(ArrayProp->Inner))
		{
			FScriptArrayHelper Helper(ArrayProp, ArrayProp->ContainerPtrToValuePtr<void>(Boss));
			for (int32 i = 0; i < Helper.Num(); ++i)
			{
				const UObject* Entry = Inner->GetObjectPropertyValue(Helper.GetRawPtr(i));
				Pool += (Pool.IsEmpty() ? TEXT("") : TEXT(", ")) + (Entry ? Entry->GetName() : FString(TEXT("None")));
			}
		}
	}

	const bool bCharge = Montage->GetName().Contains(TEXT("Charge"));
	const FString Line = FString::Printf(TEXT("BossAttack: %s%s | phase %d | boss HP %s | gap to player %.0f cm (close < %.0f) | t=%.1fs | could pick: %s"),
		*Montage->GetName(), bCharge ? TEXT("  <<< CHARGE") : TEXT(""), Phase,
		bHasHealth ? *FString::Printf(TEXT("%.0f%%"), 100.0 * Health / MaxHealth) : TEXT("?"),
		Gap, CloseGap, GetWorld()->GetTimeSeconds(), *Pool);
	UE_LOG(LogTemp, Display, TEXT("%s"), *Line);

	if (bShowDebug && bCharge)
	{
		UKismetSystemLibrary::PrintString(const_cast<UBossPhaseComponent*>(this), TEXT("Boss: CHARGE!"), true, false, FLinearColor(1.f, 0.3f, 0.1f), 2.f);
	}
}

void UBossPhaseComponent::DoShockwave()
{
	const AActor* Boss = GetOwner();
	const ACharacter* BossChar = Cast<ACharacter>(Boss);
	if (!Boss || !BossChar)
	{
		return;
	}

	// Ground point in front of the boss
	FVector Center = Boss->GetActorLocation() + Boss->GetActorForwardVector() * ShockwaveForwardOffset;
	Center.Z -= BossChar->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const float Radius = ShockwaveRadius * (Phase >= 2 ? PhaseTwoShockwaveScale : 1.f);

	if (ShockwaveEffect)
	{
		UGameplayStatics::SpawnEmitterAtLocation(this, ShockwaveEffect, Center, FRotator::ZeroRotator, FVector(Phase >= 2 ? 2.f : 1.5f));
	}
	if (ShockwaveSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, ShockwaveSound, Center, 1.5f);
	}

	ACharacter* Player = Cast<ACharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!Player || FVector::Dist2D(Player->GetActorLocation(), Center) > Radius)
	{
		return;
	}
	FVector Away = (Player->GetActorLocation() - Boss->GetActorLocation()).GetSafeNormal2D();
	if (Away.IsNearlyZero())
	{
		Away = Boss->GetActorForwardVector();
	}
	Player->LaunchCharacter(Away * KnockbackStrength + FVector(0.f, 0.f, KnockbackUp), true, true);
}

void UBossPhaseComponent::SpawnMinions()
{
	AActor* Boss = GetOwner();
	if (!Boss || !MinionClass || MinionCount <= 0)
	{
		return;
	}
	for (int32 i = 0; i < MinionCount; ++i)
	{
		// Spread them in a half circle behind the boss
		const float Angle = 180.f + (MinionCount == 1 ? 0.f : -60.f + 120.f * i / (MinionCount - 1));
		const FVector Dir = Boss->GetActorRotation().RotateVector(FRotator(0.f, Angle, 0.f).Vector());
		const FVector Location = Boss->GetActorLocation() + Dir * 350.f;
		const FTransform Transform(Boss->GetActorRotation(), Location);

		APawn* Minion = GetWorld()->SpawnActorDeferred<APawn>(MinionClass, Transform, nullptr, nullptr,
			ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
		if (!Minion)
		{
			continue;
		}
		Minion->AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
		Minion->FinishSpawning(Transform);
		if (!Minion->GetController())
		{
			Minion->SpawnDefaultController();
		}
		// Summoned skeletons go straight for the player and keep at it (also after a respawn)
		UCombatMemoryComponent* Memory = NewObject<UCombatMemoryComponent>(Minion, TEXT("CombatMemory"));
		Memory->bAlwaysHunt = true;
		Memory->RegisterComponent();

		// The boss's own hammer ignores its minions: add each one to the "Enemy" ignore list
		// on the boss's TraceComponent (the list is otherwise only filled once at BeginPlay)
		for (UActorComponent* Comp : Boss->GetComponents())
		{
			const FArrayProperty* ArrayProp = Comp ? CastField<FArrayProperty>(Comp->GetClass()->FindPropertyByName(TEXT("Enemy"))) : nullptr;
			const FObjectProperty* Inner = ArrayProp ? CastField<FObjectProperty>(ArrayProp->Inner) : nullptr;
			if (Inner)
			{
				FScriptArrayHelper Helper(ArrayProp, ArrayProp->ContainerPtrToValuePtr<void>(Comp));
				const int32 Index = Helper.AddValue();
				Inner->SetObjectPropertyValue(Helper.GetRawPtr(Index), Minion);
			}
		}

		if (ShockwaveEffect)
		{
			UGameplayStatics::SpawnEmitterAtLocation(this, ShockwaveEffect, Location);
		}
	}
}

bool UBossPhaseComponent::ReadNumber(FName Name, double& Out) const
{
	const AActor* Owner = GetOwner();
	const FNumericProperty* Prop = Owner ? CastField<FNumericProperty>(Owner->GetClass()->FindPropertyByName(Name)) : nullptr;
	if (!Prop)
	{
		return false;
	}
	const void* Value = Prop->ContainerPtrToValuePtr<void>(Owner);
	Out = Prop->IsFloatingPoint() ? Prop->GetFloatingPointPropertyValue(Value) : double(Prop->GetSignedIntPropertyValue(Value));
	return true;
}

void UBossPhaseComponent::SetAttackList(const TArray<TObjectPtr<UAnimMontage>>& Attacks)
{
	AActor* Owner = GetOwner();
	const FArrayProperty* ArrayProp = Owner ? CastField<FArrayProperty>(Owner->GetClass()->FindPropertyByName(AttackListVariable)) : nullptr;
	const FObjectProperty* Inner = ArrayProp ? CastField<FObjectProperty>(ArrayProp->Inner) : nullptr;
	if (!Inner)
	{
		return;
	}

	FScriptArrayHelper Helper(ArrayProp, ArrayProp->ContainerPtrToValuePtr<void>(Owner));
	Helper.EmptyValues();
	for (UAnimMontage* Montage : Attacks)
	{
		if (Montage)
		{
			const int32 Index = Helper.AddValue();
			Inner->SetObjectPropertyValue(Helper.GetRawPtr(Index), Montage);
		}
	}
	bListSet = true;
}

void UBossPhaseComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	// Phase 2 once health drops low enough
	double Health = 0.0, MaxHealth = 0.0;
	if (Phase == 1 && ReadNumber(HealthVariable, Health) && ReadNumber(MaxHealthVariable, MaxHealth)
		&& MaxHealth > 0.0 && Health > 0.0 && Health <= MaxHealth * PhaseTwoHealthFraction)
	{
		EnterPhaseTwo();
	}

	// Swap to the close attacks while the player is hugging the boss
	// Measured body to body, so a big boss does not count every melee fight as "close"
	const ACharacter* Player = Cast<ACharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	const ACharacter* Boss = Cast<ACharacter>(Owner);
	bool bClose = false;
	if (Player && Boss)
	{
		const float Bodies = Boss->GetCapsuleComponent()->GetScaledCapsuleRadius() + Player->GetCapsuleComponent()->GetScaledCapsuleRadius();
		bClose = FVector::Dist2D(Player->GetActorLocation(), Owner->GetActorLocation()) - Bodies < CloseGap;
	}
	if (bClose != bCloseSet || !bListSet)
	{
		bCloseSet = bClose;
		if (bClose)
		{
			SetAttackList(CloseAttacks);
		}
		else
		{
			TArray<TObjectPtr<UAnimMontage>> Attacks = PhaseOneAttacks;
			if (Phase >= 2)
			{
				Attacks.Append(PhaseTwoAttacks);
			}
			SetAttackList(Attacks);
		}

		if (bShowDebug)
		{
			const FString Message = bClose ? TEXT("Boss: player too close -> smash only")
				: FString::Printf(TEXT("Boss phase %d: %s"), Phase, Phase >= 2 ? TEXT("4 attacks") : TEXT("2 attacks"));
			UKismetSystemLibrary::PrintString(this, Message, true, false, FLinearColor::Yellow, 2.f);
		}
	}
}

void UBossPhaseComponent::EnterPhaseTwo()
{
	Phase = 2;

	if (ACharacter* Boss = Cast<ACharacter>(GetOwner()))
	{
		if (USkeletalMeshComponent* Mesh = Boss->GetMesh())
		{
			Mesh->GlobalAnimRateScale = PhaseTwoAnimSpeed;
		}
		if (UCharacterMovementComponent* Move = Boss->GetCharacterMovement())
		{
			Move->MaxWalkSpeed *= PhaseTwoMoveSpeedMultiplier;
		}
	}

	if (PhaseTwoSound)
	{
		// Twice, a moment apart, so the roar lasts longer
		UGameplayStatics::PlaySound2D(this, PhaseTwoSound, 1.5f, PhaseTwoSoundPitch);
		FTimerHandle Echo;
		GetWorld()->GetTimerManager().SetTimer(Echo, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			UGameplayStatics::PlaySound2D(this, PhaseTwoSound, 1.2f, PhaseTwoSoundPitch * 0.9f);
		}), 0.6f, false);
	}
	if (PhaseTwoStinger)
	{
		UGameplayStatics::PlaySound2D(this, PhaseTwoStinger);
	}
	UKismetSystemLibrary::PrintString(this, TEXT("The Troll is enraged and calls its minions!"), true, false, FLinearColor(1.f, 0.3f, 0.1f), 4.f);

	SpawnMinions();

	// Rebuild the list next tick with the new attacks
	bListSet = false;
	OnPhaseTwo();
}
