#include "UI/SCityMenuOverlay.h"

#include "Game/CityGameState.h"
#include "Game/CityLanDiscovery.h"
#include "Game/CityPlayerController.h"
#include "UI/CityProfileSubsystem.h"

#include "CityPawnVisual.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Input/SMenuAnchor.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SWidgetSwitcher.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
    FLinearColor Srgb(uint8 R, uint8 G, uint8 B, uint8 A = 255)
    {
        return FLinearColor::FromSRGBColor(FColor(R, G, B, A));
    }
}

TSharedRef<SWidget> SCityMenuOverlay::MakeRoundedButton(
    const FText& Label,
    const FLinearColor& BgColor,
    const FLinearColor& TextColor,
    int32 FontSize,
    const FMargin& Padding,
    FOnClicked OnClicked,
    bool bBold) const
{
    return SNew(SButton)
        .ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("NoBorder"))
        .ContentPadding(0.0f)
        .OnClicked(OnClicked)
        [
            SNew(SBorder)
            .BorderImage(&ButtonBrush)
            .BorderBackgroundColor(BgColor)
            .Padding(Padding)
            .HAlign(HAlign_Center)
            .VAlign(VAlign_Center)
            [
                SNew(STextBlock)
                .Text(Label)
                .Font(FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", FontSize))
                .ColorAndOpacity(TextColor)
            ]
        ];
}

TSharedRef<SWidget> SCityMenuOverlay::MakeToggleButton(
    TAttribute<FText> LabelAttr,
    TAttribute<FSlateColor> BgColorAttr,
    int32 FontSize,
    const FMargin& Padding,
    FOnClicked OnClicked) const
{
    return SNew(SButton)
        .ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("NoBorder"))
        .ContentPadding(0.0f)
        .OnClicked(OnClicked)
        [
            SNew(SBorder)
            .BorderImage(&ButtonBrush)
            .BorderBackgroundColor(BgColorAttr)
            .Padding(Padding)
            .HAlign(HAlign_Center)
            .VAlign(VAlign_Center)
            [
                SNew(STextBlock)
                .Text(LabelAttr)
                .Font(FCoreStyle::GetDefaultFontStyle("Bold", FontSize))
                .ColorAndOpacity(FLinearColor::White)
            ]
        ];
}

TSharedRef<SWidget> SCityMenuOverlay::BuildThemeDropdownMenu()
{
    return SNew(SBox)
        .MinDesiredWidth(240.0f)
        [
            SNew(SBorder)
            .BorderImage(&PopupBrush)
            .BorderBackgroundColor(Srgb(212, 172, 68, 220))
            .Padding(FMargin(1.5f))
            [
                SNew(SBorder)
                .BorderImage(&PopupBrush)
                .BorderBackgroundColor(Srgb(14, 24, 42, 248))
                .Padding(FMargin(8.0f, 8.0f))
                [
                    SNew(SVerticalBox)
                    + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 2.0f)
                    [
                        MakeRoundedButton(
                            FText::FromString(TEXT("Dünya Turu")),
                            Srgb(32, 108, 138), FLinearColor::White, 10, FMargin(12.0f, 8.0f),
                            FOnClicked::CreateSP(this, &SCityMenuOverlay::OnSelectThemeClicked, ECityBoardTheme::WorldTour), true)
                    ]
                    + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 2.0f)
                    [
                        MakeRoundedButton(
                            FText::FromString(TEXT("Avrupa")),
                            Srgb(42, 84, 146), FLinearColor::White, 10, FMargin(12.0f, 8.0f),
                            FOnClicked::CreateSP(this, &SCityMenuOverlay::OnSelectThemeClicked, ECityBoardTheme::Europe), true)
                    ]
                    + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 2.0f)
                    [
                        SNew(SBorder)
                        .BorderImage(&ButtonBrush)
                        .BorderBackgroundColor(Srgb(36, 42, 56))
                        .Padding(FMargin(12.0f, 8.0f))
                        .HAlign(HAlign_Center)
                        [
                            SNew(STextBlock)
                            .Text(FText::FromString(TEXT("Türkiye Turu (Yakında)")))
                            .Font(FCoreStyle::GetDefaultFontStyle("Italic", 10))
                            .ColorAndOpacity(Srgb(146, 156, 174))
                        ]
                    ]
                ]
            ]
        ];
}

void SCityMenuOverlay::Construct(const FArguments& InArgs)
{
    OwningPC = InArgs._OwningPC;

    ChildSlot
    [
        SNew(SBox)
        .Visibility(this, &SCityMenuOverlay::GetOverlayVisibility)
        [
            SNew(SOverlay)
            + SOverlay::Slot()
            .HAlign(HAlign_Center)
            .VAlign(VAlign_Center)
            [
                SNew(SBox)
                .WidthOverride(560.0f)
                [
                    SNew(SBorder)
                    .BorderImage(&CardOuterBrush)
                    .BorderBackgroundColor(Srgb(212, 172, 68, 210))
                    .Padding(FMargin(2.5f))
                    [
                        SNew(SBorder)
                        .BorderImage(&CardInnerBrush)
                        .BorderBackgroundColor(Srgb(12, 20, 36, 240))
                        .Padding(FMargin(32.0f, 26.0f))
                        [
                            SNew(SVerticalBox)
                            + SVerticalBox::Slot()
                            .AutoHeight()
                            .HAlign(HAlign_Center)
                            .Padding(0.0f, 0.0f, 0.0f, 4.0f)
                            [
                                SNew(STextBlock)
                                .Text(FText::FromString(TEXT("CITY GAMES")))
                                .Font(FCoreStyle::GetDefaultFontStyle("Bold", 30))
                                .ColorAndOpacity(Srgb(248, 206, 86))
                            ]
                            + SVerticalBox::Slot()
                            .AutoHeight()
                            .HAlign(HAlign_Center)
                            .Padding(0.0f, 0.0f, 0.0f, 20.0f)
                            [
                                SNew(STextBlock)
                                .Text(FText::FromString(TEXT("Dünya Turu & Avrupa · LAN Çok Oyunculu")))
                                .Font(FCoreStyle::GetDefaultFontStyle("Regular", 12))
                                .ColorAndOpacity(Srgb(188, 210, 238))
                            ]
                            + SVerticalBox::Slot()
                            .AutoHeight()
                            [
                                SNew(SWidgetSwitcher)
                                .WidgetIndex(this, &SCityMenuOverlay::GetActiveWidgetIndex)
                                + SWidgetSwitcher::Slot() [ BuildAuthScreen() ]
                                + SWidgetSwitcher::Slot() [ BuildMainMenuScreen() ]
                                + SWidgetSwitcher::Slot() [ BuildJoinLanScreen() ]
                                + SWidgetSwitcher::Slot() [ BuildLobbyScreen() ]
                                + SWidgetSwitcher::Slot() [ BuildSettingsScreen() ]
                            ]
                            + SVerticalBox::Slot()
                            .AutoHeight()
                            .Padding(0.0f, 12.0f, 0.0f, 0.0f)
                            [
                                SNew(SBorder)
                                .Visibility(this, &SCityMenuOverlay::GetErrorVisibility)
                                .BorderImage(&ErrorBrush)
                                .BorderBackgroundColor(Srgb(142, 36, 40, 240))
                                .Padding(FMargin(12.0f, 8.0f))
                                [
                                    SNew(STextBlock)
                                    .Text(this, &SCityMenuOverlay::GetErrorText)
                                    .AutoWrapText(true)
                                    .Font(FCoreStyle::GetDefaultFontStyle("Regular", 10))
                                    .ColorAndOpacity(Srgb(255, 236, 230))
                                ]
                            ]
                        ]
                    ]
                ]
            ]
        ]
    ];

    SyncJoinInputsFromProfile();
    RebuildLobbyRosterBox();
}

void SCityMenuOverlay::SyncJoinInputsFromProfile()
{
    if (UCityProfileSubsystem* Profile = GetProfile())
    {
        if (JoinIpInput.IsValid())
        {
            JoinIpInput->SetText(FText::FromString(Profile->GetLastJoinIp()));
        }
        if (JoinPortInput.IsValid())
        {
            JoinPortInput->SetText(FText::FromString(FString::FromInt(Profile->GetLastJoinPort())));
        }
        if (EditDisplayNameInput.IsValid() && Profile->IsSignedIn())
        {
            EditDisplayNameInput->SetText(FText::FromString(Profile->GetSignedInDisplayName()));
        }
    }
}

