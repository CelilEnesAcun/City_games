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

    TSharedRef<SWidget> MakeFlatButton(
        const FText& Label,
        const FLinearColor& BgColor,
        const FLinearColor& TextColor,
        int32 FontSize,
        const FMargin& Padding,
        FOnClicked OnClicked,
        bool bBold = true)
    {
        return SNew(SButton)
            .ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("NoBorder"))
            .ContentPadding(0.0f)
            .OnClicked(OnClicked)
            [
                SNew(SBorder)
                .BorderImage(FCoreStyle::Get().GetBrush("GenericWhiteBox"))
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
                .WidthOverride(480.0f)
                [
                    SNew(SBorder)
                    .BorderImage(FCoreStyle::Get().GetBrush("GenericWhiteBox"))
                    .BorderBackgroundColor(Srgb(212, 172, 68, 200))
                    .Padding(FMargin(2.0f))
                    [
                        SNew(SBorder)
                        .BorderImage(FCoreStyle::Get().GetBrush("GenericWhiteBox"))
                        .BorderBackgroundColor(Srgb(12, 20, 36, 236))
                        .Padding(FMargin(28.0f, 24.0f))
                        [
                            SNew(SVerticalBox)
                            + SVerticalBox::Slot()
                            .AutoHeight()
                            .HAlign(HAlign_Center)
                            .Padding(0.0f, 0.0f, 0.0f, 4.0f)
                            [
                                SNew(STextBlock)
                                .Text(FText::FromString(TEXT("CITY GAMES")))
                                .Font(FCoreStyle::GetDefaultFontStyle("Bold", 28))
                                .ColorAndOpacity(Srgb(248, 206, 86))
                            ]
                            + SVerticalBox::Slot()
                            .AutoHeight()
                            .HAlign(HAlign_Center)
                            .Padding(0.0f, 0.0f, 0.0f, 18.0f)
                            [
                                SNew(STextBlock)
                                .Text(FText::FromString(TEXT("Dünya Turu · Klasik LAN Sürümü")))
                                .Font(FCoreStyle::GetDefaultFontStyle("Regular", 11))
                                .ColorAndOpacity(Srgb(184, 206, 234))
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
                            ]
                            + SVerticalBox::Slot()
                            .AutoHeight()
                            .Padding(0.0f, 12.0f, 0.0f, 0.0f)
                            [
                                SNew(SBorder)
                                .Visibility(this, &SCityMenuOverlay::GetErrorVisibility)
                                .BorderImage(FCoreStyle::Get().GetBrush("GenericWhiteBox"))
                                .BorderBackgroundColor(Srgb(138, 34, 34, 240))
                                .Padding(FMargin(10.0f, 7.0f))
                                [
                                    SNew(STextBlock)
                                    .Text(this, &SCityMenuOverlay::GetErrorText)
                                    .AutoWrapText(true)
                                    .Font(FCoreStyle::GetDefaultFontStyle("Regular", 10))
                                    .ColorAndOpacity(Srgb(255, 234, 228))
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
    RebuildLobbySeatSelector();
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
        + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 14.0f)
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(1.0f).Padding(0.0f, 0.0f, 4.0f, 0.0f)
            [
                SNew(SButton)
                .ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("NoBorder"))
                .ContentPadding(0.0f)
                .OnClicked(this, &SCityMenuOverlay::OnSwitchToLoginTab)
                [
                    SNew(SBorder)
                    .BorderImage(FCoreStyle::Get().GetBrush("GenericWhiteBox"))
                    .BorderBackgroundColor_Lambda([this]() { return !bRegisterMode ? Srgb(40, 114, 198) : Srgb(28, 38, 56); })
                    .Padding(FMargin(10.0f, 9.0f))
                    .HAlign(HAlign_Center)
                    [
                        SNew(STextBlock)
                        .Text(FText::FromString(TEXT("Giriş Yap")))
                        .Font(FCoreStyle::GetDefaultFontStyle("Bold", 11))
                        .ColorAndOpacity(FLinearColor::White)
                    ]
                ]
            ]
            + SHorizontalBox::Slot().FillWidth(1.0f).Padding(4.0f, 0.0f, 0.0f, 0.0f)
            [
                SNew(SButton)
                .ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("NoBorder"))
                .ContentPadding(0.0f)
                .OnClicked(this, &SCityMenuOverlay::OnSwitchToRegisterTab)
                [
                    SNew(SBorder)
                    .BorderImage(FCoreStyle::Get().GetBrush("GenericWhiteBox"))
                    .BorderBackgroundColor_Lambda([this]() { return bRegisterMode ? Srgb(34, 142, 82) : Srgb(28, 38, 56); })
                    .Padding(FMargin(10.0f, 9.0f))
                    .HAlign(HAlign_Center)
                    [
                        SNew(STextBlock)
                        .Text(FText::FromString(TEXT("Hesap Oluştur")))
                        .Font(FCoreStyle::GetDefaultFontStyle("Bold", 11))
                        .ColorAndOpacity(FLinearColor::White)
                    ]
                ]
            ]
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f)
        [
            SNew(STextBlock).Text(FText::FromString(TEXT("Profil Kimliği"))).ColorAndOpacity(Srgb(218, 228, 242))
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 2.0f, 0.0f, 8.0f)
        [
            SAssignNew(ProfileHandleInput, SEditableTextBox)
            .HintText(FText::FromString(TEXT("ör. furkan (3–24 ASCII)")))
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f)
        [
            SNew(SVerticalBox)
            .Visibility(this, &SCityMenuOverlay::GetRegisterFieldVisibility)
            + SVerticalBox::Slot().AutoHeight()
            [
                SNew(STextBlock).Text(FText::FromString(TEXT("Görünen Ad (maçta görünecek ad)"))).ColorAndOpacity(Srgb(218, 228, 242))
            ]
            + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 2.0f, 0.0f, 8.0f)
            [
                SAssignNew(DisplayNameInput, SEditableTextBox)
                .HintText(FText::FromString(TEXT("ör. Furkan Ş.")))
            ]
        ]
        + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 2.0f, 0.0f, 14.0f)
        [
            SNew(STextBlock)
            .Text(FText::FromString(TEXT("Yerel LAN profili · Parola gerektirmez")))
            .Font(FCoreStyle::GetDefaultFontStyle("Italic", 9))
            .ColorAndOpacity(Srgb(164, 186, 214))
        ]
        + SVerticalBox::Slot().AutoHeight()
        [
            SNew(SButton)
            .ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("NoBorder"))
            .ContentPadding(0.0f)
            .OnClicked(this, &SCityMenuOverlay::OnAuthSubmit)
            [
                SNew(SBorder)
                .BorderImage(FCoreStyle::Get().GetBrush("GenericWhiteBox"))
                .BorderBackgroundColor(Srgb(235, 184, 52))
                .Padding(FMargin(16.0f, 11.0f))
                .HAlign(HAlign_Center)
                [
                    SNew(STextBlock)
                    .Text(this, &SCityMenuOverlay::GetAuthSubmitText)
                    .Font(FCoreStyle::GetDefaultFontStyle("Bold", 12))
                    .ColorAndOpacity(Srgb(16, 22, 34))
                ]
            ]
        ];
}

