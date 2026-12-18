#include "SCrimsonPlayHUDWidget.h"

#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

void SCrimsonPlayHUDWidget::Construct(const FArguments& InArgs)
{
	HeroAndZoneTextAttr = InArgs._HeroAndZoneText;
	StyleRankTextAttr = InArgs._StyleRankText;
	BeatIndicatorTextAttr = InArgs._BeatIndicatorText;
	TrackNameTextAttr = InArgs._TrackNameText;
	DoorPromptTextAttr = InArgs._DoorPromptText;
	DoorPromptVisibilityAttr = InArgs._DoorPromptVisibility;

	const FLinearColor PanelBg(0.03f, 0.03f, 0.05f, 0.78f);
	const FLinearColor GoldAccent(0.90f, 0.72f, 0.28f, 1.0f);
	const FLinearColor CrimsonAccent(0.84f, 0.16f, 0.24f, 1.0f);
	const FLinearColor SubtleText(0.85f, 0.85f, 0.90f, 1.0f);
	const FSlateBrush* WhiteBrush = FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));

	ChildSlot
	[
		SNew(SOverlay)

		// Top-Left: Hero + Zone banner
		+ SOverlay::Slot()
		.HAlign(HAlign_Left)
		.VAlign(VAlign_Top)
		.Padding(24.0f, 20.0f)
		[
			SNew(SBorder)
			.BorderImage(WhiteBrush)
			.BorderBackgroundColor(PanelBg)
			.Padding(FMargin(16.0f, 10.0f))
			[
				SNew(STextBlock)
				.Text(HeroAndZoneTextAttr)
				.Font(FCoreStyle::GetDefaultFontStyle("Bold", 14))
				.ColorAndOpacity(GoldAccent)
			]
		]

		// Top-Right: Style Rank + Beat Indicator + Track Name
		+ SOverlay::Slot()
		.HAlign(HAlign_Right)
		.VAlign(VAlign_Top)
		.Padding(24.0f, 20.0f)
		[
			SNew(SBorder)
			.BorderImage(WhiteBrush)
			.BorderBackgroundColor(PanelBg)
			.Padding(FMargin(16.0f, 10.0f))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot()
				.AutoHeight()
				[
					SNew(STextBlock)
					.Text(StyleRankTextAttr)
					.Font(FCoreStyle::GetDefaultFontStyle("Bold", 16))
					.ColorAndOpacity(CrimsonAccent)
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(0.0f, 2.0f, 0.0f, 0.0f)
				[
					SNew(STextBlock)
					.Text(BeatIndicatorTextAttr)
					.Font(FCoreStyle::GetDefaultFontStyle("Bold", 11))
					.ColorAndOpacity(GoldAccent)
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(0.0f, 2.0f, 0.0f, 0.0f)
				[
					SNew(STextBlock)
					.Text(TrackNameTextAttr)
					.Font(FCoreStyle::GetDefaultFontStyle("Regular", 10))
					.ColorAndOpacity(SubtleText)
				]
			]
		]

		// Bottom-Center: [E] Door Prompt + Compact Controls Bar
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Bottom)
		.Padding(0.0f, 0.0f, 0.0f, 20.0f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot()
			.AutoHeight()
			.HAlign(HAlign_Center)
			.Padding(0.0f, 0.0f, 0.0f, 10.0f)
			[
				SNew(SBorder)
				.Visibility(DoorPromptVisibilityAttr)
				.BorderImage(WhiteBrush)
				.BorderBackgroundColor(FLinearColor(0.14f, 0.04f, 0.06f, 0.90f))
				.Padding(FMargin(18.0f, 8.0f))
				[
					SNew(STextBlock)
					.Text(DoorPromptTextAttr)
					.Font(FCoreStyle::GetDefaultFontStyle("Bold", 13))
					.ColorAndOpacity(GoldAccent)
				]
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			.HAlign(HAlign_Center)
			[
				SNew(SBorder)
				.BorderImage(WhiteBrush)
				.BorderBackgroundColor(PanelBg)
				.Padding(FMargin(16.0f, 6.0f))
				[
					SNew(STextBlock)
					.Text(FText::FromString(TEXT("WASD: Move | Shift: Sprint | Space: Jump | LMB: Attack | E: Door | Tab: Switch World | F9: Title")))
					.Font(FCoreStyle::GetDefaultFontStyle("Regular", 10))
					.ColorAndOpacity(SubtleText)
				]
			]
		]
	];
}
