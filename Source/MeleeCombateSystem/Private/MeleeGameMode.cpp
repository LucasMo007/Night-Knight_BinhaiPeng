#include "MeleeGameMode.h"
#include "SoulDrop.h"
#include "BonfireMenuWidget.h"
#include "CombatMemoryComponent.h"
#include "TimerManager.h"
#include "Blueprint/UserWidget.h"
#include "EngineUtils.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "Components/AudioComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

AMeleeGameMode::AMeleeGameMode()
{
	SoulDropClass = ASoulDrop::StaticClass();

	// Default sounds from the imported pack (Content/Assets/Sounds)
	static ConstructorHelpers::FObjectFinder<USoundBase> Confirm(TEXT("/Game/Assets/Sounds/UI/A_UI_Box_Confirm.A_UI_Box_Confirm"));
	static ConstructorHelpers::FObjectFinder<USoundBase> Stinger(TEXT("/Game/Assets/Sounds/Music/Stingers/A_Music_Stinger02_Cue.A_Music_Stinger02_Cue"));
	static ConstructorHelpers::FObjectFinder<USoundBase> Powerup(TEXT("/Game/Assets/Sounds/Character/SC_Character_Powerup.SC_Character_Powerup"));
	static ConstructorHelpers::FObjectFinder<USoundBase> Select02(TEXT("/Game/Assets/Sounds/UI/A_UI_Select02.A_UI_Select02"));
	static ConstructorHelpers::FObjectFinder<USoundBase> Select01(TEXT("/Game/Assets/Sounds/UI/A_UI_Select01.A_UI_Select01"));
	static ConstructorHelpers::FObjectFinder<USoundBase> GameOver(TEXT("/Game/Assets/Sounds/UI/A_UI_GameOver01.A_UI_GameOver01"));
	static ConstructorHelpers::FObjectFinder<USoundBase> WaveEnd(TEXT("/Game/Assets/Sounds/UI/A_UI_WaveEnd.A_UI_WaveEnd"));
	static ConstructorHelpers::FObjectFinder<USoundBase> BossTrack(TEXT("/Game/Assets/Sounds/Music/Ice_BossBattle01_Cue.Ice_BossBattle01_Cue"));

	DepositSound = Confirm.Object;
	SealOpenSound = Stinger.Object;
	UpgradeSound = Powerup.Object;
	UpgradeFailSound = Select02.Object;
	ClickSound = Select01.Object;
	DeathSound = GameOver.Object;
	BossDefeatedSound = Stinger.Object;
	VictorySound = WaveEnd.Object;
	BossMusic = BossTrack.Object;

	static ConstructorHelpers::FObjectFinder<USoundBase> ExploreTrack(TEXT("/Game/Assets/Sounds/Music/Dungeons_EndBossBattle.Dungeons_EndBossBattle"));
	ExplorationMusic = ExploreTrack.Object;
}

namespace
{
	// Blueprint "Float" variables are doubles in UE5; this handles float, double and int
	FNumericProperty* FindNumber(UClass* Class, FName Name)
	{
		return Class ? CastField<FNumericProperty>(Class->FindPropertyByName(Name)) : nullptr;
	}

	double GetNumber(const FNumericProperty* Prop, const UObject* Object)
	{
		const void* Value = Prop->ContainerPtrToValuePtr<void>(Object);
		return Prop->IsFloatingPoint() ? Prop->GetFloatingPointPropertyValue(Value) : double(Prop->GetSignedIntPropertyValue(Value));
	}

	void SetNumber(const FNumericProperty* Prop, UObject* Object, double NewValue)
	{
		void* Value = Prop->ContainerPtrToValuePtr<void>(Object);
		if (Prop->IsFloatingPoint())
		{
			Prop->SetFloatingPointPropertyValue(Value, NewValue);
		}
		else
		{
			Prop->SetIntPropertyValue(Value, int64(FMath::RoundToInt(NewValue)));
		}
	}

