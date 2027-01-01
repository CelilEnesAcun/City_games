#include "Game/CityPlayerController.h"

#include "Board/BoardGenerator.h"
#include "Game/CityGameMode.h"
#include "Game/CityGameState.h"
#include "Game/CityLanDiscovery.h"
#include "Game/CityPlayerState.h"
#include "Pawn/CityPawn.h"
#include "UI/CityHud.h"
#include "UI/CityProfileSubsystem.h"
#include "UI/SCityMenuOverlay.h"
#include "CityEconomyHud.h"
#include "CityLanLobbyUi.h"
#include "CityTurnHud.h"

#include "Camera/CameraActor.h"
#include "Components/InputComponent.h"
#include "Framework/Application/SlateApplication.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/NetConnection.h"
#include "Engine/NetDriver.h"
#include "Engine/World.h"
#include "GameFramework/GameSession.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/PlatformMisc.h"
#include "IPAddress.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/CommandLine.h"
#include "Misc/OutputDeviceRedirector.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Net/UnrealNetwork.h"
#include "SocketSubsystem.h"
#include "UnrealClient.h"

#include <string>

namespace
{
    void ExitLanAutoWithError(UWorld* World, uint8 StatusCode)
    {
        if (World)
        {
            if (UNetDriver* NetDriver = World->GetNetDriver())
            {
                NetDriver->Shutdown();
            }
        }
        if (GLog)
        {
            GLog->Flush();
        }
        // UE 5.6.1 Windows -NullRHI swallows exit status 1 with Force=false (returns 0),
        // so flush logs and shut down the NetDriver first, then force-exit with StatusCode.
        FPlatformMisc::RequestExitWithStatus(true, StatusCode);
    }

    FString UrlEncodeQueryValue(const FString& Value)
    {
        const FTCHARToUTF8 Utf8(*Value);
        FString Out;
        Out.Reserve(Utf8.Length() * 3);
        const char* Bytes = Utf8.Get();
        for (int32 i = 0; i < Utf8.Length(); ++i)
        {
            const uint8 Ch = static_cast<uint8>(Bytes[i]);
            const bool bUnreserved =
                (Ch >= 'A' && Ch <= 'Z') ||
                (Ch >= 'a' && Ch <= 'z') ||
                (Ch >= '0' && Ch <= '9') ||
                Ch == '-' || Ch == '_' || Ch == '.' || Ch == '~';
            if (bUnreserved)
            {
                Out.AppendChar(static_cast<TCHAR>(Ch));
            }
            else
            {
                Out.Append(FString::Printf(TEXT("%%%02X"), Ch));
            }
        }
        return Out;
    }
}

struct FCityLanClientState
{
    CityGames::FLanSessionUiState UiState;
    FCityLanDiscovery Discovery;
};

ACityPlayerController::ACityPlayerController()
    : LanClientState(MakeUnique<FCityLanClientState>())
{
}

ACityPlayerController::ACityPlayerController(FVTableHelper& Helper)
    : Super(Helper)
    , LanClientState(MakeUnique<FCityLanClientState>())
{
}

ACityPlayerController::~ACityPlayerController() = default;

void ACityPlayerController::BeginPlay()
{
    Super::BeginPlay();

    if (IsLocalController())
    {
        bAutoManageActiveCameraTarget = false;
        bShowMouseCursor = true;
        bEnableClickEvents = true;
        bEnableMouseOverEvents = true;

        if (GEngine)
        {
            if (!NetworkFailureHandle.IsValid())
            {
                NetworkFailureHandle = GEngine->OnNetworkFailure().AddUObject(this, &ACityPlayerController::HandleNetworkFailure);
            }
            if (!TravelFailureHandle.IsValid())
            {
                TravelFailureHandle = GEngine->OnTravelFailure().AddUObject(this, &ACityPlayerController::HandleTravelFailure);
            }
        }

        if (ABoardGenerator* Board = Cast<ABoardGenerator>(UGameplayStatics::GetActorOfClass(GetWorld(), ABoardGenerator::StaticClass())))
        {
            CachedBoard = Board;
            SetViewTarget(Board);
        }

#if WITH_DEV_AUTOMATION_TESTS || !UE_BUILD_SHIPPING
        const TCHAR* CmdLine = FCommandLine::Get();
        if (FParse::Value(CmdLine, TEXT("CityCaptureMode="), CaptureMode) &&
            FParse::Value(CmdLine, TEXT("CityCaptureOut="), CaptureOutPath))
        {
            bCaptureActive = true;
            bCaptureScenePrepared = false;
            bCaptureRequested = false;
            CaptureTimerSec = 0.0f;
            bShowcasePawnsLocked = true;
            UE_LOG(LogTemp, Log, TEXT("CityCapture enabled: mode=%s out=%s"), *CaptureMode, *CaptureOutPath);
        }

        if (FParse::Value(CmdLine, TEXT("CityLanAutoRole="), LanAutoRole) &&
            FParse::Value(CmdLine, TEXT("CityLanLogOut="), LanAutoLogOutPath))
        {
            bLanAutoActive = true;
            bLanAutoStarted = false;
            bLanAutoLogWritten = false;
            LanAutoElapsedSec = 0.0f;
            LanAutoPostLogSec = 0.0f;
            UE_LOG(LogTemp, Log, TEXT("CityLanAuto enabled: role=%s out=%s"), *LanAutoRole, *LanAutoLogOutPath);
        }
#endif

        if (UGameInstance* GI = GetGameInstance())
        {
            if (UCityProfileSubsystem* Profile = GI->GetSubsystem<UCityProfileSubsystem>())
            {
                if (GetNetMode() == NM_Client && Profile->GetCurrentMenuScreen() == ECityMenuScreen::Auth)
                {
                    Profile->SetCurrentMenuScreen(ECityMenuScreen::Lobby);
                }
                bLocalAudioMuted = Profile->IsAudioMuted();
                if (CachedBoard.IsValid())
                {
                    CachedBoard->SetMasterVolume(Profile->GetMasterVolume());
                    CachedBoard->SetSfxVolume(Profile->GetSfxVolume());
                    CachedBoard->SetAudioMuted(bLocalAudioMuted);
                }
            }
        }
        bDisplayNameSyncedToServer = false;
        LastSyncedDisplayName.Reset();

        const bool bSkipOverlayForCapture = bCaptureActive && !CaptureMode.StartsWith(TEXT("issue57_"), ESearchCase::IgnoreCase);
        if (!bLanAutoActive && !bSkipOverlayForCapture)
        {
            AttachMenuOverlay();
        }
    }
}

void ACityPlayerController::SetupInputComponent()
{
    Super::SetupInputComponent();

    if (!InputComponent)
    {
        return;
    }

    InputComponent->BindKey(EKeys::F5, IE_Pressed, this, &ACityPlayerController::HostLanFromKeyboard);
    InputComponent->BindKey(EKeys::Enter, IE_Pressed, this, &ACityPlayerController::StartLanMatchFromKeyboard);
    InputComponent->BindKey(EKeys::SpaceBar, IE_Pressed, this, &ACityPlayerController::RollFromKeyboard);
    InputComponent->BindKey(EKeys::B, IE_Pressed, this, &ACityPlayerController::BuyFromKeyboard);
    InputComponent->BindKey(EKeys::P, IE_Pressed, this, &ACityPlayerController::PassFromKeyboard);
    InputComponent->BindKey(EKeys::E, IE_Pressed, this, &ACityPlayerController::EndTurnFromKeyboard);
    InputComponent->BindKey(EKeys::BackSpace, IE_Pressed, this, &ACityPlayerController::ReturnToLobbyFromKeyboard);
    InputComponent->BindKey(EKeys::C, IE_Pressed, this, &ACityPlayerController::ToggleCameraModeFromKeyboard);
    InputComponent->BindKey(EKeys::R, IE_Pressed, this, &ACityPlayerController::ResetCameraFromKeyboard);
    InputComponent->BindKey(EKeys::MouseScrollUp, IE_Pressed, this, &ACityPlayerController::ZoomCameraInFromWheel);
    InputComponent->BindKey(EKeys::MouseScrollDown, IE_Pressed, this, &ACityPlayerController::ZoomCameraOutFromWheel);
    InputComponent->BindKey(EKeys::M, IE_Pressed, this, &ACityPlayerController::ToggleAudioMuteFromKeyboard);
    InputComponent->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &ACityPlayerController::SelectHoveredTileFromMouse).bConsumeInput = false;
    InputComponent->BindKey(EKeys::T, IE_Pressed, this, &ACityPlayerController::ToggleAnimationSpeedFromKeyboard);
    InputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &ACityPlayerController::ToggleSettingsMenuFromKeyboard);
}

const ACityGameState* ACityPlayerController::GetClassicGameState() const
{
    const UWorld* World = GetWorld();
    const ACityGameState* State = World ? World->GetGameState<ACityGameState>() : nullptr;
    return State && !State->bMonopolyModeActive ? State : nullptr;
}

void ACityPlayerController::SyncActionGuards(const ACityGameState* State)
{
    if (!State || State->MatchPhase != ECityMatchPhase::InGame)
    {
        bRollRequestInFlight = false;
        RollInFlightTurnNumber = -1;
        RollInFlightPlayerId = -1;
        bPurchaseDecisionInFlight = false;
        PurchaseInFlightTurnNumber = -1;
        PurchaseInFlightTileIndex = -1;
        return;
    }

    if (State->bMonopolyModeActive)
    {
        if (bRollRequestInFlight &&
            (State->CompletedTurns != RollInFlightTurnNumber ||
             State->ActivePlayerId != RollInFlightPlayerId ||
             State->MonopolySnapshot.SubPhase != ECityMonopolySubPhase::WaitingForRoll))
        {
            bRollRequestInFlight = false;
            RollInFlightTurnNumber = -1;
            RollInFlightPlayerId = -1;
        }
        if (bPurchaseDecisionInFlight &&
            (State->CompletedTurns != PurchaseInFlightTurnNumber ||
             State->MonopolySnapshot.SubPhase != ECityMonopolySubPhase::AwaitingBuyDecision ||
             State->MonopolySnapshot.PendingBuyTileIndex != PurchaseInFlightTileIndex))
        {
            bPurchaseDecisionInFlight = false;
            PurchaseInFlightTurnNumber = -1;
            PurchaseInFlightTileIndex = -1;
        }
        return;
    }

    if (bRollRequestInFlight &&
        (State->CompletedTurns != RollInFlightTurnNumber ||
         State->ActivePlayerId != RollInFlightPlayerId ||
         State->PendingOffer.bVisible))
    {
        bRollRequestInFlight = false;
        RollInFlightTurnNumber = -1;
        RollInFlightPlayerId = -1;
    }

    if (bPurchaseDecisionInFlight &&
        (State->CompletedTurns != PurchaseInFlightTurnNumber ||
         !State->PendingOffer.bVisible ||
         State->PendingOffer.TileIndex != PurchaseInFlightTileIndex))
    {
        bPurchaseDecisionInFlight = false;
        PurchaseInFlightTurnNumber = -1;
        PurchaseInFlightTileIndex = -1;
    }
}

bool ACityPlayerController::TriggerHostLanAction()
{
    const UWorld* World = GetWorld();
    const ACityGameState* State = World ? World->GetGameState<ACityGameState>() : nullptr;
    if (!State || GetNetMode() != NM_Standalone ||
        (State->MatchPhase != ECityMatchPhase::MainMenu && State->MatchPhase != ECityMatchPhase::Lobby))
    {
        return false;
    }

    if (UGameInstance* GI = GetGameInstance())
    {
        if (const UCityProfileSubsystem* Profile = GI->GetSubsystem<UCityProfileSubsystem>())
        {
            if (!Profile->IsSignedIn())
            {
                NotifyConnectionFailed(TEXT("Oda kurmadan önce oyuncu adınızı girin."));
                return false;
            }
        }
    }

    CityHostLan(ActiveHostPort);
    return !bInConnectionError && (GetNetMode() == NM_ListenServer || (GetWorld() && GetWorld()->GetNetDriver() != nullptr));
}

bool ACityPlayerController::TriggerStartLanMatchAction()
{
    const UWorld* World = GetWorld();
    const ACityGameState* State = World ? World->GetGameState<ACityGameState>() : nullptr;
    if (State && State->MatchPhase == ECityMatchPhase::Lobby &&
        GetNetMode() == NM_ListenServer && CanLocalStartLanMatch())
    {
        if (State->bMonopolyModeActive)
        {
            ServerStartMonopolyMatch();
        }
        else
        {
            CityStartMatch(500, 40);
        }
        return true;
    }
    return false;
}

bool ACityPlayerController::TriggerRollAction()
{
    const UWorld* World = GetWorld();
    const ACityGameState* State = World ? World->GetGameState<ACityGameState>() : nullptr;
    SyncActionGuards(State);
    if (!CanLocalPlayerRoll(State))
    {
        return false;
    }
    bRollRequestInFlight = true;
    RollInFlightTurnNumber = State->CompletedTurns;
    RollInFlightPlayerId = State->ActivePlayerId;
    if (State->bMonopolyModeActive)
    {
        ServerMonopolyRollDice();
    }
    else
    {
        CityRoll();
    }
    return true;
}

bool ACityPlayerController::TriggerBuyAction()
{
    const UWorld* World = GetWorld();
    const ACityGameState* State = World ? World->GetGameState<ACityGameState>() : nullptr;
    SyncActionGuards(State);
    if (!CanLocalPlayerBuy(State))
    {
        return false;
    }
    bPurchaseDecisionInFlight = true;
    PurchaseInFlightTurnNumber = State->CompletedTurns;
    PurchaseInFlightTileIndex = State->bMonopolyModeActive ? State->MonopolySnapshot.PendingBuyTileIndex : State->PendingOffer.TileIndex;
    if (State->bMonopolyModeActive)
    {
        ServerMonopolyPurchaseDecision(true);
    }
    else
    {
        CityBuy();
    }
    return true;
}

