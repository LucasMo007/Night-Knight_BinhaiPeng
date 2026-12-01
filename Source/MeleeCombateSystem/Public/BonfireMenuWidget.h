#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "BonfireMenuWidget.generated.h"

class UButton;
class UTextBlock;
class UVerticalBox;
class AMeleeGameMode;

// Bonfire level-up menu, built entirely in C++ (no UMG asset needed).
// Spend carried souls on attack or max health.
UCLASS()
class MELEECOMBATESYSTEM_API UBonfireMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	// Re-reads souls, levels and cost from the game mode
	void Refresh();

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	UPROPERTY()
	TObjectPtr<UTextBlock> InfoText;

	UPROPERTY()
	TObjectPtr<UTextBlock> AttackText;

	UPROPERTY()
	TObjectPtr<UTextBlock> HealthText;

	UPROPERTY()
	TObjectPtr<UTextBlock> MessageText;

	UFUNCTION()
	void OnAttackClicked();

	UFUNCTION()
	void OnHealthClicked();

	UFUNCTION()
	void OnLeaveClicked();

	UTextBlock* MakeText(UVerticalBox* Box, int32 Size);
	UButton* MakeButton(UVerticalBox* Box, UTextBlock*& OutLabel);
	AMeleeGameMode* GetMeleeGameMode() const;
	void ShowResult(bool bSuccess, bool bMaxed);
};