TSharedRef<SWidget> SCityMenuOverlay::BuildMainMenuScreen()
{
    return SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 0.0f, 0.0f, 10.0f)
        [
            SNew(STextBlock)
            .Text(this, &SCityMenuOverlay::GetSignedInBadgeText)
            .Font(FCoreStyle::GetDefaultFontStyle("Bold", 12))
            .ColorAndOpacity(Srgb(92, 224, 144))
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 12.0f)
        [
            SNew(SVerticalBox)
            + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 3.0f)
            [
                SNew(STextBlock)
                .Text(FText::FromString(TEXT("Görünen Adı Güncelle")))
                .Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
                .ColorAndOpacity(Srgb(184, 204, 228))
            ]
            + SVerticalBox::Slot().AutoHeight()
            [
                SNew(SHorizontalBox)
                + SHorizontalBox::Slot().FillWidth(1.0f).Padding(0.0f, 0.0f, 6.0f, 0.0f)
                [
                    SAssignNew(EditDisplayNameInput, SEditableTextBox)
                    .HintText(FText::FromString(TEXT("Yeni görünen ad")))
                ]
                + SHorizontalBox::Slot().AutoWidth()
                [
                    MakeFlatButton(
                        FText::FromString(TEXT("Kaydet")),
                        Srgb(235, 184, 52),
                        Srgb(16, 22, 34),
                        10,
                        FMargin(12.0f, 5.0f),
                        FOnClicked::CreateSP(this, &SCityMenuOverlay::OnSaveDisplayNameClicked))
                ]
            ]
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 5.0f)
        [
            MakeFlatButton(
                FText::FromString(TEXT("Oda Kur")),
                Srgb(34, 142, 82),
                FLinearColor::White,
                13,
                FMargin(16.0f, 12.0f),
                FOnClicked::CreateSP(this, &SCityMenuOverlay::OnHostRoomClicked))
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 5.0f)
        [
            MakeFlatButton(
                FText::FromString(TEXT("Odaya Katıl")),
                Srgb(40, 114, 198),
                FLinearColor::White,
                13,
                FMargin(16.0f, 12.0f),
                FOnClicked::CreateSP(this, &SCityMenuOverlay::OnOpenJoinScreenClicked))
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 14.0f, 0.0f, 4.0f)
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(1.0f).Padding(0.0f, 0.0f, 4.0f, 0.0f)
            [
                MakeFlatButton(
                    FText::FromString(TEXT("Hesaptan Çık")),
                    Srgb(52, 64, 84),
                    FLinearColor::White,
                    11,
                    FMargin(12.0f, 9.0f),
                    FOnClicked::CreateSP(this, &SCityMenuOverlay::OnSignOutClicked),
                    false)
            ]
            + SHorizontalBox::Slot().FillWidth(1.0f).Padding(4.0f, 0.0f, 0.0f, 0.0f)
            [
                MakeFlatButton(
                    FText::FromString(TEXT("Çıkış")),
                    Srgb(154, 46, 46),
                    FLinearColor::White,
                    11,
                    FMargin(12.0f, 9.0f),
                    FOnClicked::CreateSP(this, &SCityMenuOverlay::OnExitGameClicked),
                    true)
            ]
        ];
}