bool ACityPlayerController::TriggerPassAction()
{
    const UWorld* World = GetWorld();
    const ACityGameState* State = World ? World->GetGameState<ACityGameState>() : nullptr;
    SyncActionGuards(State);
    if (!CanLocalPlayerPass(State))
    {
        return false;
    }
    bPurchaseDecisionInFlight = true;
    PurchaseInFlightTurnNumber = State->CompletedTurns;
    PurchaseInFlightTileIndex = State->bMonopolyModeActive ? State->MonopolySnapshot.PendingBuyTileIndex : State->PendingOffer.TileIndex;
    if (State->bMonopolyModeActive)
    {
        ServerMonopolyPurchaseDecision(false);
    }
    else
    {
        CityPass();
    }
    return true;
}

bool ACityPlayerController::TriggerEndTurnAction()
{
    const UWorld* World = GetWorld();
    const ACityGameState* State = World ? World->GetGameState<ACityGameState>() : nullptr;
    if (!State || !State->bMonopolyModeActive || State->MatchPhase != ECityMatchPhase::InGame)
    {
        return false;
    }
    const FCityMonopolyHudSnapshot Snap = State->BuildLocalMonopolyHudSnapshot(ResolveEffectivePlayerId());
    if (!Snap.LocalActions.bCanEndTurn)
    {
        return false;
    }
    ServerMonopolyEndTurn();
    return true;
}

bool ACityPlayerController::TriggerReturnToLobbyAction()
{
    const UWorld* World = GetWorld();
    const ACityGameState* State = World ? World->GetGameState<ACityGameState>() : nullptr;
    if (State && State->MatchPhase == ECityMatchPhase::Finished)
    {
        ReturnToMainMenuFromEndScreen();
        return true;
    }
    return false;
}

bool ACityPlayerController::CanLocalRequestRematch() const
{
    const UWorld* World = GetWorld();
    const ACityGameState* GS = World ? World->GetGameState<ACityGameState>() : nullptr;
    if (!GS || !GS->bMonopolyModeActive)
    {
        return false;
    }
    const FCityMonopolyHudSnapshot Snap = GS->BuildLocalMonopolyHudSnapshot(GetEffectiveCityPlayerId());
    return Snap.LocalActions.bCanRequestRematch;
}

bool ACityPlayerController::TriggerRematchAction(bool bAutoStartMatch)
{
    if (!CanLocalRequestRematch())
    {
        return false;
    }
    ServerMonopolyRequestRematch(bAutoStartMatch);
    return true;
}

void ACityPlayerController::HostLanFromKeyboard() { TriggerHostLanAction(); }
void ACityPlayerController::StartLanMatchFromKeyboard() { TriggerStartLanMatchAction(); }
void ACityPlayerController::RollFromKeyboard() { TriggerRollAction(); }
void ACityPlayerController::BuyFromKeyboard() { TriggerBuyAction(); }
void ACityPlayerController::PassFromKeyboard() { TriggerPassAction(); }
void ACityPlayerController::EndTurnFromKeyboard() { TriggerEndTurnAction(); }
void ACityPlayerController::ReturnToLobbyFromKeyboard() { TriggerReturnToLobbyAction(); }

bool ACityPlayerController::CanUseBoardCameraInput() const
{
    if (!IsLocalController())
    {
        return false;
    }
    const UWorld* World = GetWorld();
    const ACityGameState* GS = World ? World->GetGameState<ACityGameState>() : nullptr;
    if (!GS || GS->MatchPhase != ECityMatchPhase::InGame)
    {
        return false;
    }
    if (const UGameInstance* GI = GetGameInstance())
    {
        if (const UCityProfileSubsystem* Profile = GI->GetSubsystem<UCityProfileSubsystem>();
            Profile && Profile->GetCurrentMenuScreen() == ECityMenuScreen::Settings)
        {
            return false;
        }
    }
    if (FSlateApplication::IsInitialized())
    {
        if (const TSharedPtr<SWidget> Focused = FSlateApplication::Get().GetKeyboardFocusedWidget(); Focused.IsValid())
        {
            const FName TypeName = Focused->GetType();
            if (TypeName == TEXT("SEditableText") || TypeName == TEXT("SEditableTextBox") || TypeName == TEXT("SMultiLineEditableText"))
            {
                return false;
            }
        }
    }
    if (const ACityHud* Hud = Cast<ACityHud>(GetHUD()))
    {
        if (Hud->IsEndScreenVisible() || Hud->IsAnyCardModalOpen() || Hud->IsCursorOverHudHitBox())
        {
            return false;
        }
    }
    return true;
}

void ACityPlayerController::ToggleCameraModeFromKeyboard()
{
    if (!CanUseBoardCameraInput())
    {
        return;
    }
    if (ABoardGenerator* Board = CachedBoard.IsValid() ? CachedBoard.Get() : Cast<ABoardGenerator>(UGameplayStatics::GetActorOfClass(GetWorld(), ABoardGenerator::StaticClass())))
    {
        const ECityCameraMode Mode = Board->ToggleCameraMode();
        if (ACityHud* Hud = Cast<ACityHud>(GetHUD()))
        {
            Hud->PushToastNotification(
                Mode == ECityCameraMode::FreeOrbit ? TEXT("Kamera: Serbest Döndürme (Sağ tık sürükle / Tekerlek)") : TEXT("Kamera: Sabit İzometrik"),
                ECityToastKind::Info,
                1.6);
        }
    }
}

void ACityPlayerController::ResetCameraFromKeyboard()
{
    if (!CanUseBoardCameraInput())
    {
        return;
    }
    if (ABoardGenerator* Board = CachedBoard.IsValid() ? CachedBoard.Get() : Cast<ABoardGenerator>(UGameplayStatics::GetActorOfClass(GetWorld(), ABoardGenerator::StaticClass())))
    {
        Board->ResetCameraToIsometric();
        if (ACityHud* Hud = Cast<ACityHud>(GetHUD()))
        {
            Hud->PushToastNotification(TEXT("Kamera sıfırlandı: Sabit İzometrik"), ECityToastKind::Info, 1.6);
        }
    }
}

void ACityPlayerController::ZoomCameraInFromWheel()
{
    if (!CanUseBoardCameraInput())
    {
        return;
    }
    if (ABoardGenerator* Board = CachedBoard.IsValid() ? CachedBoard.Get() : nullptr)
    {
        Board->AdjustOrbitCamera(0.0, 0.0, -0.08);
    }
}

void ACityPlayerController::ZoomCameraOutFromWheel()
{
    if (!CanUseBoardCameraInput())
    {
        return;
    }
    if (ABoardGenerator* Board = CachedBoard.IsValid() ? CachedBoard.Get() : nullptr)
    {
        Board->AdjustOrbitCamera(0.0, 0.0, 0.08);
    }
}

bool ACityPlayerController::ToggleAudioMute()
{
    if (CachedBoard.IsValid())
    {
        bLocalAudioMuted = CachedBoard->ToggleAudioMute();
    }
    else
    {
        bLocalAudioMuted = !bLocalAudioMuted;
    }
    if (UGameInstance* GI = GetGameInstance())
    {
        if (UCityProfileSubsystem* Profile = GI->GetSubsystem<UCityProfileSubsystem>())
        {
            Profile->SetAudioMuted(bLocalAudioMuted);
        }
    }
    return bLocalAudioMuted;
}

void ACityPlayerController::SetAudioMuted(bool bMute)
{
    bLocalAudioMuted = bMute;
    if (CachedBoard.IsValid())
    {
        CachedBoard->SetAudioMuted(bMute);
    }
    if (UGameInstance* GI = GetGameInstance())
    {
        if (UCityProfileSubsystem* Profile = GI->GetSubsystem<UCityProfileSubsystem>())
        {
            Profile->SetAudioMuted(bMute);
        }
    }
}

bool ACityPlayerController::IsAudioMuted() const
{
    return CachedBoard.IsValid() ? CachedBoard->IsAudioMuted() : bLocalAudioMuted;
}

void ACityPlayerController::SetAudioMasterVolume(float NewVolume)
{
    const float Clamped = FMath::IsFinite(NewVolume) ? FMath::Clamp(NewVolume, 0.0f, 1.0f) : 1.0f;
    if (CachedBoard.IsValid())
    {
        CachedBoard->SetMasterVolume(Clamped);
    }
    if (UGameInstance* GI = GetGameInstance())
    {
        if (UCityProfileSubsystem* Profile = GI->GetSubsystem<UCityProfileSubsystem>())
        {
            Profile->SetMasterVolume(Clamped);
        }
    }
}

float ACityPlayerController::GetAudioMasterVolume() const
{
    if (CachedBoard.IsValid())
    {
        return CachedBoard->GetMasterVolume();
    }
    if (const UGameInstance* GI = GetGameInstance())
    {
        if (const UCityProfileSubsystem* Profile = GI->GetSubsystem<UCityProfileSubsystem>())
        {
            return Profile->GetMasterVolume();
        }
    }
    return 1.0f;
}

void ACityPlayerController::SetAudioSfxVolume(float NewVolume)
{
    const float Clamped = FMath::IsFinite(NewVolume) ? FMath::Clamp(NewVolume, 0.0f, 1.0f) : 0.85f;
    if (CachedBoard.IsValid())
    {
        CachedBoard->SetSfxVolume(Clamped);
    }
    if (UGameInstance* GI = GetGameInstance())
    {
        if (UCityProfileSubsystem* Profile = GI->GetSubsystem<UCityProfileSubsystem>())
        {
            Profile->SetSfxVolume(Clamped);
        }
    }
}

float ACityPlayerController::GetAudioSfxVolume() const
{
    if (CachedBoard.IsValid())
    {
        return CachedBoard->GetSfxVolume();
    }
    if (const UGameInstance* GI = GetGameInstance())
    {
        if (const UCityProfileSubsystem* Profile = GI->GetSubsystem<UCityProfileSubsystem>())
        {
            return Profile->GetSfxVolume();
        }
    }
    return 0.85f;
}

void ACityPlayerController::ApplyWindowDisplayMode(int32 ModeIndex)
{
    if (!GEngine)
    {
        return;
    }
    UGameUserSettings* Settings = GEngine->GetGameUserSettings();
    if (!Settings)
    {
        return;
    }
    const EWindowMode::Type TargetMode = (ModeIndex == 0)
        ? EWindowMode::Fullscreen
        : ((ModeIndex == 1) ? EWindowMode::WindowedFullscreen : EWindowMode::Windowed);
    Settings->SetFullscreenMode(TargetMode);
    Settings->ApplySettings(false);
    Settings->SaveSettings();
}

int32 ACityPlayerController::GetCurrentWindowDisplayMode() const
{
    if (GEngine)
    {
        if (const UGameUserSettings* Settings = GEngine->GetGameUserSettings())
        {
            const EWindowMode::Type Mode = Settings->GetFullscreenMode();
            if (Mode == EWindowMode::Fullscreen) return 0;
            if (Mode == EWindowMode::WindowedFullscreen) return 1;
            return 2;
        }
    }
    return 2;
}

void ACityPlayerController::ToggleSettingsMenu()
{
    UGameInstance* GI = GetGameInstance();
    UCityProfileSubsystem* Profile = GI ? GI->GetSubsystem<UCityProfileSubsystem>() : nullptr;
    if (!Profile)
    {
        return;
    }
    if (Profile->GetCurrentMenuScreen() == ECityMenuScreen::Settings)
    {
        Profile->CloseSettingsScreen();
    }
    else if (Profile->GetCurrentMenuScreen() != ECityMenuScreen::Auth)
    {
        Profile->OpenSettingsFromCurrentScreen();
    }
}

void ACityPlayerController::ToggleAudioMuteFromKeyboard()
{
    (void)ToggleAudioMute();
}

void ACityPlayerController::ToggleSettingsMenuFromKeyboard()
{
    ToggleSettingsMenu();
}

int32 ACityPlayerController::GetHoveredTileIndex() const
{
    return CachedBoard.IsValid() ? CachedBoard->GetHoveredTileIndex() : -1;
}

int32 ACityPlayerController::GetSelectedTileIndex() const
{
    return CachedBoard.IsValid() ? CachedBoard->GetSelectedTileIndex() : -1;
}

void ACityPlayerController::ClearSelectedTile()
{
    if (CachedBoard.IsValid())
    {
        CachedBoard->SetSelectedTileIndex(-1);
    }
}

void ACityPlayerController::SetAnimationSpeedMultiplier(float NewMultiplier)
{
    LocalAnimationSpeed = FMath::IsFinite(NewMultiplier) ? FMath::Clamp(NewMultiplier, 0.5f, 3.0f) : 1.0f;
    if (CachedBoard.IsValid())
    {
        CachedBoard->SetAnimationSpeedMultiplier(LocalAnimationSpeed);
    }
}

float ACityPlayerController::GetAnimationSpeedMultiplier() const
{
    return CachedBoard.IsValid() ? CachedBoard->GetAnimationSpeedMultiplier() : LocalAnimationSpeed;
}

float ACityPlayerController::ToggleAnimationSpeed()
{
    if (CachedBoard.IsValid())
    {
        LocalAnimationSpeed = CachedBoard->ToggleAnimationSpeed();
    }
    else
    {
        LocalAnimationSpeed = (LocalAnimationSpeed >= 1.5f) ? 1.0f : 2.0f;
    }
    return LocalAnimationSpeed;
}

void ACityPlayerController::SelectHoveredTileFromMouse()
{
    if (!CachedBoard.IsValid() || bCaptureActive)
    {
        return;
    }
    const int32 Hovered = CachedBoard->GetHoveredTileIndex();
    CachedBoard->SetSelectedTileIndex(Hovered);
}

void ACityPlayerController::ToggleAnimationSpeedFromKeyboard()
{
    (void)ToggleAnimationSpeed();
}

void ACityPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    RemoveMenuOverlay();
    GetLanDiscovery().CancelSearch();
    GetLanDiscovery().TickHost(0);

    if (GEngine)
    {
        if (NetworkFailureHandle.IsValid())
        {
            GEngine->OnNetworkFailure().Remove(NetworkFailureHandle);
            NetworkFailureHandle.Reset();
        }
        if (TravelFailureHandle.IsValid())
        {
            GEngine->OnTravelFailure().Remove(TravelFailureHandle);
            TravelFailureHandle.Reset();
        }
    }

    Super::EndPlay(EndPlayReason);
}

void ACityPlayerController::HandleNetworkFailure(UWorld* InWorld, UNetDriver* /*NetDriver*/, ENetworkFailure::Type FailureType, const FString& ErrorString)
{
    if (InWorld != GetWorld())
    {
        return;
    }
    const FString Reason = ErrorString.IsEmpty() ? FString(ENetworkFailure::ToString(FailureType)) : ErrorString;
    UE_LOG(LogTemp, Warning, TEXT("CityGames network failure: %s"), *Reason);
    if (GetNetMode() == NM_Client)
    {
        HandleHostNetworkFailure(Reason);
    }
    else if (GetNetMode() == NM_Standalone &&
             (FailureType == ENetworkFailure::PendingConnectionFailure ||
              (bPendingMenuJoin &&
               (FailureType == ENetworkFailure::ConnectionTimeout ||
                FailureType == ENetworkFailure::ConnectionLost ||
                FailureType == ENetworkFailure::FailureReceived))))
    {
        NotifyConnectionFailed(Reason);
    }
}

void ACityPlayerController::HandleTravelFailure(UWorld* InWorld, ETravelFailure::Type FailureType, const FString& ErrorString)
{
    if (InWorld != GetWorld())
    {
        return;
    }
    const FString Reason = ErrorString.IsEmpty() ? FString(ETravelFailure::ToString(FailureType)) : ErrorString;
    UE_LOG(LogTemp, Warning, TEXT("CityGames travel failure: %s"), *Reason);
    if (GetNetMode() == NM_Client)
    {
        HandleHostNetworkFailure(Reason);
    }
    else if (GetNetMode() == NM_Standalone &&
             (FailureType == ETravelFailure::PendingNetGameCreateFailure || FailureType == ETravelFailure::ClientTravelFailure))
    {
        NotifyConnectionFailed(Reason);
    }
}

void ACityPlayerController::HandleHostNetworkFailure(const FString& Reason)
{
    if (GetNetMode() == NM_ListenServer || GetNetMode() == NM_DedicatedServer)
    {
        return;
    }

    UWorld* World = GetWorld();
    ACityGameState* GS = World ? World->GetGameState<ACityGameState>() : nullptr;
    if (GS && GS->MatchPhase == ECityMatchPhase::Finished)
    {
        return;
    }

    NotifyConnectionFailed(Reason);

    if (GS && GS->MatchPhase == ECityMatchPhase::InGame)
    {
        GS->MatchPhase = ECityMatchPhase::Finished;
        GS->EndReason = ECityEndReason::HostDisconnected;
        GS->WinnerPlayerId = -1;
        GS->PendingOffer.bVisible = false;

        if (ACityHud* Hud = Cast<ACityHud>(GetHUD()); Hud && GS->PlayerSummaries.Num() > 0)
        {
            Hud->ApplyEndGameSnapshot(ECityEndReason::HostDisconnected, GS->PlayerSummaries);
        }
    }
}

void ACityPlayerController::PlayerTick(float DeltaTime)
{
    Super::PlayerTick(DeltaTime);

    if (!IsLocalController())
    {
        return;
    }

    UWorld* World = GetWorld();
    if (!CachedBoard.IsValid() && World)
    {
        CachedBoard = Cast<ABoardGenerator>(UGameplayStatics::GetActorOfClass(World, ABoardGenerator::StaticClass()));
    }

    if (!bCaptureActive)
    {
        if (AActor* CurrentTarget = GetViewTarget(); !Cast<ABoardGenerator>(CurrentTarget))
        {
            if (CachedBoard.IsValid())
            {
                bAutoManageActiveCameraTarget = false;
                SetViewTarget(CachedBoard.Get());
            }
        }
    }

    if (!bCaptureActive && CachedBoard.IsValid())
    {
        FVector RayOrigin = FVector::ZeroVector;
        FVector RayDir = FVector::ZeroVector;
        if (DeprojectMousePositionToWorld(RayOrigin, RayDir) && FMath::Abs(RayDir.Z) > KINDA_SMALL_NUMBER)
        {
            const double PlaneZ = CachedBoard->GetActorLocation().Z + CachedBoard->GetTileHeight();
            const double T = (PlaneZ - RayOrigin.Z) / RayDir.Z;
            if (T > 0.0 && FMath::IsFinite(T))
            {
                const FVector Hit = RayOrigin + RayDir * T;
                CachedBoard->SetHoveredTileIndex(CachedBoard->WorldPointToTileIndex(Hit));
            }
            else
            {
                CachedBoard->SetHoveredTileIndex(-1);
            }
        }
    }

    if (CachedBoard.IsValid() && GEngine && GEngine->GameViewport)
    {
        FVector2D ViewportSize = FVector2D::ZeroVector;
        GEngine->GameViewport->GetViewportSize(ViewportSize);
        if (ViewportSize.X > 0.0f && ViewportSize.Y > 0.0f)
        {
            CachedBoard->UpdateCameraForViewport(FMath::RoundToInt(ViewportSize.X), FMath::RoundToInt(ViewportSize.Y));
        }
    }

    if (!bCaptureActive && CanUseBoardCameraInput() && CachedBoard.IsValid() && CachedBoard->GetCameraMode() == ECityCameraMode::FreeOrbit &&
        IsInputKeyDown(EKeys::RightMouseButton))
    {
        float MouseDX = 0.0f;
        float MouseDY = 0.0f;
        GetInputMouseDelta(MouseDX, MouseDY);
        if (FMath::Abs(MouseDX) > KINDA_SMALL_NUMBER || FMath::Abs(MouseDY) > KINDA_SMALL_NUMBER)
        {
            CachedBoard->AdjustOrbitCamera(static_cast<double>(MouseDX) * 2.2, static_cast<double>(-MouseDY) * 1.4, 0.0);
        }
    }

    ACityGameState* TickGS = World ? World->GetGameState<ACityGameState>() : nullptr;
    SyncActionGuards(TickGS);

    if (!bCaptureActive && TickGS && CachedBoard.IsValid() && TickGS->MatchPhase == ECityMatchPhase::InGame)
    {
        if (TickGS->LastDie1 >= 1 && TickGS->LastDie1 <= 6 && TickGS->LastDie2 >= 1 && TickGS->LastDie2 <= 6 &&
            (TickGS->CompletedTurns != LastAnimDiceTurn || TickGS->LastDie1 != LastAnimDie1 || TickGS->LastDie2 != LastAnimDie2))
        {
            LastAnimDiceTurn = TickGS->CompletedTurns;
            LastAnimDie1 = TickGS->LastDie1;
            LastAnimDie2 = TickGS->LastDie2;
            CachedBoard->TriggerDiceRollAnimation(TickGS->LastDie1, TickGS->LastDie2, 0.65);
        }
        if (!TickGS->LastStatusBanner.IsEmpty() && TickGS->LastStatusBanner != LastAnimBanner)
        {
            LastAnimBanner = TickGS->LastStatusBanner;
            if (TickGS->LastStatusBanner.Contains(TEXT("+200")) || TickGS->LastStatusBanner.Contains(TEXT("Başlangıç"), ESearchCase::IgnoreCase) || TickGS->LastStatusBanner.Contains(TEXT("Baslangic"), ESearchCase::IgnoreCase))
            {
                CachedBoard->TriggerStartPassFlash(0.85);
            }
        }
    }
    int32 DiscoveryGamePort = 0;
    if (GetNetMode() == NM_ListenServer && TickGS && TickGS->MatchPhase == ECityMatchPhase::Lobby &&
        TickGS->PlayerSummaries.Num() < CityGames::MaxLanPlayers && !bLanAutoActive && !bCaptureActive)
    {
        if (UNetDriver* Driver = World->GetNetDriver())
        {
            if (const auto Address = Driver->GetLocalAddr())
            {
                DiscoveryGamePort = Address->GetPort();
            }
        }
    }
    GetLanDiscovery().TickHost(DiscoveryGamePort);
    GetLanDiscovery().TickSearch();
    if (TickGS &&
        (TickGS->MatchPhase == ECityMatchPhase::Lobby || TickGS->MatchPhase == ECityMatchPhase::InGame) &&
        TickGS->PlayerSummaries.Num() > 0)
    {
        SyncLobbyRosterFromGameState(TickGS);
    }

    // Bug Hunter #2: sync display name only after CityPlayerId is replicated and before match starts.
    if (!bCaptureActive &&
        TickGS &&
        (TickGS->MatchPhase == ECityMatchPhase::Lobby || TickGS->MatchPhase == ECityMatchPhase::MainMenu) &&
        ResolveEffectivePlayerId() >= 0)
    {
        if (UGameInstance* GI = GetGameInstance())
        {
            if (const UCityProfileSubsystem* Profile = GI->GetSubsystem<UCityProfileSubsystem>(); Profile && Profile->IsSignedIn())
            {
                const FString DesiredName = Profile->GetSignedInDisplayName();
                if (!bDisplayNameSyncedToServer || LastSyncedDisplayName != DesiredName)
                {
                    ServerSetPlayerDisplayName(DesiredName);
                    bDisplayNameSyncedToServer = true;
                    LastSyncedDisplayName = DesiredName;
                }
            }
        }
    }

    if (MenuOverlayWidget.IsValid())
    {
        MenuOverlayWidget->RefreshState();
    }

    if (!bShowcasePawnsLocked)
    {
        ACityGameState* GS = TickGS;
        ABoardGenerator* Board = CachedBoard.Get();
        if (GS && Board && GS->PlayerSummaries.Num() > 0)
        {
            uint32 Hash = GetTypeHash(GS->PlayerSummaries.Num());
            for (const FCityPlayerSummary& S : GS->PlayerSummaries)
            {
                Hash = HashCombine(Hash, GetTypeHash(S.PlayerId));
                Hash = HashCombine(Hash, GetTypeHash(S.TileIndex));
                Hash = HashCombine(Hash, GetTypeHash(S.bDisconnected ? 1 : 0));
            }
            if (Hash != LastSyncedSummaryHash)
            {
                LastSyncedSummaryHash = Hash;
                Board->SyncVisualPawnsFromSummaries(GS->PlayerSummaries);
            }
        }
    }

#if WITH_DEV_AUTOMATION_TESTS || !UE_BUILD_SHIPPING
    HandleAutomationTick(DeltaTime);
#endif
}