TSharedRef<SWidget> SCityMenuOverlay::BuildAuthScreen()
{
    return SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 0.0f, 0.0f, 12.0f)
        [
            SNew(STextBlock)
            .Text(FText::FromString(TEXT("Oyuncu Adını Gir")))
            .Font(FCoreStyle::GetDefaultFontStyle("Bold", 16))
            .ColorAndOpacity(Srgb(248, 206, 86))
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f)
        [
            SNew(STextBlock)
            .Text(FText::FromString(TEXT("Oyuncu Adı")))
            .Font(FCoreStyle::GetDefaultFontStyle("Bold", 11))
            .ColorAndOpacity(Srgb(220, 232, 246))
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f, 0.0f, 10.0f)
        [
            SAssignNew(DisplayNameInput, SEditableTextBox)
            .HintText(FText::FromString(TEXT("ör. Furkan Ş.")))
        ]
        + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 2.0f, 0.0f, 18.0f)
        [
            SNew(STextBlock)
            .Text(FText::FromString(TEXT("Yalnızca görünen ad · Parola ve hesap oluşturma yok")))
            .Font(FCoreStyle::GetDefaultFontStyle("Italic", 10))
            .ColorAndOpacity(Srgb(168, 190, 218))
        ]
        + SVerticalBox::Slot().AutoHeight()
        [
            MakeRoundedButton(
                FText::FromString(TEXT("Devam Et")),
                Srgb(235, 184, 52),
                Srgb(16, 22, 34),
                13,
                FMargin(18.0f, 12.0f),
                FOnClicked::CreateSP(this, &SCityMenuOverlay::OnAuthSubmit))
        ];
}

TSharedRef<SWidget> SCityMenuOverlay::BuildMainMenuScreen()
{
    return SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 0.0f, 0.0f, 16.0f)
        [
            SNew(STextBlock)
            .Text(this, &SCityMenuOverlay::GetSignedInBadgeText)
            .Font(FCoreStyle::GetDefaultFontStyle("Bold", 13))
            .ColorAndOpacity(Srgb(92, 224, 144))
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 6.0f)
        [
            MakeRoundedButton(
                FText::FromString(TEXT("Oda Kur")),
                Srgb(32, 152, 86),
                FLinearColor::White,
                14,
                FMargin(18.0f, 13.0f),
                FOnClicked::CreateSP(this, &SCityMenuOverlay::OnHostRoomClicked))
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 6.0f)
        [
            MakeRoundedButton(
                FText::FromString(TEXT("Odaya Katıl")),
                Srgb(40, 114, 198),
                FLinearColor::White,
                14,
                FMargin(18.0f, 13.0f),
                FOnClicked::CreateSP(this, &SCityMenuOverlay::OnOpenJoinScreenClicked))
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 6.0f)
        [
            MakeRoundedButton(
                FText::FromString(TEXT("Ayarlar")),
                Srgb(212, 162, 42),
                Srgb(16, 22, 34),
                13,
                FMargin(18.0f, 11.0f),
                FOnClicked::CreateSP(this, &SCityMenuOverlay::OnOpenSettingsClicked))
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 16.0f, 0.0f, 4.0f)
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(1.0f).Padding(0.0f, 0.0f, 5.0f, 0.0f)
            [
                MakeRoundedButton(
                    FText::FromString(TEXT("Ad Değiştir")),
                    Srgb(54, 68, 90),
                    FLinearColor::White,
                    12,
                    FMargin(14.0f, 10.0f),
                    FOnClicked::CreateSP(this, &SCityMenuOverlay::OnSignOutClicked),
                    false)
            ]
            + SHorizontalBox::Slot().FillWidth(1.0f).Padding(5.0f, 0.0f, 0.0f, 0.0f)
            [
                MakeRoundedButton(
                    FText::FromString(TEXT("Çıkış")),
                    Srgb(168, 46, 54),
                    FLinearColor::White,
                    12,
                    FMargin(14.0f, 10.0f),
                    FOnClicked::CreateSP(this, &SCityMenuOverlay::OnExitGameClicked),
                    true)
            ]
        ];
}

TSharedRef<SWidget> SCityMenuOverlay::BuildJoinLanScreen()
{
    return SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 0.0f, 0.0f, 14.0f)
        [
            SNew(STextBlock)
            .Text(FText::FromString(TEXT("LAN Odasına Katıl")))
            .Font(FCoreStyle::GetDefaultFontStyle("Bold", 16))
            .ColorAndOpacity(Srgb(248, 206, 86))
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 4.0f)
        [
            SNew(STextBlock)
            .Text(this, &SCityMenuOverlay::GetLanSearchStatusText)
            .AutoWrapText(true)
            .Font(FCoreStyle::GetDefaultFontStyle("Regular", 10))
            .ColorAndOpacity(Srgb(218, 228, 242))
        ]
        + SVerticalBox::Slot().AutoHeight()
        [
            SNew(SBox).MaxDesiredHeight(130.0f)
            [
                SNew(SScrollBox)
                + SScrollBox::Slot()
                [
                    SAssignNew(DiscoveredRoomsBox, SVerticalBox)
                ]
            ]
        ]
        + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0.0f, 6.0f, 0.0f, 10.0f)
        [
            MakeRoundedButton(FText::FromString(TEXT("Yeniden Tara")), Srgb(54, 68, 90), FLinearColor::White,
                10, FMargin(12.0f, 7.0f), FOnClicked::CreateSP(this, &SCityMenuOverlay::OnSearchLanRoomsClicked), false)
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f)
        [
            SNew(STextBlock)
            .Text(FText::FromString(TEXT("Kurucu IP Adresi")))
            .Font(FCoreStyle::GetDefaultFontStyle("Bold", 11))
            .ColorAndOpacity(Srgb(218, 228, 242))
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 2.0f, 0.0f, 10.0f)
        [
            SAssignNew(JoinIpInput, SEditableTextBox)
            .HintText(FText::FromString(TEXT("ör. 192.168.1.101")))
            .OnTextChanged_Lambda([this](const FText&) { bAwaitingLanRooms = false; })
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f)
        [
            SNew(STextBlock)
            .Text(FText::FromString(TEXT("Port")))
            .Font(FCoreStyle::GetDefaultFontStyle("Bold", 11))
            .ColorAndOpacity(Srgb(218, 228, 242))
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 2.0f, 0.0f, 18.0f)
        [
            SAssignNew(JoinPortInput, SEditableTextBox)
            .Text(FText::FromString(TEXT("7777")))
            .OnTextChanged_Lambda([this](const FText&) { bAwaitingLanRooms = false; })
        ]
        + SVerticalBox::Slot().AutoHeight()
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(1.0f).Padding(0.0f, 0.0f, 5.0f, 0.0f)
            [
                MakeRoundedButton(
                    FText::FromString(TEXT("Geri")),
                    Srgb(54, 68, 90),
                    FLinearColor::White,
                    12,
                    FMargin(14.0f, 12.0f),
                    FOnClicked::CreateSP(this, &SCityMenuOverlay::OnBackToMainMenuClicked),
                    false)
            ]
            + SHorizontalBox::Slot().FillWidth(2.0f).Padding(5.0f, 0.0f, 0.0f, 0.0f)
            [
                MakeRoundedButton(
                    FText::FromString(TEXT("Bağlan")),
                    Srgb(32, 152, 86),
                    FLinearColor::White,
                    13,
                    FMargin(14.0f, 12.0f),
                    FOnClicked::CreateSP(this, &SCityMenuOverlay::OnConnectLanClicked))
            ]
        ];
}

