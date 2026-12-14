#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "IntroPromptWidget.generated.h"

class UTextBlock;

// Blinking "Press any key" line at the bottom of the screen, built in C++ (no UMG asset).
UCLASS()
class MELEECOMBATESYSTEM_API UIntroPromptWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetPromptText(const FText& InText);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	UPROPERTY()
	TObjectPtr<UTextBlock> PromptText;

	FText Text = FText::FromString(TEXT("Press any key"));
	float Age = 0.f;
};
