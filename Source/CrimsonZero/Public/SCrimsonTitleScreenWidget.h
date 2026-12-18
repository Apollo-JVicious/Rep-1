#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

/**
 * SCrimsonTitleScreenWidget
 *
 * Obsidian/crimson/gold left-aligned (~480px) title overlay leaving the right
 * ~65% of the viewport clear for the 3D L_TitleScreen diorama.
 */
class CRIMSONZERO_API SCrimsonTitleScreenWidget : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SCrimsonTitleScreenWidget)
		: _IsMuted(false)
		, _AudioStatusText(FText::FromString(TEXT("Audio: Active (MUS_Title_96BPM_Am_Main)")))
	{}
		SLATE_EVENT(FSimpleDelegate, OnStartZero)
		SLATE_EVENT(FSimpleDelegate, OnStartAria)
		SLATE_EVENT(FSimpleDelegate, OnToggleMute)
		SLATE_ATTRIBUTE(bool, IsMuted)
		SLATE_ATTRIBUTE(FText, AudioStatusText)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	FSimpleDelegate OnStartZeroDelegate;
	FSimpleDelegate OnStartAriaDelegate;
	FSimpleDelegate OnToggleMuteDelegate;
	TAttribute<bool> IsMutedAttr;
	TAttribute<FText> AudioStatusTextAttr;

	FReply HandleStartZeroClicked();
	FReply HandleStartAriaClicked();
	FReply HandleToggleMuteClicked();
	FText GetMuteButtonText() const;
};