void ACityPlayerController::HandleAutomationTick(float DeltaTime)
{
#if WITH_DEV_AUTOMATION_TESTS || !UE_BUILD_SHIPPING
    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    if (bCaptureActive)
    {
        if (!bCaptureScenePrepared)
        {
            ABoardGenerator* Board = Cast<ABoardGenerator>(UGameplayStatics::GetActorOfClass(World, ABoardGenerator::StaticClass()));
            ACityGameMode* GM = World->GetAuthGameMode<ACityGameMode>();
            ACityGameState* GS = World->GetGameState<ACityGameState>();
            ACityHud* Hud = Cast<ACityHud>(GetHUD());
            if (!Board || !GS || !Hud)
            {
                return;
            }

            SetViewTarget(Board);
            const TArray<FString> FiveNames = { TEXT("Ali"), TEXT("Ayse"), TEXT("Deniz"), TEXT("Ece"), TEXT("Mert") };

            if (CaptureMode.Equals(TEXT("board_hud"), ESearchCase::IgnoreCase))
            {
                if (GM)
                {
                    GM->StartMatchWithPlayers(FiveNames, 1500, 40);
                    GM->HandleRollDiceRequest(0, 1, 2);
                    GM->HandlePurchaseDecision(0, true);
                    GM->HandleRollDiceRequest(1, 2, 3);
                    GM->HandlePurchaseDecision(1, true);
                }
                Board->SyncVisualPawnsFromSummaries(GS->PlayerSummaries);
            }
            else if (CaptureMode.Equals(TEXT("hud_modal"), ESearchCase::IgnoreCase))
            {
                if (GM)
                {
                    GM->StartMatchWithPlayers(FiveNames, 1500, 40);
                    GM->HandleRollDiceRequest(0, 1, 2); // tile 3 unowned offer modal
                }
                Board->SyncVisualPawnsFromSummaries(GS->PlayerSummaries);
            }
            else if (CaptureMode.Equals(TEXT("pawns_corners"), ESearchCase::IgnoreCase))
            {
                if (GM)
                {
                    GM->StartMatchWithPlayers({ TEXT("P1"), TEXT("P2"), TEXT("P3"), TEXT("P4") }, 1500, 40);
                    GM->SetPlayerTileIndexForTest(0, 0);
                    GM->SetPlayerTileIndexForTest(1, 1);
                    GM->SetPlayerTileIndexForTest(2, 10);
                    GM->SetPlayerTileIndexForTest(3, 39);
                }
                Board->SpawnShowcasePawns(false);
            }
            else if (CaptureMode.Equals(TEXT("pawns_five"), ESearchCase::IgnoreCase))
            {
                if (GM)
                {
                    GM->StartMatchWithPlayers(FiveNames, 1500, 40);
                    for (int32 i = 0; i < 5; ++i)
                    {
                        GM->SetPlayerTileIndexForTest(i, 10);
                    }
                }
                Board->SpawnShowcasePawns(true);
            }
            else if (CaptureMode.Equals(TEXT("endgame_5p"), ESearchCase::IgnoreCase))
            {
                if (GM)
                {
                    GM->StartMatchWithPlayers(FiveNames, 500, 2);
                    GM->HandleRollDiceRequest(0, 1, 2);
                    GM->HandlePurchaseDecision(0, true);
                    GM->HandleRollDiceRequest(1, 1, 2);
                }
                Board->SyncVisualPawnsFromSummaries(GS->PlayerSummaries);
                Hud->ApplyEndGameSnapshot(ECityEndReason::MaxRoundsReached, GS->PlayerSummaries);
                GS->MatchPhase = ECityMatchPhase::Finished;
                GS->EndReason = ECityEndReason::MaxRoundsReached;
                GS->WinnerPlayerId = Hud->WinnerPlayerId;
            }
            else if (CaptureMode.Equals(TEXT("issue56_hud_5p_wide"), ESearchCase::IgnoreCase) ||
                     CaptureMode.Equals(TEXT("issue56_hud_5p_narrow"), ESearchCase::IgnoreCase))
            {
                Board->RebuildCityLandmarks();
                if (GM)
                {
                    const TArray<FString> DisplayNames = { TEXT("Furkan"), TEXT("Cüneyt"), TEXT("Celil"), TEXT("Ayşe"), TEXT("Mehmet") };
                    GM->StartMatchWithPlayers(DisplayNames, 500, 40);
                    GM->HandleRollDiceRequest(0, 1, 2);
                    GM->HandlePurchaseDecision(0, true);
                    GM->HandleRollDiceRequest(1, 1, 2);
                }
                if (ACityPlayerState* CityPS = GetPlayerState<ACityPlayerState>())
                {
                    CityPS->CityPlayerId = 2;
                    CityPS->bIsHost = false;
                }
                LocalCityPlayerId = 2;
                Board->SyncVisualPawnsFromSummaries(GS->PlayerSummaries);
                if (Hud)
                {
                    Hud->bShowHUD = true;
                }
            }
            else if (CaptureMode.Equals(TEXT("issue56_offer_affordable"), ESearchCase::IgnoreCase) ||
                     CaptureMode.Equals(TEXT("issue56_offer_insufficient"), ESearchCase::IgnoreCase))
            {
                Board->RebuildCityLandmarks();
                const bool bAffordable = CaptureMode.Equals(TEXT("issue56_offer_affordable"), ESearchCase::IgnoreCase);
                if (GM)
                {
                    const TArray<FString> TwoNames = { TEXT("Furkan"), TEXT("Celil") };
                    GM->StartMatchWithPlayers(TwoNames, bAffordable ? 500 : 40, 40);
                    GM->HandleRollDiceRequest(0, 1, 2); // Tile 3 (price 60)
                }
                if (ACityPlayerState* CityPS = GetPlayerState<ACityPlayerState>())
                {
                    CityPS->CityPlayerId = 0;
                    CityPS->bIsHost = true;
                }
                LocalCityPlayerId = 0;
                Board->SyncVisualPawnsFromSummaries(GS->PlayerSummaries);
                if (Hud)
                {
                    Hud->bShowHUD = true;
                }
            }
            else if (CaptureMode.Equals(TEXT("issue57_auth"), ESearchCase::IgnoreCase) ||
                     CaptureMode.Equals(TEXT("issue57_main_menu"), ESearchCase::IgnoreCase) ||
                     CaptureMode.Equals(TEXT("issue57_join_lan"), ESearchCase::IgnoreCase) ||
                     CaptureMode.Equals(TEXT("issue57_lobby"), ESearchCase::IgnoreCase))
            {
                Board->RebuildCityLandmarks();
                if (Hud)
                {
                    Hud->bShowHUD = false;
                }
                if (UGameInstance* GI = GetGameInstance())
                {
                    if (UCityProfileSubsystem* Profile = GI->GetSubsystem<UCityProfileSubsystem>())
                    {
                        const FString CaptureStore = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("CityGamesProfiles"), TEXT("capture_profiles.json"));
                        Profile->SetStoreFilePathForTest(CaptureStore);
                        FString AuthErr;
                        if (CaptureMode.Equals(TEXT("issue57_auth"), ESearchCase::IgnoreCase))
                        {
                            Profile->SignOut();
                            Profile->SetCurrentMenuScreen(ECityMenuScreen::Auth);
                        }
                        else
                        {
                            Profile->EnterWithDisplayName(TEXT("Furkan Ş."), AuthErr);
                            if (CaptureMode.Equals(TEXT("issue57_main_menu"), ESearchCase::IgnoreCase))
                            {
                                Profile->SetCurrentMenuScreen(ECityMenuScreen::MainMenu);
                            }
                            else if (CaptureMode.Equals(TEXT("issue57_join_lan"), ESearchCase::IgnoreCase))
                            {
                                Profile->SetLastJoinTarget(TEXT("192.168.1.101"), 7777);
                                Profile->SetCurrentMenuScreen(ECityMenuScreen::JoinLan);
                            }
                            else if (CaptureMode.Equals(TEXT("issue57_lobby"), ESearchCase::IgnoreCase))
                            {
                                GS->MatchPhase = ECityMatchPhase::Lobby;
                                GS->PlayerSummaries.Reset();
                                const TArray<FString> LobbyNames = { TEXT("Furkan Ş."), TEXT("Cüneyt"), TEXT("Celil") };
                                for (int32 i = 0; i < LobbyNames.Num(); ++i)
                                {
                                    FCityPlayerSummary Summary;
                                    Summary.PlayerId = i;
                                    Summary.DisplayName = LobbyNames[i];
                                    Summary.Balance = 1500;
                                    Summary.TileIndex = 0;
                                    Summary.bIsHost = (i == 0);
                                    Summary.bDisconnected = false;
                                    GS->PlayerSummaries.Add(Summary);
                                }
                                Board->SyncVisualPawnsFromSummaries(GS->PlayerSummaries);
                                SyncLobbyRosterFromGameState(GS);
                                Profile->SetCurrentMenuScreen(ECityMenuScreen::Lobby);
                            }
                        }
                    }
                }
                AttachMenuOverlay();
                if (MenuOverlayWidget.IsValid())
                {
                    MenuOverlayWidget->SyncJoinInputsFromProfile();
                    MenuOverlayWidget->RefreshState();
                }
            }
            else if (CaptureMode.Equals(TEXT("issue68_isometric"), ESearchCase::IgnoreCase) ||
                     CaptureMode.Equals(TEXT("issue68_orbit"), ESearchCase::IgnoreCase) ||
                     CaptureMode.Equals(TEXT("issue68_narrow"), ESearchCase::IgnoreCase))
            {
                Board->RebuildCityLandmarks();
                if (GM)
                {
                    const TArray<FString> DisplayNames = { TEXT("Furkan"), TEXT("Cüneyt"), TEXT("Celil"), TEXT("Ayşe"), TEXT("Mehmet") };
                    GM->StartMatchWithPlayers(DisplayNames, 1500, 40);
                    GM->HandleRollDiceRequest(0, 1, 2);
                    GM->HandlePurchaseDecision(0, true);
                    GM->HandleRollDiceRequest(1, 2, 3);
                    GM->HandlePurchaseDecision(1, true);
                }
                Board->SyncVisualPawnsFromSummaries(GS->PlayerSummaries);
                Board->NotifyBuildingVisualAction(19, ECityBuildingTier::Skyscraper, false);
                Board->NotifyBuildingVisualAction(3, ECityBuildingTier::Apartment, false);
                Board->NotifyBuildingVisualAction(5, ECityBuildingTier::House, false);
                if (CaptureMode.Equals(TEXT("issue68_orbit"), ESearchCase::IgnoreCase))
                {
                    Board->SetCameraMode(ECityCameraMode::FreeOrbit);
                    Board->AdjustOrbitCamera(115.0, -7.0, -0.18);
                }
                else
                {
                    Board->ResetCameraToIsometric();
                }
                if (Hud)
                {
                    Hud->bShowHUD = true;
                    Hud->PushToastNotification(
                        CaptureMode.Equals(TEXT("issue68_orbit"), ESearchCase::IgnoreCase)
                            ? TEXT("Serbest Döndürme Modu (360° orbit + zoom)")
                            : TEXT("Sabit İzometrik Kamera (45° / 41° stüdyo ışığı)"),
                        ECityToastKind::Info,
                        10.0);
                }
            }
            else if (CaptureMode.Equals(TEXT("issue69_dice_hop"), ESearchCase::IgnoreCase))
            {
                Board->RebuildCityLandmarks();
                if (GM)
                {
                    const TArray<FString> DisplayNames = { TEXT("Furkan"), TEXT("Cüneyt"), TEXT("Celil"), TEXT("Ayşe"), TEXT("Mehmet") };
                    GM->StartMatchWithPlayers(DisplayNames, 1500, 40);
                    GM->SetPlayerTileIndexForTest(0, 39);
                    GM->SetPlayerTileIndexForTest(1, 10);
                    GM->SetPlayerTileIndexForTest(2, 20);
                }
                Board->ResetCameraToIsometric();
                Board->SyncVisualPawnsFromSummaries(GS->PlayerSummaries);
                Board->NotifyBuildingVisualAction(3, ECityBuildingTier::Complex, true);
                Board->TriggerDiceRollAnimation(3, 5, 10.0);
                Board->TriggerStartPassFlash(10.0);
                if (TObjectPtr<ACityPawn>* P0 = Board->VisualPawns.Find(0); P0 && *P0)
                {
                    (*P0)->MoveStepDurationSec = 10.0;
                    (*P0)->StartHopMoveToTile(Board, 2, 0, 1);
                    (*P0)->AdvanceHopAnimation(5.0); // peak parabolic mid-air jump
                }
                if (Hud)
                {
                    Hud->bShowHUD = true;
                    Hud->PushToastNotification(TEXT("Başlangıçtan geçildi: +200 TL"), ECityToastKind::StartBonus, 10.0);
                    Hud->PushToastNotification(TEXT("Zar atıldı: 3 + 5 = 8"), ECityToastKind::Dice, 10.0);
                }
            }
            else if (CaptureMode.Equals(TEXT("issue89_clean_start"), ESearchCase::IgnoreCase) ||
                     CaptureMode.Equals(TEXT("issue89_owned_and_tiers"), ESearchCase::IgnoreCase) ||
                     CaptureMode.Equals(TEXT("issue89_orbit"), ESearchCase::IgnoreCase))
            {
                Board->RebuildBoard();
                if (Hud)
                {
                    Hud->bShowHUD = false;
                }
                if (GM)
                {
                    const TArray<FString> Names = CaptureMode.Equals(TEXT("issue89_clean_start"), ESearchCase::IgnoreCase)
                        ? TArray<FString>{ TEXT("Cüneyt"), TEXT("Celil") }
                        : TArray<FString>{ TEXT("Cüneyt"), TEXT("Celil"), TEXT("Ayşe"), TEXT("Mehmet") };
                    GM->StartMatchWithPlayers(Names, 1500, 40);
                }
                Board->SyncVisualPawnsFromSummaries(GS->PlayerSummaries, true);
                if (!CaptureMode.Equals(TEXT("issue89_clean_start"), ESearchCase::IgnoreCase))
                {
                    Board->UpdateTileOwnershipVisual(1, 0, 0, false);
                    Board->UpdateTileOwnershipVisual(3, 0, 0, false);
                    Board->UpdateTileOwnershipVisual(6, 1, 1, false);
                    Board->UpdateTileOwnershipVisual(8, 1, 1, false);
                    Board->UpdateTileOwnershipVisual(19, 2, 2, false);
                    Board->UpdateTileOwnershipVisual(32, 3, 3, false);
                    Board->UpdateTileOwnershipVisual(34, 3, 3, false);
                    Board->UpdateTileOwnershipVisual(39, 0, 0, false);
                    Board->NotifyBuildingVisualAction(3, ECityBuildingTier::House, false);
                    Board->NotifyBuildingVisualAction(6, ECityBuildingTier::Apartment, false);
                    Board->NotifyBuildingVisualAction(8, ECityBuildingTier::Complex, false);
                    Board->NotifyBuildingVisualAction(19, ECityBuildingTier::Skyscraper, false);
                    Board->NotifyBuildingVisualAction(32, ECityBuildingTier::Skyscraper, false);
                    Board->NotifyBuildingVisualAction(34, ECityBuildingTier::Skyscraper, false);
                }
                if (CaptureMode.Equals(TEXT("issue89_orbit"), ESearchCase::IgnoreCase))
                {
                    Board->SetCameraMode(ECityCameraMode::FreeOrbit);
                    Board->AdjustOrbitCamera(110.0, -6.0, -0.15);
                }
                else
                {
                    Board->ResetCameraToIsometric();
                }
            }
            else if (CaptureMode.Equals(TEXT("issue97_v09_showcase"), ESearchCase::IgnoreCase) ||
                     CaptureMode.Equals(TEXT("issue97_orbit"), ESearchCase::IgnoreCase))
            {
                Board->RebuildBoard();
                if (Hud) { Hud->bShowHUD = false; }
                if (GM)
                {
                    const TArray<FString> Names = { TEXT("Cüneyt"), TEXT("Celil"), TEXT("Ayşe"), TEXT("Mehmet"), TEXT("Deniz") };
                    GM->StartMatchWithPlayers(Names, 1500, 40);
                }
                Board->SyncVisualPawnsFromSummaries(GS->PlayerSummaries, true);
                Board->UpdateTileOwnershipVisual(1, 0, 0, false);
                Board->UpdateTileOwnershipVisual(3, 0, 0, false);
                Board->UpdateTileOwnershipVisual(6, 1, 1, false);
                Board->UpdateTileOwnershipVisual(8, 1, 1, false);
                Board->UpdateTileOwnershipVisual(19, 2, 2, false);
                Board->UpdateTileOwnershipVisual(32, 3, 3, false);
                Board->UpdateTileOwnershipVisual(34, 4, 4, false);
                Board->NotifyBuildingVisualAction(3, ECityBuildingTier::House, false);
                Board->NotifyBuildingVisualAction(6, ECityBuildingTier::Apartment, false);
                Board->NotifyBuildingVisualAction(8, ECityBuildingTier::Complex, false);
                Board->NotifyBuildingVisualAction(19, ECityBuildingTier::Skyscraper, false);
                Board->NotifyBuildingVisualAction(32, ECityBuildingTier::Skyscraper, false);
                Board->NotifyBuildingVisualAction(34, ECityBuildingTier::Skyscraper, false);
                Board->SetHoveredTileIndex(11);
                Board->SetSelectedTileIndex(39);
                if (CaptureMode.Equals(TEXT("issue97_orbit"), ESearchCase::IgnoreCase))
                {
                    Board->SetCameraMode(ECityCameraMode::FreeOrbit);
                    Board->AdjustOrbitCamera(110.0, -7.0, -0.18);
                }
                else
                {
                    Board->ResetCameraToIsometric();
                }
            }
            else if (CaptureMode.Equals(TEXT("issue70_purchase_card"), ESearchCase::IgnoreCase) ||
                     CaptureMode.Equals(TEXT("issue70_upgrade_card"), ESearchCase::IgnoreCase) ||
                     CaptureMode.Equals(TEXT("issue70_sell_card"), ESearchCase::IgnoreCase) ||
                     CaptureMode.Equals(TEXT("issue70_chance_toast"), ESearchCase::IgnoreCase) ||
                     CaptureMode.Equals(TEXT("issue70_endgame_640x420"), ESearchCase::IgnoreCase))
            {
                Board->RebuildCityLandmarks();
                Board->ResetCameraToIsometric();
                if (GM)
                {
                    const TArray<FString> DisplayNames = { TEXT("Furkan"), TEXT("Cüneyt"), TEXT("Celil"), TEXT("Ayşe"), TEXT("Mehmet") };
                    GM->StartMatchWithPlayers(DisplayNames, 1500, CaptureMode.Equals(TEXT("issue70_endgame_640x420"), ESearchCase::IgnoreCase) ? 2 : 40);
                    GM->HandleRollDiceRequest(0, 1, 2);
                }
                if (ACityPlayerState* CityPS = GetPlayerState<ACityPlayerState>())
                {
                    CityPS->CityPlayerId = 0;
                    CityPS->bIsHost = true;
                }
                LocalCityPlayerId = 0;
                Board->SyncVisualPawnsFromSummaries(GS->PlayerSummaries);
                if (Hud)
                {
                    Hud->bShowHUD = true;
                    if (CaptureMode.Equals(TEXT("issue70_purchase_card"), ESearchCase::IgnoreCase))
                    {
                        GS->PendingOffer.bVisible = true;
                        GS->PendingOffer.TileIndex = 32;
                        GS->PendingOffer.TileName = TEXT("Paris");
                        GS->PendingOffer.PurchasePrice = 300;
                        GS->PendingOffer.RentAmount = 26;
                        GS->LastStatusBanner = TEXT("Oyuncu 0, Paris karesine geldi (Fiyat: 300 TL, Kira: 26 TL).");
                        Hud->OpenPurchaseModal(GS->PendingOffer);
                    }
                    else if (CaptureMode.Equals(TEXT("issue70_upgrade_card"), ESearchCase::IgnoreCase))
                    {
                        GS->PendingOffer.bVisible = false;
                        GS->LastStatusBanner = TEXT("İstanbul geliştirme aşamasında (Ev -> Apartman).");
                        Hud->OpenUpgradeModal(19, TEXT("İstanbul"), ECityBuildingTier::House, 150, 50, 110, 180, true);
                    }
                    else if (CaptureMode.Equals(TEXT("issue70_sell_card"), ESearchCase::IgnoreCase))
                    {
                        GS->PendingOffer.bVisible = false;
                        GS->LastStatusBanner = TEXT("Londra satış / ipotek işlemi.");
                        Hud->OpenSellMortgageModal(34, TEXT("Londra"), ECityBuildingTier::Apartment, 260, 160, false, true, true);
                    }
                    else if (CaptureMode.Equals(TEXT("issue70_chance_toast"), ESearchCase::IgnoreCase))
                    {
                        GS->PendingOffer.bVisible = false;
                        GS->LastStatusBanner = TEXT("Şans kartı çekildi.");
                        Hud->OpenChanceCardModal(TEXT("Tebrikler!"), TEXT("Uluslararası şehir fuarı gelir payı olarak kasadan +150 TL kazandınız."), false);
                        Hud->PushToastNotification(TEXT("Hapis uyarısı: Zar çift gelmezse bekle"), ECityToastKind::Jail, 10.0);
                        Hud->PushToastNotification(TEXT("Başlangıçtan geçildi: +200 TL"), ECityToastKind::StartBonus, 10.0);
                        Hud->PushToastNotification(TEXT("Kira ödendi: -45 TL (Roma)"), ECityToastKind::Rent, 10.0);
                    }
                    else if (CaptureMode.Equals(TEXT("issue70_endgame_640x420"), ESearchCase::IgnoreCase))
                    {
                        GS->PendingOffer.bVisible = false;
                        Hud->ApplyEndGameSnapshot(ECityEndReason::MaxRoundsReached, GS->PlayerSummaries);
                        GS->MatchPhase = ECityMatchPhase::Finished;
                        GS->EndReason = ECityEndReason::MaxRoundsReached;
                        GS->WinnerPlayerId = Hud->WinnerPlayerId;
                    }
                }
            }
            else if (CaptureMode.Equals(TEXT("worldtour_monopoly_hud"), ESearchCase::IgnoreCase))
            {
                Board->RebuildCityLandmarks();
                if (GM)
                {
                    FString DemoErr;
                    GM->StartMonopolyDemoMatch(ECityBoardTheme::WorldTour, 4, true, ECityMatchPlayMode::FreeForAll, DemoErr);
                    const int32 Active0 = GS->ActivePlayerId;
                    GM->HandleMonopolyRollDice(Active0, 1, 2, DemoErr);
                    GM->HandleMonopolyPurchaseDecision(Active0, true, DemoErr);
                    GM->HandleMonopolyEndTurn(Active0, DemoErr);
                    const int32 Active1 = GS->ActivePlayerId;
                    GM->HandleMonopolyRollDice(Active1, 1, 1, DemoErr);
                }
                Board->SyncVisualPawnsFromSummaries(GS->PlayerSummaries);
                if (Hud)
                {
                    Hud->bShowHUD = true;
                    Hud->ApplyMonopolySnapshot(GS->BuildLocalMonopolyHudSnapshot(GS->ActivePlayerId));
                }
            }
            else if (CaptureMode.Equals(TEXT("issue108_overview"), ESearchCase::IgnoreCase) ||
                     CaptureMode.Equals(TEXT("issue108_closeup"), ESearchCase::IgnoreCase))
            {
                if (Hud)
                {
                    Hud->bShowHUD = false;
                }
                Board->RebuildCityLandmarks();
                if (GM)
                {
                    FString DemoErr;
                    GM->StartMonopolyDemoMatch(ECityBoardTheme::WorldTour, 5, true, ECityMatchPlayMode::FreeForAll, DemoErr);
                }
                Board->SyncVisualPawnsFromSummaries(GS->PlayerSummaries, true);
                Board->UpdateTileOwnershipVisual(3, 0, 0, false);
                Board->UpdateTileOwnershipVisual(8, 1, 1, false);
                Board->UpdateTileOwnershipVisual(19, 2, 2, false);
                Board->UpdateTileOwnershipVisual(32, 3, 3, false);
                Board->UpdateTileOwnershipVisual(34, 4, 4, false);
                Board->NotifyBuildingVisualAction(3, ECityBuildingTier::House, false);
                Board->NotifyBuildingVisualAction(8, ECityBuildingTier::Apartment, false);
                Board->NotifyBuildingVisualAction(19, ECityBuildingTier::Skyscraper, false);
                Board->NotifyBuildingVisualAction(32, ECityBuildingTier::Complex, false);
                Board->NotifyBuildingVisualAction(34, ECityBuildingTier::House, false);
                Board->TriggerDiceRollAnimation(1, 6, 0.40);
                Board->AdvanceVisualAnimationsForTest(0.50);
                if (CaptureMode.Equals(TEXT("issue108_closeup"), ESearchCase::IgnoreCase))
                {
                    Board->SetCameraMode(ECityCameraMode::FreeOrbit);
                    Board->AdjustOrbitCamera(8.0, -4.0, -0.36);
                }
            }
            else if (CaptureMode.Equals(TEXT("issue106_tabletop"), ESearchCase::IgnoreCase) ||
                     CaptureMode.Equals(TEXT("issue106_mid_anim"), ESearchCase::IgnoreCase))
            {
                if (Hud)
                {
                    Hud->bShowHUD = false;
                }
                Board->RebuildCityLandmarks();
                if (GM)
                {
                    FString DemoErr;
                    GM->StartMonopolyDemoMatch(ECityBoardTheme::WorldTour, 5, true, ECityMatchPlayMode::FreeForAll, DemoErr);
                }
                Board->SyncVisualPawnsFromSummaries(GS->PlayerSummaries, true);
                Board->UpdateTileOwnershipVisual(3, 0, 0, false);
                Board->UpdateTileOwnershipVisual(8, 1, 1, false);
                Board->UpdateTileOwnershipVisual(19, 2, 2, false);
                Board->UpdateTileOwnershipVisual(32, 3, 3, false);
                Board->UpdateTileOwnershipVisual(34, 4, 4, false);
                Board->NotifyBuildingVisualAction(3, ECityBuildingTier::House, false);
                Board->NotifyBuildingVisualAction(8, ECityBuildingTier::Apartment, false);
                Board->NotifyBuildingVisualAction(19, ECityBuildingTier::Skyscraper, false);
                Board->NotifyBuildingVisualAction(32, ECityBuildingTier::Complex, false);
                Board->NotifyBuildingVisualAction(34, ECityBuildingTier::House, false);
                if (CaptureMode.Equals(TEXT("issue106_mid_anim"), ESearchCase::IgnoreCase))
                {
                    Board->SetCameraMode(ECityCameraMode::FreeOrbit);
                    Board->AdjustOrbitCamera(10.0, -6.0, -0.34);
                    Board->TriggerDiceRollAnimation(4, 4, 0.90);
                    Board->NotifyBuildingVisualAction(3, ECityBuildingTier::Apartment, true);  // Upgrade ring
                    Board->NotifyBuildingVisualAction(8, ECityBuildingTier::House, true);      // Downgrade ghost + debris
                    Board->NotifyBuildingVisualAction(34, ECityBuildingTier::Land, true);      // Full demolish + debris
                    Board->AdvanceVisualAnimationsForTest(0.28);
                    Board->SetAnimationSpeedMultiplier(0.0f);
                }
                else
                {
                    Board->TriggerDiceRollAnimation(3, 5, 0.50);
                    Board->AdvanceVisualAnimationsForTest(0.60);
                }
            }
            else if (CaptureMode.Equals(TEXT("worldtour_board"), ESearchCase::IgnoreCase) ||
                     CaptureMode.Equals(TEXT("worldtour_all22_board"), ESearchCase::IgnoreCase) ||
                     CaptureMode.Equals(TEXT("europe_all22_board"), ESearchCase::IgnoreCase))
            {
                if (Hud)
                {
                    Hud->bShowHUD = false;
                }
                if (CaptureMode.StartsWith(TEXT("europe_"), ESearchCase::IgnoreCase))
                {
                    Board->SetUseEuropeThemeLandmarks(true);
                }
                Board->RebuildCityLandmarks();
                if (GM)
                {
                    GM->StartMatchWithPlayers(FiveNames, 1500, 40);
                    GM->SetPlayerTileIndexForTest(0, 19);
                    GM->SetPlayerTileIndexForTest(1, 32);
                    GM->SetPlayerTileIndexForTest(2, 34);
                    GM->SetPlayerTileIndexForTest(3, 1);
                    GM->SetPlayerTileIndexForTest(4, 29);
                }
                Board->SyncVisualPawnsFromSummaries(GS->PlayerSummaries);
            }
            else if (CaptureMode.StartsWith(TEXT("worldtour_all22_edge"), ESearchCase::IgnoreCase) ||
                     CaptureMode.StartsWith(TEXT("europe_all22_edge"), ESearchCase::IgnoreCase))
            {
                if (Hud)
                {
                    Hud->bShowHUD = false;
                }
                if (CaptureMode.StartsWith(TEXT("europe_"), ESearchCase::IgnoreCase))
                {
                    Board->SetUseEuropeThemeLandmarks(true);
                }
                Board->RebuildCityLandmarks();
                int32 Edge = 0;
                if (CaptureMode.EndsWith(TEXT("1"))) Edge = 1;
                else if (CaptureMode.EndsWith(TEXT("2"))) Edge = 2;
                else if (CaptureMode.EndsWith(TEXT("3"))) Edge = 3;

                const FVector LookTargets[4] = {
                    FVector(   0.0, -1000.0, 50.0),
                    FVector(1000.0,     0.0, 50.0),
                    FVector(   0.0,  1000.0, 50.0),
                    FVector(-1000.0,    0.0, 50.0),
                };
                const FVector CamLocs[4] = {
                    FVector(-620.0,  -380.0, 440.0),
                    FVector( 380.0,  -620.0, 440.0),
                    FVector( 620.0,   380.0, 440.0),
                    FVector(-380.0,   620.0, 440.0),
                };
                const FRotator CamRot = (LookTargets[Edge] - CamLocs[Edge]).Rotation();
                if (ACameraActor* CamActor = World->SpawnActor<ACameraActor>(CamLocs[Edge], CamRot))
                {
                    bAutoManageActiveCameraTarget = false;
                    SetViewTarget(CamActor);
                }
            }
            else if (CaptureMode.StartsWith(TEXT("worldtour_closeup_"), ESearchCase::IgnoreCase))
            {
                if (Hud)
                {
                    Hud->bShowHUD = false;
                }
                Board->RebuildCityLandmarks();
                int32 TargetTile = 19;
                double SideSign = 1.0; // Istanbul on right edge (+X); Paris/Londra on left edge (-X)
                if (CaptureMode.EndsWith(TEXT("paris"), ESearchCase::IgnoreCase))
                {
                    TargetTile = 32;
                    SideSign = -1.0;
                }
                else if (CaptureMode.EndsWith(TEXT("londra"), ESearchCase::IgnoreCase))
                {
                    TargetTile = 34;
                    SideSign = -1.0;
                }

                if (GM)
                {
                    GM->StartMatchWithPlayers(FiveNames, 1500, 40);
                    GM->SetPlayerTileIndexForTest(0, TargetTile);
                    GM->SetPlayerTileIndexForTest(1, 0);
                    GM->SetPlayerTileIndexForTest(2, 10);
                    GM->SetPlayerTileIndexForTest(3, 20);
                    GM->SetPlayerTileIndexForTest(4, 30);
                }
                Board->SyncVisualPawnsFromSummaries(GS->PlayerSummaries);

                FVector TileCenter = FVector::ZeroVector;
                if (Board->GetTileWorldCenter(TargetTile, TileCenter))
                {
                    // Oblique 3/4 view from inside the board showing landmark facade, P1 pawn, and city label side-by-side.
                    const FVector LookTarget = TileCenter + FVector(SideSign * 14.0, -8.0, 48.0);
                    const FVector CamLoc = TileCenter + FVector(-SideSign * 185.0, -320.0, 175.0);
                    const FRotator CamRot = (LookTarget - CamLoc).Rotation();
                    if (ACameraActor* CamActor = World->SpawnActor<ACameraActor>(CamLoc, CamRot))
                    {
                        bAutoManageActiveCameraTarget = false;
                        SetViewTarget(CamActor);
                    }
                }
            }

            bCaptureScenePrepared = true;
            CaptureTimerSec = 0.0f;
            return;
        }

        CaptureTimerSec += DeltaTime;
        const float MinWaitSec = CaptureMode.StartsWith(TEXT("worldtour_"), ESearchCase::IgnoreCase) ? 3.0f : 1.2f;
        if (!bCaptureRequested && CaptureTimerSec >= MinWaitSec)
        {
            if (CaptureMode.Equals(TEXT("issue69_dice_hop"), ESearchCase::IgnoreCase))
            {
                if (ABoardGenerator* Board = Cast<ABoardGenerator>(UGameplayStatics::GetActorOfClass(World, ABoardGenerator::StaticClass())))
                {
                    // Settle dice cleanly right at 0.65s so zero TAA motion blur smears the crisp pips in the screenshot!
                    Board->TriggerDiceRollAnimation(3, 5, 0.65);
                    Board->AdvanceVisualAnimationsForTest(0.65);
                    Board->TriggerStartPassFlash(10.0);
                    Board->AdvanceVisualAnimationsForTest(0.25);
                    if (TObjectPtr<ACityPawn>* P0 = Board->VisualPawns.Find(0); P0 && *P0)
                    {
                        (*P0)->PlaceOnBoardTile(Board, 39, 0, 1);
                        (*P0)->MoveStepDurationSec = 10.0;
                        (*P0)->StartHopMoveToTile(Board, 2, 0, 1);
                        (*P0)->AdvanceHopAnimation(5.0);
                    }
                }
            }
            FPaths::MakeStandardFilename(CaptureOutPath);
            FScreenshotRequest::RequestScreenshot(CaptureOutPath, /*bShowUI=*/true, /*bAddFilenameSuffix=*/false);
            bCaptureRequested = true;
            CaptureTimerSec = 0.0f;
            UE_LOG(LogTemp, Log, TEXT("CityCapture requested screenshot: %s"), *CaptureOutPath);
        }
        else if (bCaptureRequested && (CaptureTimerSec >= 2.0f || (CaptureTimerSec >= 0.4f && FPaths::FileExists(CaptureOutPath))))
        {
            UE_LOG(LogTemp, Log, TEXT("CityCapture done (exists=%d): %s"), FPaths::FileExists(CaptureOutPath) ? 1 : 0, *CaptureOutPath);
            bCaptureActive = false;
            FPlatformMisc::RequestExit(false);
        }
    }

    if (bLanAutoActive)
    {
        LanAutoElapsedSec += DeltaTime;
        ACityGameState* GS = World->GetGameState<ACityGameState>();
        ACityGameMode* GM = World->GetAuthGameMode<ACityGameMode>();

        if (LanAutoElapsedSec > 35.0f)
        {
            if (GS && !bLanAutoLogWritten)
            {
                GS->SaveTurnLogReportToFile(LanAutoLogOutPath);
                bLanAutoLogWritten = true;
            }
            UE_LOG(LogTemp, Warning, TEXT("CityLanAuto timeout on role=%s"), *LanAutoRole);
            bLanAutoActive = false;
            ExitLanAutoWithError(World, 1);
            return;
        }

        if (LanAutoRole.Equals(TEXT("host"), ESearchCase::IgnoreCase))
        {
            if (!bLanAutoStarted && GM && GS && GS->PlayerArray.Num() >= 2)
            {
                if (GM->StartRegisteredLanMatch(500, 40))
                {
                    // Deterministic CU10 sequence matching FU4/FU3 verification.
                    const bool bOk =
                        GM->HandleRollDiceRequest(0, 1, 2) &&       // P0 -> tile 3 (Liman Yolu, 60)
                        GM->HandlePurchaseDecision(0, true) &&      // P0 buys tile 3 (500 -> 440)
                        GM->HandleRollDiceRequest(1, 1, 2) &&       // P1 -> tile 3 pays 12 rent (452 / 488)
                        GM->SetPlayerTileIndexForTest(0, 39) &&     // Prepare 39 -> 0 -> 1 wrap-around
                        GM->HandleRollDiceRequest(0, 1, 1) &&       // P0 -> tile 1 (+200 PassStartBonus -> 652)
                        GM->HandlePurchaseDecision(0, false);       // Complete turn 3
                    if (!bOk)
                    {
                        UE_LOG(LogTemp, Error, TEXT("CityLanAuto host deterministic turn sequence failed."));
                        bLanAutoActive = false;
                        ExitLanAutoWithError(World, 1);
                        return;
                    }
                    bLanAutoStarted = true;
                    LanAutoPostLogSec = 0.0f;
                    UE_LOG(LogTemp, Log, TEXT("CityLanAuto host completed 3 deterministic turns."));
                }
            }
            else if (bLanAutoStarted)
            {
                LanAutoPostLogSec += DeltaTime;
                if (!bLanAutoLogWritten && LanAutoPostLogSec >= 1.0f && GS)
                {
                    const bool bSaved = GS->SaveTurnLogReportToFile(LanAutoLogOutPath);
                    UE_LOG(LogTemp, Log, TEXT("CityLanAuto host saved log (%d): %s"), bSaved ? 1 : 0, *LanAutoLogOutPath);
                    if (!bSaved)
                    {
                        UE_LOG(LogTemp, Error, TEXT("CityLanAuto host failed to save log: %s"), *LanAutoLogOutPath);
                        bLanAutoActive = false;
                        ExitLanAutoWithError(World, 1);
                        return;
                    }
                    bLanAutoLogWritten = true;
                    LanAutoPostLogSec = 0.0f;
                }
                else if (bLanAutoLogWritten && LanAutoPostLogSec >= 3.0f)
                {
                    bLanAutoActive = false;
                    FPlatformMisc::RequestExit(false);
                }
            }
        }
        else if (LanAutoRole.Equals(TEXT("client"), ESearchCase::IgnoreCase))
        {
            if (GS && GS->CompletedTurns >= 3)
            {
                LanAutoPostLogSec += DeltaTime;
                if (!bLanAutoLogWritten && LanAutoPostLogSec >= 1.0f)
                {
                    const bool bSaved = GS->SaveTurnLogReportToFile(LanAutoLogOutPath);
                    UE_LOG(LogTemp, Log, TEXT("CityLanAuto client saved log (%d): %s"), bSaved ? 1 : 0, *LanAutoLogOutPath);
                    if (!bSaved)
                    {
                        UE_LOG(LogTemp, Error, TEXT("CityLanAuto client failed to save log: %s"), *LanAutoLogOutPath);
                        bLanAutoActive = false;
                        ExitLanAutoWithError(World, 1);
                        return;
                    }
                    bLanAutoLogWritten = true;
                    LanAutoPostLogSec = 0.0f;
                }
                else if (bLanAutoLogWritten && LanAutoPostLogSec >= 2.5f)
                {
                    bLanAutoActive = false;
                    FPlatformMisc::RequestExit(false);
                }
            }
        }
    }
