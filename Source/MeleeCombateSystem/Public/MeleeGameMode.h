#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "MeleeGameMode.generated.h"

class UUserWidget;
class ASoulDrop;
class UBonfireMenuWidget;
class USoundBase;
class UAudioComponent;

// Base GameMode: bonfire checkpoints, the souls count and the win condition
UCLASS()
class MELEECOMBATESYSTEM_API AMeleeGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AMeleeGameMode();

	UFUNCTION(BlueprintCallable, Category = "Checkpoint")
	void SetCheckpoint(const FTransform& NewTransform);

	UFUNCTION(BlueprintPure, Category = "Checkpoint")
	bool HasCheckpoint() const { return bHasCheckpoint; }

	virtual void RestartPlayer(AController* NewPlayer) override;

	// Souls-like rest: every enemy goes back to where it started, alive and at full health
	UFUNCTION(BlueprintCallable, Category = "Enemies")
	void ResetEnemies();

	// Where an enemy started and the per-instance settings it had (patrol points etc.)
	struct FEnemySpawnRecord
	{
		TSubclassOf<APawn> Class;
		bool bIsBoss = false;
		FTransform Transform;
		TMap<FName, FString> Settings;

		// Components added to this one placed enemy in the level (e.g. Assassin), rebuilt on respawn
		struct FComponentRecord
		{
			TSubclassOf<UActorComponent> Class;
			FName Name;
			TMap<FName, FString> Settings;
		};
		TArray<FComponentRecord> InstanceComponents;
	};

	// Snapshot of an enemy as it is now (class, place, instance settings, added components)
	FEnemySpawnRecord MakeEnemyRecord(APawn* Enemy) const;

	// Spawns a fresh copy of a recorded enemy, with its AI and added components
	APawn* SpawnEnemyFromRecord(const FEnemySpawnRecord& Record);

	// Removes an enemy with its sword and AI controller
	void DestroyEnemy(APawn* Enemy);

	// Goes up by one every time ResetEnemies runs (lets delayed effects know the enemies were replaced)
	int32 GetEnemyResetCount() const { return EnemyResetCount; }

	UFUNCTION(BlueprintCallable, Category = "Souls")
	void AddSouls(int32 Amount);

	// Souls the player is carrying (lost on death if not picked up again)
	UFUNCTION(BlueprintPure, Category = "Souls")
	int32 GetSoulCount() const { return SoulCount; }

	// Souls already offered to the seal; these are safe and never lost
	UFUNCTION(BlueprintPure, Category = "Seal")
	int32 GetSealedSouls() const { return SealedSouls; }

	// Souls the seal needs to open
	UFUNCTION(BlueprintPure, Category = "Seal")
	int32 GetSoulsToOpenSeal() const { return SoulsToWin; }

	UFUNCTION(BlueprintPure, Category = "Seal")
	bool IsSealOpen() const { return SealedSouls >= SoulsToWin; }

	// Moves carried souls into the seal, only as many as it still needs. Returns how many were offered
	UFUNCTION(BlueprintCallable, Category = "Seal")
	int32 DepositSouls();

	// The player walked back into the souls they dropped
	void OnSoulDropCollected(ASoulDrop* Drop);

	// Called by the victory zone; wins only with enough souls (not used since the boss fight)
	UFUNCTION(BlueprintCallable, Category = "Match")
	bool TryWin(APawn* Player);

	// Call from the boss's death logic. The game is won once the boss is dead AND the seal is open
	UFUNCTION(BlueprintCallable, Category = "Match")
	void BossDefeated();

	UFUNCTION(BlueprintPure, Category = "Match")
	bool IsBossDefeated() const { return bBossDefeated; }

	UFUNCTION(BlueprintPure, Category = "Match")
	bool IsMatchOver() const { return bMatchOver; }

	// --- Bonfire level-up: spend carried souls to get stronger ---

	UFUNCTION(BlueprintCallable, Category = "Upgrade")
	bool UpgradeAttack();

	UFUNCTION(BlueprintCallable, Category = "Upgrade")
	bool UpgradeHealth();

	// Price of the next upgrade; rises with every level bought
	UFUNCTION(BlueprintPure, Category = "Upgrade")
	int32 GetUpgradeCost() const { return BaseUpgradeCost + UpgradeCostStep * (AttackLevel + HealthLevel); }

	UFUNCTION(BlueprintPure, Category = "Upgrade")
	int32 GetAttackLevel() const { return AttackLevel; }

	UFUNCTION(BlueprintPure, Category = "Upgrade")
	int32 GetHealthLevel() const { return HealthLevel; }

	UFUNCTION(BlueprintPure, Category = "Upgrade")
	int32 GetMaxUpgradeLevel() const { return MaxUpgradeLevel; }

	UFUNCTION(BlueprintPure, Category = "Upgrade")
	float GetAttackBonusPerLevel() const { return AttackBonusPerLevel; }

	UFUNCTION(BlueprintPure, Category = "Upgrade")
	float GetHealthBonusPerLevel() const { return HealthBonusPerLevel; }

	// Writes the bought levels into the player's max health and sword damage
	UFUNCTION(BlueprintCallable, Category = "Upgrade")
	void ApplyUpgrades(APawn* Player, bool bRefillHealth);

	void OpenUpgradeMenu(APlayerController* PC);

	UFUNCTION(BlueprintCallable, Category = "Upgrade")
	void CloseUpgradeMenu();

	// Plays a 2D sound (UI, menu, events). Safe to call with nullptr
	UFUNCTION(BlueprintCallable, Category = "Sound")
	void PlayGameSound(USoundBase* Sound, float Volume = 1.f);

	// Short click for menu buttons
	void PlayClickSound() { PlayGameSound(ClickSound); }

	// Loops the boss music until StopMusic
	UFUNCTION(BlueprintCallable, Category = "Sound")
	void StartBossMusic();

	UFUNCTION(BlueprintCallable, Category = "Sound")
	void StopMusic(float FadeOutSeconds = 2.f);

	// Victory screen "Restart" button: reloads the current level from the start
	UFUNCTION(BlueprintCallable, Category = "Match")
	void RestartFromStart();

	// Victory screen "Quit" button
	UFUNCTION(BlueprintCallable, Category = "Match")
	void QuitToDesktop();