	// Only the variables made in the enemy Blueprint that can be edited per instance (eye icon)
	bool IsInstanceSetting(const FProperty* Prop)
	{
		return Prop->HasAnyPropertyFlags(CPF_Edit)
			&& !Prop->HasAnyPropertyFlags(CPF_DisableEditOnInstance | CPF_EditConst | CPF_Transient
				| CPF_InstancedReference | CPF_ContainsInstancedReference)
			&& Cast<UBlueprintGeneratedClass>(Prop->GetOwnerClass()) != nullptr;
	}

	// Keeps the skeleton fighting after an attack turns it away from the player
	void AddCombatMemory(APawn* Enemy)
	{
		if (Enemy && !Enemy->FindComponentByClass<UCombatMemoryComponent>())
		{
			UCombatMemoryComponent* Memory = NewObject<UCombatMemoryComponent>(Enemy, TEXT("CombatMemory"));
			Memory->RegisterComponent();
		}
	}
}

void AMeleeGameMode::BeginPlay()
{
	Super::BeginPlay();

	PlayMusic(ExplorationMusic, ExplorationMusicVolume);

	for (APawn* Enemy : GatherEnemies())
	{
		EnemyRecords.Add(MakeEnemyRecord(Enemy));
		if (EnemyClass && Enemy->IsA(EnemyClass))
		{
			AddCombatMemory(Enemy);
		}
	}
}

AMeleeGameMode::FEnemySpawnRecord AMeleeGameMode::MakeEnemyRecord(APawn* Enemy) const
{
	FEnemySpawnRecord Record;
	if (!Enemy)
	{
		return Record;
	}
	Record.Class = Enemy->GetClass();
	Record.bIsBoss = BossClass && Enemy->IsA(BossClass);
	Record.Transform = Enemy->GetActorTransform();

	for (TFieldIterator<FProperty> PropIt(Record.Class); PropIt; ++PropIt)
	{
		if (IsInstanceSetting(*PropIt))
		{
			FString Value;
			PropIt->ExportTextItem_InContainer(Value, Enemy, nullptr, Enemy, PPF_None);
			Record.Settings.Add(PropIt->GetFName(), Value);
		}
	}

	// Components added only to this placed enemy (Details -> + Add), with their settings
	TArray<UActorComponent*> Components;
	Enemy->GetComponents(Components);
	for (UActorComponent* Component : Components)
	{
		if (Component->CreationMethod != EComponentCreationMethod::Instance || Component->IsA<USceneComponent>())
		{
			continue;
		}
		FEnemySpawnRecord::FComponentRecord CompRecord;
		CompRecord.Class = Component->GetClass();
		CompRecord.Name = Component->GetFName();
		for (TFieldIterator<FProperty> PropIt(Component->GetClass(), EFieldIteratorFlags::ExcludeSuper); PropIt; ++PropIt)
		{
			if (PropIt->HasAnyPropertyFlags(CPF_Edit) && !PropIt->HasAnyPropertyFlags(CPF_EditConst | CPF_Transient))
			{
				FString Value;
				PropIt->ExportTextItem_InContainer(Value, Component, nullptr, Component, PPF_None);
				CompRecord.Settings.Add(PropIt->GetFName(), Value);
			}
		}
		Record.InstanceComponents.Add(MoveTemp(CompRecord));
	}
	return Record;
}