TSharedRef<SWidget> SCityMenuOverlay::BuildJoinLanScreen()
{
    return SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 0.0f, 0.0f, 12.0f)
        [
            SNew(STextBlock)
            .Text(FText::FromString(TEXT("LAN Odasına Katıl")))
            .Font(FCoreStyle::GetDefaultFontStyle("Bold", 14))
            .ColorAndOpacity(Srgb(248, 206, 86))
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 4.0f)
        [
            SNew(STextBlock)
            .Text(this, &SCityMenuOverlay::GetLanSearchStatusText)
            .AutoWrapText(true)
            .ColorAndOpacity(Srgb(218, 228, 242))
        ]
        + SVerticalBox::Slot().AutoHeight()
        [
            SNew(SBox).MaxDesiredHeight(120.0f)
            [
                SNew(SScrollBox)
                + SScrollBox::Slot()
                [
                    SAssignNew(DiscoveredRoomsBox, SVerticalBox)
                ]
            ]
        ]
        + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0.0f, 4.0f, 0.0f, 8.0f)
        [
            MakeFlatButton(FText::FromString(TEXT("Yeniden Tara")), Srgb(52, 64, 84), FLinearColor::White,
                10, FMargin(9.0f, 6.0f), FOnClicked::CreateSP(this, &SCityMenuOverlay::OnSearchLanRoomsClicked), false)
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f)
        [
            SNew(STextBlock).Text(FText::FromString(TEXT("Kurucu IP Adresi"))).ColorAndOpacity(Srgb(218, 228, 242))
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 2.0f, 0.0f, 8.0f)
        [
            SAssignNew(JoinIpInput, SEditableTextBox)
            .HintText(FText::FromString(TEXT("ör. 192.168.1.101")))
            .OnTextChanged_Lambda([this](const FText&) { bAwaitingLanRooms = false; })
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f)
        [
            SNew(STextBlock).Text(FText::FromString(TEXT("Port"))).ColorAndOpacity(Srgb(218, 228, 242))
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 2.0f, 0.0f, 16.0f)
        [
            SAssignNew(JoinPortInput, SEditableTextBox)
            .Text(FText::FromString(TEXT("7777")))
            .OnTextChanged_Lambda([this](const FText&) { bAwaitingLanRooms = false; })
        ]
        + SVerticalBox::Slot().AutoHeight()
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(1.0f).Padding(0.0f, 0.0f, 4.0f, 0.0f)
            [
                MakeFlatButton(
                    FText::FromString(TEXT("Geri")),
                    Srgb(52, 64, 84),
                    FLinearColor::White,
                    11,
                    FMargin(12.0f, 11.0f),
                    FOnClicked::CreateSP(this, &SCityMenuOverlay::OnBackToMainMenuClicked),
                    false)
            ]
            + SHorizontalBox::Slot().FillWidth(2.0f).Padding(4.0f, 0.0f, 0.0f, 0.0f)
            [
                MakeFlatButton(
                    FText::FromString(TEXT("Bağlan")),
                    Srgb(34, 142, 82),
                    FLinearColor::White,
                    12,
                    FMargin(12.0f, 11.0f),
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
            .Font(FCoreStyle::GetDefaultFontStyle("Bold", 15))
            .ColorAndOpacity(Srgb(248, 206, 86))
        ]
        + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 0.0f, 0.0f, 10.0f)
        [
            SNew(STextBlock)
            .Text(this, &SCityMenuOverlay::GetLobbyHostInfoText)
            .Font(FCoreStyle::GetDefaultFontStyle("Regular", 10))
            .ColorAndOpacity(Srgb(184, 214, 242))
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f, 0.0f, 10.0f)
        [
            SNew(SBorder)
            .BorderImage(FCoreStyle::Get().GetBrush("GenericWhiteBox"))
            .BorderBackgroundColor(Srgb(20, 31, 52, 232))
            .Padding(FMargin(14.0f, 12.0f))
            [
                SAssignNew(LobbyRosterBox, SVerticalBox)
            ]
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 8.0f)
        [
            SNew(SVerticalBox)
            + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 0.0f, 0.0f, 4.0f)
            [
                SNew(STextBlock)
                .Text(FText::FromString(TEXT("Koltuk Seç (0–4)")))
                .Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
                .ColorAndOpacity(Srgb(184, 214, 242))
            ]
            + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
            [
                SAssignNew(LobbySeatBox, SHorizontalBox)
            ]
        ]
        + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 0.0f, 0.0f, 12.0f)
        [
            SNew(STextBlock)
            .Text(this, &SCityMenuOverlay::GetLobbyStatusText)
            .ColorAndOpacity(Srgb(218, 228, 242))
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f)
        [
            SNew(SBox)
            .Visibility(this, &SCityMenuOverlay::GetStartButtonVisibility)
            .IsEnabled(this, &SCityMenuOverlay::IsHostStartEnabled)
            [
                MakeFlatButton(
                    FText::FromString(TEXT("Maçı Başlat (Enter)")),
                    Srgb(34, 142, 82),
                    FLinearColor::White,
                    12,
                    FMargin(16.0f, 11.0f),
                    FOnClicked::CreateSP(this, &SCityMenuOverlay::OnStartMatchClicked))
            ]
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 6.0f, 0.0f, 0.0f)
        [
            MakeFlatButton(
                FText::FromString(TEXT("Ana Menüye Dön")),
                Srgb(52, 64, 84),
                FLinearColor::White,
                11,
                FMargin(12.0f, 10.0f),
                FOnClicked::CreateSP(this, &SCityMenuOverlay::OnLeaveLobbyToMenuClicked),
                false)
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
    if (GetOverlayVisibility() == EVisibility::Visible && Screen != ECityMenuScreen::Lobby)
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
    const UWorld* World = PC->GetWorld();
    const ACityGameState* GS = World ? World->GetGameState<ACityGameState>() : nullptr;
    if (GS && (GS->bMonopolyModeActive || GS->MatchPhase == ECityMatchPhase::InGame || GS->MatchPhase == ECityMatchPhase::Finished))
    {
        return EVisibility::Collapsed;
    }
    const UCityProfileSubsystem* Profile = GetProfile();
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
    case ECityMenuScreen::Auth:
    default:                        return 0;
    }
}

