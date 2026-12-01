#include "CombatFeelComponent.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "EngineUtils.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "TimerManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/LocalLightComponent.h"
#include "GameFramework/DamageType.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "UObject/UnrealType.h"
#include "UObject/UObjectGlobals.h"
#include "Misc/App.h"
#include "HAL/IConsoleManager.h"

namespace
{
	// Enemies already damaged by the player during the current swing (per component)
	TMap<TWeakObjectPtr<const UObject>, TSet<TWeakObjectPtr<AActor>>> GSwingVictims;

	// Hitch finder: remembers what happened recently so a slow frame can be explained in the log
	struct FRecentEvent { double Time; FString What; };
	TArray<FRecentEvent> GRecentEvents;
	bool GGCHooked = false;
	void NoteEvent(const FString& What)
	{
		const double Now = FPlatformTime::Seconds();
		GRecentEvents.Add({ Now, What });
		GRecentEvents.RemoveAll([Now](const FRecentEvent& E) { return Now - E.Time > 1.0; });
	}

	bool ReadBool(UObject* Obj, FName Name, bool& Out)
	{
		if (const FBoolProperty* P = Obj ? FindFProperty<FBoolProperty>(Obj->GetClass(), Name) : nullptr)
		{
			Out = P->GetPropertyValue_InContainer(Obj);
			return true;
		}
		return false;
	}

	float ReadNumber(UObject* Obj, FName Name, float Default)
	{
		if (!Obj)
		{
			return Default;
		}
		if (const FDoubleProperty* D = FindFProperty<FDoubleProperty>(Obj->GetClass(), Name))
		{
			return (float)D->GetPropertyValue_InContainer(Obj);
		}
		if (const FFloatProperty* F = FindFProperty<FFloatProperty>(Obj->GetClass(), Name))
		{
			return F->GetPropertyValue_InContainer(Obj);
		}
		return Default;
	}

	UObject* ReadObject(UObject* Obj, FName Name)
	{
		if (const FObjectPropertyBase* P = Obj ? FindFProperty<FObjectPropertyBase>(Obj->GetClass(), Name) : nullptr)
		{
			return P->GetObjectPropertyValue_InContainer(Obj);
		}
		return nullptr;
	}
}

UCombatFeelComponent::UCombatFeelComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;

}

void UCombatFeelComponent::BeginPlay()
{
	Super::BeginPlay();

	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	// Loaded here (not in the constructor) so the editor start-up never has to load them
	if (!AttackAction)
	{
		AttackAction = LoadObject<UInputAction>(nullptr, TEXT("/Game/ThirdPerson/Input/Actions/IA_Attack.IA_Attack"));
	}
	if (!DodgeAction)
	{
		DodgeAction = LoadObject<UInputAction>(nullptr, TEXT("/Game/ThirdPerson/Input/Actions/IA_DodgeRoll.IA_DodgeRoll"));
	}

	Camera = Owner->FindComponentByClass<UCameraComponent>();
	if (Camera)
	{
		CameraBaseLocation = Camera->GetRelativeLocation();
	}

	if (const ACharacter* Character = Cast<ACharacter>(Owner))
	{
		if (UAnimInstance* Anim = Character->GetMesh() ? Character->GetMesh()->GetAnimInstance() : nullptr)
		{
			Anim->OnMontageStarted.AddUniqueDynamic(this, &UCombatFeelComponent::OnMontageStarted);
		}
	}

	Owner->OnTakeAnyDamage.AddUniqueDynamic(this, &UCombatFeelComponent::OnOwnerDamaged);

	// Listen for damage on every other actor, including ones spawned later (boss minions)
	for (TActorIterator<APawn> It(GetWorld()); It; ++It)
	{
		WatchActor(*It);
	}
	SpawnHandle = GetWorld()->AddOnActorSpawnedHandler(FOnActorSpawned::FDelegate::CreateUObject(this, &UCombatFeelComponent::OnActorSpawned));

	TryBindInput();

	if (!GGCHooked)
	{
		GGCHooked = true;
		FCoreUObjectDelegates::GetPreGarbageCollectDelegate().AddLambda([]() { NoteEvent(TEXT("garbage collection")); });
	}

	// Performance: the 17 point/spot lights casting dynamic shadows cost ~40 ms per frame on the
	// render thread. Keep the sun's shadows, turn off shadows from the small local lights.
	int32 LightsChanged = 0;
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		TArray<ULocalLightComponent*> Lights;
		It->GetComponents<ULocalLightComponent>(Lights);
		for (ULocalLightComponent* Light : Lights)
		{
			if (Light && Light->CastShadows)
			{
				Light->SetCastShadows(false);
				++LightsChanged;
			}
		}
	}
	UE_LOG(LogTemp, Log, TEXT("CombatFeel: turned off shadows on %d point/spot lights"), LightsChanged);

	// Cheaper GPU settings that look almost the same in this level:
	// volumetric clouds off (~4 ms) and TAA instead of TSR (~4 ms)
	auto SetCVar = [](const TCHAR* Name, int32 Value)
	{
		if (IConsoleVariable* CVar = IConsoleManager::Get().FindConsoleVariable(Name))
		{
			CVar->Set(Value, ECVF_SetByCode);
		}
	};
	SetCVar(TEXT("r.VolumetricCloud"), 0);
	SetCVar(TEXT("r.AntiAliasingMethod"), 2);
}

void UCombatFeelComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->RemoveOnActorSpawnedHandler(SpawnHandle);
		World->GetTimerManager().ClearTimer(HitStopTimer);
	}
	EndHitStop();
	GSwingVictims.Remove(this);
	Super::EndPlay(EndPlayReason);
}

void UCombatFeelComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// Log frames slower than 50 ms together with what happened just before them
	{
		const float RealDelta = FApp::GetDeltaTime();
		if (RealDelta > 0.05f && GetWorld()->GetTimeSeconds() > 2.0)
		{
			FString Context;
			const double Now = FPlatformTime::Seconds();
			for (const FRecentEvent& E : GRecentEvents)
			{
				if (Now - E.Time < 0.5)
				{
					Context += TEXT(" | ") + E.What;
				}
			}
			UE_LOG(LogTemp, Warning, TEXT("Hitch: %.0f ms at t=%.1f%s"), RealDelta * 1000.f, GetWorld()->GetTimeSeconds(), *Context);
		}
	}

	if (!bInputBound)
	{
		TryBindInput();
	}
	UpdateBuffer();
	UpdateSwordAssist();
	// Use world time so the shake keeps going during hit-stop
	UpdateShake(GetWorld()->GetDeltaSeconds());
}

// ---------------- Input buffer ----------------

void UCombatFeelComponent::TryBindInput()
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	UEnhancedInputComponent* Input = Pawn ? Cast<UEnhancedInputComponent>(Pawn->InputComponent) : nullptr;
	if (!Input)
	{
		return;
	}
	if (AttackAction)
	{
		Input->BindAction(AttackAction, ETriggerEvent::Started, this, &UCombatFeelComponent::OnAttackPressed);
	}
	if (DodgeAction)
	{
		Input->BindAction(DodgeAction, ETriggerEvent::Started, this, &UCombatFeelComponent::OnDodgePressed);
	}
	bInputBound = true;
}

void UCombatFeelComponent::OnAttackPressed(const FInputActionInstance& Instance)
{
	BufferPress(AttackAction);
}

void UCombatFeelComponent::OnDodgePressed(const FInputActionInstance& Instance)
{
	BufferPress(DodgeAction);
}

void UCombatFeelComponent::BufferPress(UInputAction* Action)
{
	if (bInjecting || InputBufferTime <= 0.f)
	{
		return;
	}
	// The Blueprint already reacted this frame (a montage started) - nothing to buffer
	if (LastMontageStartFrame == GFrameCounter)
	{
		PendingAction = nullptr;
		return;
	}
	PendingAction = Action;
	PendingTime = GetWorld()->GetTimeSeconds();
	PendingMontageCount = MontageStartCount;
	PendingFrame = GFrameCounter;
}

