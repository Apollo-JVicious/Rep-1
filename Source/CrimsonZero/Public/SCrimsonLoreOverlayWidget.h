#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

/**
 * SCrimsonLoreOverlayWidget
 *
 * Styled modal displaying discovered LoreTitle, scrollable LoreBody,
 * Lore X / 6 progress counter, and [E / Esc] Close button.
 */
class CRIMSONZERO_API SCrimsonLoreOverlayWidget : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SCrimsonLoreOverlayWidget)
		: _LoreTitle(FText::FromString(TEXT("Archive Entry")))
		, _LoreBody(FText::GetEmpty())
		, _LoreCountText(FText::FromString(TEXT("Lore 1 / 6")))
	{}
		SLATE_EVENT(FSimpleDelegate, OnClose)
		SLATE_ATTRIBUTE(FText, LoreTitle)
		SLATE_ATTRIBUTE(FText, LoreBody)
		SLATE_ATTRIBUTE(FText, LoreCountText)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	FSimpleDelegate OnCloseDelegate;
};