EVisibility SCityMenuOverlay::GetRegisterFieldVisibility() const
{
    return bRegisterMode ? EVisibility::Visible : EVisibility::Collapsed;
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

FText SCityMenuOverlay::GetAuthTitleText() const
{
    return FText::FromString(bRegisterMode ? TEXT("Hesap Oluştur") : TEXT("Giriş Yap"));
}

FText SCityMenuOverlay::GetAuthSubmitText() const
{
    return FText::FromString(bRegisterMode ? TEXT("Profil Oluştur ve Devam Et") : TEXT("Giriş Yap"));
}

FText SCityMenuOverlay::GetSignedInBadgeText() const
{
    if (const UCityProfileSubsystem* Profile = GetProfile(); Profile && Profile->IsSignedIn())
    {
        return FText::FromString(FString::Printf(
            TEXT("Hoş geldin, %s (@%s)"),
            *Profile->GetSignedInDisplayName(),
            *Profile->GetSignedInProfileHandle()));
    }
    return FText::FromString(TEXT("Misafir"));
}

FText SCityMenuOverlay::GetLobbyHostInfoText() const
{
    if (const ACityPlayerController* PC = OwningPC.Get())
    {
        if (PC->GetNetMode() == NM_ListenServer)
        {
            return FText::FromString(FString::Printf(TEXT("Oda Açık · Kurucu IP: %s:7777"), *PC->GetLocalLanIpv4Address()));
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

FReply SCityMenuOverlay::OnSwitchToLoginTab()
{
    bRegisterMode = false;
    InlineError.Reset();
    return FReply::Handled();
}

FReply SCityMenuOverlay::OnSwitchToRegisterTab()
{
    bRegisterMode = true;
    InlineError.Reset();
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

    const FString Handle = ProfileHandleInput.IsValid() ? ProfileHandleInput->GetText().ToString() : FString();
    const FString Disp = DisplayNameInput.IsValid() ? DisplayNameInput->GetText().ToString() : FString();

    FString Err;
    const bool bOk = bRegisterMode
        ? Profile->RegisterProfile(Handle, Disp, Err)
        : Profile->LoginProfile(Handle, Err);
    if (!bOk)
    {
        InlineError = Err;
        return FReply::Handled();
    }

    InlineError.Reset();
    if (EditDisplayNameInput.IsValid())
    {
        EditDisplayNameInput->SetText(FText::FromString(Profile->GetSignedInDisplayName()));
    }
    if (ACityPlayerController* PC = OwningPC.Get())
    {
        PC->ServerSetPlayerDisplayName(Profile->GetSignedInDisplayName());
        if (Profile->GetPreferredMatchPlayerId() >= 0)
        {
            PC->ServerRequestChangeLobbySeat(Profile->GetPreferredMatchPlayerId());
        }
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
    if (ACityPlayerController* PC = OwningPC.Get())
    {
        PC->ServerSetPlayerDisplayName(Profile->GetSignedInDisplayName());
    }
    return FReply::Handled();
}

FReply SCityMenuOverlay::OnSeatClicked(int32 SeatId)
{
    InlineError.Reset();
    if (UCityProfileSubsystem* Profile = GetProfile(); Profile && Profile->IsSignedIn())
    {
        FString Err;
        if (!Profile->UpdatePreferredMatchPlayerId(SeatId, Err))
        {
            InlineError = Err;
            return FReply::Handled();
        }
    }
    if (ACityPlayerController* PC = OwningPC.Get())
    {
        PC->ServerRequestChangeLobbySeat(SeatId);
    }
    LastRosterHash = 0;
    RebuildLobbySeatSelector();
    return FReply::Handled();
}

FReply SCityMenuOverlay::OnHostRoomClicked()
{
    InlineError.Reset();
    if (UCityProfileSubsystem* Profile = GetProfile())
    {
        Profile->SetCurrentMenuScreen(ECityMenuScreen::Lobby);
    }
    if (ACityPlayerController* PC = OwningPC.Get())
    {
        PC->TriggerHostLanAction();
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
                MakeFlatButton(FText::FromString(FString::Printf(TEXT("Katıl: %s:%d"), *Room.Address, Room.Port)),
                    Srgb(34, 142, 82), FLinearColor::White, 11, FMargin(9.0f, 6.0f),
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
        const FString Label = FString::Printf(
            TEXT("[#%d] %s%s"),
            P.PlayerId,
            *P.DisplayName,
            P.bIsHost ? TEXT("  [Kurucu]") : TEXT(""));

        LobbyRosterBox->AddSlot().AutoHeight().Padding(0.0f, 3.0f)
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 8.0f, 0.0f)
            [
                SNew(SBox).WidthOverride(14.0f).HeightOverride(14.0f)
                [
                    SNew(SBorder)
                    .BorderImage(FCoreStyle::Get().GetBrush("GenericWhiteBox"))
                    .BorderBackgroundColor(DotCol)
                ]
            ]
            + SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
            [
                SNew(STextBlock)
                .Text(FText::FromString(Label))
                .Font(FCoreStyle::GetDefaultFontStyle(P.bIsHost ? "Bold" : "Regular", 11))
                .ColorAndOpacity(P.bIsHost ? Srgb(248, 206, 86) : FLinearColor::White)
            ]
        ];
    }
}

void SCityMenuOverlay::RebuildLobbySeatSelector()
{
    if (!LobbySeatBox.IsValid())
    {
        return;
    }
    LobbySeatBox->ClearChildren();

    const ACityPlayerController* PC = OwningPC.Get();
    const UWorld* World = PC ? PC->GetWorld() : nullptr;
    const ACityGameState* GS = World ? World->GetGameState<ACityGameState>() : nullptr;
    int32 LocalSeat = PC ? PC->GetEffectiveCityPlayerId() : -1;
    if (LocalSeat < 0)
    {
        if (const UCityProfileSubsystem* Profile = GetProfile())
        {
            LocalSeat = Profile->GetPreferredMatchPlayerId();
        }
    }

    for (int32 Seat = 0; Seat <= 4; ++Seat)
    {
        bool bOccupiedByOther = false;
        if (GS)
        {
            for (const FCityPlayerSummary& P : GS->PlayerSummaries)
            {
                if (P.PlayerId == Seat && P.PlayerId != LocalSeat)
                {
                    bOccupiedByOther = true;
                    break;
                }
            }
        }
        const bool bIsMine = (Seat == LocalSeat);
        const FLinearColor Bg = bIsMine
            ? Srgb(40, 114, 198)
            : (bOccupiedByOther ? Srgb(30, 36, 48) : Srgb(40, 56, 82));
        const FLinearColor Fg = bOccupiedByOther ? Srgb(112, 124, 144) : FLinearColor::White;

        LobbySeatBox->AddSlot()
        .AutoWidth()
        .Padding(3.0f, 0.0f)
        [
            SNew(SBox)
            .WidthOverride(44.0f)
            .IsEnabled(!bOccupiedByOther)
            [
                MakeFlatButton(
                    FText::AsNumber(Seat),
                    Bg,
                    Fg,
                    11,
                    FMargin(8.0f, 6.0f),
                    FOnClicked::CreateSP(this, &SCityMenuOverlay::OnSeatClicked, Seat),
                    bIsMine)
            ]
        ];
    }
}

void SCityMenuOverlay::RefreshState()
{
    RefreshLanRoomSearch();
    const ACityPlayerController* PC = OwningPC.Get();
    const UWorld* World = PC ? PC->GetWorld() : nullptr;
    const ACityGameState* GS = World ? World->GetGameState<ACityGameState>() : nullptr;
    uint32 Hash = GetTypeHash(PC ? PC->GetEffectiveCityPlayerId() : -1);
    if (GS)
    {
        Hash = HashCombine(Hash, GetTypeHash(GS->PlayerSummaries.Num()));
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
        RebuildLobbySeatSelector();
    }
}