TSharedRef<SWidget> SCityMenuOverlay::BuildLobbyScreen()
{
    return SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 0.0f, 0.0f, 6.0f)
        [
            SNew(STextBlock)
            .Text(FText::FromString(TEXT("LAN LOBİSİ")))
            .Font(FCoreStyle::GetDefaultFontStyle("Bold", 17))
            .ColorAndOpacity(Srgb(248, 206, 86))
        ]
        + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 0.0f, 0.0f, 12.0f)
        [
            SNew(STextBlock)
            .Text(this, &SCityMenuOverlay::GetLobbyHostInfoText)
            .Font(FCoreStyle::GetDefaultFontStyle("Regular", 11))
            .ColorAndOpacity(Srgb(184, 214, 242))
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f, 0.0f, 10.0f)
        [
            SNew(SBorder)
            .Visibility(this, &SCityMenuOverlay::GetMonopolyLobbySettingsVisibility)
            .BorderImage(&PanelBrush)
            .BorderBackgroundColor(Srgb(18, 28, 46, 236))
            .Padding(FMargin(16.0f, 14.0f))
            [
                SNew(SVerticalBox)
                + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 5.0f)
                [
                    SNew(STextBlock)
                    .Text(FText::FromString(TEXT("MAÇ AYARLARI")))
                    .Font(FCoreStyle::GetDefaultFontStyle("Bold", 11))
                    .ColorAndOpacity(Srgb(248, 206, 86))
                ]
                + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 10.0f)
                [
                    SNew(STextBlock)
                    .Text(this, &SCityMenuOverlay::GetLobbySettingsSummaryText)
                    .AutoWrapText(true)
                    .Font(FCoreStyle::GetDefaultFontStyle("Regular", 10))
                    .ColorAndOpacity(Srgb(206, 222, 244))
                ]
                + SVerticalBox::Slot().AutoHeight()
                [
                    SNew(SVerticalBox)
                    .Visibility_Lambda([this]() { return CanHostEditLobbySettings() ? EVisibility::Visible : EVisibility::Collapsed; })
                    + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 3.0f, 0.0f, 6.0f)
                    [
                        SAssignNew(ThemeMenuAnchor, SMenuAnchor)
                        .Placement(MenuPlacement_BelowAnchor)
                        .OnGetMenuContent(this, &SCityMenuOverlay::BuildThemeDropdownMenu)
                        [
                            SNew(SButton)
                            .ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("NoBorder"))
                            .ContentPadding(0.0f)
                            .OnClicked(this, &SCityMenuOverlay::OnToggleThemeDropdownClicked)
                            [
                                SNew(SBorder)
                                .BorderImage(&ButtonBrush)
                                .BorderBackgroundColor(Srgb(44, 76, 122))
                                .Padding(FMargin(12.0f, 9.0f))
                                .HAlign(HAlign_Center)
                                [
                                    SNew(STextBlock)
                                    .Text_Lambda([this]() {
                                        const bool bOpen = ThemeMenuAnchor.IsValid() && ThemeMenuAnchor->IsOpen();
                                        return FText::FromString(FString::Printf(TEXT("Tema: %s %s"),
                                            *GetThemeToggleLabel().ToString(),
                                            bOpen ? TEXT("▲") : TEXT("▼")));
                                    })
                                    .Font(FCoreStyle::GetDefaultFontStyle("Bold", 11))
                                    .ColorAndOpacity(FLinearColor::White)
                                ]
                            ]
                        ]
                    ]
                    + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f, 0.0f, 6.0f)
                    [
                        SNew(SHorizontalBox)
                        + SHorizontalBox::Slot().FillWidth(1.0f).Padding(0.0f, 0.0f, 4.0f, 0.0f)
                        [
                            MakeToggleButton(
                                TAttribute<FText>::Create([this]() {
                                    const ACityPlayerController* PC = OwningPC.Get();
                                    const UWorld* World = PC ? PC->GetWorld() : nullptr;
                                    const ACityGameState* GS = World ? World->GetGameState<ACityGameState>() : nullptr;
                                    const bool bTeams = GS && GS->MonopolyLobbyConfig.PlayMode == ECityMatchPlayMode::Teams2v2;
                                    return FText::FromString(bTeams ? TEXT("2v2 Modu: AÇIK  ●") : TEXT("2v2 Modu: KAPALI  ○"));
                                }),
                                TAttribute<FSlateColor>::Create([this]() {
                                    const ACityPlayerController* PC = OwningPC.Get();
                                    const UWorld* World = PC ? PC->GetWorld() : nullptr;
                                    const ACityGameState* GS = World ? World->GetGameState<ACityGameState>() : nullptr;
                                    const bool bTeams = GS && GS->MonopolyLobbyConfig.PlayMode == ECityMatchPlayMode::Teams2v2;
                                    return FSlateColor(bTeams ? Srgb(32, 152, 86) : Srgb(168, 46, 54));
                                }),
                                10,
                                FMargin(8.0f, 9.0f),
                                FOnClicked::CreateSP(this, &SCityMenuOverlay::OnTogglePlayModeClicked))
                        ]
                        + SHorizontalBox::Slot().FillWidth(1.0f).Padding(4.0f, 0.0f, 0.0f, 0.0f)
                        [
                            MakeToggleButton(
                                TAttribute<FText>::Create([this]() {
                                    const ACityPlayerController* PC = OwningPC.Get();
                                    const UWorld* World = PC ? PC->GetWorld() : nullptr;
                                    const ACityGameState* GS = World ? World->GetGameState<ACityGameState>() : nullptr;
                                    const bool bAuction = !GS || GS->MonopolyLobbyConfig.bEnablePropertyAuctions;
                                    return FText::FromString(bAuction ? TEXT("Açık Artırma: AÇIK  ●") : TEXT("Açık Artırma: KAPALI  ○"));
                                }),
                                TAttribute<FSlateColor>::Create([this]() {
                                    const ACityPlayerController* PC = OwningPC.Get();
                                    const UWorld* World = PC ? PC->GetWorld() : nullptr;
                                    const ACityGameState* GS = World ? World->GetGameState<ACityGameState>() : nullptr;
                                    const bool bAuction = !GS || GS->MonopolyLobbyConfig.bEnablePropertyAuctions;
                                    return FSlateColor(bAuction ? Srgb(32, 152, 86) : Srgb(168, 46, 54));
                                }),
                                10,
                                FMargin(8.0f, 9.0f),
                                FOnClicked::CreateSP(this, &SCityMenuOverlay::OnToggleAuctionsClicked))
                        ]
                    ]
                    + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 6.0f, 0.0f, 3.0f)
                    [
                        SNew(SHorizontalBox)
                        + SHorizontalBox::Slot().FillWidth(1.0f)
                        [
                            SNew(STextBlock)
                            .Text(FText::FromString(TEXT("Başlangıç Parası")))
                            .Font(FCoreStyle::GetDefaultFontStyle("Regular", 10))
                            .ColorAndOpacity(Srgb(218, 230, 246))
                        ]
                        + SHorizontalBox::Slot().AutoWidth()
                        [
                            SNew(STextBlock)
                            .Text(this, &SCityMenuOverlay::GetInitialBalanceLabel)
                            .Font(FCoreStyle::GetDefaultFontStyle("Bold", 11))
                            .ColorAndOpacity(Srgb(248, 206, 86))
                        ]
                    ]
                    + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 2.0f, 0.0f, 6.0f)
                    [
                        SNew(SSlider)
                        .MinValue(500.0f)
                        .MaxValue(5000.0f)
                        .StepSize(100.0f)
                        .Value_Lambda([this]() {
                            const ACityPlayerController* PC = OwningPC.Get();
                            const UWorld* World = PC ? PC->GetWorld() : nullptr;
                            const ACityGameState* GS = World ? World->GetGameState<ACityGameState>() : nullptr;
                            return GS ? static_cast<float>(GS->MonopolyLobbyConfig.InitialBalance) : 1500.0f;
                        })
                        .OnValueChanged(this, &SCityMenuOverlay::OnInitialBalanceSliderChanged)
                    ]
                    + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f, 0.0f, 3.0f)
                    [
                        SNew(SHorizontalBox)
                        + SHorizontalBox::Slot().FillWidth(1.0f)
                        [
                            SNew(STextBlock)
                            .Text(FText::FromString(TEXT("Start Ödülü")))
                            .Font(FCoreStyle::GetDefaultFontStyle("Regular", 10))
                            .ColorAndOpacity(Srgb(218, 230, 246))
                        ]
                        + SHorizontalBox::Slot().AutoWidth()
                        [
                            SNew(STextBlock)
                            .Text(this, &SCityMenuOverlay::GetPassStartBonusLabel)
                            .Font(FCoreStyle::GetDefaultFontStyle("Bold", 11))
                            .ColorAndOpacity(Srgb(92, 224, 144))
                        ]
                    ]
                    + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 2.0f, 0.0f, 2.0f)
                    [
                        SNew(SSlider)
                        .MinValue(0.0f)
                        .MaxValue(1000.0f)
                        .StepSize(50.0f)
                        .Value_Lambda([this]() {
                            const ACityPlayerController* PC = OwningPC.Get();
                            const UWorld* World = PC ? PC->GetWorld() : nullptr;
                            const ACityGameState* GS = World ? World->GetGameState<ACityGameState>() : nullptr;
                            return GS ? static_cast<float>(GS->MonopolyLobbyConfig.PassStartBonus) : 200.0f;
                        })
                        .OnValueChanged(this, &SCityMenuOverlay::OnPassStartBonusSliderChanged)
                    ]
                ]
            ]
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f, 0.0f, 10.0f)
        [
            SNew(SBorder)
            .BorderImage(&PanelBrush)
            .BorderBackgroundColor(Srgb(20, 31, 52, 236))
            .Padding(FMargin(16.0f, 12.0f))
            [
                SAssignNew(LobbyRosterBox, SVerticalBox)
            ]
        ]
        + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 0.0f, 0.0f, 6.0f)
        [
            SNew(STextBlock)
            .Text(FText::FromString(TEXT("En az 2 oyuncuyla başlar · Sıra maç başında rastgele dağıtılır")))
            .Font(FCoreStyle::GetDefaultFontStyle("Italic", 10))
            .ColorAndOpacity(Srgb(168, 190, 218))
        ]
        + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 0.0f, 0.0f, 12.0f)
        [
            SNew(STextBlock)
            .Text(this, &SCityMenuOverlay::GetLobbyStatusText)
            .Font(FCoreStyle::GetDefaultFontStyle("Bold", 11))
            .ColorAndOpacity(Srgb(222, 232, 246))
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f)
        [
            SNew(SBox)
            .Visibility(this, &SCityMenuOverlay::GetStartButtonVisibility)
            .IsEnabled(this, &SCityMenuOverlay::IsHostStartEnabled)
            [
                MakeRoundedButton(
                    FText::FromString(TEXT("Maçı Başlat (Enter)")),
                    Srgb(32, 152, 86),
                    FLinearColor::White,
                    13,
                    FMargin(18.0f, 12.0f),
                    FOnClicked::CreateSP(this, &SCityMenuOverlay::OnStartMatchClicked))
            ]
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 8.0f, 0.0f, 0.0f)
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(1.0f).Padding(0.0f, 0.0f, 4.0f, 0.0f)
            [
                MakeRoundedButton(
                    FText::FromString(TEXT("Ayarlar")),
                    Srgb(212, 162, 42),
                    Srgb(16, 22, 34),
                    12,
                    FMargin(12.0f, 11.0f),
                    FOnClicked::CreateSP(this, &SCityMenuOverlay::OnOpenSettingsClicked))
            ]
            + SHorizontalBox::Slot().FillWidth(1.0f).Padding(4.0f, 0.0f, 0.0f, 0.0f)
            [
                MakeRoundedButton(
                    FText::FromString(TEXT("Ana Menüye Dön")),
                    Srgb(54, 68, 90),
                    FLinearColor::White,
                    12,
                    FMargin(12.0f, 11.0f),
                    FOnClicked::CreateSP(this, &SCityMenuOverlay::OnLeaveLobbyToMenuClicked),
                    false)
            ]
        ];
}