#endif
}

bool ACityPlayerController::HostLanSession(const FString& HostName, int32 Port, FString& OutError)
{
    OutError.Reset();
    if (!LanClientState)
    {
        OutError = TEXT("LAN istemci durumu başlatılamadı.");
        return false;
    }

    const int32 HostId = LocalCityPlayerId >= 0 ? LocalCityPlayerId : 0;
    const std::string HostNameUtf8(TCHAR_TO_UTF8(*HostName));
    LanClientState->UiState = CityGames::CreateHostLobbyUi(HostId, HostNameUtf8, Port);

    if (LanClientState->UiState.Screen == CityGames::ELanScreenState::ConnectionError)
    {
        bInConnectionError = true;
        LastLanError = UTF8_TO_TCHAR(LanClientState->UiState.ErrorMessage.c_str());
        OutError = LastLanError;
        return false;
    }

    bInConnectionError = false;
    LastLanError.Reset();
    ActiveHostPort = Port;
    LocalCityPlayerId = LanClientState->UiState.LocalPlayerId;
    return true;
}

bool ACityPlayerController::JoinLanSession(const FString& HostAddress, int32 Port, FString& OutError)
{
    OutError.Reset();
    if (!LanClientState)
    {
        OutError = TEXT("LAN istemci durumu başlatılamadı.");
        return false;
    }

    const std::string AddressUtf8(TCHAR_TO_UTF8(*HostAddress));
    LanClientState->UiState = CityGames::BeginJoinLanUi(AddressUtf8, Port);

    if (LanClientState->UiState.Screen == CityGames::ELanScreenState::ConnectionError)
    {
        bInConnectionError = true;
        LastLanError = UTF8_TO_TCHAR(LanClientState->UiState.ErrorMessage.c_str());
        OutError = LastLanError;
        return false;
    }

    bInConnectionError = false;
    LastLanError.Reset();
    return true;
}