void UCombatFeelComponent::UpdateBuffer()
{
	if (!PendingAction)
	{
		return;
	}
	// Something started playing after the press -> the press was used
	if (MontageStartCount != PendingMontageCount)
	{
		PendingAction = nullptr;
		return;
	}
	if (GetWorld()->GetTimeSeconds() - PendingTime > InputBufferTime)
	{
		PendingAction = nullptr;
		return;
	}
	// Give the Blueprint one frame to react to the real press, then retry every other frame
	if (GFrameCounter <= PendingFrame + 1 || (GFrameCounter % 2) != 0)
	{
		return;
	}

	const APawn* Pawn = Cast<APawn>(GetOwner());
	const APlayerController* PC = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	const ULocalPlayer* LocalPlayer = PC ? PC->GetLocalPlayer() : nullptr;
	UEnhancedInputLocalPlayerSubsystem* Subsystem = LocalPlayer ? LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
	if (!Subsystem)
	{
		PendingAction = nullptr;
		return;
	}
	bInjecting = true;
	Subsystem->InjectInputForAction(PendingAction, FInputActionValue(true), {}, {});
	bInjecting = false;
}

void UCombatFeelComponent::OnMontageStarted(UAnimMontage* Montage)
{
	++MontageStartCount;
	LastMontageStartFrame = GFrameCounter;
	if (Montage)
	{
		NoteEvent(TEXT("player montage ") + Montage->GetName());
	}

	if (!Montage)
	{
		return;
	}
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	UAnimInstance* Anim = Character && Character->GetMesh() ? Character->GetMesh()->GetAnimInstance() : nullptr;
	if (!Anim)
	{
		return;
	}
	const FString Name = Montage->GetName();
	if (Name.Contains(TEXT("Attack")) && !FMath::IsNearlyEqual(AttackPlayRate, 1.f))
	{
		Anim->Montage_SetPlayRate(Montage, AttackPlayRate);
	}
	else if (Name.Contains(TEXT("Roll")) && !FMath::IsNearlyEqual(RollPlayRate, 1.f))
	{
		Anim->Montage_SetPlayRate(Montage, RollPlayRate);
	}
}

// ---------------- Hit feedback ----------------

void UCombatFeelComponent::WatchActor(AActor* Actor)
{
	if (Actor && Actor != GetOwner() && Actor->IsA<APawn>())
	{
		Actor->OnTakeAnyDamage.AddUniqueDynamic(this, &UCombatFeelComponent::OnEnemyDamaged);
	}
}

void UCombatFeelComponent::OnActorSpawned(AActor* Actor)
{
	if (Actor)
	{
		NoteEvent(TEXT("spawn ") + Actor->GetClass()->GetName());
	}
	WatchActor(Actor);
}

void UCombatFeelComponent::OnEnemyDamaged(AActor* DamagedActor, float Damage, const UDamageType* DamageType, AController* InstigatedBy, AActor* DamageCauser)
{
	AActor* Owner = GetOwner();
	const APawn* OwnerPawn = Cast<APawn>(Owner);
	const bool bFromPlayer = DamageCauser == Owner
		|| (DamageCauser && DamageCauser->GetOwner() == Owner)
		|| (InstigatedBy && OwnerPawn && InstigatedBy == OwnerPawn->GetController());
	if (!bFromPlayer || Damage <= 0.f)
	{
		return;
	}
	NoteEvent(TEXT("player hit ") + (DamagedActor ? DamagedActor->GetClass()->GetName() : FString()));
	if (DamagedActor)
	{
		GSwingVictims.FindOrAdd(this).Add(DamagedActor);
	}

	StartHitStop(DamagedActor);
	ShakeCamera(HitShakeStrength, HitShakeDuration);

	if (RumbleIntensity > 0.f && OwnerPawn)
	{
		if (APlayerController* PC = Cast<APlayerController>(OwnerPawn->GetController()))
		{
			PC->PlayDynamicForceFeedback(RumbleIntensity, 0.15f, true, true, true, true);
		}
	}
}

void UCombatFeelComponent::OnOwnerDamaged(AActor* DamagedActor, float Damage, const UDamageType* DamageType, AController* InstigatedBy, AActor* DamageCauser)
{
	NoteEvent(TEXT("player got hurt"));
	if (Damage > 0.f)
	{
		ShakeCamera(HurtShakeStrength, HitShakeDuration);
	}
}