TSharedRef<SWidget> SCityMenuOverlay::BuildSettingsScreen()
{
    auto MakeDisplayBtn = [this](const TCHAR* Text, int32 ModeIdx) -> TSharedRef<SWidget>
    {
        return SNew(SButton)
            .ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("NoBorder"))
            .ContentPadding(0.0f)
            .OnClicked_Lambda([this, ModeIdx]() { return OnSelectDisplayModeClicked(ModeIdx); })
            [
                SNew(SBorder)
                .BorderImage(&ButtonBrush)
                .BorderBackgroundColor_Lambda([this, ModeIdx]() {
                    const ACityPlayerController* PC = OwningPC.Get();
                    const bool bActive = PC && PC->GetCurrentWindowDisplayMode() == ModeIdx;
                    return bActive ? Srgb(40, 118, 206) : Srgb(44, 56, 76);
                })
                .Padding(FMargin(8.0f, 10.0f))
                .HAlign(HAlign_Center)
                [
                    SNew(STextBlock)
                    .Text(FText::FromString(Text))
                    .Font(FCoreStyle::GetDefaultFontStyle("Bold", 11))
                    .ColorAndOpacity(FLinearColor::White)
                ]
            ];
    };

    return SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 0.0f, 0.0f, 14.0f)
        [
            SNew(STextBlock)
            .Text(FText::FromString(TEXT("AYARLAR")))
            .Font(FCoreStyle::GetDefaultFontStyle("Bold", 17))
            .ColorAndOpacity(Srgb(248, 206, 86))
        ]
        // Ekran Modu
        + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 2.0f, 0.0f, 6.0f)
        [
            SNew(STextBlock)
            .Text(FText::FromString(TEXT("Ekran Modu")))
            .Font(FCoreStyle::GetDefaultFontStyle("Bold", 11))
            .ColorAndOpacity(Srgb(220, 232, 246))
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 14.0f)
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(1.0f).Padding(0.0f, 0.0f, 4.0f, 0.0f) [ MakeDisplayBtn(TEXT("Tam Ekran"), 0) ]
            + SHorizontalBox::Slot().FillWidth(1.0f).Padding(4.0f, 0.0f) [ MakeDisplayBtn(TEXT("Çerçevesiz"), 1) ]
            + SHorizontalBox::Slot().FillWidth(1.0f).Padding(4.0f, 0.0f, 0.0f, 0.0f) [ MakeDisplayBtn(TEXT("Pencereli"), 2) ]
        ]
        // Oyuncu Adı
        + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 2.0f, 0.0f, 6.0f)
        [
            SNew(STextBlock)
            .Text(FText::FromString(TEXT("Oyuncu Adını Değiştir")))
            .Font(FCoreStyle::GetDefaultFontStyle("Bold", 11))
            .ColorAndOpacity(Srgb(220, 232, 246))
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 14.0f)
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(1.0f).Padding(0.0f, 0.0f, 8.0f, 0.0f)
            [
                SAssignNew(EditDisplayNameInput, SEditableTextBox)
                .HintText(FText::FromString(TEXT("Yeni oyuncu adı")))
            ]
            + SHorizontalBox::Slot().AutoWidth()
            [
                MakeRoundedButton(
                    FText::FromString(TEXT("Kaydet")),
                    Srgb(235, 184, 52),
                    Srgb(16, 22, 34),
                    11,
                    FMargin(16.0f, 8.0f),
                    FOnClicked::CreateSP(this, &SCityMenuOverlay::OnSaveDisplayNameClicked))
            ]
        ]
        // Ses Ayarları
        + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 2.0f, 0.0f, 3.0f)
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(1.0f)
            [
                SNew(STextBlock)
                .Text(FText::FromString(TEXT("Ana Ses")))
                .Font(FCoreStyle::GetDefaultFontStyle("Bold", 11))
                .ColorAndOpacity(Srgb(220, 232, 246))
            ]
            + SHorizontalBox::Slot().AutoWidth()
            [
                SNew(STextBlock)
                .Text_Lambda([this]() {
                    const ACityPlayerController* PC = OwningPC.Get();
                    const int32 Pct = FMath::RoundToInt((PC ? PC->GetAudioMasterVolume() : 1.0f) * 100.0f);
                    return FText::FromString(FString::Printf(TEXT("%d%%"), Pct));
                })
                .Font(FCoreStyle::GetDefaultFontStyle("Bold", 11))
                .ColorAndOpacity(Srgb(248, 206, 86))
            ]
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 2.0f, 0.0f, 10.0f)
        [
            SNew(SSlider)
            .MinValue(0.0f)
            .MaxValue(1.0f)
            .Value_Lambda([this]() {
                const ACityPlayerController* PC = OwningPC.Get();
                return PC ? PC->GetAudioMasterVolume() : 1.0f;
            })
            .OnValueChanged(this, &SCityMenuOverlay::OnMasterVolumeSliderChanged)
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 2.0f, 0.0f, 3.0f)
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(1.0f)
            [
                SNew(STextBlock)
                .Text(FText::FromString(TEXT("Efekt Sesi (SFX)")))
                .Font(FCoreStyle::GetDefaultFontStyle("Bold", 11))
                .ColorAndOpacity(Srgb(220, 232, 246))
            ]
            + SHorizontalBox::Slot().AutoWidth()
            [
                SNew(STextBlock)
                .Text_Lambda([this]() {
                    const ACityPlayerController* PC = OwningPC.Get();
                    const int32 Pct = FMath::RoundToInt((PC ? PC->GetAudioSfxVolume() : 0.85f) * 100.0f);
                    return FText::FromString(FString::Printf(TEXT("%d%%"), Pct));
                })
                .Font(FCoreStyle::GetDefaultFontStyle("Bold", 11))
                .ColorAndOpacity(Srgb(92, 224, 144))
            ]
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 2.0f, 0.0f, 12.0f)
        [
            SNew(SSlider)
            .MinValue(0.0f)
            .MaxValue(1.0f)
            .Value_Lambda([this]() {
                const ACityPlayerController* PC = OwningPC.Get();
                return PC ? PC->GetAudioSfxVolume() : 0.85f;
            })
            .OnValueChanged(this, &SCityMenuOverlay::OnSfxVolumeSliderChanged)
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 2.0f, 0.0f, 14.0f)
        [
            MakeToggleButton(
                TAttribute<FText>::Create([this]() {
                    const ACityPlayerController* PC = OwningPC.Get();
                    return FText::FromString((PC && PC->IsAudioMuted()) ? TEXT("Ses: KAPALI  ○") : TEXT("Ses: AÇIK  ●"));
                }),
                TAttribute<FSlateColor>::Create([this]() {
                    const ACityPlayerController* PC = OwningPC.Get();
                    return FSlateColor((PC && PC->IsAudioMuted()) ? Srgb(168, 46, 54) : Srgb(32, 152, 86));
                }),
                12,
                FMargin(14.0f, 10.0f),
                FOnClicked::CreateSP(this, &SCityMenuOverlay::OnToggleMuteClicked))
        ]
        + SVerticalBox::Slot().AutoHeight()
        [
            MakeRoundedButton(
                FText::FromString(TEXT("Kapat / Geri [Esc]")),
                Srgb(54, 68, 90),
                FLinearColor::White,
                12,
                FMargin(14.0f, 11.0f),
                FOnClicked::CreateSP(this, &SCityMenuOverlay::OnCloseSettingsClicked))
        ];
}

