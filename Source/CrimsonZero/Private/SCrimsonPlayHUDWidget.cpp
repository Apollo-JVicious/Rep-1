#include "SCrimsonPlayHUDWidget.h"

#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Notifications/SProgressBar.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

void SCrimsonPlayHUDWidget::Construct(const FArguments& InArgs)
{
	HeroAndZoneTextAttr = InArgs._HeroAndZoneText;
	ProgressStatsTextAttr = InArgs._ProgressStatsText;
	BossNameTextAttr = InArgs._BossNameText;
	BossHealthPercentAttr = InArgs._BossHealthPercent;
	BossBarVisibilityAttr = InArgs._BossBarVisibility;
	StyleRankTextAttr = InArgs._StyleRankText;
	BeatIndicatorTextAttr = InArgs._BeatIndicatorText;
	TrackNameTextAttr = InArgs._TrackNameText;
	HealthPercentAttr = InArgs._HealthPercent;
	HealthTextAttr = InArgs._HealthText;
	ResonancePercentAttr = InArgs._ResonancePercent;
	ResonanceTextAttr = InArgs._ResonanceText;
	AwakeningBadgeVisibilityAttr = InArgs._AwakeningBadgeVisibility;
	TelegraphBannerVisibilityAttr = InArgs._TelegraphBannerVisibility;
	WaveBannerTextAttr = InArgs._WaveBannerText;
	WaveBannerVisibilityAttr = InArgs._WaveBannerVisibility;
	DefeatOverlayVisibilityAttr = InArgs._DefeatOverlayVisibility;
	VictoryTitleTextAttr = InArgs._VictoryTitleText;
	VictoryDetailsTextAttr = InArgs._VictoryDetailsText;
	VictoryNewHighScoreVisibilityAttr = InArgs._VictoryNewHighScoreVisibility;
	VictoryBannerVisibilityAttr = InArgs._VictoryBannerVisibility;
	HitPopupTextAttr = InArgs._HitPopupText;
	HitPopupVisibilityAttr = InArgs._HitPopupVisibility;
	DoorPromptTextAttr = InArgs._DoorPromptText;
	DoorPromptVisibilityAttr = InArgs._DoorPromptVisibility;

	const FLinearColor PanelBg(0.03f, 0.03f, 0.05f, 0.80f);
	const FLinearColor GoldAccent(0.90f, 0.72f, 0.28f, 1.0f);
	const FLinearColor CrimsonAccent(0.84f, 0.16f, 0.24f, 1.0f);
	const FLinearColor CyanAccent(0.24f, 0.82f, 0.96f, 1.0f);
	const FLinearColor SubtleText(0.85f, 0.85f, 0.90f, 1.0f);
	const FSlateBrush* WhiteBrush = FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));

	ChildSlot
	[
		SNew(SOverlay)

		// Top-Left: Hero + Zone + Shards/Defeated + Awakening Badge
		+ SOverlay::Slot()
		.HAlign(HAlign_Left)
		.VAlign(VAlign_Top)
		.Padding(24.0f, 20.0f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot()
			.AutoHeight()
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
						.Text(HeroAndZoneTextAttr)
						.Font(FCoreStyle::GetDefaultFontStyle("Bold", 14))
						.ColorAndOpacity(GoldAccent)
					]
					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(0.0f, 3.0f, 0.0f, 0.0f)
					[
						SNew(STextBlock)
						.Text(ProgressStatsTextAttr)
						.Font(FCoreStyle::GetDefaultFontStyle("Bold", 11))
						.ColorAndOpacity(CyanAccent)
					]
				]
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(0.0f, 8.0f, 0.0f, 0.0f)
			[
				SNew(SBorder)
				.Visibility(AwakeningBadgeVisibilityAttr)
				.BorderImage(WhiteBrush)
				.BorderBackgroundColor(FLinearColor(0.35f, 0.04f, 0.06f, 0.92f))
				.Padding(FMargin(14.0f, 6.0f))
				[
					SNew(STextBlock)
					.Text(FText::FromString(TEXT("CRIMSON AWAKENING ACTIVE")))
					.Font(FCoreStyle::GetDefaultFontStyle("Bold", 11))
					.ColorAndOpacity(GoldAccent)
				]
			]
		]

		// Top-Center: Boss HP Bar + Telegraph Sight Focus Banner + Wave Banner
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Top)
		.Padding(0.0f, 20.0f, 0.0f, 0.0f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot()
			.AutoHeight()
			.HAlign(HAlign_Center)
			[
				SNew(SBox)
				.WidthOverride(420.0f)
				.Visibility(BossBarVisibilityAttr)
				[
					SNew(SBorder)
					.BorderImage(WhiteBrush)
					.BorderBackgroundColor(PanelBg)
					.Padding(FMargin(16.0f, 10.0f))
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot()
						.AutoHeight()
						.HAlign(HAlign_Center)
						.Padding(0.0f, 0.0f, 0.0f, 6.0f)
						[
							SNew(STextBlock)
							.Text(BossNameTextAttr)
							.Font(FCoreStyle::GetDefaultFontStyle("Bold", 13))
							.ColorAndOpacity(GoldAccent)
						]
						+ SVerticalBox::Slot()
						.AutoHeight()
						[
							SNew(SBox)
							.HeightOverride(12.0f)
							[
								SNew(SProgressBar)
								.Percent(BossHealthPercentAttr)
								.FillColorAndOpacity(CrimsonAccent)
							]
						]
					]
				]
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			.HAlign(HAlign_Center)
			.Padding(0.0f, 10.0f, 0.0f, 0.0f)
			[
				SNew(SBorder)
				.Visibility(WaveBannerVisibilityAttr)
				.BorderImage(WhiteBrush)
				.BorderBackgroundColor(FLinearColor(0.14f, 0.04f, 0.06f, 0.90f))
				.Padding(FMargin(22.0f, 8.0f))
				[
					SNew(STextBlock)
					.Text(WaveBannerTextAttr)
					.Font(FCoreStyle::GetDefaultFontStyle("Bold", 15))
					.ColorAndOpacity(GoldAccent)
				]
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			.HAlign(HAlign_Center)
			.Padding(0.0f, 10.0f, 0.0f, 0.0f)
			[
				SNew(SBorder)
				.Visibility(TelegraphBannerVisibilityAttr)
				.BorderImage(WhiteBrush)
				.BorderBackgroundColor(FLinearColor(0.04f, 0.16f, 0.24f, 0.92f))
				.Padding(FMargin(20.0f, 8.0f))
				[
					SNew(STextBlock)
					.Text(FText::FromString(TEXT("[RMB/Q] TELEGRAPH SIGHT — MANA-CANCELLATION COUNTER!")))
					.Font(FCoreStyle::GetDefaultFontStyle("Bold", 13))
					.ColorAndOpacity(CyanAccent)
				]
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

		// Center Overlay: End-of-Trial Summary Overlay
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(SBorder)
			.Visibility(VictoryBannerVisibilityAttr)
			.BorderImage(WhiteBrush)
			.BorderBackgroundColor(FLinearColor(0.04f, 0.03f, 0.06f, 0.92f))
			.Padding(FMargin(36.0f, 24.0f))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot()
				.AutoHeight()
				.HAlign(HAlign_Center)
				[
					SNew(STextBlock)
					.Text(VictoryTitleTextAttr)
					.Font(FCoreStyle::GetDefaultFontStyle("Bold", 20))
					.ColorAndOpacity(GoldAccent)
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.HAlign(HAlign_Center)
				.Padding(0.0f, 6.0f, 0.0f, 0.0f)
				[
					SNew(STextBlock)
					.Visibility(VictoryNewHighScoreVisibilityAttr)
					.Text(FText::FromString(TEXT("★ NEW HIGH SCORE! ★")))
					.Font(FCoreStyle::GetDefaultFontStyle("Bold", 14))
					.ColorAndOpacity(CrimsonAccent)
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.HAlign(HAlign_Center)
				.Padding(0.0f, 8.0f, 0.0f, 0.0f)
				[
					SNew(STextBlock)
					.Text(VictoryDetailsTextAttr)
					.Font(FCoreStyle::GetDefaultFontStyle("Bold", 12))
					.ColorAndOpacity(CyanAccent)
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.HAlign(HAlign_Center)
				.Padding(0.0f, 8.0f, 0.0f, 0.0f)
				[
					SNew(STextBlock)
					.Text(FText::FromString(TEXT("Return to Shrine [E] to replay or [Tab] to switch hero")))
					.Font(FCoreStyle::GetDefaultFontStyle("Regular", 11))
					.ColorAndOpacity(SubtleText)
				]
			]
		]

		// Center Overlay: Defeat / Respawn
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(SBorder)
			.Visibility(DefeatOverlayVisibilityAttr)
			.BorderImage(WhiteBrush)
			.BorderBackgroundColor(FLinearColor(0.18f, 0.02f, 0.04f, 0.94f))
			.Padding(FMargin(36.0f, 22.0f))
			[
				SNew(STextBlock)
				.Text(FText::FromString(TEXT("FALLEN — RETURNING TO SANCTUARY...")))
				.Font(FCoreStyle::GetDefaultFontStyle("Bold", 22))
				.ColorAndOpacity(CrimsonAccent)
			]
		]

		// Bottom-Left: HP & Resonance Bars
		+ SOverlay::Slot()
		.HAlign(HAlign_Left)
		.VAlign(VAlign_Bottom)
		.Padding(24.0f, 0.0f, 0.0f, 20.0f)
		[
			SNew(SBox)
			.WidthOverride(280.0f)
			[
				SNew(SBorder)
				.BorderImage(WhiteBrush)
				.BorderBackgroundColor(PanelBg)
				.Padding(FMargin(14.0f, 10.0f))
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot()
					.AutoHeight()
					[
						SNew(STextBlock)
						.Text(HealthTextAttr)
						.Font(FCoreStyle::GetDefaultFontStyle("Bold", 10))
						.ColorAndOpacity(SubtleText)
					]
					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(0.0f, 3.0f, 0.0f, 8.0f)
					[
						SNew(SBox)
						.HeightOverride(10.0f)
						[
							SNew(SProgressBar)
							.Percent(HealthPercentAttr)
							.FillColorAndOpacity(CrimsonAccent)
						]
					]
					+ SVerticalBox::Slot()
					.AutoHeight()
					[
						SNew(STextBlock)
						.Text(ResonanceTextAttr)
						.Font(FCoreStyle::GetDefaultFontStyle("Bold", 10))
						.ColorAndOpacity(CyanAccent)
					]
					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(0.0f, 3.0f, 0.0f, 0.0f)
					[
						SNew(SBox)
						.HeightOverride(10.0f)
						[
							SNew(SProgressBar)
							.Percent(ResonancePercentAttr)
							.FillColorAndOpacity(CyanAccent)
						]
					]
				]
			]
		]

		// Bottom-Center: Transient Hit Popup + [E] Prompt + Controls Bar
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Bottom)
		.Padding(0.0f, 0.0f, 0.0f, 20.0f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot()
			.AutoHeight()
			.HAlign(HAlign_Center)
			.Padding(0.0f, 0.0f, 0.0f, 8.0f)
			[
				SNew(SBorder)
				.Visibility(HitPopupVisibilityAttr)
				.BorderImage(WhiteBrush)
				.BorderBackgroundColor(FLinearColor(0.18f, 0.04f, 0.08f, 0.90f))
				.Padding(FMargin(18.0f, 6.0f))
				[
					SNew(STextBlock)
					.Text(HitPopupTextAttr)
					.Font(FCoreStyle::GetDefaultFontStyle("Bold", 14))
					.ColorAndOpacity(GoldAccent)
				]
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			.HAlign(HAlign_Center)
			.Padding(0.0f, 0.0f, 0.0f, 8.0f)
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
					.Text(FText::FromString(TEXT("WASD: Move | Shift: Sprint | Space: Jump | LMB/F: Strike | RMB/Q: Cleave | Ctrl/C: Dash | R: Awaken | E: Interact | Tab: World | Esc/P: Pause")))
					.Font(FCoreStyle::GetDefaultFontStyle("Regular", 10))
					.ColorAndOpacity(SubtleText)
				]
			]
		]
	];
}
