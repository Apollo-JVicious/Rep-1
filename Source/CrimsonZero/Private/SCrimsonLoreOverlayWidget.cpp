#include "SCrimsonLoreOverlayWidget.h"

#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

void SCrimsonLoreOverlayWidget::Construct(const FArguments& InArgs)
{
	OnCloseDelegate = InArgs._OnClose;

	const FLinearColor DimBg(0.01f, 0.01f, 0.02f, 0.72f);
	const FLinearColor PanelBg(0.04f, 0.04f, 0.06f, 0.96f);
	const FLinearColor GoldAccent(0.90f, 0.72f, 0.28f, 1.0f);
	const FLinearColor CyanAccent(0.24f, 0.82f, 0.96f, 1.0f);
	const FLinearColor SubtleText(0.88f, 0.88f, 0.92f, 1.0f);
	const FLinearColor ButtonBg(0.12f, 0.06f, 0.08f, 0.95f);
	const FSlateBrush* WhiteBrush = FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));

	ChildSlot
	[
		SNew(SBorder)
		.BorderImage(WhiteBrush)
		.BorderBackgroundColor(DimBg)
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(SBox)
			.WidthOverride(620.0f)
			.HeightOverride(420.0f)
			[
				SNew(SBorder)
				.BorderImage(WhiteBrush)
				.BorderBackgroundColor(PanelBg)
				.Padding(FMargin(28.0f, 24.0f))
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot()
					.AutoHeight()
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot()
						.FillWidth(1.0f)
						[
							SNew(STextBlock)
							.Text(InArgs._LoreTitle)
							.Font(FCoreStyle::GetDefaultFontStyle("Bold", 20))
							.ColorAndOpacity(GoldAccent)
						]
						+ SHorizontalBox::Slot()
						.AutoWidth()
						.VAlign(VAlign_Center)
						[
							SNew(STextBlock)
							.Text(InArgs._LoreCountText)
							.Font(FCoreStyle::GetDefaultFontStyle("Bold", 12))
							.ColorAndOpacity(CyanAccent)
						]
					]
					+ SVerticalBox::Slot()
					.FillHeight(1.0f)
					.Padding(0.0f, 16.0f, 0.0f, 16.0f)
					[
						SNew(SScrollBox)
						+ SScrollBox::Slot()
						[
							SNew(STextBlock)
							.Text(InArgs._LoreBody)
							.Font(FCoreStyle::GetDefaultFontStyle("Regular", 13))
							.ColorAndOpacity(SubtleText)
							.AutoWrapText(true)
						]
					]
					+ SVerticalBox::Slot()
					.AutoHeight()
					.HAlign(HAlign_Center)
					[
						SNew(SButton)
						.ButtonColorAndOpacity(ButtonBg)
						.ContentPadding(FMargin(24.0f, 10.0f))
						.OnClicked_Lambda([this]() { OnCloseDelegate.ExecuteIfBound(); return FReply::Handled(); })
						[
							SNew(STextBlock)
							.Text(FText::FromString(TEXT("[E / Esc] Close")))
							.Font(FCoreStyle::GetDefaultFontStyle("Bold", 12))
							.ColorAndOpacity(GoldAccent)
						]
					]
				]
			]
		]
	];
}
