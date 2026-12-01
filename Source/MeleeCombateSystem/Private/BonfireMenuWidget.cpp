#include "BonfireMenuWidget.h"
#include "MeleeGameMode.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/World.h"

TSharedRef<SWidget> UBonfireMenuWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UOverlay* Root = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("Root"));
		WidgetTree->RootWidget = Root;

		// Dark panel in the middle of the screen
		UBorder* Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Panel"));
		Panel->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.8f));
		Panel->SetPadding(FMargin(30.f, 20.f));
		if (UOverlaySlot* PanelSlot = Root->AddChildToOverlay(Panel))
		{
			PanelSlot->SetHorizontalAlignment(HAlign_Center);
			PanelSlot->SetVerticalAlignment(VAlign_Center);
		}

		UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Box"));
		Panel->SetContent(Box);

		UTextBlock* Title = MakeText(Box, 28);
		Title->SetText(FText::FromString(TEXT("Bonfire - Spend Souls")));
		Title->SetColorAndOpacity(FSlateColor(FLinearColor(1.f, 0.6f, 0.2f)));

		InfoText = MakeText(Box, 18);

		UTextBlock* Label = nullptr;
		MakeButton(Box, Label)->OnClicked.AddDynamic(this, &UBonfireMenuWidget::OnAttackClicked);
		AttackText = Label;

		MakeButton(Box, Label)->OnClicked.AddDynamic(this, &UBonfireMenuWidget::OnHealthClicked);
		HealthText = Label;

		MakeButton(Box, Label)->OnClicked.AddDynamic(this, &UBonfireMenuWidget::OnLeaveClicked);
		Label->SetText(FText::FromString(TEXT("Leave")));

		MessageText = MakeText(Box, 16);
		MessageText->SetColorAndOpacity(FSlateColor(FLinearColor(1.f, 0.4f, 0.4f)));

		Refresh();
	}
	return Super::RebuildWidget();
}

UTextBlock* UBonfireMenuWidget::MakeText(UVerticalBox* Box, int32 Size)
{
	UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	FSlateFontInfo Font = Text->GetFont();
	Font.Size = Size;
	Text->SetFont(Font);
	if (UVerticalBoxSlot* TextSlot = Box->AddChildToVerticalBox(Text))
	{
		TextSlot->SetPadding(FMargin(0.f, 4.f));
		TextSlot->SetHorizontalAlignment(HAlign_Center);
	}
	return Text;
}

UButton* UBonfireMenuWidget::MakeButton(UVerticalBox* Box, UTextBlock*& OutLabel)
{
	UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
	OutLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	FSlateFontInfo Font = OutLabel->GetFont();
	Font.Size = 18;
	OutLabel->SetFont(Font);
	OutLabel->SetColorAndOpacity(FSlateColor(FLinearColor::Black));
	Button->SetContent(OutLabel);
	if (UVerticalBoxSlot* ButtonSlot = Box->AddChildToVerticalBox(Button))
	{
		ButtonSlot->SetPadding(FMargin(0.f, 6.f));
	}
	return Button;
}

AMeleeGameMode* UBonfireMenuWidget::GetMeleeGameMode() const
{
	const UWorld* World = GetWorld();
	return World ? World->GetAuthGameMode<AMeleeGameMode>() : nullptr;
}

void UBonfireMenuWidget::Refresh()
{
	AMeleeGameMode* GameMode = GetMeleeGameMode();
	if (!GameMode || !InfoText)
	{
		return;
	}

	const int32 MaxLevel = GameMode->GetMaxUpgradeLevel();
	InfoText->SetText(FText::FromString(FString::Printf(TEXT("Souls: %d     Upgrade cost: %d"),
		GameMode->GetSoulCount(), GameMode->GetUpgradeCost())));

	const int32 AttackLevel = GameMode->GetAttackLevel();
	AttackText->SetText(FText::FromString(AttackLevel >= MaxLevel
		? FString::Printf(TEXT("Attack  (MAX %d/%d)"), AttackLevel, MaxLevel)
		: FString::Printf(TEXT("Attack +%d%%   (Lv %d/%d)"),
			FMath::RoundToInt(GameMode->GetAttackBonusPerLevel() * 100.f), AttackLevel, MaxLevel)));

	const int32 HealthLevel = GameMode->GetHealthLevel();
	HealthText->SetText(FText::FromString(HealthLevel >= MaxLevel
		? FString::Printf(TEXT("Max Health  (MAX %d/%d)"), HealthLevel, MaxLevel)
		: FString::Printf(TEXT("Max Health +%d   (Lv %d/%d)"),
			FMath::RoundToInt(GameMode->GetHealthBonusPerLevel()), HealthLevel, MaxLevel)));
}

void UBonfireMenuWidget::ShowResult(bool bSuccess, bool bMaxed)
{
	if (MessageText)
	{
		MessageText->SetText(bSuccess ? FText::GetEmpty()
			: FText::FromString(bMaxed ? TEXT("Already at max level") : TEXT("Not enough souls")));
	}
	Refresh();
}

void UBonfireMenuWidget::OnAttackClicked()
{
	if (AMeleeGameMode* GameMode = GetMeleeGameMode())
	{
		const bool bMaxed = GameMode->GetAttackLevel() >= GameMode->GetMaxUpgradeLevel();
		ShowResult(GameMode->UpgradeAttack(), bMaxed);
	}
}

void UBonfireMenuWidget::OnHealthClicked()
{
	if (AMeleeGameMode* GameMode = GetMeleeGameMode())
	{
		const bool bMaxed = GameMode->GetHealthLevel() >= GameMode->GetMaxUpgradeLevel();
		ShowResult(GameMode->UpgradeHealth(), bMaxed);
	}
}

void UBonfireMenuWidget::OnLeaveClicked()
{
	if (AMeleeGameMode* GameMode = GetMeleeGameMode())
	{
		GameMode->PlayClickSound();
		GameMode->CloseUpgradeMenu();
	}
}