int32 SCityMenuOverlay::OnPaint(
    const FPaintArgs& Args,
    const FGeometry& AllottedGeometry,
    const FSlateRect& MyCullingRect,
    FSlateWindowElementList& OutDrawElements,
    int32 LayerId,
    const FWidgetStyle& InWidgetStyle,
    bool bParentEnabled) const
{
    const ECityMenuScreen Screen = GetProfile() ? GetProfile()->GetCurrentMenuScreen() : ECityMenuScreen::Auth;
    if (GetOverlayVisibility() == EVisibility::Visible && Screen == ECityMenuScreen::Settings)
    {
        const FVector2D Size = AllottedGeometry.GetLocalSize();
        FSlateDrawElement::MakeBox(
            OutDrawElements, LayerId,
            AllottedGeometry.ToPaintGeometry(Size, FSlateLayoutTransform(FVector2D::ZeroVector)),
            FCoreStyle::Get().GetBrush("GenericWhiteBox"),
            ESlateDrawEffect::None,
            Srgb(6, 10, 20, 175));
        LayerId += 1;
    }
    else if (GetOverlayVisibility() == EVisibility::Visible && Screen != ECityMenuScreen::Lobby)
    {
        const FVector2D Size = AllottedGeometry.GetLocalSize();
        const FSlateBrush* White = FCoreStyle::Get().GetBrush("GenericWhiteBox");

        // Smooth procedural twilight sky gradient (deep navy -> twilight blue -> warm golden-amber horizon)
        const int32 Bands = 72;
        const FLinearColor TopSky = Srgb(9, 16, 36);
        const FLinearColor MidSky = Srgb(22, 42, 74);
        const FLinearColor Horizon = Srgb(112, 68, 56);
        for (int32 i = 0; i < Bands; ++i)
        {
            const float T = static_cast<float>(i) / static_cast<float>(Bands - 1);
            const FLinearColor BandCol = (T < 0.62f)
                ? FMath::Lerp(TopSky, MidSky, T / 0.62f)
                : FMath::Lerp(MidSky, Horizon, (T - 0.62f) / 0.38f);
            const float Y0 = Size.Y * (static_cast<float>(i) / static_cast<float>(Bands));
            const float BH = Size.Y / static_cast<float>(Bands) + 2.0f;
            FSlateDrawElement::MakeBox(
                OutDrawElements, LayerId,
                AllottedGeometry.ToPaintGeometry(FVector2D(Size.X, BH), FSlateLayoutTransform(FVector2D(0.0f, Y0))),
                White, ESlateDrawEffect::None, BandCol);
        }

        // Subtle stars in the upper twilight sky
        const FLinearColor StarCol = Srgb(235, 240, 255, 165);
        for (int32 s = 0; s < 38; ++s)
        {
            const float SX = Size.X * FMath::Frac(FMath::Sin(static_cast<float>(s) * 12.9898f) * 43758.5453f);
            const float SY = Size.Y * (0.04f + 0.42f * FMath::Frac(FMath::Sin(static_cast<float>(s) * 78.233f) * 19341.123f));
            const float SR = (s % 5 == 0) ? 2.5f : 1.5f;
            FSlateDrawElement::MakeBox(
                OutDrawElements, LayerId + 1,
                AllottedGeometry.ToPaintGeometry(FVector2D(SR, SR), FSlateLayoutTransform(FVector2D(SX, SY))),
                White, ESlateDrawEffect::None, StarCol);
        }

        // Stylized world skyline silhouette along bottom edge
        const FLinearColor Silhouette = Srgb(10, 17, 30);
        const FLinearColor WindowGlow = Srgb(250, 206, 98, 175);
        struct FBuildingBar { float XFrac; float WFrac; float HFrac; bool bSpire; };
        const FBuildingBar Bars[] = {
            {0.00f, 0.06f, 0.22f, false}, {0.05f, 0.05f, 0.31f, true},  {0.10f, 0.07f, 0.19f, false},
            {0.16f, 0.04f, 0.38f, true},  {0.20f, 0.06f, 0.26f, false}, {0.26f, 0.08f, 0.17f, false},
            {0.34f, 0.05f, 0.29f, true},  {0.40f, 0.06f, 0.20f, false}, {0.56f, 0.06f, 0.21f, false},
            {0.62f, 0.05f, 0.34f, true},  {0.68f, 0.07f, 0.24f, false}, {0.75f, 0.05f, 0.42f, true},
            {0.81f, 0.06f, 0.25f, false}, {0.87f, 0.07f, 0.30f, true},  {0.93f, 0.08f, 0.21f, false}
        };
        for (const FBuildingBar& B : Bars)
        {
            const float BX = Size.X * B.XFrac;
            const float BW = Size.X * B.WFrac;
            const float BH = Size.Y * B.HFrac;
            const float BY = Size.Y - BH;
            FSlateDrawElement::MakeBox(
                OutDrawElements, LayerId + 2,
                AllottedGeometry.ToPaintGeometry(FVector2D(BW, BH), FSlateLayoutTransform(FVector2D(BX, BY))),
                White, ESlateDrawEffect::None, Silhouette);
            if (B.bSpire)
            {
                const float SW = FMath::Max(4.0f, BW * 0.14f);
                const float SH = Size.Y * 0.06f;
                FSlateDrawElement::MakeBox(
                    OutDrawElements, LayerId + 2,
                    AllottedGeometry.ToPaintGeometry(FVector2D(SW, SH), FSlateLayoutTransform(FVector2D(BX + (BW - SW) * 0.5f, BY - SH))),
                    White, ESlateDrawEffect::None, Silhouette);
            }
            // Subtle warm lit windows
            for (float WY = BY + 14.0f; WY < Size.Y - 18.0f; WY += 22.0f)
            {
                for (float WX = BX + 10.0f; WX < BX + BW - 14.0f; WX += 16.0f)
                {
                    if ((static_cast<int32>(WX + WY) % 3) != 0)
                    {
                        FSlateDrawElement::MakeBox(
                            OutDrawElements, LayerId + 3,
                            AllottedGeometry.ToPaintGeometry(FVector2D(5.0f, 8.0f), FSlateLayoutTransform(FVector2D(WX, WY))),
                            White, ESlateDrawEffect::None, WindowGlow);
                    }
                }
            }
        }
        LayerId += 4;
    }

    return SCompoundWidget::OnPaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
}

UCityProfileSubsystem* SCityMenuOverlay::GetProfile() const
{
    if (ACityPlayerController* PC = OwningPC.Get())
    {
        if (UGameInstance* GI = PC->GetGameInstance())
        {
            return GI->GetSubsystem<UCityProfileSubsystem>();
        }
    }
    return nullptr;
}

EVisibility SCityMenuOverlay::GetOverlayVisibility() const
{
    ACityPlayerController* PC = OwningPC.Get();
    if (!PC)
    {
        return EVisibility::Collapsed;
    }
    const UCityProfileSubsystem* Profile = GetProfile();
    if (Profile && Profile->GetCurrentMenuScreen() == ECityMenuScreen::Settings)
    {
        return EVisibility::Visible;
    }
    const UWorld* World = PC->GetWorld();
    const ACityGameState* GS = World ? World->GetGameState<ACityGameState>() : nullptr;
    if (GS && (GS->MatchPhase == ECityMatchPhase::InGame || GS->MatchPhase == ECityMatchPhase::Finished))
    {
        return EVisibility::Collapsed;
    }
    if (Profile && Profile->GetCurrentMenuScreen() == ECityMenuScreen::Hidden)
    {
        return EVisibility::Collapsed;
    }
    return EVisibility::Visible;
}

int32 SCityMenuOverlay::GetActiveWidgetIndex() const
{
    const UCityProfileSubsystem* Profile = GetProfile();
    const ECityMenuScreen Screen = Profile ? Profile->GetCurrentMenuScreen() : ECityMenuScreen::Auth;
    switch (Screen)
    {
    case ECityMenuScreen::MainMenu: return 1;
    case ECityMenuScreen::JoinLan:  return 2;
    case ECityMenuScreen::Lobby:    return 3;
    case ECityMenuScreen::Settings: return 4;
    case ECityMenuScreen::Auth:
    default:                        return 0;
    }
}

EVisibility SCityMenuOverlay::GetErrorVisibility() const
{
    const bool bHasControllerErr = OwningPC.IsValid() && OwningPC->IsInConnectionError() && !OwningPC->GetLastLanError().IsEmpty();
    return (!InlineError.IsEmpty() || bHasControllerErr) ? EVisibility::Visible : EVisibility::Collapsed;
}

FText SCityMenuOverlay::GetErrorText() const
{
    if (!InlineError.IsEmpty())
    {
        return FText::FromString(InlineError);
    }
    if (OwningPC.IsValid() && OwningPC->IsInConnectionError())
    {
        return FText::FromString(OwningPC->GetLastLanError());
    }
    return FText::GetEmpty();
}

FText SCityMenuOverlay::GetSignedInBadgeText() const
{
    if (const UCityProfileSubsystem* Profile = GetProfile(); Profile && Profile->IsSignedIn())
    {
        return FText::FromString(FString::Printf(TEXT("Hoş geldin, %s"), *Profile->GetSignedInDisplayName()));
    }
    return FText::FromString(TEXT("Misafir"));
}

FText SCityMenuOverlay::GetLobbyHostInfoText() const
{
    if (const ACityPlayerController* PC = OwningPC.Get())
    {
        if (PC->GetNetMode() == NM_ListenServer)
        {
            return FText::FromString(FString::Printf(TEXT("Oda Açık · Kurucu IP: %s:%d"), *PC->GetLocalLanIpv4Address(), PC->GetActiveHostPort()));
        }
        if (PC->GetNetMode() == NM_Client)
        {
            return FText::FromString(TEXT("Kurucunun maçı başlatması bekleniyor..."));
        }
    }
    return FText::FromString(TEXT("Yerel Lobi"));
}