APawn* AMeleeGameMode::SpawnEnemyFromRecord(const FEnemySpawnRecord& Record)
{
	if (!Record.Class)
	{
		return nullptr;
	}
	APawn* Enemy = GetWorld()->SpawnActorDeferred<APawn>(Record.Class, Record.Transform, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (!Enemy)
	{
		return nullptr;
	}

	// Give the new enemy the same patrol points and settings as the one placed in the level
	for (const TPair<FName, FString>& Setting : Record.Settings)
	{
		if (FProperty* Prop = Record.Class->FindPropertyByName(Setting.Key))
		{
			Prop->ImportText_InContainer(*Setting.Value, Enemy, Enemy, PPF_None);
		}
	}

	Enemy->AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
	Enemy->FinishSpawning(Record.Transform);

	if (!Enemy->GetController())
	{
		Enemy->SpawnDefaultController();
	}

	// Give back the components that were added to the placed enemy (e.g. Assassin)
	for (const FEnemySpawnRecord::FComponentRecord& CompRecord : Record.InstanceComponents)
	{
		if (!CompRecord.Class)
		{
			continue;
		}
		UActorComponent* Component = NewObject<UActorComponent>(Enemy, CompRecord.Class, CompRecord.Name);
		for (const TPair<FName, FString>& Setting : CompRecord.Settings)
		{
			if (FProperty* Prop = CompRecord.Class->FindPropertyByName(Setting.Key))
			{
				Prop->ImportText_InContainer(*Setting.Value, Component, Component, PPF_None);
			}
		}
		Component->CreationMethod = EComponentCreationMethod::Instance;
		Enemy->AddInstanceComponent(Component);
		Component->RegisterComponent();
	}
	if (EnemyClass && Enemy->IsA(EnemyClass))
	{
		AddCombatMemory(Enemy);
	}
	return Enemy;
}

TArray<APawn*> AMeleeGameMode::GatherEnemies() const
{
	TArray<APawn*> Enemies;
	for (const TSubclassOf<APawn>& Class : { EnemyClass, BossClass })
	{
		if (!Class)
		{
			continue;
		}
		for (TActorIterator<APawn> It(GetWorld(), Class); It; ++It)
		{
			Enemies.AddUnique(*It);
		}
	}
	return Enemies;
}

void AMeleeGameMode::ResetEnemies()
{
	if (bMatchOver)
	{
		return;
	}

	++EnemyResetCount;

	for (APawn* Enemy : GatherEnemies())
	{
		// Leave the beaten boss's body where it fell
		if (bBossDefeated && BossClass && Enemy->IsA(BossClass))
		{
			continue;
		}
		DestroyEnemy(Enemy);
	}

	for (const FEnemySpawnRecord& Record : EnemyRecords)
	{
		if (Record.bIsBoss && bBossDefeated)
		{
			continue;
		}

		SpawnEnemyFromRecord(Record);
	}
}

void AMeleeGameMode::DestroyEnemy(APawn* Enemy)
{
	// Weapons the enemy spawned at runtime (its sword), attached or dropped
	TArray<AActor*> Extras;
	Enemy->GetAttachedActors(Extras, true, true);
	for (TFieldIterator<FObjectProperty> PropIt(Enemy->GetClass()); PropIt; ++PropIt)
	{
		AActor* Actor = Cast<AActor>(PropIt->GetObjectPropertyValue_InContainer(Enemy));
		if (Actor && !Actor->IsA<APawn>() && !Actor->IsA<AController>() && !Actor->IsNetStartupActor())
		{
			Extras.AddUnique(Actor);
		}
	}
	for (AActor* Extra : Extras)
	{
		if (IsValid(Extra))
		{
			Extra->Destroy();
		}
	}

	// Removing the body ends its overlaps; BP_Skeleton's "End Overlap" then writes to the blackboard
	// of a controller that is already gone ("Accessed None ... GetBlackboard"). Unhook those events first.
	TArray<UPrimitiveComponent*> Parts;
	Enemy->GetComponents<UPrimitiveComponent>(Parts);
	for (UPrimitiveComponent* Part : Parts)
	{
		Part->OnComponentBeginOverlap.Clear();
		Part->OnComponentEndOverlap.Clear();
	}

	AController* Controller = Enemy->GetController();
	Enemy->Destroy();
	if (Controller && !Controller->IsPlayerController())
	{
		Controller->Destroy();
	}
}

void AMeleeGameMode::SetCheckpoint(const FTransform& NewTransform)
{
	CheckpointTransform = NewTransform;
	bHasCheckpoint = true;
}

void AMeleeGameMode::RestartPlayer(AController* NewPlayer)
{
	if (bHasCheckpoint && NewPlayer)
	{
		RestartPlayerAtTransform(NewPlayer, CheckpointTransform);

		// Like resting: dying sends every enemy back to its post
		ResetEnemies();
	}
	else
	{
		// No bonfire touched yet: use the PlayerStart
		Super::RestartPlayer(NewPlayer);
	}

	// Find out when this body dies so the souls can drop there
	if (NewPlayer && NewPlayer->GetPawn())
	{
		APawn* Pawn = NewPlayer->GetPawn();
		Pawn->OnDestroyed.AddUniqueDynamic(this, &AMeleeGameMode::OnPlayerPawnDestroyed);

		// The new body starts with Blueprint defaults: give it the bought levels again.
		// Next tick as well, in case the sword is spawned a moment later.
		ApplyUpgrades(Pawn, true);
		TWeakObjectPtr<APawn> WeakPawn = Pawn;
		GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this, WeakPawn]()
		{
			if (WeakPawn.IsValid())
			{
				ApplyUpgrades(WeakPawn.Get(), true);
			}
		}));
	}
}

