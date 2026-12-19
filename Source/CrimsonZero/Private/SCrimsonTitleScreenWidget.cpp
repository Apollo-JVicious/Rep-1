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
	OnQuitGameDelegate = InArgs._OnQuitGame;
	OnClickSfxDelegate = InArgs._OnClickSfx;
	OnStepMasterVolumeDelegate = InArgs._OnStepMasterVolume;
	OnStepMusicVolumeDelegate = InArgs._OnStepMusicVolume;
	OnStepSfxVolumeDelegate = InArgs._OnStepSfxVolume;
	OnSelectQualityDelegate = InArgs._OnSelectQuality;

	IsMutedAttr = InArgs._IsMuted;
	AudioStatusTextAttr = InArgs._AudioStatusText;
	SaveSummaryTextAttr = InArgs._SaveSummaryText;
	VolumeSummaryTextAttr = InArgs._VolumeSummaryText;
	QualityLabelTextAttr = InArgs._QualityLabelText;

	const FLinearColor ObsidianBg(0.03f, 0.03f, 0.05f, 0.90f);
	const FLinearColor CrimsonAccent(0.78f, 0.12f, 0.18f, 1.0f);
	const FLinearColor GoldAccent(0.90f, 0.72f, 0.28f, 1.0f);
	const FLinearColor CyanAccent(0.24f, 0.82f, 0.96f, 1.0f);
	const FLinearColor SubtleText(0.78f, 0.78f, 0.84f, 1.0f);
	const FLinearColor ButtonBg(0.11f, 0.05f, 0.07f, 0.95f);

	const FSlateBrush* WhiteBrush = FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));

	auto MakeSmallBtn = [&](const FString& Label, TFunction<void()> Callback)
	{
		return SNew(SButton)
			.ButtonColorAndOpacity(ButtonBg)
			.ContentPadding(FMargin(8.0f, 4.0f))
			.OnClicked_Lambda([this, Callback]()
			{
				OnClickSfxDelegate.ExecuteIfBound();
				Callback();
				return FReply::Handled();
			})
			[
				SNew(STextBlock)
				.Text(FText::FromString(Label))
				.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
				.ColorAndOpacity(GoldAccent)
			];
	};

	ChildSlot
	[
		SNew(SOverlay)
		+ SOverlay::Slot()
		.HAlign(HAlign_Left)
		.VAlign(VAlign_Fill)
		[
			SNew(SBox)
			.WidthOverride(540.0f)
			[
				SNew(SBorder)
				.BorderImage(WhiteBrush)
				.BorderBackgroundColor(ObsidianBg)
				.Padding(FMargin(36.0f, 36.0f, 36.0f, 28.0f))
				[
					SNew(SVerticalBox)

					// Crimson top accent bar
					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(0.0f, 0.0f, 0.0f, 12.0f)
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
						.Font(FCoreStyle::GetDefaultFontStyle("Bold", 36))
						.ColorAndOpacity(GoldAccent)
					]

					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(0.0f, 2.0f, 0.0f, 10.0f)
					[
						SNew(STextBlock)
						.Text(FText::FromString(TEXT("RHYTHM-ACTION RPG  ·  v1.0")))
						.Font(FCoreStyle::GetDefaultFontStyle("Bold", 11))
						.ColorAndOpacity(CrimsonAccent)
					]

					// Live SaveGame summary
					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(0.0f, 0.0f, 0.0f, 18.0f)
					[
						SNew(STextBlock)
						.Text(SaveSummaryTextAttr)
						.Font(FCoreStyle::GetDefaultFontStyle("Bold", 10))
						.ColorAndOpacity(CyanAccent)
						.AutoWrapText(true)
					]

					// Start as Zero
					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(0.0f, 0.0f, 0.0f, 10.0f)
					[
						SNew(SButton)
						.ButtonColorAndOpacity(ButtonBg)
						.ContentPadding(FMargin(18.0f, 12.0f))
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
					.Padding(0.0f, 0.0f, 0.0f, 14.0f)
					[
						SNew(SButton)
						.ButtonColorAndOpacity(ButtonBg)
						.ContentPadding(FMargin(18.0f, 12.0f))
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

					// Settings / Controls / Mute / Quit row
					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(0.0f, 0.0f, 0.0f, 12.0f)
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0.0f, 0.0f, 6.0f, 0.0f)
						[
							SNew(SButton)
							.ButtonColorAndOpacity(ButtonBg)
							.ContentPadding(FMargin(4.0f, 6.0f))
							.OnClicked(this, &SCrimsonTitleScreenWidget::HandleToggleSettingsClicked)
							[
								SNew(STextBlock)
								.Text(FText::FromString(TEXT("SETTINGS")))
								.Font(FCoreStyle::GetDefaultFontStyle("Bold", 10))
								.ColorAndOpacity(GoldAccent)
								.Justification(ETextJustify::Center)
							]
						]
						+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0.0f, 0.0f, 6.0f, 0.0f)
						[
							SNew(SButton)
							.ButtonColorAndOpacity(ButtonBg)
							.ContentPadding(FMargin(4.0f, 6.0f))
							.OnClicked(this, &SCrimsonTitleScreenWidget::HandleToggleControlsClicked)
							[
								SNew(STextBlock)
								.Text(FText::FromString(TEXT("CONTROLS")))
								.Font(FCoreStyle::GetDefaultFontStyle("Bold", 10))
								.ColorAndOpacity(CyanAccent)
								.Justification(ETextJustify::Center)
							]
						]
						+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0.0f, 0.0f, 6.0f, 0.0f)
						[
							SNew(SButton)
							.ButtonColorAndOpacity(ButtonBg)
							.ContentPadding(FMargin(4.0f, 6.0f))
							.OnClicked(this, &SCrimsonTitleScreenWidget::HandleToggleMuteClicked)
							[
								SNew(STextBlock)
								.Text(this, &SCrimsonTitleScreenWidget::GetMuteButtonText)
								.Font(FCoreStyle::GetDefaultFontStyle("Bold", 10))
								.ColorAndOpacity(GoldAccent)
								.Justification(ETextJustify::Center)
							]
						]
						+ SHorizontalBox::Slot().FillWidth(1.0f)
						[
							SNew(SButton)
							.ButtonColorAndOpacity(ButtonBg)
							.ContentPadding(FMargin(4.0f, 6.0f))
							.OnClicked(this, &SCrimsonTitleScreenWidget::HandleQuitClicked)
							[
								SNew(STextBlock)
								.Text(FText::FromString(TEXT("QUIT")))
								.Font(FCoreStyle::GetDefaultFontStyle("Bold", 10))
								.ColorAndOpacity(CrimsonAccent)
								.Justification(ETextJustify::Center)
							]
						]
					]

					// Collapsible Settings Panel
					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(0.0f, 0.0f, 0.0f, 10.0f)
					[
						SNew(SBorder)
						.Visibility(this, &SCrimsonTitleScreenWidget::GetSettingsVisibility)
						.BorderImage(WhiteBrush)
						.BorderBackgroundColor(FLinearColor(0.07f, 0.07f, 0.10f, 0.88f))
						.Padding(FMargin(12.0f, 10.0f))
						[
							SNew(SVerticalBox)
							+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 4.0f)
							[
								SNew(STextBlock)
								.Text(VolumeSummaryTextAttr)
								.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
								.ColorAndOpacity(SubtleText)
							]
							+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 8.0f)
							[
								SNew(SHorizontalBox)
								+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 3.0f, 0.0f)
								[ MakeSmallBtn(TEXT("M-"), [this]() { OnStepMasterVolumeDelegate.ExecuteIfBound(-0.1f); }) ]
								+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 6.0f, 0.0f)
								[ MakeSmallBtn(TEXT("M+"), [this]() { OnStepMasterVolumeDelegate.ExecuteIfBound(0.1f); }) ]
								+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 3.0f, 0.0f)
								[ MakeSmallBtn(TEXT("Mus-"), [this]() { OnStepMusicVolumeDelegate.ExecuteIfBound(-0.1f); }) ]
								+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 6.0f, 0.0f)
								[ MakeSmallBtn(TEXT("Mus+"), [this]() { OnStepMusicVolumeDelegate.ExecuteIfBound(0.1f); }) ]
								+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 3.0f, 0.0f)
								[ MakeSmallBtn(TEXT("SFX-"), [this]() { OnStepSfxVolumeDelegate.ExecuteIfBound(-0.1f); }) ]
								+ SHorizontalBox::Slot().AutoWidth()
								[ MakeSmallBtn(TEXT("SFX+"), [this]() { OnStepSfxVolumeDelegate.ExecuteIfBound(0.1f); }) ]
							]
							+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 4.0f)
							[
								SNew(STextBlock)
								.Text(QualityLabelTextAttr)
								.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
								.ColorAndOpacity(SubtleText)
							]
							+ SVerticalBox::Slot().AutoHeight()
							[
								SNew(SHorizontalBox)
								+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0.0f, 0.0f, 4.0f, 0.0f)
								[ MakeSmallBtn(TEXT("Low"), [this]() { OnSelectQualityDelegate.ExecuteIfBound(0); }) ]
								+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0.0f, 0.0f, 4.0f, 0.0f)
								[ MakeSmallBtn(TEXT("Med"), [this]() { OnSelectQualityDelegate.ExecuteIfBound(1); }) ]
								+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0.0f, 0.0f, 4.0f, 0.0f)
								[ MakeSmallBtn(TEXT("High"), [this]() { OnSelectQualityDelegate.ExecuteIfBound(2); }) ]
								+ SHorizontalBox::Slot().FillWidth(1.0f)
								[ MakeSmallBtn(TEXT("Epic"), [this]() { OnSelectQualityDelegate.ExecuteIfBound(3); }) ]
							]
						]
					]

					// Audio status
					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(0.0f, 0.0f, 0.0f, 10.0f)
					[
						SNew(STextBlock)
						.Text(AudioStatusTextAttr)
						.Font(FCoreStyle::GetDefaultFontStyle("Regular", 10))
						.ColorAndOpacity(SubtleText)
						.AutoWrapText(true)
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
						.Visibility(this, &SCrimsonTitleScreenWidget::GetControlsVisibility)
						.BorderImage(WhiteBrush)
						.BorderBackgroundColor(FLinearColor(0.07f, 0.07f, 0.10f, 0.85f))
						.Padding(FMargin(14.0f, 10.0f))
						[
							SNew(STextBlock)
							.Text(FText::FromString(TEXT(
								"CONTROLS\n"
								"WASD: Move  |  Shift: Sprint  |  Space: Jump  |  Ctrl/C: Dash\n"
								"LMB/F: Strike  |  RMB/Q: Cleave/Counter  |  R: Awaken\n"
								"E: Interact/Lore/Shrine  |  Tab: Switch World  |  Esc/P: Pause"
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
	OnClickSfxDelegate.ExecuteIfBound();
	OnStartZeroDelegate.ExecuteIfBound();
	return FReply::Handled();
}

FReply SCrimsonTitleScreenWidget::HandleStartAriaClicked()
{
	OnClickSfxDelegate.ExecuteIfBound();
	OnStartAriaDelegate.ExecuteIfBound();
	return FReply::Handled();
}

FReply SCrimsonTitleScreenWidget::HandleToggleMuteClicked()
{
	OnClickSfxDelegate.ExecuteIfBound();
	OnToggleMuteDelegate.ExecuteIfBound();
	return FReply::Handled();
}

FReply SCrimsonTitleScreenWidget::HandleToggleSettingsClicked()
{
	OnClickSfxDelegate.ExecuteIfBound();
	bShowSettings = !bShowSettings;
	return FReply::Handled();
}

FReply SCrimsonTitleScreenWidget::HandleToggleControlsClicked()
{
	OnClickSfxDelegate.ExecuteIfBound();
	bShowControls = !bShowControls;
	return FReply::Handled();
}

FReply SCrimsonTitleScreenWidget::HandleQuitClicked()
{
	OnClickSfxDelegate.ExecuteIfBound();
	OnQuitGameDelegate.ExecuteIfBound();
	return FReply::Handled();
}

FText SCrimsonTitleScreenWidget::GetMuteButtonText() const
{
	return IsMutedAttr.Get(false)
		? FText::FromString(TEXT("UNMUTE"))
		: FText::FromString(TEXT("MUTE"));
}

EVisibility SCrimsonTitleScreenWidget::GetSettingsVisibility() const
{
	return bShowSettings ? EVisibility::Visible : EVisibility::Collapsed;
}

EVisibility SCrimsonTitleScreenWidget::GetControlsVisibility() const
{
	return bShowControls ? EVisibility::Visible : EVisibility::Collapsed;
}
