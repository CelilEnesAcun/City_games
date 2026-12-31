#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

class ACityPlayerController;
class SEditableTextBox;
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

    UCityProfileSubsystem* GetProfile() const;
    int32 GetActiveWidgetIndex() const;
    EVisibility GetOverlayVisibility() const;
    EVisibility GetRegisterFieldVisibility() const;
    EVisibility GetErrorVisibility() const;
    FText GetErrorText() const;
    FText GetAuthTitleText() const;
    FText GetAuthSubmitText() const;
    FText GetSignedInBadgeText() const;
    FText GetLobbyHostInfoText() const;
    FText GetLobbyStatusText() const;
    bool IsHostStartEnabled() const;
    EVisibility GetStartButtonVisibility() const;

    FReply OnSwitchToLoginTab();
    FReply OnSwitchToRegisterTab();
    FReply OnAuthSubmit();
    FReply OnSaveDisplayNameClicked();
    FReply OnSeatClicked(int32 SeatId);
    FReply OnHostRoomClicked();
    FReply OnOpenJoinScreenClicked();
    FReply OnSignOutClicked();
    FReply OnExitGameClicked();
    FReply OnConnectLanClicked();
    FReply OnSearchLanRoomsClicked();
    FReply ConnectToLanRoom(FString Address, int32 Port);
    FText GetLanSearchStatusText() const;
    FReply OnBackToMainMenuClicked();
    FReply OnStartMatchClicked();
    FReply OnLeaveLobbyToMenuClicked();

    void RefreshLanRoomSearch();
    void RebuildLobbyRosterBox();
    void RebuildLobbySeatSelector();

    TWeakObjectPtr<ACityPlayerController> OwningPC;
    bool bRegisterMode = false;
    bool bAwaitingLanRooms = false;
    FText LanSearchStatus;
    FString InlineError;
    uint32 LastRosterHash = 0;

    TSharedPtr<SEditableTextBox> ProfileHandleInput;
    TSharedPtr<SEditableTextBox> DisplayNameInput;
    TSharedPtr<SEditableTextBox> EditDisplayNameInput;
    TSharedPtr<SEditableTextBox> JoinIpInput;
    TSharedPtr<SEditableTextBox> JoinPortInput;
    TSharedPtr<SVerticalBox> DiscoveredRoomsBox;
    TSharedPtr<SVerticalBox> LobbyRosterBox;
    TSharedPtr<SHorizontalBox> LobbySeatBox;
};