void AMeleeGameMode::OnPlayerPawnDestroyed(AActor* DestroyedActor)
{
	UWorld* World = GetWorld();
	if (!World || World->bIsTearingDown || bMatchOver)
	{
		return;
	}

	CloseUpgradeMenu();
	PlayGameSound(DeathSound);

	// Died again before getting them back: those souls are gone for good
	if (ActiveSoulDrop.IsValid())
	{
		ActiveSoulDrop->Destroy();
	}
	ActiveSoulDrop = nullptr;

	if (SoulCount <= 0 || !SoulDropClass)
	{
		return;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (ASoulDrop* Drop = World->SpawnActor<ASoulDrop>(SoulDropClass, DestroyedActor->GetActorLocation(), FRotator::ZeroRotator, Params))
	{
		Drop->SetSouls(SoulCount);
		ActiveSoulDrop = Drop;
	}
	SoulCount = 0;
}

void AMeleeGameMode::OnSoulDropCollected(ASoulDrop* Drop)
{
	AddSouls(Drop->GetSouls());
	if (ActiveSoulDrop.Get() == Drop)
	{
		ActiveSoulDrop = nullptr;
	}
}

void AMeleeGameMode::AddSouls(int32 Amount)
{
	SoulCount = FMath::Max(0, SoulCount + Amount);

	// The boss may already be dead: reaching the soul goal then finishes the game
	CheckVictory();
}

int32 AMeleeGameMode::DepositSouls()
{
	if (bMatchOver)
	{
		return 0;
	}

	const int32 Offered = FMath::Min(SoulCount, FMath::Max(0, SoulsToWin - SealedSouls));
	if (Offered <= 0)
	{
		return 0;
	}

	SoulCount -= Offered;
	SealedSouls += Offered;

	if (IsSealOpen())
	{
		// The seal breaks: stinger now, boss music once it has rung out
		PlayGameSound(SealOpenSound);
		FTimerHandle MusicDelay;
		GetWorldTimerManager().SetTimer(MusicDelay, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			if (!bMatchOver && !bBossDefeated)
			{
				StartBossMusic();
			}
		}), 3.f, false);
	}
	else
	{
		PlayGameSound(DepositSound);
	}

	// The boss may already be dead: opening the seal then finishes the game
	CheckVictory();
	return Offered;
}

bool AMeleeGameMode::TryWin(APawn* Player)
{
	if (bMatchOver || !Player)
	{
		return false;
	}

	if (SoulCount < SoulsToWin)
	{
		OnNotEnoughSouls(SoulCount, SoulsToWin);
		return false;
	}

	EndMatchWithVictory(Cast<APlayerController>(Player->GetController()));
	return true;
}

void AMeleeGameMode::BossDefeated()
{
	if (bMatchOver || bBossDefeated)
	{
		return;
	}

	bBossDefeated = true;
	StopMusic();
	PlayGameSound(BossDefeatedSound);
	CheckVictory();

	if (!bMatchOver)
	{
		const FString Message = FString::Printf(TEXT("Boss defeated! Offer %d souls to the seal to win (%d / %d)"), SoulsToWin, SealedSouls, SoulsToWin);
		UKismetSystemLibrary::PrintString(this, Message, true, false, FLinearColor::Yellow, 5.f);
	}
}

void AMeleeGameMode::CheckVictory()
{
	if (!bMatchOver && bBossDefeated && IsSealOpen())
	{
		EndMatchWithVictory(GetWorld()->GetFirstPlayerController());
	}
}

