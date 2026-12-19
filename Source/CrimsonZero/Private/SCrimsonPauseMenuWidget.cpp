#include "SCrimsonPauseMenuWidget.h"

#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

void SCrimsonPauseMenuWidget::Construct(const FArguments& InArgs)
{
	OnResumeDelegate = InArgs._OnResume;
	OnSwitchWorldDelegate = InArgs._OnSwitchWorld;
	OnRestartZoneDelegate = InArgs._OnRestartZone;
	OnReturnTitleDelegate = InArgs._OnReturnTitle;
	OnQuitGameDelegate = InArgs._OnQuitGame;
	OnToggleMuteDelegate = InArgs._OnToggleMute;
	OnStepMasterVolumeDelegate = InArgs._OnStepMasterVolume;
	OnStepMusicVolumeDelegate = InArgs._OnStepMusicVolume;
	OnStepSfxVolumeDelegate = InArgs._OnStepSfxVolume;
	OnSelectQualityDelegate = InArgs._OnSelectQuality;
	VolumeSummaryTextAttr = InArgs._VolumeSummaryText;
	QualityLabelTextAttr = InArgs._QualityLabelText;
	IsMutedAttr = InArgs._IsMuted;

	const FLinearColor DimBg(0.01f, 0.01f, 0.02f, 0.72f);
	const FLinearColor PanelBg(0.04f, 0.04f, 0.06f, 0.95f);
	const FLinearColor ButtonBg(0.12f, 0.06f, 0.08f, 0.95f);
	const FLinearColor GoldAccent(0.90f, 0.72f, 0.28f, 1.0f);
	const FLinearColor CrimsonAccent(0.84f, 0.16f, 0.24f, 1.0f);
	const FLinearColor CyanAccent(0.24f, 0.82f, 0.96f, 1.0f);
	const FLinearColor SubtleText(0.85f, 0.85f, 0.90f, 1.0f);
	const FSlateBrush* WhiteBrush = FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));

	auto MakeMenuButton = [&](const FString& Label, const FLinearColor& TextColor, FSimpleDelegate& Delegate)
	{
		return SNew(SButton)
			.ButtonColorAndOpacity(ButtonBg)
			.ContentPadding(FMargin(14.0f, 8.0f))
			.OnClicked_Lambda([&Delegate]() { Delegate.ExecuteIfBound(); return FReply::Handled(); })
			[
				SNew(STextBlock)
				.Text(FText::FromString(Label))
				.Font(FCoreStyle::GetDefaultFontStyle("Bold", 12))
				.ColorAndOpacity(TextColor)
				.Justification(ETextJustify::Center)
			];
	};

	auto MakeSmallBtn = [&](const FString& Label, TFunction<void()> Callback)
	{
		return SNew(SButton)
			.ButtonColorAndOpacity(ButtonBg)
			.ContentPadding(FMargin(10.0f, 4.0f))
			.OnClicked_Lambda([Callback]() { Callback(); return FReply::Handled(); })
			[
				SNew(STextBlock)
				.Text(FText::FromString(Label))
				.Font(FCoreStyle::GetDefaultFontStyle("Bold", 10))
				.ColorAndOpacity(GoldAccent)
			];
	};

	ChildSlot
	[
		SNew(SBorder)
		.BorderImage(WhiteBrush)
		.BorderBackgroundColor(DimBg)
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(SBox)
			.WidthOverride(560.0f)
			[
				SNew(SBorder)
				.BorderImage(WhiteBrush)
				.BorderBackgroundColor(PanelBg)
				.Padding(FMargin(28.0f, 24.0f))
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot()
					.AutoHeight()
					.HAlign(HAlign_Center)
					.Padding(0.0f, 0.0f, 0.0f, 16.0f)
					[
						SNew(STextBlock)
						.Text(FText::FromString(TEXT("PAUSED")))
						.Font(FCoreStyle::GetDefaultFontStyle("Bold", 24))
						.ColorAndOpacity(GoldAccent)
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 8.0f)
					[ MakeMenuButton(TEXT("RESUME"), GoldAccent, OnResumeDelegate) ]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 8.0f)
					[ MakeMenuButton(TEXT("SWITCH HERO / WORLD"), CyanAccent, OnSwitchWorldDelegate) ]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 8.0f)
					[ MakeMenuButton(TEXT("RESTART ZONE"), SubtleText, OnRestartZoneDelegate) ]

					// Audio settings
					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(0.0f, 8.0f, 0.0f, 6.0f)
					[
						SNew(STextBlock)
						.Text(VolumeSummaryTextAttr)
						.Font(FCoreStyle::GetDefaultFontStyle("Bold", 10))
						.ColorAndOpacity(SubtleText)
					]
					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(0.0f, 0.0f, 0.0f, 8.0f)
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 4.0f, 0.0f)
						[ MakeSmallBtn(TEXT("Mst -"), [this]() { OnStepMasterVolumeDelegate.ExecuteIfBound(-0.1f); }) ]
						+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 8.0f, 0.0f)
						[ MakeSmallBtn(TEXT("Mst +"), [this]() { OnStepMasterVolumeDelegate.ExecuteIfBound(0.1f); }) ]
						+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 4.0f, 0.0f)
						[ MakeSmallBtn(TEXT("Mus -"), [this]() { OnStepMusicVolumeDelegate.ExecuteIfBound(-0.1f); }) ]
						+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 8.0f, 0.0f)
						[ MakeSmallBtn(TEXT("Mus +"), [this]() { OnStepMusicVolumeDelegate.ExecuteIfBound(0.1f); }) ]
						+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 4.0f, 0.0f)
						[ MakeSmallBtn(TEXT("SFX -"), [this]() { OnStepSfxVolumeDelegate.ExecuteIfBound(-0.1f); }) ]
						+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 8.0f, 0.0f)
						[ MakeSmallBtn(TEXT("SFX +"), [this]() { OnStepSfxVolumeDelegate.ExecuteIfBound(0.1f); }) ]
						+ SHorizontalBox::Slot().FillWidth(1.0f)
						[
							SNew(SButton)
							.ButtonColorAndOpacity(ButtonBg)
							.ContentPadding(FMargin(8.0f, 4.0f))
							.OnClicked_Lambda([this]() { OnToggleMuteDelegate.ExecuteIfBound(); return FReply::Handled(); })
							[
								SNew(STextBlock)
								.Text(this, &SCrimsonPauseMenuWidget::GetMuteLabel)
								.Font(FCoreStyle::GetDefaultFontStyle("Bold", 10))
								.ColorAndOpacity(CrimsonAccent)
								.Justification(ETextJustify::Center)
							]
						]
					]

					// Graphics quality
					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(0.0f, 2.0f, 0.0f, 6.0f)
					[
						SNew(STextBlock)
						.Text(QualityLabelTextAttr)
						.Font(FCoreStyle::GetDefaultFontStyle("Bold", 10))
						.ColorAndOpacity(SubtleText)
					]
					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(0.0f, 0.0f, 0.0f, 12.0f)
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

					+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 8.0f)
					[ MakeMenuButton(TEXT("RETURN TO TITLE SCREEN"), SubtleText, OnReturnTitleDelegate) ]
					+ SVerticalBox::Slot().AutoHeight()
					[ MakeMenuButton(TEXT("QUIT TO DESKTOP"), CrimsonAccent, OnQuitGameDelegate) ]
				]
			]
		]
	];
}

FText SCrimsonPauseMenuWidget::GetMuteLabel() const
{
	return IsMutedAttr.Get(false) ? FText::FromString(TEXT("UNMUTE")) : FText::FromString(TEXT("MUTE"));
}