void UCombatFeelComponent::StartHitStop(AActor* Victim)
{
	if (HitStopDuration <= 0.f)
	{
		return;
	}
	if (bInHitStop)
	{
		EndHitStop();
	}
	bInHitStop = true;
	HitStopVictim = Victim;
	GetOwner()->CustomTimeDilation = 0.05f;
	if (Victim)
	{
		Victim->CustomTimeDilation = 0.05f;
	}
	GetWorld()->GetTimerManager().SetTimer(HitStopTimer, this, &UCombatFeelComponent::EndHitStop, HitStopDuration, false);
}

void UCombatFeelComponent::EndHitStop()
{
	if (!bInHitStop)
	{
		return;
	}
	bInHitStop = false;
	if (AActor* Owner = GetOwner())
	{
		Owner->CustomTimeDilation = 1.f;
	}
	if (AActor* Victim = HitStopVictim.Get())
	{
		Victim->CustomTimeDilation = 1.f;
	}
	HitStopVictim.Reset();
}

void UCombatFeelComponent::ShakeCamera(float Strength, float Duration)
{
	if (Strength <= 0.f || Duration <= 0.f || !Camera)
	{
		return;
	}
	// Keep the stronger of two overlapping shakes
	if (ShakeTimeLeft > 0.f && ShakeAmount * (ShakeTimeLeft / ShakeTotalTime) > Strength)
	{
		return;
	}
	ShakeAmount = Strength;
	ShakeTotalTime = Duration;
	ShakeTimeLeft = Duration;
}

void UCombatFeelComponent::UpdateShake(float DeltaTime)
{
	if (!Camera || ShakeTimeLeft <= 0.f)
	{
		return;
	}
	ShakeTimeLeft -= DeltaTime;
	if (ShakeTimeLeft <= 0.f)
	{
		ShakeTimeLeft = 0.f;
		Camera->SetRelativeLocation(CameraBaseLocation);
		return;
	}
	const float Fade = ShakeTimeLeft / ShakeTotalTime;
	const FVector Offset(0.f, FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f));
	Camera->SetRelativeLocation(CameraBaseLocation + Offset * ShakeAmount * Fade);
}

// ---------------- Sword hit assist ----------------

