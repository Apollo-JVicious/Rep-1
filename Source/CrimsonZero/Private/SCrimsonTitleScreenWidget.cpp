#include "SCrimsonTitleScreenWidget.h"

#include "Styling/CoreStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

void SCrimsonTitleScreenWidget::Construct(const FArguments& InArgs)
{
	OnStartZeroDelegate = InArgs._OnStartZero;
	OnStartAriaDelegate = InArgs._OnStartAria;
	OnToggleMuteDelegate = InArgs._OnToggleMute;
	IsMutedAttr = InArgs._IsMuted;
	AudioStatusTextAttr = InArgs._AudioStatusText;

	const FLinearColor ObsidianBg(0.03f, 0.03f, 0.05f, 0.90f);
	const FLinearColor CrimsonAccent(0.78f, 0.12f, 0.18f, 1.0f);
	const FLinearColor GoldAccent(0.90f, 0.72f, 0.28f, 1.0f);
	const FLinearColor SubtleText(0.78f, 0.78f, 0.84f, 1.0f);
	const FLinearColor ButtonBg(0.11f, 0.05f, 0.07f, 0.95f);

	const FSlateBrush* WhiteBrush = FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));

	ChildSlot
	[
		SNew(SOverlay)
		+ SOverlay::Slot()
		.HAlign(HAlign_Left)
		.VAlign(VAlign_Fill)
		[
			SNew(SBox)
			.WidthOverride(480.0f)
			[
				SNew(SBorder)
				.BorderImage(WhiteBrush)
				.BorderBackgroundColor(ObsidianBg)
				.Padding(FMargin(36.0f, 44.0f, 36.0f, 36.0f))
				[
					SNew(SVerticalBox)

					// Crimson top accent bar
					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(0.0f, 0.0f, 0.0f, 16.0f)
					[
						SNew(SBox)
						.HeightOverride(4.0f)
						[
							SNew(SImage)
							.Image(WhiteBrush)
							.ColorAndOpacity(CrimsonAccent)
						]
					]

					// Title
					+ SVerticalBox::Slot()
					.AutoHeight()
					[
						SNew(STextBlock)
						.Text(FText::FromString(TEXT("CRIMSON ZERO")))
						.Font(FCoreStyle::GetDefaultFontStyle("Bold", 38))
						.ColorAndOpacity(GoldAccent)
					]

					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(0.0f, 4.0f, 0.0f, 28.0f)
					[
						SNew(STextBlock)
						.Text(FText::FromString(TEXT("RHYTHM-ACTION VERTICAL SLICE")))
						.Font(FCoreStyle::GetDefaultFontStyle("Bold", 12))
						.ColorAndOpacity(CrimsonAccent)
					]

					// Start as Zero
					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(0.0f, 0.0f, 0.0f, 12.0f)
					[
						SNew(SButton)
						.ButtonColorAndOpacity(ButtonBg)
						.ContentPadding(FMargin(18.0f, 14.0f))
						.OnClicked(this, &SCrimsonTitleScreenWidget::HandleStartZeroClicked)
						[
							SNew(SVerticalBox)
							+ SVerticalBox::Slot()
							.AutoHeight()
							[
								SNew(STextBlock)
								.Text(FText::FromString(TEXT("START AS ZERO")))
								.Font(FCoreStyle::GetDefaultFontStyle("Bold", 16))
								.ColorAndOpacity(GoldAccent)
							]
							+ SVerticalBox::Slot()
							.AutoHeight()
							[
								SNew(STextBlock)
								.Text(FText::FromString(TEXT("[1] Lumeris Academy — Room 9 & Courtyard")))
								.Font(FCoreStyle::GetDefaultFontStyle("Regular", 10))
								.ColorAndOpacity(SubtleText)
							]
						]
					]

					// Start as Aria
					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(0.0f, 0.0f, 0.0f, 24.0f)
					[
						SNew(SButton)
						.ButtonColorAndOpacity(ButtonBg)
						.ContentPadding(FMargin(18.0f, 14.0f))
						.OnClicked(this, &SCrimsonTitleScreenWidget::HandleStartAriaClicked)
						[
							SNew(SVerticalBox)
							+ SVerticalBox::Slot()
							.AutoHeight()
							[
								SNew(STextBlock)
								.Text(FText::FromString(TEXT("START AS ARIA")))
								.Font(FCoreStyle::GetDefaultFontStyle("Bold", 16))
								.ColorAndOpacity(CrimsonAccent)
							]
							+ SVerticalBox::Slot()
							.AutoHeight()
							[
								SNew(STextBlock)
								.Text(FText::FromString(TEXT("[2] Crimson Forest — Woodland Cabin & Valley")))
								.Font(FCoreStyle::GetDefaultFontStyle("Regular", 10))
								.ColorAndOpacity(SubtleText)
							]
						]
					]

					// Audio status + Mute button
					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(0.0f, 0.0f, 0.0f, 18.0f)
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot()
						.FillWidth(1.0f)
						.VAlign(VAlign_Center)
						[
							SNew(STextBlock)
							.Text(AudioStatusTextAttr)
							.Font(FCoreStyle::GetDefaultFontStyle("Regular", 10))
							.ColorAndOpacity(SubtleText)
							.AutoWrapText(true)
						]
						+ SHorizontalBox::Slot()
						.AutoWidth()
						.Padding(12.0f, 0.0f, 0.0f, 0.0f)
						[
							SNew(SButton)
							.ButtonColorAndOpacity(ButtonBg)
							.ContentPadding(FMargin(12.0f, 6.0f))
							.OnClicked(this, &SCrimsonTitleScreenWidget::HandleToggleMuteClicked)
							[
								SNew(STextBlock)
								.Text(this, &SCrimsonTitleScreenWidget::GetMuteButtonText)
								.Font(FCoreStyle::GetDefaultFontStyle("Bold", 10))
								.ColorAndOpacity(GoldAccent)
							]
						]
					]

					+ SVerticalBox::Slot()
					.FillHeight(1.0f)
					[
						SNew(SSpacer)
					]

					// Controls guide
					+ SVerticalBox::Slot()
					.AutoHeight()
					[
						SNew(SBorder)
						.BorderImage(WhiteBrush)
						.BorderBackgroundColor(FLinearColor(0.07f, 0.07f, 0.10f, 0.85f))
						.Padding(FMargin(14.0f, 12.0f))
						[
							SNew(STextBlock)
							.Text(FText::FromString(TEXT(
								"CONTROLS\n"
								"WASD: Move   |   Left Shift: Sprint   |   Space: Jump\n"
								"LMB: Beat Attack   |   E: Open Door   |   Tab: Switch World\n"
								"F9 / BackSpace: Return to Title   |   1 / 2: Quick Start"
							)))
							.Font(FCoreStyle::GetDefaultFontStyle("Regular", 10))
							.ColorAndOpacity(SubtleText)
							.AutoWrapText(true)
						]
					]
				]
			]
		]
	];
}

FReply SCrimsonTitleScreenWidget::HandleStartZeroClicked()
{
	OnStartZeroDelegate.ExecuteIfBound();
	return FReply::Handled();
}

FReply SCrimsonTitleScreenWidget::HandleStartAriaClicked()
{
	OnStartAriaDelegate.ExecuteIfBound();
	return FReply::Handled();
}

FReply SCrimsonTitleScreenWidget::HandleToggleMuteClicked()
{
	OnToggleMuteDelegate.ExecuteIfBound();
	return FReply::Handled();
}

FText SCrimsonTitleScreenWidget::GetMuteButtonText() const
{
	return IsMutedAttr.Get(false)
		? FText::FromString(TEXT("UNMUTE"))
		: FText::FromString(TEXT("MUTE"));
}