void AMeleeGameMode::EndMatchWithVictory(APlayerController* PC)
{
	bMatchOver = true;
	StopMusic(1.f);
	PlayGameSound(VictorySound);

	if (PC)
	{
		if (VictoryWidgetClass)
		{
			if (UUserWidget* Widget = CreateWidget<UUserWidget>(PC, VictoryWidgetClass))
			{
				Widget->AddToViewport();

				// Show the mouse so the buttons on the victory screen can be clicked
				FInputModeUIOnly InputMode;
				InputMode.SetWidgetToFocus(Widget->TakeWidget());
				PC->SetInputMode(InputMode);
				PC->bShowMouseCursor = true;
			}
		}
		if (APawn* Player = PC->GetPawn())
		{
			Player->DisableInput(PC);
		}
	}

	OnVictory();
}

void AMeleeGameMode::OnNotEnoughSouls_Implementation(int32 Current, int32 Needed)
{
	const FString Message = FString::Printf(TEXT("Need %d souls to enter the church (%d / %d)"), Needed, Current, Needed);
	UKismetSystemLibrary::PrintString(this, Message, true, false, FLinearColor::Red, 3.f);
}

bool AMeleeGameMode::SpendForUpgrade(int32 CurrentLevel)
{
	const int32 Cost = GetUpgradeCost();
	if (bMatchOver || CurrentLevel >= MaxUpgradeLevel || SoulCount < Cost)
	{
		PlayGameSound(UpgradeFailSound);
		return false;
	}
	SoulCount -= Cost;
	PlayGameSound(UpgradeSound);
	return true;
}

bool AMeleeGameMode::UpgradeAttack()
{
	if (!SpendForUpgrade(AttackLevel))
	{
		return false;
	}
	++AttackLevel;
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		ApplyUpgrades(PC->GetPawn(), false);
	}
	return true;
}

bool AMeleeGameMode::UpgradeHealth()
{
	if (!SpendForUpgrade(HealthLevel))
	{
		return false;
	}
	++HealthLevel;
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		ApplyUpgrades(PC->GetPawn(), true);
	}
	return true;
}

void AMeleeGameMode::ApplyUpgrades(APawn* Player, bool bRefillHealth)
{
	if (!IsValid(Player))
	{
		return;
	}

	UClass* PlayerClass = Player->GetClass();

	// Max health = Blueprint default + bonus
	if (HealthLevel > 0)
	{
		if (const FNumericProperty* MaxProp = FindNumber(PlayerClass, MaxHealthVariable))
		{
			const double NewMax = GetNumber(MaxProp, PlayerClass->GetDefaultObject()) + HealthBonusPerLevel * HealthLevel;
			SetNumber(MaxProp, Player, NewMax);

			if (const FNumericProperty* HealthProp = FindNumber(PlayerClass, HealthVariable))
			{
				const double Current = GetNumber(HealthProp, Player);
				SetNumber(HealthProp, Player, bRefillHealth ? NewMax : FMath::Min(Current, NewMax));
			}
			RefreshPlayerHUD(Player);
		}
	}

	// Sword damage = Blueprint default x (1 + bonus); finds the sword the player holds
	if (AttackLevel > 0)
	{
		TArray<AActor*> Held;
		Player->GetAttachedActors(Held, true, true);
		for (TFieldIterator<FObjectProperty> PropIt(PlayerClass); PropIt; ++PropIt)
		{
			if (AActor* Actor = Cast<AActor>(PropIt->GetObjectPropertyValue_InContainer(Player)))
			{
				Held.AddUnique(Actor);
			}
		}

		const double Multiplier = 1.0 + AttackBonusPerLevel * AttackLevel;
		for (AActor* Actor : Held)
		{
			if (!IsValid(Actor) || Actor == Player)
			{
				continue;
			}
			if (const FNumericProperty* DamageProp = FindNumber(Actor->GetClass(), SwordDamageVariable))
			{
				SetNumber(DamageProp, Actor, GetNumber(DamageProp, Actor->GetClass()->GetDefaultObject()) * Multiplier);
			}
		}
	}
}