FCityLanDiscovery& ACityPlayerController::GetLanDiscovery()
{
    return LanClientState->Discovery;
}

void ACityPlayerController::NotifyConnectionFailed(const FString& Reason)
{
    if (bPendingMenuJoin)
    {
        bPendingMenuJoin = false;
        if (UGameInstance* GI = GetGameInstance())
        {
            if (UCityProfileSubsystem* Profile = GI->GetSubsystem<UCityProfileSubsystem>())
            {
                Profile->SetCurrentMenuScreen(ECityMenuScreen::JoinLan);
            }
        }
    }
    if (!LanClientState)
    {
        bInConnectionError = true;
        LastLanError = Reason;
        return;
    }
    const std::string ReasonUtf8(TCHAR_TO_UTF8(*Reason));
    CityGames::ApplyConnectionFailure(LanClientState->UiState, ReasonUtf8);
    bInConnectionError = true;
    LastLanError = UTF8_TO_TCHAR(LanClientState->UiState.ErrorMessage.c_str());
}

void ACityPlayerController::ClearConnectionError()
{
    bInConnectionError = false;
    LastLanError.Reset();
}

bool ACityPlayerController::SyncLobbyRosterFromGameState(const ACityGameState* State)
{
    if (!State || !LanClientState || State->PlayerSummaries.Num() == 0)
    {
        return false;
    }

    std::vector<CityGames::FLanPlayerSlot> Roster;
    Roster.reserve(static_cast<std::size_t>(State->PlayerSummaries.Num()));
    for (const FCityPlayerSummary& Summary : State->PlayerSummaries)
    {
        CityGames::FLanPlayerSlot Slot;
        Slot.PlayerId = Summary.PlayerId;
        Slot.Name = std::string(TCHAR_TO_UTF8(*Summary.DisplayName));
        Slot.bIsHost = Summary.bIsHost;
        Slot.bIsActiveTurn = Summary.bIsActiveTurn;
        Slot.bConnected = !Summary.bDisconnected;
        Roster.push_back(std::move(Slot));
    }

    LanClientState->UiState.LocalPlayerId = ResolveEffectivePlayerId();
    const bool bApplied = CityGames::ApplyServerRosterSnapshot(
        LanClientState->UiState,
        Roster,
        State->ActivePlayerId,
        State->MatchPhase == ECityMatchPhase::InGame);
    if (bApplied)
    {
        bInConnectionError = false;
        LastLanError.Reset();
    }
    return bApplied;
}

bool ACityPlayerController::CanLocalStartLanMatch() const
{
    if (const UWorld* World = GetWorld())
    {
        if (const ACityGameState* GS = World->GetGameState<ACityGameState>(); GS && GS->bMonopolyModeActive)
        {
            return GS->BuildLocalMonopolyHudSnapshot(ResolveEffectivePlayerId()).LocalActions.bCanStartMatch;
        }
    }
    return LanClientState && LanClientState->UiState.bCanStartMatch;
}

