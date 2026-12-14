#include "IntroPromptWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/TextBlock.h"

void UIntroPromptWidget::SetPromptText(const FText& InText)
{
	Text = InText;
	if (PromptText)
	{
		PromptText->SetText(Text);
	}
}

TSharedRef<SWidget> UIntroPromptWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UOverlay* Root = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("Root"));
		WidgetTree->RootWidget = Root;

		PromptText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Prompt"));
		FSlateFontInfo Font = PromptText->GetFont();
		Font.Size = 22;
		PromptText->SetFont(Font);
		PromptText->SetText(Text);
		PromptText->SetColorAndOpacity(FSlateColor(FLinearColor(1.f, 0.85f, 0.6f)));
		PromptText->SetShadowOffset(FVector2D(1.f, 1.f));
		PromptText->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.8f));
		PromptText->SetRenderOpacity(0.f);

		if (UOverlaySlot* TextSlot = Root->AddChildToOverlay(PromptText))
		{
			TextSlot->SetHorizontalAlignment(HAlign_Center);
			TextSlot->SetVerticalAlignment(VAlign_Bottom);
			TextSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 80.f));
		}
	}
	return Super::RebuildWidget();
}

void UIntroPromptWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	if (PromptText)
	{
		Age += InDeltaTime;
		// Fade in over 1s, then pulse gently
		const float FadeIn = FMath::Clamp(Age, 0.f, 1.f);
		const float Pulse = 0.65f + 0.35f * FMath::Cos(Age * 2.5f);
		PromptText->SetRenderOpacity(FadeIn * Pulse);
	}
}
