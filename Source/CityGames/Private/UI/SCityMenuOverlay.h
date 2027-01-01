#pragma once

#include "CoreMinimal.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "CityGamesTypes.h"
#include "Widgets/SCompoundWidget.h"

class ACityPlayerController;
class SEditableTextBox;
class SMenuAnchor;
class STextBlock;
class SWidgetSwitcher;
class SVerticalBox;
class UCityProfileSubsystem;

/**
 * City Games Slate menu overlay covering Issue #57:
 * Auth (Giriş Yap / Hesap Oluştur), Main Menu (Oda Kur / Odaya Katıl / Çıkış),
 * Join LAN (IP + Port), and LAN Lobby (player roster, host-only Start, error banner).
 * Renders a procedural city-themed twilight skyline backdrop on menu screens and
 * collapses automatically during active gameplay / end screen.
 */
class SCityMenuOverlay : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SCityMenuOverlay) {}
        SLATE_ARGUMENT(TWeakObjectPtr<ACityPlayerController>, OwningPC)
    SLATE_END_ARGS()

    void Construct(const FArguments& InArgs);

    virtual int32 OnPaint(
        const FPaintArgs& Args,
        const FGeometry& AllottedGeometry,
        const FSlateRect& MyCullingRect,
        FSlateWindowElementList& OutDrawElements,
        int32 LayerId,
        const FWidgetStyle& InWidgetStyle,
        bool bParentEnabled) const override;

    void RefreshState();
    void SyncJoinInputsFromProfile();

private:
    TSharedRef<SWidget> BuildAuthScreen();
    TSharedRef<SWidget> BuildMainMenuScreen();
    TSharedRef<SWidget> BuildJoinLanScreen();
    TSharedRef<SWidget> BuildLobbyScreen();
    TSharedRef<SWidget> BuildSettingsScreen();
    TSharedRef<SWidget> BuildThemeDropdownMenu();
    TSharedRef<SWidget> MakeRoundedButton(
        const FText& Label,
        const FLinearColor& BgColor,
        const FLinearColor& TextColor,
        int32 FontSize,
        const FMargin& Padding,
        FOnClicked OnClicked,
        bool bBold = true) const;
    TSharedRef<SWidget> MakeToggleButton(
        TAttribute<FText> LabelAttr,
        TAttribute<FSlateColor> BgColorAttr,
        int32 FontSize,
        const FMargin& Padding,
        FOnClicked OnClicked) const;

    UCityProfileSubsystem* GetProfile() const;
    int32 GetActiveWidgetIndex() const;
    EVisibility GetOverlayVisibility() const;
    EVisibility GetErrorVisibility() const;
    FText GetErrorText() const;
    FText GetSignedInBadgeText() const;
    FText GetLobbyHostInfoText() const;
    FText GetLobbyStatusText() const;
    bool IsHostStartEnabled() const;
    EVisibility GetStartButtonVisibility() const;
    EVisibility GetMonopolyLobbySettingsVisibility() const;
    bool CanHostEditLobbySettings() const;
    FText GetLobbySettingsSummaryText() const;
    FText GetThemeToggleLabel() const;
    FText GetPlayModeToggleLabel() const;
    FText GetInitialBalanceLabel() const;
    FText GetPassStartBonusLabel() const;
    FText GetAuctionToggleLabel() const;
    void ApplyHostLobbyConfigChange(TFunctionRef<void(FCityMonopolyLobbyConfig&)> Mutator);

    FReply OnAuthSubmit();
    FReply OnSaveDisplayNameClicked();
    FReply OnHostRoomClicked();
    FReply OnOpenJoinScreenClicked();
    FReply OnSignOutClicked();
    FReply OnExitGameClicked();
    FReply OnConnectLanClicked();
    FReply OnSearchLanRoomsClicked();
    FReply ConnectToLanRoom(FString Address, int32 Port);
    FText GetLanSearchStatusText() const;
    FReply OnBackToMainMenuClicked();
    FReply OnOpenSettingsClicked();
    FReply OnCloseSettingsClicked();
    FReply OnSelectDisplayModeClicked(int32 ModeIndex);
    FReply OnToggleMuteClicked();
    FReply OnToggleThemeClicked();
    FReply OnToggleThemeDropdownClicked();
    FReply OnSelectThemeClicked(ECityBoardTheme Theme);
    FReply OnTogglePlayModeClicked();
    FReply OnCycleInitialBalanceClicked();
    FReply OnCyclePassStartBonusClicked();
    FReply OnToggleAuctionsClicked();
    FReply OnSwitchTeamClicked(int32 TargetTeamId);
    FReply OnStartMatchClicked();
    FReply OnLeaveLobbyToMenuClicked();
    void OnInitialBalanceSliderChanged(float NewValue);
    void OnPassStartBonusSliderChanged(float NewValue);
    void OnMasterVolumeSliderChanged(float NewValue);
    void OnSfxVolumeSliderChanged(float NewValue);

    void RefreshLanRoomSearch();
    void RebuildLobbyRosterBox();

    TWeakObjectPtr<ACityPlayerController> OwningPC;
    bool bAwaitingLanRooms = false;
    bool bThemeDropdownOpen = false;
    FText LanSearchStatus;
    FString InlineError;
    uint32 LastRosterHash = 0;

    TSharedPtr<SEditableTextBox> DisplayNameInput;
    TSharedPtr<SEditableTextBox> EditDisplayNameInput;
    TSharedPtr<SEditableTextBox> JoinIpInput;
    TSharedPtr<SEditableTextBox> JoinPortInput;
    TSharedPtr<SVerticalBox> DiscoveredRoomsBox;
    TSharedPtr<SVerticalBox> LobbyRosterBox;
    TSharedPtr<SMenuAnchor> ThemeMenuAnchor;

    FSlateRoundedBoxBrush CardOuterBrush{FLinearColor::White, 18.0f};
    FSlateRoundedBoxBrush CardInnerBrush{FLinearColor::White, 16.0f};
    FSlateRoundedBoxBrush PanelBrush{FLinearColor::White, 12.0f};
    FSlateRoundedBoxBrush PopupBrush{FLinearColor::White, 10.0f};
    FSlateRoundedBoxBrush ButtonBrush{FLinearColor::White, 9.0f};
    FSlateRoundedBoxBrush DotBrush{FLinearColor::White, 7.0f};
    FSlateRoundedBoxBrush ErrorBrush{FLinearColor::White, 9.0f};
};