protected:
	virtual void BeginPlay() override;

	// Enemies of this class are recorded at start and respawned by ResetEnemies (set to BP_Skeleton)
	UPROPERTY(EditDefaultsOnly, Category = "Enemies")
	TSubclassOf<APawn> EnemyClass;

	// The boss is recorded and respawned the same way, so dying to it gives a fresh fight (set to Boss_BP)
	UPROPERTY(EditDefaultsOnly, Category = "Enemies")
	TSubclassOf<APawn> BossClass;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Checkpoint")
	FTransform CheckpointTransform;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Checkpoint")
	bool bHasCheckpoint = false;

	// Lives in the GameMode so it survives the player dying
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Souls")
	int32 SoulCount = 0;

	// Souls the seal needs before it opens
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Match")
	int32 SoulsToWin = 800;

	// Lives in the GameMode, so offered souls survive death
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Seal")
	int32 SealedSouls = 0;

	UPROPERTY(EditDefaultsOnly, Category = "Upgrade", meta = (ClampMin = "1"))
	int32 MaxUpgradeLevel = 5;

	UPROPERTY(EditDefaultsOnly, Category = "Upgrade")
	int32 BaseUpgradeCost = 100;

	UPROPERTY(EditDefaultsOnly, Category = "Upgrade")
	int32 UpgradeCostStep = 50;

	// 0.1 = +10% sword damage per level
	UPROPERTY(EditDefaultsOnly, Category = "Upgrade")
	float AttackBonusPerLevel = 0.1f;

	UPROPERTY(EditDefaultsOnly, Category = "Upgrade")
	float HealthBonusPerLevel = 15.f;

	// Names of the Blueprint variables the upgrades change
	UPROPERTY(EditDefaultsOnly, Category = "Upgrade|Variables")
	FName MaxHealthVariable = TEXT("Maxhealth");

	UPROPERTY(EditDefaultsOnly, Category = "Upgrade|Variables")
	FName HealthVariable = TEXT("Health");

	UPROPERTY(EditDefaultsOnly, Category = "Upgrade|Variables")
	FName SwordDamageVariable = TEXT("SwordDamage");

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Upgrade")
	int32 AttackLevel = 0;

	// --- Sounds (defaults come from Content/Assets/Sounds; change them in BP_MeleeGameMode) ---

	// Souls offered to the seal
	UPROPERTY(EditDefaultsOnly, Category = "Sound")
	TObjectPtr<USoundBase> DepositSound;

	// The seal breaks open
	UPROPERTY(EditDefaultsOnly, Category = "Sound")
	TObjectPtr<USoundBase> SealOpenSound;

	UPROPERTY(EditDefaultsOnly, Category = "Sound")
	TObjectPtr<USoundBase> UpgradeSound;

	// Not enough souls / max level
	UPROPERTY(EditDefaultsOnly, Category = "Sound")
	TObjectPtr<USoundBase> UpgradeFailSound;

	UPROPERTY(EditDefaultsOnly, Category = "Sound")
	TObjectPtr<USoundBase> ClickSound;

	UPROPERTY(EditDefaultsOnly, Category = "Sound")
	TObjectPtr<USoundBase> DeathSound;

	UPROPERTY(EditDefaultsOnly, Category = "Sound")
	TObjectPtr<USoundBase> BossDefeatedSound;

	UPROPERTY(EditDefaultsOnly, Category = "Sound")
	TObjectPtr<USoundBase> VictorySound;

	// Starts when the seal opens (the boss room is behind it)
	UPROPERTY(EditDefaultsOnly, Category = "Sound")
	TObjectPtr<USoundBase> BossMusic;

	// Plays in the level from the start, until the boss music takes over
	UPROPERTY(EditDefaultsOnly, Category = "Sound")
	TObjectPtr<USoundBase> ExplorationMusic;

	UPROPERTY(EditDefaultsOnly, Category = "Sound", meta = (ClampMin = "0", ClampMax = "2"))
	float ExplorationMusicVolume = 0.3f;

	UPROPERTY(EditDefaultsOnly, Category = "Sound", meta = (ClampMin = "0", ClampMax = "2"))
	float MusicVolume = 0.5f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Upgrade")
	int32 HealthLevel = 0;

	// Spawned where the player dies, holding all their souls (can be a Blueprint child for looks)
	UPROPERTY(EditDefaultsOnly, Category = "Souls")
	TSubclassOf<ASoulDrop> SoulDropClass;

	// Shown when the player wins (set to UI_PlayerVictoryHUD)
	UPROPERTY(EditDefaultsOnly, Category = "Match")
	TSubclassOf<UUserWidget> VictoryWidgetClass;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Match")
	bool bMatchOver = false;

	// A dead boss stays dead: it is not respawned by ResetEnemies any more
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Match")
	bool bBossDefeated = false;

	// Player reached the goal without enough souls; override in Blueprint for a nicer message
	UFUNCTION(BlueprintNativeEvent, Category = "Match")
	void OnNotEnoughSouls(int32 Current, int32 Needed);

	UFUNCTION(BlueprintImplementableEvent, Category = "Match")
	void OnVictory();