void UCombatFeelComponent::UpdateSwordAssist()
{
	AActor* Owner = GetOwner();
	if (!bSwordAssist || !Owner)
	{
		return;
	}

	if (!TraceComp.IsValid())
	{
		for (UActorComponent* Comp : Owner->GetComponents())
		{
			if (Comp && Comp->GetClass()->GetName().StartsWith(TEXT("TraceComponent")))
			{
				TraceComp = Comp;
				break;
			}
		}
		if (!TraceComp.IsValid())
		{
			return;
		}
	}
	UObject* Trace = TraceComp.Get();

	bool bActive = false;
	ReadBool(Trace, TEXT("WeaponActive"), bActive);
	AActor* Sword = Cast<AActor>(ReadObject(Trace, TEXT("SwordRef")));
	USkeletalMeshComponent* Blade = Sword ? Sword->FindComponentByClass<USkeletalMeshComponent>() : nullptr;
	if (!bActive || !Blade)
	{
		if (bWasWeaponActive)
		{
			UE_LOG(LogTemp, Log, TEXT("SwordAssist: swing ended, %d enemies hit"), GSwingVictims.FindOrAdd(this).Num());
			GSwingVictims.FindOrAdd(this).Reset();
		}
		bWasWeaponActive = false;
		return;
	}

	const FVector Start = Blade->GetSocketLocation(TEXT("Start"));
	const FVector End = Blade->GetSocketLocation(TEXT("End"));
	const float Radius = FMath::Max(ReadNumber(Trace, TEXT("Radius"), 20.f), 10.f);

	TArray<AActor*> Ignore;
	Ignore.Add(Owner);
	Ignore.Add(Sword);
	TArray<TEnumAsByte<EObjectTypeQuery>> Types;
	Types.Add(UEngineTypes::ConvertToObjectType(ECC_Pawn));

	TSet<AActor*> Victims;
	auto Sweep = [&](const FVector& A, const FVector& B)
	{
		TArray<FHitResult> Hits;
		UKismetSystemLibrary::SphereTraceMultiForObjects(this, A, B, Radius, Types, false, Ignore, EDrawDebugTrace::None, Hits, true);
		for (const FHitResult& Hit : Hits)
		{
			if (AActor* HitActor = Hit.GetActor())
			{
				Victims.Add(HitActor);
			}
		}
	};

	// 1) Fill the gap between last frame's blade and this frame's blade
	if (bWasWeaponActive && SwingSubSteps > 0)
	{
		for (int32 i = 1; i <= SwingSubSteps; ++i)
		{
			const float T = (float)i / (float)(SwingSubSteps + 1);
			Sweep(FMath::Lerp(PrevBladeStart, Start, T), FMath::Lerp(PrevBladeEnd, End, T));
		}
		Sweep(PrevBladeEnd, End); // arc of the tip
		Sweep(FMath::Lerp(PrevBladeStart, PrevBladeEnd, 0.5f), FMath::Lerp(Start, End, 0.5f)); // arc of the middle
	}

	// 2) Enemies hugging the player, in front of them
	if (CloseHitGap > 0.f)
	{
		const FVector OwnerLoc = Owner->GetActorLocation();
		const FVector Forward = Owner->GetActorForwardVector().GetSafeNormal2D();
		const float CosLimit = FMath::Cos(FMath::DegreesToRadians(CloseHitAngle));
		float OwnerRadius = 40.f;
		if (const ACharacter* OwnerChar = Cast<ACharacter>(Owner))
		{
			OwnerRadius = OwnerChar->GetCapsuleComponent()->GetScaledCapsuleRadius();
		}
		for (TActorIterator<APawn> It(GetWorld()); It; ++It)
		{
			APawn* Other = *It;
			if (!Other || Other == Owner || !Other->GetController())
			{
				continue;
			}
			float OtherRadius = 40.f;
			if (const ACharacter* OtherChar = Cast<ACharacter>(Other))
			{
				OtherRadius = OtherChar->GetCapsuleComponent()->GetScaledCapsuleRadius();
			}
			const FVector To = Other->GetActorLocation() - OwnerLoc;
			if (FMath::Abs(To.Z) > 150.f)
			{
				continue;
			}
			const float Gap = To.Size2D() - OwnerRadius - OtherRadius;
			if (Gap > CloseHitGap)
			{
				continue;
			}
			if (Gap > 0.f && FVector::DotProduct(Forward, To.GetSafeNormal2D()) < CosLimit)
			{
				continue;
			}
			Victims.Add(Other);
		}
	}

	for (AActor* Victim : Victims)
	{
		AssistHit(Victim, Trace, Sword);
	}

	PrevBladeStart = Start;
	PrevBladeEnd = End;
	bWasWeaponActive = true;
}

void UCombatFeelComponent::AssistHit(AActor* Victim, UObject* Trace, AActor* Sword)
{
	APawn* VictimPawn = Cast<APawn>(Victim);
	AActor* Owner = GetOwner();
	if (!VictimPawn || VictimPawn == Owner || !VictimPawn->GetController() || !IsValid(VictimPawn))
	{
		return;
	}

	// Skip enemies this swing already damaged (by the Blueprint trace or by us)
	TSet<TWeakObjectPtr<AActor>>& Hit = GSwingVictims.FindOrAdd(this);
	if (Hit.Contains(Victim))
	{
		return;
	}
	Hit.Add(Victim);

	const float Damage = ReadNumber(Sword, TEXT("SwordDamage"), 10.f);
	const APawn* OwnerPawn = Cast<APawn>(Owner);
	UE_LOG(LogTemp, Log, TEXT("SwordAssist: extra hit on %s for %.1f"), *Victim->GetName(), Damage);
	UGameplayStatics::ApplyDamage(Victim, Damage, OwnerPawn ? OwnerPawn->GetController() : nullptr, Sword, UDamageType::StaticClass());
}