FText SCityMenuOverlay::GetLobbyStatusText() const
{
    if (const ACityPlayerController* PC = OwningPC.Get())
    {
        if (const UWorld* World = PC->GetWorld())
        {
            if (const ACityGameState* GS = World->GetGameState<ACityGameState>())
            {
                if (GS->bMonopolyModeActive && GS->MonopolyLobbyConfig.PlayMode == ECityMatchPlayMode::Teams2v2)
                {
                    return FText::FromString(FString::Printf(TEXT("Oyuncular: %d / 4 (2v2)"), GS->PlayerSummaries.Num()));
                }
                return FText::FromString(FString::Printf(TEXT("Oyuncular: %d / 5"), GS->PlayerSummaries.Num()));
            }
        }
    }
    return FText::FromString(TEXT("Oyuncular: 0 / 5"));
}

bool SCityMenuOverlay::IsHostStartEnabled() const
{
    const ACityPlayerController* PC = OwningPC.Get();
    return PC && PC->GetNetMode() == NM_ListenServer && PC->CanLocalStartLanMatch();
}

EVisibility SCityMenuOverlay::GetStartButtonVisibility() const
{
    const ACityPlayerController* PC = OwningPC.Get();
    return (PC && PC->GetNetMode() == NM_ListenServer) ? EVisibility::Visible : EVisibility::Collapsed;
}

EVisibility SCityMenuOverlay::GetMonopolyLobbySettingsVisibility() const
{
    const ACityPlayerController* PC = OwningPC.Get();
    const UWorld* World = PC ? PC->GetWorld() : nullptr;
    const ACityGameState* GS = World ? World->GetGameState<ACityGameState>() : nullptr;
    return (GS && GS->bMonopolyModeActive && GS->MatchPhase == ECityMatchPhase::Lobby) ? EVisibility::Visible : EVisibility::Collapsed;
}

bool SCityMenuOverlay::CanHostEditLobbySettings() const
{
    const ACityPlayerController* PC = OwningPC.Get();
    return PC && PC->GetNetMode() == NM_ListenServer;
}

FText SCityMenuOverlay::GetLobbySettingsSummaryText() const
{
    const ACityPlayerController* PC = OwningPC.Get();
    const UWorld* World = PC ? PC->GetWorld() : nullptr;
    const ACityGameState* GS = World ? World->GetGameState<ACityGameState>() : nullptr;
    if (!GS || !GS->bMonopolyModeActive)
    {
        return FText::GetEmpty();
    }
    const FCityMonopolyLobbyConfig& Cfg = GS->MonopolyLobbyConfig;
    const FString ThemeStr = (Cfg.Theme == ECityBoardTheme::Europe) ? TEXT("Avrupa") : TEXT("Dünya Turu");
    const FString ModeStr = (Cfg.PlayMode == ECityMatchPlayMode::Teams2v2) ? TEXT("Takımlı 2v2 (4 oyuncu)") : TEXT("Bireysel (2–5 oyuncu)");
    const FString AucStr = Cfg.bEnablePropertyAuctions ? TEXT("Açık") : TEXT("Kapalı");
    return FText::FromString(FString::Printf(
        TEXT("Tema: %s · Mod: %s\nBaşlangıç: %d TL · Start: +%d TL · Açık Artırma: %s"),
        *ThemeStr, *ModeStr, Cfg.InitialBalance, Cfg.PassStartBonus, *AucStr));
}

FText SCityMenuOverlay::GetThemeToggleLabel() const
{
    const ACityPlayerController* PC = OwningPC.Get();
    const UWorld* World = PC ? PC->GetWorld() : nullptr;
    const ACityGameState* GS = World ? World->GetGameState<ACityGameState>() : nullptr;
    return FText::FromString((GS && GS->MonopolyLobbyConfig.Theme == ECityBoardTheme::Europe) ? TEXT("Avrupa") : TEXT("Dünya Turu"));
}

FText SCityMenuOverlay::GetPlayModeToggleLabel() const
{
    const ACityPlayerController* PC = OwningPC.Get();
    const UWorld* World = PC ? PC->GetWorld() : nullptr;
    const ACityGameState* GS = World ? World->GetGameState<ACityGameState>() : nullptr;
    return FText::FromString((GS && GS->MonopolyLobbyConfig.PlayMode == ECityMatchPlayMode::Teams2v2) ? TEXT("2v2") : TEXT("Bireysel"));
}

FText SCityMenuOverlay::GetInitialBalanceLabel() const
{
    const ACityPlayerController* PC = OwningPC.Get();
    const UWorld* World = PC ? PC->GetWorld() : nullptr;
    const ACityGameState* GS = World ? World->GetGameState<ACityGameState>() : nullptr;
    return FText::FromString(FString::Printf(TEXT("%d TL"), GS ? GS->MonopolyLobbyConfig.InitialBalance : 1500));
}

FText SCityMenuOverlay::GetPassStartBonusLabel() const
{
    const ACityPlayerController* PC = OwningPC.Get();
    const UWorld* World = PC ? PC->GetWorld() : nullptr;
    const ACityGameState* GS = World ? World->GetGameState<ACityGameState>() : nullptr;
    return FText::FromString(FString::Printf(TEXT("+%d TL"), GS ? GS->MonopolyLobbyConfig.PassStartBonus : 200));
}

FText SCityMenuOverlay::GetAuctionToggleLabel() const
{
    const ACityPlayerController* PC = OwningPC.Get();
    const UWorld* World = PC ? PC->GetWorld() : nullptr;
    const ACityGameState* GS = World ? World->GetGameState<ACityGameState>() : nullptr;
    return FText::FromString((GS && !GS->MonopolyLobbyConfig.bEnablePropertyAuctions) ? TEXT("Kapalı") : TEXT("Açık"));
}

void SCityMenuOverlay::ApplyHostLobbyConfigChange(TFunctionRef<void(FCityMonopolyLobbyConfig&)> Mutator)
{
    ACityPlayerController* PC = OwningPC.Get();
    const UWorld* World = PC ? PC->GetWorld() : nullptr;
    const ACityGameState* GS = World ? World->GetGameState<ACityGameState>() : nullptr;
    if (!PC || !GS || !GS->bMonopolyModeActive || !CanHostEditLobbySettings())
    {
        return;
    }
    FCityMonopolyLobbyConfig Next = GS->MonopolyLobbyConfig;
    Next.bAllowUpcomingThemes = false;
    Mutator(Next);
    PC->ServerConfigureMonopolyLobby(Next);
}

FReply SCityMenuOverlay::OnToggleThemeClicked()
{
    ApplyHostLobbyConfigChange([](FCityMonopolyLobbyConfig& Cfg) {
        Cfg.Theme = (Cfg.Theme == ECityBoardTheme::WorldTour) ? ECityBoardTheme::Europe : ECityBoardTheme::WorldTour;
    });
    return FReply::Handled();
}

FReply SCityMenuOverlay::OnToggleThemeDropdownClicked()
{
    bThemeDropdownOpen = !bThemeDropdownOpen;
    if (ThemeMenuAnchor.IsValid())
    {
        ThemeMenuAnchor->SetIsOpen(!ThemeMenuAnchor->IsOpen());
    }
    return FReply::Handled();
}

FReply SCityMenuOverlay::OnSelectThemeClicked(ECityBoardTheme Theme)
{
    bThemeDropdownOpen = false;
    if (ThemeMenuAnchor.IsValid())
    {
        ThemeMenuAnchor->SetIsOpen(false);
    }
    ApplyHostLobbyConfigChange([Theme](FCityMonopolyLobbyConfig& Cfg) {
        Cfg.Theme = Theme;
    });
    return FReply::Handled();
}

void SCityMenuOverlay::OnInitialBalanceSliderChanged(float NewValue)
{
    const int32 Stepped = FMath::Clamp(FMath::RoundToInt(NewValue / 100.0f) * 100, 500, 5000);
    const ACityPlayerController* PC = OwningPC.Get();
    const UWorld* World = PC ? PC->GetWorld() : nullptr;
    const ACityGameState* GS = World ? World->GetGameState<ACityGameState>() : nullptr;
    if (GS && GS->MonopolyLobbyConfig.InitialBalance == Stepped)
    {
        return;
    }
    ApplyHostLobbyConfigChange([Stepped](FCityMonopolyLobbyConfig& Cfg) {
        Cfg.InitialBalance = Stepped;
    });
}

void SCityMenuOverlay::OnPassStartBonusSliderChanged(float NewValue)
{
    const int32 Stepped = FMath::Clamp(FMath::RoundToInt(NewValue / 50.0f) * 50, 0, 1000);
    const ACityPlayerController* PC = OwningPC.Get();
    const UWorld* World = PC ? PC->GetWorld() : nullptr;
    const ACityGameState* GS = World ? World->GetGameState<ACityGameState>() : nullptr;
    if (GS && GS->MonopolyLobbyConfig.PassStartBonus == Stepped)
    {
        return;
    }
    ApplyHostLobbyConfigChange([Stepped](FCityMonopolyLobbyConfig& Cfg) {
        Cfg.PassStartBonus = Stepped;
    });
}