void AMeleeGameMode::RefreshPlayerHUD(APawn* Player)
{
	// The character keeps its HUD in a "PlayerHUD" variable; the HUD has an UpdateHealthBar event
	const FObjectProperty* HudProp = CastField<FObjectProperty>(Player->GetClass()->FindPropertyByName(TEXT("PlayerHUD")));
	UObject* Hud = HudProp ? HudProp->GetObjectPropertyValue_InContainer(Player) : nullptr;
	if (!IsValid(Hud))
	{
		return;
	}
	if (UFunction* Update = Hud->FindFunction(TEXT("UpdateHealthBar")))
	{
		if (Update->NumParms == 0)
		{
			Hud->ProcessEvent(Update, nullptr);
		}
	}
}

void AMeleeGameMode::OpenUpgradeMenu(APlayerController* PC)
{
	if (!PC || bMatchOver)
	{
		return;
	}

	if (!UpgradeMenu)
	{
		UpgradeMenu = CreateWidget<UBonfireMenuWidget>(PC, UBonfireMenuWidget::StaticClass());
	}
	if (!UpgradeMenu)
	{
		return;
	}

	UpgradeMenu->Refresh();
	if (!UpgradeMenu->IsInViewport())
	{
		UpgradeMenu->AddToViewport(10);
	}

	// Mouse for the buttons; the player can still walk away to close it
	FInputModeGameAndUI InputMode;
	InputMode.SetHideCursorDuringCapture(false);
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	PC->SetInputMode(InputMode);
	PC->bShowMouseCursor = true;
}

void AMeleeGameMode::CloseUpgradeMenu()
{
	if (!UpgradeMenu || !UpgradeMenu->IsInViewport())
	{
		return;
	}

	UpgradeMenu->RemoveFromParent();
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		PC->SetInputMode(FInputModeGameOnly());
		PC->bShowMouseCursor = false;
	}
}

void AMeleeGameMode::PlayGameSound(USoundBase* Sound, float Volume)
{
	if (Sound)
	{
		UGameplayStatics::PlaySound2D(this, Sound, Volume);
	}
}

void AMeleeGameMode::StartBossMusic()
{
	PlayMusic(BossMusic, MusicVolume);
}

void AMeleeGameMode::PlayMusic(USoundBase* Track, float Volume)
{
	if (!Track)
	{
		return;
	}
	if (MusicComponent && MusicComponent->Sound == Track && MusicComponent->IsPlaying())
	{
		bMusicWanted = true;
		return;
	}
	// Not wanted while switching, so stopping the old track does not restart it
	bMusicWanted = false;
	if (!MusicComponent)
	{
		MusicComponent = UGameplayStatics::CreateSound2D(this, Track, Volume, 1.f, 0.f, nullptr, false, false);
		if (!MusicComponent)
		{
			return;
		}
		MusicComponent->OnAudioFinished.AddDynamic(this, &AMeleeGameMode::OnMusicFinished);
	}
	else
	{
		MusicComponent->Stop();
		MusicComponent->SetSound(Track);
	}
	bMusicWanted = true;
	// The fade level multiplies the volume, so fade up to 1 (full = Volume)
	MusicComponent->SetVolumeMultiplier(Volume);
	MusicComponent->FadeIn(1.5f, 1.f);
}

void AMeleeGameMode::StopMusic(float FadeOutSeconds)
{
	bMusicWanted = false;
	if (MusicComponent && MusicComponent->IsPlaying())
	{
		MusicComponent->FadeOut(FadeOutSeconds, 0.f);
	}
}

void AMeleeGameMode::OnMusicFinished()
{
	if (bMusicWanted && !bMatchOver && MusicComponent)
	{
		MusicComponent->Play();
	}
}

void AMeleeGameMode::RestartFromStart()
{
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		PC->SetInputMode(FInputModeGameOnly());
		PC->bShowMouseCursor = false;
	}
	const FString LevelName = UGameplayStatics::GetCurrentLevelName(this, true);
	UGameplayStatics::OpenLevel(this, FName(*LevelName));
}

void AMeleeGameMode::QuitToDesktop()
{
	UKismetSystemLibrary::QuitGame(this, GetWorld()->GetFirstPlayerController(), EQuitPreference::Quit, false);
}