bool ACityPlayerController::CanLocalPlayerRoll(const ACityGameState* State) const
{
    if (State == nullptr || State->MatchPhase != ECityMatchPhase::InGame)
    {
        return false;
    }

    const int32 EffectivePlayerId = ResolveEffectivePlayerId();
    const bool bInFlight = bRollRequestInFlight &&
        State->CompletedTurns == RollInFlightTurnNumber &&
        State->ActivePlayerId == RollInFlightPlayerId;

    if (State->bMonopolyModeActive)
    {
        if (bInFlight)
        {
            return false;
        }
        return State->BuildLocalMonopolyHudSnapshot(EffectivePlayerId).LocalActions.bCanRoll;
    }

    const CityGames::FTurnHudState Hud = CityGames::BuildTurnHudState(
        EffectivePlayerId,
        State->ActivePlayerId,
        State->CompletedTurns + 1,
        State->PendingOffer.bVisible || bInFlight,
        State->LastDie1,
        State->LastDie2);

    return Hud.bRollButtonEnabled;
}

bool ACityPlayerController::CanLocalPlayerBuy(const ACityGameState* State) const
{
    if (State == nullptr || State->MatchPhase != ECityMatchPhase::InGame)
    {
        return false;
    }

    if (State->bMonopolyModeActive)
    {
        if (bPurchaseDecisionInFlight &&
            State->CompletedTurns == PurchaseInFlightTurnNumber &&
            State->MonopolySnapshot.PendingBuyTileIndex == PurchaseInFlightTileIndex)
        {
            return false;
        }
        return State->BuildLocalMonopolyHudSnapshot(ResolveEffectivePlayerId()).LocalActions.bCanBuyPendingTile;
    }

    if (!State->PendingOffer.bVisible)
    {
        return false;
    }

    if (bPurchaseDecisionInFlight &&
        State->CompletedTurns == PurchaseInFlightTurnNumber &&
        State->PendingOffer.TileIndex == PurchaseInFlightTileIndex)
    {
        return false;
    }

    const int32 EffectivePlayerId = ResolveEffectivePlayerId();
    int32 LocalBalance = -1;
    for (const FCityPlayerSummary& Summary : State->PlayerSummaries)
    {
        if (Summary.PlayerId == EffectivePlayerId)
        {
            LocalBalance = Summary.Balance;
            break;
        }
    }

    if (LocalBalance < 0)
    {
        return false;
    }

    const int32 TileIndex = State->PendingOffer.TileIndex;
    const bool bTileUnowned = State->TileOwners.IsValidIndex(TileIndex) && State->TileOwners[TileIndex] == -1;
    const std::string TileNameUtf8(TCHAR_TO_UTF8(*State->PendingOffer.TileName));

    const CityGames::FPropertyOfferPrompt Prompt = CityGames::BuildPurchasePrompt(
        EffectivePlayerId,
        State->ActivePlayerId,
        TileIndex,
        TileNameUtf8,
        State->PendingOffer.PurchasePrice,
        State->PendingOffer.RentAmount,
        LocalBalance,
        bTileUnowned,
        false);

    return Prompt.bBuyButtonEnabled;
}

bool ACityPlayerController::CanLocalPlayerPass(const ACityGameState* State) const
{
    if (State == nullptr || State->MatchPhase != ECityMatchPhase::InGame)
    {
        return false;
    }

    if (State->bMonopolyModeActive)
    {
        if (bPurchaseDecisionInFlight &&
            State->CompletedTurns == PurchaseInFlightTurnNumber &&
            State->MonopolySnapshot.PendingBuyTileIndex == PurchaseInFlightTileIndex)
        {
            return false;
        }
        return State->BuildLocalMonopolyHudSnapshot(ResolveEffectivePlayerId()).LocalActions.bCanPassPendingTile;
    }

    if (!State->PendingOffer.bVisible)
    {
        return false;
    }

    if (bPurchaseDecisionInFlight &&
        State->CompletedTurns == PurchaseInFlightTurnNumber &&
        State->PendingOffer.TileIndex == PurchaseInFlightTileIndex)
    {
        return false;
    }

    const int32 EffectivePlayerId = ResolveEffectivePlayerId();
    return EffectivePlayerId >= 0 && State->ActivePlayerId == EffectivePlayerId;
}

void ACityPlayerController::ServerRequestRollDice_Implementation()
{
    UWorld* World = GetWorld();
    if (World == nullptr)
    {
        return;
    }

    if (ACityGameMode* GM = World->GetAuthGameMode<ACityGameMode>())
    {
        GM->HandleRollDiceRequest(ResolveEffectivePlayerId());
    }
}

void ACityPlayerController::ServerRequestPurchaseDecision_Implementation(bool bWantsToBuy)
{
    UWorld* World = GetWorld();
    if (World == nullptr)
    {
        return;
    }

    if (ACityGameMode* GM = World->GetAuthGameMode<ACityGameMode>())
    {
        GM->HandlePurchaseDecision(ResolveEffectivePlayerId(), bWantsToBuy);
    }
}

void ACityPlayerController::ServerNotifyDisconnect_Implementation()
{
    UWorld* World = GetWorld();
    if (World == nullptr)
    {
        return;
    }

    if (ACityGameMode* GM = World->GetAuthGameMode<ACityGameMode>())
    {
        bool bIsHost = false;
        if (const ACityPlayerState* CityPS = GetPlayerState<ACityPlayerState>())
        {
            bIsHost = CityPS->bIsHost;
        }
        const int32 CallerId = ResolveEffectivePlayerId();
        if (GM->IsMonopolyModeActive())
        {
            GM->HandleMonopolyDisconnect(CallerId, bIsHost);
        }
        else
        {
            GM->HandlePlayerDisconnect(CallerId, bIsHost);
        }
        if (UNetConnection* NetConn = GetNetConnection())
        {
            if (GM->GameSession)
            {
                GM->GameSession->KickPlayer(this, FText::FromString(TEXT("Baglanti sonlandirildi.")));
            }
            else
            {
                NetConn->Close();
            }
        }
    }
}

int32 ACityPlayerController::GetEffectiveCityPlayerId() const
{
    return ResolveEffectivePlayerId();
}

void ACityPlayerController::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ACityPlayerController, LocalCityPlayerId);
}

void ACityPlayerController::ClientNotifyJoinRejected_Implementation(const FString& Reason)
{
    UE_LOG(LogTemp, Warning, TEXT("ACityPlayerController: join rejected: %s"), *Reason);
    NotifyConnectionFailed(Reason);
}

void ACityPlayerController::ServerStartLanMatch_Implementation(int32 InitialBalance, int32 MaxTurns)
{
    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    const ACityPlayerState* CityPS = GetPlayerState<ACityPlayerState>();
    if (!CityPS || !CityPS->bIsHost)
    {
        UE_LOG(LogTemp, Warning, TEXT("ACityPlayerController::ServerStartLanMatch rejected: caller is not host."));
        return;
    }

    if (ACityGameMode* GM = World->GetAuthGameMode<ACityGameMode>())
    {
        const int32 CallerId = ResolveEffectivePlayerId();
        if (!GM->IsPlayerAuthorizedHost(CallerId))
        {
            UE_LOG(LogTemp, Warning, TEXT("ACityPlayerController::ServerStartLanMatch rejected: player %d is not authoritative host."), CallerId);
            return;
        }
        GM->StartRegisteredLanMatch(InitialBalance, MaxTurns, /*bShuffleTurnOrder=*/!bLanAutoActive);
    }
}

void ACityPlayerController::CityStartMatch(int32 InitialBalance, int32 MaxTurns)
{
    ServerStartLanMatch(InitialBalance, MaxTurns);
}

void ACityPlayerController::CityStartDemoMatch(int32 PlayerCount, int32 InitialBalance, int32 MaxTurns)
{
#if UE_BUILD_SHIPPING
    return;
#else
    UWorld* World = GetWorld();
    ACityGameMode* GM = World ? World->GetAuthGameMode<ACityGameMode>() : nullptr;
    if (!GM)
    {
        UE_LOG(LogTemp, Warning, TEXT("CityStartDemoMatch requires server authority."));
        return;
    }

    const int32 ClampedCount = FMath::Clamp(PlayerCount, 2, 5);
    TArray<FString> Names;
    Names.Reserve(ClampedCount);
    for (int32 Idx = 0; Idx < ClampedCount; ++Idx)
    {
        Names.Add(FString::Printf(TEXT("Oyuncu%d"), Idx + 1));
    }
    GM->StartMatchWithPlayers(Names, InitialBalance, MaxTurns);
#endif
}

void ACityPlayerController::CityRoll()
{
    ServerRequestRollDice();
}

void ACityPlayerController::CityBuy()
{
    ServerRequestPurchaseDecision(true);
}

void ACityPlayerController::CityPass()
{
    ServerRequestPurchaseDecision(false);
}

FString ACityPlayerController::BuildHostListenTravelUrl(int32 Port, bool bMonopoly)
{
    if (bMonopoly)
    {
        return FString::Printf(TEXT("/Game/Maps/CityBoardMap?listen?port=%d?monopoly=1"), Port);
    }
    return FString::Printf(TEXT("/Game/Maps/CityBoardMap?listen?port=%d"), Port);
}

FString ACityPlayerController::SanitizeExportLogFileName(const FString& FileName)
{
    const FString Trimmed = FileName.TrimStartAndEnd();
    const FString SafeName = FPaths::GetCleanFilename(Trimmed);
    if (SafeName.IsEmpty() ||
        SafeName == TEXT(".") ||
        SafeName == TEXT("..") ||
        SafeName.Contains(TEXT("/")) ||
        SafeName.Contains(TEXT("\\")) ||
        SafeName.Contains(TEXT(":")))
    {
        return TEXT("turn_log.txt");
    }
    return SafeName;
}

void ACityPlayerController::CityExportLog(const FString& FileName)
{
#if UE_BUILD_SHIPPING
    return;
#else
    UWorld* World = GetWorld();
    const ACityGameState* GS = World ? World->GetGameState<ACityGameState>() : nullptr;
    if (!GS)
    {
        UE_LOG(LogTemp, Warning, TEXT("CityExportLog failed: no ACityGameState."));
        return;
    }

    const FString SafeName = SanitizeExportLogFileName(FileName);
    const FString FullPath = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("CityGamesLogs"), SafeName);
    if (GS->SaveTurnLogReportToFile(FullPath))
    {
        UE_LOG(LogTemp, Log, TEXT("CityExportLog saved: %s"), *FullPath);
    }
    else
    {
        UE_LOG(LogTemp, Warning, TEXT("CityExportLog failed to save: %s"), *FullPath);
    }
#endif
}

void ACityPlayerController::ServerSetPlayerDisplayName_Implementation(const FString& DisplayName)
{
    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    const FString SafeName = UCityProfileSubsystem::SanitizeDisplayName(DisplayName);
    if (ACityGameMode* GM = World->GetAuthGameMode<ACityGameMode>())
    {
        GM->SetRegisteredPlayerDisplayName(ResolveEffectivePlayerId(), SafeName);
    }
}

void ACityPlayerController::ExitGameFromMenu()
{
    if (UWorld* World = GetWorld())
    {
        UKismetSystemLibrary::QuitGame(World, this, EQuitPreference::Quit, false);
        return;
    }
    FPlatformMisc::RequestExit(false);
}

void ACityPlayerController::ReturnToMainMenuFromEndScreen()
{
    ClearConnectionError();
    if (LanClientState)
    {
        *LanClientState = FCityLanClientState{};
    }
    bDisplayNameSyncedToServer = false;
    LastSyncedDisplayName.Reset();
    if (UGameInstance* GI = GetGameInstance())
    {
        if (UCityProfileSubsystem* Profile = GI->GetSubsystem<UCityProfileSubsystem>())
        {
            Profile->SetCurrentMenuScreen(Profile->IsSignedIn() ? ECityMenuScreen::MainMenu : ECityMenuScreen::Auth);
        }
    }
    ClientTravel(TEXT("/Game/Maps/CityBoardMap"), TRAVEL_Absolute);
}

FString ACityPlayerController::GetLocalLanIpv4Address() const
{
    if (ISocketSubsystem* SocketSub = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM))
    {
        bool bCanBindAll = false;
        if (GLog)
        {
            TSharedRef<FInternetAddr> LocalAddr = SocketSub->GetLocalHostAddr(*GLog, bCanBindAll);
            const FString IpStr = LocalAddr->ToString(false);
            if (!IpStr.IsEmpty() && IpStr != TEXT("0.0.0.0"))
            {
                return IpStr;
            }
        }
    }
    return TEXT("127.0.0.1");
}

void ACityPlayerController::AttachMenuOverlay()
{
    if (!IsLocalController() || MenuOverlayWidget.IsValid() || !GEngine || !GEngine->GameViewport)
    {
        return;
    }

    MenuOverlayWidget = SNew(SCityMenuOverlay).OwningPC(this);
    GEngine->GameViewport->AddViewportWidgetContent(MenuOverlayWidget.ToSharedRef(), 100);
}

void ACityPlayerController::RemoveMenuOverlay()
{
    if (MenuOverlayWidget.IsValid())
    {
        if (GEngine && GEngine->GameViewport)
        {
            GEngine->GameViewport->RemoveViewportWidgetContent(MenuOverlayWidget.ToSharedRef());
        }
        MenuOverlayWidget.Reset();
    }
}