private:
	TArray<FEnemySpawnRecord> EnemyRecords;
	int32 EnemyResetCount = 0;

	UPROPERTY()
	TObjectPtr<UBonfireMenuWidget> UpgradeMenu;

	UPROPERTY()
	TObjectPtr<UAudioComponent> MusicComponent;

	bool bMusicWanted = false;

	// Crossfades the music component to a new track
	void PlayMusic(USoundBase* Track, float Volume);

	// Starts the track again when it ends, so it loops even if the asset is not set to loop
	UFUNCTION()
	void OnMusicFinished();

	// Pays for one upgrade from carried souls
	bool SpendForUpgrade(int32 CurrentLevel);

	// Asks the HUD to redraw the health bar after max health changed
	void RefreshPlayerHUD(APawn* Player);

	// Only one drop at a time: dying again before picking it up loses it
	TWeakObjectPtr<ASoulDrop> ActiveSoulDrop;

	UFUNCTION()
	void OnPlayerPawnDestroyed(AActor* DestroyedActor);

	// Every pawn in the world that is an enemy or the boss
	TArray<APawn*> GatherEnemies() const;

	// Wins if both goals are met: boss dead and seal open
	void CheckVictory();

	// Shows the victory screen and freezes the player
	void EndMatchWithVictory(APlayerController* PC);
};