FReply SCityMenuOverlay::OnOpenSettingsClicked()
{
    InlineError.Reset();
    bThemeDropdownOpen = false;
    if (ThemeMenuAnchor.IsValid())
    {
        ThemeMenuAnchor->SetIsOpen(false);
    }
    if (UCityProfileSubsystem* Profile = GetProfile())
    {
        if (EditDisplayNameInput.IsValid() && Profile->IsSignedIn())
        {
            EditDisplayNameInput->SetText(FText::FromString(Profile->GetSignedInDisplayName()));
        }
        Profile->OpenSettingsFromCurrentScreen();
    }
    return FReply::Handled();
}

FReply SCityMenuOverlay::OnCloseSettingsClicked()
{
    InlineError.Reset();
    if (UCityProfileSubsystem* Profile = GetProfile())
    {
        Profile->CloseSettingsScreen();
    }
    return FReply::Handled();
}

FReply SCityMenuOverlay::OnSelectDisplayModeClicked(int32 ModeIndex)
{
    if (ACityPlayerController* PC = OwningPC.Get())
    {
        PC->ApplyWindowDisplayMode(ModeIndex);
    }
    return FReply::Handled();
}

FReply SCityMenuOverlay::OnToggleMuteClicked()
{
    if (ACityPlayerController* PC = OwningPC.Get())
    {
        PC->ToggleAudioMute();
    }
    return FReply::Handled();
}

void SCityMenuOverlay::OnMasterVolumeSliderChanged(float NewValue)
{
    if (ACityPlayerController* PC = OwningPC.Get())
    {
        PC->SetAudioMasterVolume(NewValue);
    }
}

void SCityMenuOverlay::OnSfxVolumeSliderChanged(float NewValue)
{
    if (ACityPlayerController* PC = OwningPC.Get())
    {
        PC->SetAudioSfxVolume(NewValue);
    }
}

FReply SCityMenuOverlay::OnTogglePlayModeClicked()
{
    ApplyHostLobbyConfigChange([](FCityMonopolyLobbyConfig& Cfg) {
        Cfg.PlayMode = (Cfg.PlayMode == ECityMatchPlayMode::FreeForAll) ? ECityMatchPlayMode::Teams2v2 : ECityMatchPlayMode::FreeForAll;
    });
    return FReply::Handled();
}

FReply SCityMenuOverlay::OnCycleInitialBalanceClicked()
{
    ApplyHostLobbyConfigChange([](FCityMonopolyLobbyConfig& Cfg) {
        if (Cfg.InitialBalance <= 1000) Cfg.InitialBalance = 1500;
        else if (Cfg.InitialBalance <= 1500) Cfg.InitialBalance = 2000;
        else Cfg.InitialBalance = 1000;
    });
    return FReply::Handled();
}

FReply SCityMenuOverlay::OnCyclePassStartBonusClicked()
{
    ApplyHostLobbyConfigChange([](FCityMonopolyLobbyConfig& Cfg) {
        if (Cfg.PassStartBonus <= 150) Cfg.PassStartBonus = 200;
        else if (Cfg.PassStartBonus <= 200) Cfg.PassStartBonus = 300;
        else Cfg.PassStartBonus = 150;
    });
    return FReply::Handled();
}

FReply SCityMenuOverlay::OnToggleAuctionsClicked()
{
    ApplyHostLobbyConfigChange([](FCityMonopolyLobbyConfig& Cfg) {
        Cfg.bEnablePropertyAuctions = !Cfg.bEnablePropertyAuctions;
    });
    return FReply::Handled();
}

FReply SCityMenuOverlay::OnSwitchTeamClicked(int32 TargetTeamId)
{
    if (ACityPlayerController* PC = OwningPC.Get())
    {
        PC->ServerSetMonopolyLobbyTeam(TargetTeamId);
    }
    return FReply::Handled();
}

FReply SCityMenuOverlay::OnAuthSubmit()
{
    UCityProfileSubsystem* Profile = GetProfile();
    if (!Profile)
    {
        InlineError = TEXT("Profil sistemi başlatılamadı.");
        return FReply::Handled();
    }

    const FString Disp = DisplayNameInput.IsValid() ? DisplayNameInput->GetText().ToString() : FString();
    FString Err;
    if (!Profile->EnterWithDisplayName(Disp, Err))
    {
        InlineError = Err;
        return FReply::Handled();
    }

    InlineError.Reset();
    if (EditDisplayNameInput.IsValid())
    {
        EditDisplayNameInput->SetText(FText::FromString(Profile->GetSignedInDisplayName()));
    }
    return FReply::Handled();
}

FReply SCityMenuOverlay::OnSaveDisplayNameClicked()
{
    UCityProfileSubsystem* Profile = GetProfile();
    if (!Profile)
    {
        InlineError = TEXT("Profil sistemi başlatılamadı.");
        return FReply::Handled();
    }
    const FString NewName = EditDisplayNameInput.IsValid() ? EditDisplayNameInput->GetText().ToString() : FString();
    FString Err;
    if (!Profile->UpdateDisplayName(NewName, Err))
    {
        InlineError = Err;
        return FReply::Handled();
    }
    InlineError.Reset();
    if (EditDisplayNameInput.IsValid())
    {
        EditDisplayNameInput->SetText(FText::FromString(Profile->GetSignedInDisplayName()));
    }
    if (ACityPlayerController* PC = OwningPC.Get(); PC && PC->GetEffectiveCityPlayerId() >= 0)
    {
        PC->ServerSetPlayerDisplayName(Profile->GetSignedInDisplayName());
    }
    return FReply::Handled();
}

FReply SCityMenuOverlay::OnHostRoomClicked()
{
    InlineError.Reset();
    ACityPlayerController* PC = OwningPC.Get();
    if (!PC || !PC->TriggerHostLanAction())
    {
        InlineError = (PC && !PC->GetLastLanError().IsEmpty())
            ? PC->GetLastLanError()
            : TEXT("Oda kurulamadı. Lütfen tekrar deneyin.");
        return FReply::Handled();
    }
    if (UCityProfileSubsystem* Profile = GetProfile())
    {
        Profile->SetCurrentMenuScreen(ECityMenuScreen::Lobby);
    }
    return FReply::Handled();
}

FReply SCityMenuOverlay::OnOpenJoinScreenClicked()
{
    InlineError.Reset();
    if (UCityProfileSubsystem* Profile = GetProfile())
    {
        Profile->SetCurrentMenuScreen(ECityMenuScreen::JoinLan);
        if (JoinIpInput.IsValid()) JoinIpInput->SetText(FText::FromString(Profile->GetLastJoinIp()));
        if (JoinPortInput.IsValid()) JoinPortInput->SetText(FText::FromString(FString::FromInt(Profile->GetLastJoinPort())));
        return OnSearchLanRoomsClicked();
    }
    return FReply::Handled();
}

FReply SCityMenuOverlay::OnSignOutClicked()
{
    InlineError.Reset();
    if (UCityProfileSubsystem* Profile = GetProfile())
    {
        Profile->SignOut();
    }
    return FReply::Handled();
}

FReply SCityMenuOverlay::OnExitGameClicked()
{
    if (ACityPlayerController* PC = OwningPC.Get())
    {
        PC->ExitGameFromMenu();
    }
    return FReply::Handled();
}

FReply SCityMenuOverlay::OnConnectLanClicked()
{
    InlineError.Reset();
    const FString Ip = JoinIpInput.IsValid() ? JoinIpInput->GetText().ToString().TrimStartAndEnd() : FString();
    const FString PortStr = JoinPortInput.IsValid() ? JoinPortInput->GetText().ToString().TrimStartAndEnd() : TEXT("7777");
    int32 Port = 0;
    if (!LexTryParseString(Port, *PortStr) || Port < 1 || Port > 65535)
    {
        InlineError = TEXT("Port 1–65535 arasında olmalıdır.");
        return FReply::Handled();
    }
    return ConnectToLanRoom(Ip, Port);
}

FReply SCityMenuOverlay::ConnectToLanRoom(FString Address, int32 Port)
{
    if (ACityPlayerController* PC = OwningPC.Get())
    {
        bAwaitingLanRooms = false;
        PC->GetLanDiscovery().CancelSearch();
        LanSearchStatus = FText::GetEmpty();
        PC->ConnectToLanRoom(Address, Port, InlineError);
    }
    return FReply::Handled();
}

FReply SCityMenuOverlay::OnSearchLanRoomsClicked()
{
    InlineError.Reset();
    if (DiscoveredRoomsBox.IsValid())
    {
        DiscoveredRoomsBox->ClearChildren();
    }

    ACityPlayerController* PC = OwningPC.Get();
    bAwaitingLanRooms = PC && PC->GetLanDiscovery().StartSearch();
    LanSearchStatus = FText::FromString(bAwaitingLanRooms
        ? TEXT("Yerel ağda oda aranıyor…")
        : TEXT("Oda araması başlatılamadı. IP ve port ile bağlanabilirsin."));
    return FReply::Handled();
}