void ACityPlayerController::CityHostLan(int32 Port)
{
    FString HostName = TEXT("Host");
    if (UGameInstance* GI = GetGameInstance())
    {
        if (const UCityProfileSubsystem* Profile = GI->GetSubsystem<UCityProfileSubsystem>())
        {
            if (Profile->IsSignedIn())
            {
                HostName = UCityProfileSubsystem::SanitizeDisplayName(Profile->GetSignedInDisplayName());
            }
        }
    }

    FString Error;
    if (!HostLanSession(HostName, Port, Error))
    {
        UE_LOG(LogTemp, Warning, TEXT("CityHostLan rejected: %s"), *Error);
        return;
    }

    if (UWorld* World = GetWorld())
    {
        if (UGameInstance* GI = GetGameInstance(); GI && !World->GetNetDriver() && World->GetMapName().Contains(TEXT("CityBoardMap")))
        {
            if (!GI->EnableListenServer(true, Port))
            {
                const FString ListenErr = FString::Printf(TEXT("Port %d uzerinde listen server baslatilamadi."), Port);
                UE_LOG(LogTemp, Warning, TEXT("ACityPlayerController::CityHostLan: %s"), *ListenErr);
                NotifyConnectionFailed(ListenErr);
                return;
            }
            ServerSetPlayerDisplayName(HostName);
            if (!bLanAutoActive)
            {
                ServerEnableMonopolyLobby();
            }
            return;
        }
    }

    ClientTravel(BuildHostListenTravelUrl(Port, !bLanAutoActive), TRAVEL_Absolute);
}

void ACityPlayerController::CityJoinLan(const FString& Address, int32 Port)
{
    FString Error;
    if (!ConnectToLanRoom(Address, Port, Error))
    {
        UE_LOG(LogTemp, Warning, TEXT("CityJoinLan rejected: %s"), *Error);
    }
}

bool ACityPlayerController::ConnectToLanRoom(const FString& Address, int32 Port, FString& OutError)
{
    if (!JoinLanSession(Address, Port, OutError))
    {
        return false;
    }

    FString TravelUrl = FString::Printf(TEXT("%s:%d"), *Address, Port);
    if (UGameInstance* GI = GetGameInstance())
    {
        if (const UCityProfileSubsystem* Profile = GI->GetSubsystem<UCityProfileSubsystem>(); Profile && Profile->IsSignedIn())
        {
            const FString SafeName = UCityProfileSubsystem::SanitizeDisplayName(Profile->GetSignedInDisplayName());
            TravelUrl += FString::Printf(TEXT("?Name=%s"), *UrlEncodeQueryValue(SafeName));
        }
    }

    if (UGameInstance* GI = GetGameInstance())
    {
        if (UCityProfileSubsystem* Profile = GI->GetSubsystem<UCityProfileSubsystem>();
            Profile && Profile->GetCurrentMenuScreen() == ECityMenuScreen::JoinLan)
        {
            Profile->SetLastJoinTarget(Address, Port);
            Profile->SetCurrentMenuScreen(ECityMenuScreen::Lobby);
            bPendingMenuJoin = true;
        }
    }
    GetLanDiscovery().CancelSearch();
    ClientTravel(TravelUrl, TRAVEL_Absolute);
    return true;
}

int32 ACityPlayerController::ResolveEffectivePlayerId() const
{
    if (const ACityPlayerState* CityPS = GetPlayerState<ACityPlayerState>())
    {
        return CityPS->CityPlayerId;
    }
    return -1;
}

void ACityPlayerController::ServerEnableMonopolyLobby_Implementation()
{
    if (bLanAutoActive)
    {
        return;
    }
    if (UWorld* World = GetWorld())
    {
        if (ACityGameMode* GM = World->GetAuthGameMode<ACityGameMode>())
        {
            const int32 CallerId = ResolveEffectivePlayerId();
            if (!GM->IsPlayerAuthorizedHost(CallerId) && GetNetMode() != NM_Standalone)
            {
                return;
            }
            FString Err;
            if (!GM->EnableMonopolyLobbyMode(Err))
            {
                UE_LOG(LogTemp, Warning, TEXT("ServerEnableMonopolyLobby failed: %s"), *Err);
            }
        }
    }
}

void ACityPlayerController::ServerSetMonopolyLobbyTeam_Implementation(int32 TeamId)
{
    if (UWorld* World = GetWorld())
    {
        if (ACityGameMode* GM = World->GetAuthGameMode<ACityGameMode>())
        {
            FString Err;
            if (!GM->SetMonopolyLobbyPlayerTeam(ResolveEffectivePlayerId(), TeamId, Err))
            {
                UE_LOG(LogTemp, Warning, TEXT("ServerSetMonopolyLobbyTeam failed: %s"), *Err);
            }
        }
    }
}

void ACityPlayerController::ServerConfigureMonopolyLobby_Implementation(const FCityMonopolyLobbyConfig& Config)
{
    if (UWorld* World = GetWorld())
    {
        if (ACityGameMode* GM = World->GetAuthGameMode<ACityGameMode>())
        {
            if (GM->IsPlayerAuthorizedHost(ResolveEffectivePlayerId()))
            {
                FCityMonopolyLobbyConfig SafeConfig = Config;
                SafeConfig.bAllowUpcomingThemes = false;
                FString Err;
                GM->ConfigureMonopolyLobby(SafeConfig, Err);
            }
        }
    }
}

void ACityPlayerController::ServerStartMonopolyMatch_Implementation()
{
    if (UWorld* World = GetWorld())
    {
        if (ACityGameMode* GM = World->GetAuthGameMode<ACityGameMode>())
        {
            FString Err;
            GM->StartMonopolyMatch(ResolveEffectivePlayerId(), Err);
        }
    }
}

void ACityPlayerController::ServerMonopolyRollDice_Implementation()
{
    if (UWorld* World = GetWorld())
    {
        if (ACityGameMode* GM = World->GetAuthGameMode<ACityGameMode>())
        {
            FString Err;
            GM->HandleMonopolyRollDice(ResolveEffectivePlayerId(), 0, 0, Err);
        }
    }
}

void ACityPlayerController::ServerMonopolyPayJailBail_Implementation()
{
    if (UWorld* World = GetWorld())
    {
        if (ACityGameMode* GM = World->GetAuthGameMode<ACityGameMode>())
        {
            FString Err;
            GM->HandleMonopolyPayJailBail(ResolveEffectivePlayerId(), Err);
        }
    }
}

void ACityPlayerController::ServerMonopolyUseFreeJailCard_Implementation()
{
    if (UWorld* World = GetWorld())
    {
        if (ACityGameMode* GM = World->GetAuthGameMode<ACityGameMode>())
        {
            FString Err;
            GM->HandleMonopolyUseFreeJailCard(ResolveEffectivePlayerId(), Err);
        }
    }
}

void ACityPlayerController::ServerMonopolyPurchaseDecision_Implementation(bool bWantsToBuy)
{
    if (UWorld* World = GetWorld())
    {
        if (ACityGameMode* GM = World->GetAuthGameMode<ACityGameMode>())
        {
            FString Err;
            GM->HandleMonopolyPurchaseDecision(ResolveEffectivePlayerId(), bWantsToBuy, Err);
        }
    }
}

void ACityPlayerController::ServerMonopolyAuctionBid_Implementation(int32 Amount)
{
    if (UWorld* World = GetWorld())
    {
        if (ACityGameMode* GM = World->GetAuthGameMode<ACityGameMode>())
        {
            FString Err;
            GM->HandleMonopolyAuctionBid(ResolveEffectivePlayerId(), Amount, Err);
        }
    }
}

void ACityPlayerController::ServerMonopolyAuctionPass_Implementation()
{
    if (UWorld* World = GetWorld())
    {
        if (ACityGameMode* GM = World->GetAuthGameMode<ACityGameMode>())
        {
            FString Err;
            GM->HandleMonopolyAuctionPass(ResolveEffectivePlayerId(), Err);
        }
    }
}

void ACityPlayerController::ServerMonopolyBuildProperty_Implementation(int32 TileIndex)
{
    if (UWorld* World = GetWorld())
    {
        if (ACityGameMode* GM = World->GetAuthGameMode<ACityGameMode>())
        {
            FString Err;
            GM->HandleMonopolyBuildProperty(ResolveEffectivePlayerId(), TileIndex, Err);
        }
    }
}

void ACityPlayerController::ServerMonopolyDowngradeProperty_Implementation(int32 TileIndex)
{
    if (UWorld* World = GetWorld())
    {
        if (ACityGameMode* GM = World->GetAuthGameMode<ACityGameMode>())
        {
            FString Err;
            GM->HandleMonopolyDowngradeProperty(ResolveEffectivePlayerId(), TileIndex, Err);
        }
    }
}

void ACityPlayerController::ServerMonopolySellPropertyToBank_Implementation(int32 TileIndex)
{
    if (UWorld* World = GetWorld())
    {
        if (ACityGameMode* GM = World->GetAuthGameMode<ACityGameMode>())
        {
            FString Err;
            GM->HandleMonopolySellPropertyToBank(ResolveEffectivePlayerId(), TileIndex, Err);
        }
    }
}

void ACityPlayerController::ServerMonopolyMortgageProperty_Implementation(int32 TileIndex)
{
    if (UWorld* World = GetWorld())
    {
        if (ACityGameMode* GM = World->GetAuthGameMode<ACityGameMode>())
        {
            FString Err;
            GM->HandleMonopolyMortgageProperty(ResolveEffectivePlayerId(), TileIndex, Err);
        }
    }
}

void ACityPlayerController::ServerMonopolyUnmortgageProperty_Implementation(int32 TileIndex)
{
    if (UWorld* World = GetWorld())
    {
        if (ACityGameMode* GM = World->GetAuthGameMode<ACityGameMode>())
        {
            FString Err;
            GM->HandleMonopolyUnmortgageProperty(ResolveEffectivePlayerId(), TileIndex, Err);
        }
    }
}

void ACityPlayerController::ServerMonopolyTrade_Implementation(const FCityMonopolyTradeOffer& Offer)
{
    // Issue #74 Critical #2: unilateral trade RPC now routes through the two-step consent proposal flow.
    ServerMonopolyProposeTrade_Implementation(Offer);
}

void ACityPlayerController::ServerMonopolyProposeTrade_Implementation(const FCityMonopolyTradeOffer& Offer)
{
    if (UWorld* World = GetWorld())
    {
        if (ACityGameMode* GM = World->GetAuthGameMode<ACityGameMode>())
        {
            FString Err;
            GM->HandleMonopolyProposeTrade(ResolveEffectivePlayerId(), Offer, Err);
        }
    }
}

void ACityPlayerController::ServerMonopolyRespondTrade_Implementation(bool bAccept)
{
    if (UWorld* World = GetWorld())
    {
        if (ACityGameMode* GM = World->GetAuthGameMode<ACityGameMode>())
        {
            FString Err;
            GM->HandleMonopolyRespondTrade(ResolveEffectivePlayerId(), bAccept, Err);
        }
    }
}

void ACityPlayerController::ServerMonopolyTransferCashToTeammate_Implementation(int32 ToPlayerId, int32 Amount)
{
    if (UWorld* World = GetWorld())
    {
        if (ACityGameMode* GM = World->GetAuthGameMode<ACityGameMode>())
        {
            FString Err;
            GM->HandleMonopolyTransferCashToTeammate(ResolveEffectivePlayerId(), ToPlayerId, Amount, Err);
        }
    }
}

void ACityPlayerController::ServerMonopolySettlePendingDebt_Implementation()
{
    if (UWorld* World = GetWorld())
    {
        if (ACityGameMode* GM = World->GetAuthGameMode<ACityGameMode>())
        {
            FString Err;
            GM->HandleMonopolySettlePendingDebt(ResolveEffectivePlayerId(), Err);
        }
    }
}

void ACityPlayerController::ServerMonopolyDeclareBankruptcy_Implementation()
{
    if (UWorld* World = GetWorld())
    {
        if (ACityGameMode* GM = World->GetAuthGameMode<ACityGameMode>())
        {
            FString Err;
            GM->HandleMonopolyDeclareBankruptcy(ResolveEffectivePlayerId(), Err);
        }
    }
}

void ACityPlayerController::ServerMonopolyEndTurn_Implementation()
{
    if (UWorld* World = GetWorld())
    {
        if (ACityGameMode* GM = World->GetAuthGameMode<ACityGameMode>())
        {
            FString Err;
            GM->HandleMonopolyEndTurn(ResolveEffectivePlayerId(), Err);
        }
    }
}

void ACityPlayerController::ServerMonopolyRequestRematch_Implementation(bool bAutoStartMatch)
{
    if (UWorld* World = GetWorld())
    {
        if (ACityGameMode* GM = World->GetAuthGameMode<ACityGameMode>())
        {
            FString Err;
            GM->HandleMonopolyRematch(ResolveEffectivePlayerId(), bAutoStartMatch, Err);
        }
    }
}

void ACityPlayerController::CityMonopolyDemo(int32 PlayerCount, bool bEuropeTheme, bool bTeams2v2, bool bAuctions)
{
#if !UE_BUILD_SHIPPING
    if (UWorld* World = GetWorld())
    {
        if (ACityGameMode* GM = World->GetAuthGameMode<ACityGameMode>())
        {
            FString Err;
            GM->StartMonopolyDemoMatch(
                bEuropeTheme ? ECityBoardTheme::Europe : ECityBoardTheme::WorldTour,
                PlayerCount,
                bAuctions,
                bTeams2v2 ? ECityMatchPlayMode::Teams2v2 : ECityMatchPlayMode::FreeForAll,
                Err);
        }
    }
#endif
}

void ACityPlayerController::CityMonopolyRoll() { ServerMonopolyRollDice(); }
void ACityPlayerController::CityMonopolyBuy() { ServerMonopolyPurchaseDecision(true); }
void ACityPlayerController::CityMonopolyPass() { ServerMonopolyPurchaseDecision(false); }
void ACityPlayerController::CityMonopolyBid(int32 Amount) { ServerMonopolyAuctionBid(Amount); }
void ACityPlayerController::CityMonopolyAuctionPass() { ServerMonopolyAuctionPass(); }
void ACityPlayerController::CityMonopolyBuild(int32 TileIndex) { ServerMonopolyBuildProperty(TileIndex); }
void ACityPlayerController::CityMonopolyEndTurn() { ServerMonopolyEndTurn(); }