FText SCityMenuOverlay::GetLanSearchStatusText() const
{
    return LanSearchStatus;
}

void SCityMenuOverlay::RefreshLanRoomSearch()
{
    if (!bAwaitingLanRooms)
    {
        return;
    }

    ACityPlayerController* PC = OwningPC.Get();
    if (!PC || PC->GetLanDiscovery().IsSearching())
    {
        return;
    }
    bAwaitingLanRooms = false;

    const TArray<FCityDiscoveredLanRoom>& Rooms = PC->GetLanDiscovery().GetRooms();
    if (Rooms.Num() == 1)
    {
        ConnectToLanRoom(Rooms[0].Address, Rooms[0].Port);
        return;
    }

    LanSearchStatus = FText::FromString(Rooms.IsEmpty()
        ? TEXT("Oda bulunamadı. Yeniden tara veya IP ve port gir.")
        : TEXT("Birden fazla oda bulundu. Katılacağın odayı seç."));

    if (DiscoveredRoomsBox.IsValid())
    {
        for (const FCityDiscoveredLanRoom& Room : Rooms)
        {
            DiscoveredRoomsBox->AddSlot().AutoHeight().Padding(0.0f, 2.0f)
            [
                MakeRoundedButton(FText::FromString(FString::Printf(TEXT("Katıl: %s:%d"), *Room.Address, Room.Port)),
                    Srgb(32, 152, 86), FLinearColor::White, 11, FMargin(12.0f, 8.0f),
                    FOnClicked::CreateSP(this, &SCityMenuOverlay::ConnectToLanRoom, Room.Address, Room.Port))
            ];
        }
    }
}

FReply SCityMenuOverlay::OnBackToMainMenuClicked()
{
    bAwaitingLanRooms = false;
    if (ACityPlayerController* PC = OwningPC.Get())
    {
        PC->GetLanDiscovery().CancelSearch();
        PC->ClearConnectionError();
    }
    InlineError.Reset();
    if (UCityProfileSubsystem* Profile = GetProfile())
    {
        Profile->SetCurrentMenuScreen(Profile->IsSignedIn() ? ECityMenuScreen::MainMenu : ECityMenuScreen::Auth);
    }
    return FReply::Handled();
}

FReply SCityMenuOverlay::OnStartMatchClicked()
{
    if (ACityPlayerController* PC = OwningPC.Get())
    {
        PC->TriggerStartLanMatchAction();
    }
    return FReply::Handled();
}

FReply SCityMenuOverlay::OnLeaveLobbyToMenuClicked()
{
    InlineError.Reset();
    if (ACityPlayerController* PC = OwningPC.Get())
    {
        PC->ReturnToMainMenuFromEndScreen();
    }
    return FReply::Handled();
}

void SCityMenuOverlay::RebuildLobbyRosterBox()
{
    if (!LobbyRosterBox.IsValid())
    {
        return;
    }
    LobbyRosterBox->ClearChildren();

    const ACityPlayerController* PC = OwningPC.Get();
    const UWorld* World = PC ? PC->GetWorld() : nullptr;
    const ACityGameState* GS = World ? World->GetGameState<ACityGameState>() : nullptr;
    if (!GS || GS->PlayerSummaries.Num() == 0)
    {
        LobbyRosterBox->AddSlot().AutoHeight()
        [
            SNew(STextBlock).Text(FText::FromString(TEXT("Henüz oyuncu yok."))).ColorAndOpacity(FLinearColor(0.75f, 0.80f, 0.88f, 1.0f))
        ];
        return;
    }

    std::vector<int> Ids;
    for (const FCityPlayerSummary& P : GS->PlayerSummaries)
    {
        if (P.PlayerId >= 0) Ids.push_back(P.PlayerId);
    }
    const auto Owners = CityGames::AssignPawnProfiles(Ids);

    const bool bTeams2v2Lobby = GS->bMonopolyModeActive && GS->MonopolyLobbyConfig.PlayMode == ECityMatchPlayMode::Teams2v2;
    const int32 LocalId = PC ? PC->GetEffectiveCityPlayerId() : -1;

    for (int32 i = 0; i < GS->PlayerSummaries.Num(); ++i)
    {
        const FCityPlayerSummary& P = GS->PlayerSummaries[i];
        int32 ProfileIdx = i % 5;
        if (Owners.has_value())
        {
            for (int32 Slot = 0; Slot < CityGames::MaxPawnPlayers; ++Slot)
            {
                if ((*Owners)[static_cast<std::size_t>(Slot)] == P.PlayerId) { ProfileIdx = Slot; break; }
            }
        }
        const auto ProfileOpt = CityGames::GetPawnVisualProfile(ProfileIdx);
        const FLinearColor DotCol = ProfileOpt.has_value()
            ? FLinearColor(ProfileOpt->Color.R, ProfileOpt->Color.G, ProfileOpt->Color.B, 1.0f)
            : FLinearColor::White;
        int32 TeamId = -1;
        if (bTeams2v2Lobby)
        {
            for (const FCityMonopolyPlayerState& Mp : GS->MonopolySnapshot.Players)
            {
                if (Mp.PlayerId == P.PlayerId) { TeamId = Mp.TeamId; break; }
            }
        }
        const FString TeamSuffix = (bTeams2v2Lobby && (TeamId == 0 || TeamId == 1))
            ? FString::Printf(TEXT("  [Takım %d]"), TeamId + 1)
            : TEXT("");
        const FString Label = FString::Printf(
            TEXT("[#%d] %s%s%s"),
            i + 1,
            *P.DisplayName,
            P.bIsHost ? TEXT("  [Kurucu]") : TEXT(""),
            *TeamSuffix);

        TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox)
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 8.0f, 0.0f)
            [
                SNew(SBox).WidthOverride(14.0f).HeightOverride(14.0f)
                [
                    SNew(SBorder)
                    .BorderImage(&DotBrush)
                    .BorderBackgroundColor(DotCol)
                ]
            ]
            + SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
            [
                SNew(STextBlock)
                .Text(FText::FromString(Label))
                .Font(FCoreStyle::GetDefaultFontStyle(P.bIsHost ? "Bold" : "Regular", 11))
                .ColorAndOpacity(P.bIsHost ? Srgb(248, 206, 86) : FLinearColor::White)
            ];

        if (bTeams2v2Lobby && P.PlayerId == LocalId)
        {
            const int32 NextTeam = (TeamId == 0) ? 1 : 0;
            Row->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(6.0f, 0.0f, 0.0f, 0.0f)
            [
                MakeRoundedButton(
                    FText::FromString(FString::Printf(TEXT("Takım %d'e Geç"), NextTeam + 1)),
                    Srgb(48, 88, 138), FLinearColor::White, 9, FMargin(9.0f, 4.0f),
                    FOnClicked::CreateSP(this, &SCityMenuOverlay::OnSwitchTeamClicked, NextTeam), false)
            ];
        }

        LobbyRosterBox->AddSlot().AutoHeight().Padding(0.0f, 3.0f) [ Row ];
    }
}

void SCityMenuOverlay::RefreshState()
{
    RefreshLanRoomSearch();
    const ACityPlayerController* PC = OwningPC.Get();
    const UWorld* World = PC ? PC->GetWorld() : nullptr;
    const ACityGameState* GS = World ? World->GetGameState<ACityGameState>() : nullptr;
    uint32 Hash = 0;
    if (GS)
    {
        Hash = GetTypeHash(GS->PlayerSummaries.Num());
        Hash = HashCombine(Hash, GetTypeHash(GS->bMonopolyModeActive ? 1 : 0));
        Hash = HashCombine(Hash, GetTypeHash(static_cast<uint8>(GS->MonopolyLobbyConfig.Theme)));
        Hash = HashCombine(Hash, GetTypeHash(static_cast<uint8>(GS->MonopolyLobbyConfig.PlayMode)));
        Hash = HashCombine(Hash, GetTypeHash(GS->MonopolyLobbyConfig.InitialBalance));
        Hash = HashCombine(Hash, GetTypeHash(GS->MonopolyLobbyConfig.PassStartBonus));
        Hash = HashCombine(Hash, GetTypeHash(GS->MonopolyLobbyConfig.bEnablePropertyAuctions ? 1 : 0));
        Hash = HashCombine(Hash, GetTypeHash(PC ? PC->GetEffectiveCityPlayerId() : -1));
        for (const FCityMonopolyPlayerState& Mp : GS->MonopolySnapshot.Players)
        {
            Hash = HashCombine(Hash, GetTypeHash(Mp.TeamId));
        }
        for (const FCityPlayerSummary& P : GS->PlayerSummaries)
        {
            Hash = HashCombine(Hash, GetTypeHash(P.PlayerId));
            Hash = HashCombine(Hash, GetTypeHash(P.DisplayName));
            Hash = HashCombine(Hash, GetTypeHash(P.bIsHost ? 1 : 0));
        }
    }
    if (Hash != LastRosterHash)
    {
        LastRosterHash = Hash;
        RebuildLobbyRosterBox();
    }
}
