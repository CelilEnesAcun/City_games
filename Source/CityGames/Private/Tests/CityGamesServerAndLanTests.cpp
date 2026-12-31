#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/World.h"
#include "Game/CityGameMode.h"
#include "Game/CityGameState.h"
#include "Game/CityPlayerController.h"
#include "Game/CityPlayerState.h"
#include "Misc/Paths.h"
#include "UI/CityHud.h"

namespace
{
    struct FCityTestHarness
    {
        UWorld* World = nullptr;
        ACityGameMode* GameMode = nullptr;
        ACityGameState* GameState = nullptr;

        bool Initialize(const FName WorldName)
        {
            World = UWorld::CreateWorld(EWorldType::Game, false, WorldName);
            if (World == nullptr)
            {
                return false;
            }

            GameMode = NewObject<ACityGameMode>(World);
            GameState = NewObject<ACityGameState>(World);
            if (GameMode == nullptr || GameState == nullptr)
            {
                World->DestroyWorld(false);
                World = nullptr;
                GameMode = nullptr;
                GameState = nullptr;
                return false;
            }

            GameMode->SetOverrideGameState(GameState);
            return true;
        }

        ~FCityTestHarness()
        {
            if (World != nullptr)
            {
                World->DestroyWorld(false);
                World = nullptr;
            }
        }
    };

    const FCityPlayerSummary* FindSummary(const ACityGameState* State, int32 PlayerId)
    {
        if (State == nullptr)
        {
            return nullptr;
        }
        for (const FCityPlayerSummary& Summary : State->PlayerSummaries)
        {
            if (Summary.PlayerId == PlayerId)
            {
                return &Summary;
            }
        }
        return nullptr;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCityTurnAuthorityAndWrapAroundTest,
    "CityGames.FU3.TurnAuthorityAndWrapAround",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FCityTurnAuthorityAndWrapAroundTest::RunTest(const FString& Parameters)
{
    FCityTestHarness Harness;
    TestTrue(TEXT("Transient world initialized"), Harness.Initialize(TEXT("CityGamesFU3World")));
    if (Harness.World == nullptr)
    {
        return false;
    }

    const TArray<FString> Names = { TEXT("Ali"), TEXT("Ayse") };
    TestTrue(TEXT("Start 2-player match"), Harness.GameMode->StartMatchWithPlayers(Names, 1500, 40));
    TestEqual(TEXT("Active player starts at 0"), Harness.GameState->ActivePlayerId, 0);

    // Out-of-turn request rejected.
    TestFalse(TEXT("Out-of-turn roll rejected"), Harness.GameMode->HandleRollDiceRequest(1, 2, 3));

    // Invalid dice rejected.
    TestFalse(TEXT("Invalid dice (0,7) rejected"), Harness.GameMode->HandleRollDiceRequest(0, 0, 7));
    TestFalse(TEXT("Invalid dice (0,3) rejected"), Harness.GameMode->HandleRollDiceRequest(0, 0, 3));

    // Player 0 rolls (1, 2) -> tile 3 (Liman Yolu, unowned property).
    TestTrue(TEXT("Player 0 valid roll accepted"), Harness.GameMode->HandleRollDiceRequest(0, 1, 2));
    TestTrue(TEXT("Pending offer visible on unowned property"), Harness.GameState->PendingOffer.bVisible);
    TestEqual(TEXT("Pending offer tile index is 3"), Harness.GameState->PendingOffer.TileIndex, 3);

    // Second roll in same turn while pending offer is open must be rejected.
    TestFalse(TEXT("Second roll while purchase pending rejected"), Harness.GameMode->HandleRollDiceRequest(0, 1, 1));

    // Player 0 declines purchase -> turn moves to player 1.
    TestTrue(TEXT("Player 0 declines purchase"), Harness.GameMode->HandlePurchaseDecision(0, false));
    TestFalse(TEXT("Pending offer cleared"), Harness.GameState->PendingOffer.bVisible);
    TestEqual(TEXT("Turn advances to player 1"), Harness.GameState->ActivePlayerId, 1);

    // Player 1 rolls (1, 1) -> tile 2 (Sehir Fonu 1), turn moves back to player 0.
    TestTrue(TEXT("Player 1 valid roll accepted"), Harness.GameMode->HandleRollDiceRequest(1, 1, 1));
    TestEqual(TEXT("Turn returns to player 0"), Harness.GameState->ActivePlayerId, 0);

    // Wrap-around check: tile 39 + (1,1) -> tile 1 with +200 PassStartBonus.
    TestTrue(TEXT("Set player 0 to tile 39"), Harness.GameMode->SetPlayerTileIndexForTest(0, 39));
    TestTrue(TEXT("Player 0 wrap-around roll accepted"), Harness.GameMode->HandleRollDiceRequest(0, 1, 1));

    const FCityPlayerSummary* P0 = FindSummary(Harness.GameState, 0);
    TestNotNull(TEXT("Player 0 summary exists"), P0);
    if (P0 != nullptr)
    {
        TestEqual(TEXT("Wrapped to tile 1"), P0->TileIndex, 1);
        TestEqual(TEXT("PassStartBonus (+200) awarded"), P0->Balance, 1700);
    }

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCityEconomyPurchaseAndRentTest,
    "CityGames.FU4.EconomyPurchaseAndRent",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FCityEconomyPurchaseAndRentTest::RunTest(const FString& Parameters)
{
    FCityTestHarness Harness;
    TestTrue(TEXT("Transient world initialized"), Harness.Initialize(TEXT("CityGamesFU4World")));
    if (Harness.World == nullptr)
    {
        return false;
    }

    const TArray<FString> Names = { TEXT("Deniz"), TEXT("Ece") };
    TestTrue(TEXT("Start 2-player economy match"), Harness.GameMode->StartMatchWithPlayers(Names, 500, 40));

    // P0 rolls (1, 2) -> tile 3 (Liman Yolu, price 60, rent 12).
    TestTrue(TEXT("P0 rolls to Liman Yolu"), Harness.GameMode->HandleRollDiceRequest(0, 1, 2));
    TestEqual(TEXT("Offer price is 60"), Harness.GameState->PendingOffer.PurchasePrice, 60);
    TestEqual(TEXT("Offer rent is 12"), Harness.GameState->PendingOffer.RentAmount, 12);

    // Purchase once succeeds.
    TestTrue(TEXT("P0 purchases Liman Yolu"), Harness.GameMode->HandlePurchaseDecision(0, true));
    // Double purchase attempt must fail (no double charge).
    TestFalse(TEXT("Duplicate purchase decision rejected"), Harness.GameMode->HandlePurchaseDecision(0, true));

    TestEqual(TEXT("Tile 3 owned by P0"), Harness.GameState->TileOwners[3], 0);
    const FCityPlayerSummary* P0AfterBuy = FindSummary(Harness.GameState, 0);
    TestNotNull(TEXT("P0 summary after buy"), P0AfterBuy);
    if (P0AfterBuy != nullptr)
    {
        TestEqual(TEXT("P0 charged once (440)"), P0AfterBuy->Balance, 440);
    }

    // P1 rolls (1, 2) -> tile 3 -> rent (12) transferred automatically.
    TestTrue(TEXT("P1 rolls to Liman Yolu"), Harness.GameMode->HandleRollDiceRequest(1, 1, 2));

    const FCityPlayerSummary* P0AfterRent = FindSummary(Harness.GameState, 0);
    const FCityPlayerSummary* P1AfterRent = FindSummary(Harness.GameState, 1);
    TestNotNull(TEXT("P0 summary after rent"), P0AfterRent);
    TestNotNull(TEXT("P1 summary after rent"), P1AfterRent);
    if (P0AfterRent != nullptr && P1AfterRent != nullptr)
    {
        TestEqual(TEXT("P0 received rent (452)"), P0AfterRent->Balance, 452);
        TestEqual(TEXT("P1 paid rent (488)"), P1AfterRent->Balance, 488);
        TestEqual(TEXT("Total money conserved (940)"), P0AfterRent->Balance + P1AfterRent->Balance, 940);
    }

    // Insufficient funds purchase attempt rejected (property stays unowned).
    TestTrue(TEXT("Restart with low balance"), Harness.GameMode->StartMatchWithPlayers(Names, 50, 40));
    TestTrue(TEXT("P0 rolls to tile 3 with 50 cash"), Harness.GameMode->HandleRollDiceRequest(0, 1, 2));
    TestTrue(TEXT("Low-balance purchase decision processed"), Harness.GameMode->HandlePurchaseDecision(0, true));
    TestEqual(TEXT("Tile 3 remains unowned"), Harness.GameState->TileOwners[3], -1);

    const FCityPlayerSummary* P0LowFunds = FindSummary(Harness.GameState, 0);
    TestNotNull(TEXT("P0 low-funds summary exists"), P0LowFunds);
    if (P0LowFunds != nullptr)
    {
        TestEqual(TEXT("P0 balance unchanged (50)"), P0LowFunds->Balance, 50);
    }

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCityLanSessionCapAndErrorRecoveryTest,
    "CityGames.FU5.LanSessionCapAndErrorRecovery",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FCityLanSessionCapAndErrorRecoveryTest::RunTest(const FString& Parameters)
{
    FCityTestHarness Harness;
    TestTrue(TEXT("Transient world initialized"), Harness.Initialize(TEXT("CityGamesFU5World")));
    if (Harness.World == nullptr)
    {
        return false;
    }

    int32 PlayerId = -1;
    FString Error;

    TestTrue(TEXT("Register host player 0"), Harness.GameMode->RegisterLanPlayer(TEXT("Kurucu"), true, PlayerId, Error));
    TestEqual(TEXT("Host id is 0"), PlayerId, 0);

    TestFalse(TEXT("Second host rejected"), Harness.GameMode->RegisterLanPlayer(TEXT("IkinciHost"), true, PlayerId, Error));
    TestFalse(TEXT("Second host returns error"), Error.IsEmpty());

    for (int32 i = 1; i < 5; ++i)
    {
        TestTrue(
            *FString::Printf(TEXT("Register player %d"), i),
            Harness.GameMode->RegisterLanPlayer(FString::Printf(TEXT("Misafir%d"), i), false, PlayerId, Error));
        TestEqual(TEXT("Assigned sequential id"), PlayerId, i);
    }

    // 6th player must be rejected.
    TestFalse(TEXT("6th LAN player rejected"), Harness.GameMode->RegisterLanPlayer(TEXT("Fazla"), false, PlayerId, Error));
    TestFalse(TEXT("6th player error message not empty"), Error.IsEmpty());

    TestTrue(TEXT("Start 5-player registered LAN match"), Harness.GameMode->StartRegisteredLanMatch(1500, 40));
    TestEqual(TEXT("Match phase is InGame"), Harness.GameState->MatchPhase, ECityMatchPhase::InGame);
    TestEqual(TEXT("5 player summaries replicated"), Harness.GameState->PlayerSummaries.Num(), 5);

    // Controller error recovery test: bad host -> error state -> valid retry -> cleared.
    ACityPlayerController* Controller = NewObject<ACityPlayerController>(Harness.World);
    TestNotNull(TEXT("Controller created"), Controller);
    if (Controller != nullptr)
    {
        FString JoinError;
        TestFalse(TEXT("Invalid host address rejected"), Controller->JoinLanSession(TEXT("bad host"), 7777, JoinError));
        TestTrue(TEXT("Controller in connection error"), Controller->IsInConnectionError());
        TestFalse(TEXT("LastLanError populated"), Controller->GetLastLanError().IsEmpty());

        TestTrue(TEXT("Valid host retry succeeds"), Controller->JoinLanSession(TEXT("127.0.0.1"), 7777, JoinError));
        TestFalse(TEXT("Connection error cleared on retry"), Controller->IsInConnectionError());
        TestTrue(TEXT("LastLanError cleared on retry"), Controller->GetLastLanError().IsEmpty());

        // Issue #18: listen travel URL must preserve validated port and log filename sanitization must block directories.
        const FString ListenUrl = ACityPlayerController::BuildHostListenTravelUrl(8888);
        TestTrue(TEXT("Listen URL includes ?listen"), ListenUrl.Contains(TEXT("?listen")));
        TestTrue(TEXT("Listen URL includes ?port=8888"), ListenUrl.Contains(TEXT("?port=8888")));

        TestEqual(TEXT("Empty log name defaults to turn_log.txt"), ACityPlayerController::SanitizeExportLogFileName(TEXT("")), FString(TEXT("turn_log.txt")));
        TestEqual(TEXT("Trailing slash log name defaults to turn_log.txt"), ACityPlayerController::SanitizeExportLogFileName(TEXT("foo/")), FString(TEXT("turn_log.txt")));
        TestEqual(TEXT("Parent traversal log name defaults to turn_log.txt"), ACityPlayerController::SanitizeExportLogFileName(TEXT("../../")), FString(TEXT("turn_log.txt")));
        TestEqual(TEXT("Dot log name defaults to turn_log.txt"), ACityPlayerController::SanitizeExportLogFileName(TEXT(".")), FString(TEXT("turn_log.txt")));
        TestEqual(TEXT("DotDot log name defaults to turn_log.txt"), ACityPlayerController::SanitizeExportLogFileName(TEXT("..")), FString(TEXT("turn_log.txt")));
        TestEqual(TEXT("Nested valid file keeps basename"), ACityPlayerController::SanitizeExportLogFileName(TEXT("dir/sub/custom.txt")), FString(TEXT("custom.txt")));
    }

    // Perform a completed turn and verify deterministic per-turn snapshot export (CU10 / Issue #14).
    TestTrue(TEXT("Player 0 rolls (1,1) to tile 2"), Harness.GameMode->HandleRollDiceRequest(0, 1, 1));
    const FString Report = Harness.GameState->ExportTurnLogReport();
    TestFalse(TEXT("ExportTurnLogReport is non-empty"), Report.IsEmpty());
    TestTrue(TEXT("Report includes turn entry"), Report.Contains(TEXT("Tur 1")));
    TestTrue(TEXT("Report includes per-turn Players snapshot"), Report.Contains(TEXT("Players=[")));
    TestTrue(TEXT("Report includes per-turn Owners snapshot"), Report.Contains(TEXT("Owners=[")));
    TestEqual(TEXT("Turn 1 log stores 5 player snapshots"), Harness.GameState->TurnLog[0].Players.Num(), 5);
    TestEqual(TEXT("Turn 1 log stores 40 tile owners"), Harness.GameState->TurnLog[0].TileOwners.Num(), 40);

    TestFalse(TEXT("A repeated LAN start cannot reset a live match"), Harness.GameMode->StartRegisteredLanMatch(1, 2));
    TestEqual(TEXT("A duplicate start preserves the full turn report"), Harness.GameState->ExportTurnLogReport(), Report);

    // Non-host disconnect (caller passes wrong bWasHost=true, server must ignore and keep match going).
    TestTrue(TEXT("Non-host player 4 disconnects"), Harness.GameMode->HandlePlayerDisconnect(4, true));
    TestEqual(TEXT("Match stays InGame because server knows player 4 is not host"), Harness.GameState->MatchPhase, ECityMatchPhase::InGame);
    TestFalse(TEXT("Repeated disconnect on player 4 rejected"), Harness.GameMode->HandlePlayerDisconnect(4, false));

    // Host disconnect (server verifies player 0 is host even if caller passes bWasHost=false).
    TestTrue(TEXT("Host player 0 disconnects"), Harness.GameMode->HandlePlayerDisconnect(0, false));
    TestEqual(TEXT("Match finishes with HostDisconnected"), Harness.GameState->EndReason, ECityEndReason::HostDisconnected);
    TestEqual(TEXT("No winner on HostDisconnected"), Harness.GameState->WinnerPlayerId, -1);
    TestFalse(TEXT("Disconnect after Finished rejected"), Harness.GameMode->HandlePlayerDisconnect(1, false));
    TestFalse(TEXT("RegisterLanPlayer after Finished rejected"), Harness.GameMode->RegisterLanPlayer(TEXT("Late"), false, PlayerId, Error));

    TestFalse(TEXT("A stale start cannot reopen a finished room"), Harness.GameMode->StartRegisteredLanMatch(500, 40));
    TestEqual(TEXT("Host disconnect result preserved"), Harness.GameState->EndReason, ECityEndReason::HostDisconnected);

    // Issue #13: lobby disconnect must not recycle PlayerId, and host handoff must sync ACityPlayerState::bIsHost.
    FCityTestHarness LobbyHarness;
    if (!TestTrue(TEXT("Lobby harness initialized"), LobbyHarness.Initialize(TEXT("CityGamesLobbyDisconnectTest"))))
    {
        return false;
    }
    int32 L0 = -1, L1 = -1, L2 = -1, L3 = -1;
    FString LobbyErr;
    TestTrue(TEXT("Lobby reg 0 host"), LobbyHarness.GameMode->RegisterLanPlayer(TEXT("H"), true, L0, LobbyErr));
    TestTrue(TEXT("Lobby reg 1"), LobbyHarness.GameMode->RegisterLanPlayer(TEXT("A"), false, L1, LobbyErr));
    TestTrue(TEXT("Lobby reg 2"), LobbyHarness.GameMode->RegisterLanPlayer(TEXT("B"), false, L2, LobbyErr));

    ACityPlayerState* PS0 = NewObject<ACityPlayerState>(LobbyHarness.World);
    ACityPlayerState* PS2 = NewObject<ACityPlayerState>(LobbyHarness.World);
    PS0->CityPlayerId = L0;
    PS0->bIsHost = true;
    PS2->CityPlayerId = L2;
    PS2->bIsHost = false;
    LobbyHarness.GameState->PlayerArray.Add(PS0);
    LobbyHarness.GameState->PlayerArray.Add(PS2);

    TestTrue(TEXT("Lobby disconnect player 1"), LobbyHarness.GameMode->HandlePlayerDisconnect(L1, false));
    TestTrue(TEXT("Lobby reg after disconnect gets monotonic ID 3"), LobbyHarness.GameMode->RegisterLanPlayer(TEXT("C"), false, L3, LobbyErr));
    TestEqual(TEXT("Monotonic ID is 3 (no collision with 2)"), L3, 3);
    TestTrue(TEXT("Lobby host 0 disconnects -> handoff to player 2"), LobbyHarness.GameMode->HandlePlayerDisconnect(L0, true));
    TestFalse(TEXT("Leaving lobby host PlayerState cleared bIsHost=false"), PS0->bIsHost);
    TestEqual(TEXT("Leaving lobby host PlayerState cleared CityPlayerId=-1"), PS0->CityPlayerId, -1);
    TestFalse(TEXT("Leaving lobby host is not authorized host"), LobbyHarness.GameMode->IsPlayerAuthorizedHost(L0));
    TestTrue(TEXT("New host PlayerState synced bIsHost=true"), PS2->bIsHost);
    TestTrue(TEXT("New host is authorized host"), LobbyHarness.GameMode->IsPlayerAuthorizedHost(L2));

    // Issue #13 MEDIUM: disconnect while awaiting purchase decision records movement + PassStartBonus in TurnLog.
    TestTrue(TEXT("Start match with [2, 3]"), LobbyHarness.GameMode->StartRegisteredLanMatch(500, 40));
    TestEqual(TEXT("Player 2 starts match"), LobbyHarness.GameState->ActivePlayerId, L2);
    TestTrue(TEXT("Place player 2 on tile 39"), LobbyHarness.GameMode->SetPlayerTileIndexForTest(L2, 39));
    TestTrue(TEXT("Player 2 rolls (1,1) to tile 1 (+200, awaiting buy)"), LobbyHarness.GameMode->HandleRollDiceRequest(L2, 1, 1));
    TestTrue(TEXT("Pending offer visible before disconnect"), LobbyHarness.GameState->PendingOffer.bVisible);
    TestFalse(TEXT("Start rejected during purchase"), LobbyHarness.GameMode->StartRegisteredLanMatch(1, 1));
    TestTrue(TEXT("Offer survives duplicate start"), LobbyHarness.GameState->PendingOffer.bVisible);
    TestEqual(TEXT("Pending tile survives duplicate start"), LobbyHarness.GameState->PendingOffer.TileIndex, 1);
    const int32 TurnsBeforeDisconnect = LobbyHarness.GameState->CompletedTurns;
    TestTrue(TEXT("Player 2 disconnects while awaiting purchase"), LobbyHarness.GameMode->HandlePlayerDisconnect(L2, true));
    TestEqual(TEXT("CompletedTurns incremented for pending turn"), LobbyHarness.GameState->CompletedTurns, TurnsBeforeDisconnect + 1);
    TestTrue(TEXT("TurnLog captured pending turn"), LobbyHarness.GameState->TurnLog.Num() >= 1);
    TestFalse(TEXT("PendingOffer cleared after match finishes on disconnect"), LobbyHarness.GameState->PendingOffer.bVisible);

    // Issue #24: non-active host disconnect during active player's purchase offer must clear PendingOffer.
    FCityTestHarness HostDropHarness;
    if (!TestTrue(TEXT("HostDrop harness initialized"), HostDropHarness.Initialize(TEXT("CityGamesHostDropOfferTest"))))
    {
        return false;
    }
    int32 H0 = -1, H1 = -1;
    FString HErr;
    TestTrue(TEXT("Reg host H0"), HostDropHarness.GameMode->RegisterLanPlayer(TEXT("H0"), true, H0, HErr));
    TestTrue(TEXT("Reg guest H1"), HostDropHarness.GameMode->RegisterLanPlayer(TEXT("H1"), false, H1, HErr));
    TestTrue(TEXT("Start match H0/H1"), HostDropHarness.GameMode->StartRegisteredLanMatch(500, 40));
    TestTrue(TEXT("H0 rolls past tile 2 to pass turn"), HostDropHarness.GameMode->HandleRollDiceRequest(H0, 1, 1));
    TestEqual(TEXT("Active player is now H1"), HostDropHarness.GameState->ActivePlayerId, H1);
    TestTrue(TEXT("H1 lands on unowned tile 3"), HostDropHarness.GameMode->HandleRollDiceRequest(H1, 1, 2));
    TestTrue(TEXT("H1 purchase offer visible"), HostDropHarness.GameState->PendingOffer.bVisible);
    TestTrue(TEXT("Non-active host H0 disconnects"), HostDropHarness.GameMode->HandlePlayerDisconnect(H0, true));
    TestEqual(TEXT("Match finished with HostDisconnected"), HostDropHarness.GameState->EndReason, ECityEndReason::HostDisconnected);
    TestFalse(TEXT("PendingOffer cleared on non-active host disconnect"), HostDropHarness.GameState->PendingOffer.bVisible);

    // Issue #26: colon rejected by SanitizeExportLogFileName (NTFS ADS / drive-relative path guard).
    TestEqual(TEXT("Colon log name defaults to turn_log.txt"), ACityPlayerController::SanitizeExportLogFileName(TEXT("report:stream.txt")), FString(TEXT("turn_log.txt")));
    TestEqual(TEXT("Drive-prefixed log name defaults to turn_log.txt"), ACityPlayerController::SanitizeExportLogFileName(TEXT("C:evil.txt")), FString(TEXT("turn_log.txt")));

    // Issue #27 (item 2): SkipTurns must clear LastDie1/LastDie2.
    FCityTestHarness SkipHarness;
    if (!TestTrue(TEXT("SkipHarness initialized"), SkipHarness.Initialize(TEXT("CityGamesSkipDiceTest"))))
    {
        return false;
    }
    const TArray<FString> SkipNames = { TEXT("A"), TEXT("B") };
    TestTrue(TEXT("Start match for SkipTurns dice reset"), SkipHarness.GameMode->StartMatchWithPlayers(SkipNames, 500, 40));
    TestTrue(TEXT("Place player 0 at tile 28"), SkipHarness.GameMode->SetPlayerTileIndexForTest(0, 28));
    TestTrue(TEXT("Player 0 lands on GoToPenalty (tile 30)"), SkipHarness.GameMode->HandleRollDiceRequest(0, 1, 1));
    TestTrue(TEXT("Player 1 rolls (2,3)"), SkipHarness.GameMode->HandleRollDiceRequest(1, 2, 3));
    TestTrue(TEXT("Player 1 declines property on tile 5"), SkipHarness.GameMode->HandlePurchaseDecision(1, false));
    TestEqual(TEXT("LastDie1 is 2 before skipped turn"), SkipHarness.GameState->LastDie1, 2);
    TestEqual(TEXT("LastDie2 is 3 before skipped turn"), SkipHarness.GameState->LastDie2, 3);
    TestTrue(TEXT("Player 0 executes skipped turn"), SkipHarness.GameMode->HandleRollDiceRequest(0, 4, 5));
    TestEqual(TEXT("LastDie1 reset to 0 on SkipTurns"), SkipHarness.GameState->LastDie1, 0);
    TestEqual(TEXT("LastDie2 reset to 0 on SkipTurns"), SkipHarness.GameState->LastDie2, 0);

    // Issue #27 (item 5): last player leaving Lobby returns MatchPhase to MainMenu.
    FCityTestHarness EmptyLobbyHarness;
    if (!TestTrue(TEXT("EmptyLobbyHarness initialized"), EmptyLobbyHarness.Initialize(TEXT("CityGamesEmptyLobbyTest"))))
    {
        return false;
    }
    int32 SoloId = -1;
    FString SoloErr;
    TestTrue(TEXT("Register solo host in lobby"), EmptyLobbyHarness.GameMode->RegisterLanPlayer(TEXT("Solo"), true, SoloId, SoloErr));
    TestEqual(TEXT("Phase is Lobby"), EmptyLobbyHarness.GameState->MatchPhase, ECityMatchPhase::Lobby);
    TestTrue(TEXT("Solo host leaves lobby"), EmptyLobbyHarness.GameMode->HandlePlayerDisconnect(SoloId, true));
    TestEqual(TEXT("Phase returns to MainMenu when lobby is empty"), EmptyLobbyHarness.GameState->MatchPhase, ECityMatchPhase::MainMenu);

    // Issue #27 (PR #32 follow-up): lobby host handoff + ACityPlayerController::SyncLobbyRosterFromGameState -> ApplyServerRosterSnapshot.
    FCityTestHarness HandoffHarness;
    if (!TestTrue(TEXT("HandoffHarness initialized"), HandoffHarness.Initialize(TEXT("CityGamesHostHandoffTest"))))
    {
        return false;
    }
    int32 HD0 = -1, HD1 = -1, HD2 = -1;
    FString HDErr;
    TestTrue(TEXT("Handoff reg P0 host"), HandoffHarness.GameMode->RegisterLanPlayer(TEXT("P0"), true, HD0, HDErr));
    TestTrue(TEXT("Handoff reg P1"), HandoffHarness.GameMode->RegisterLanPlayer(TEXT("P1"), false, HD1, HDErr));
    TestTrue(TEXT("Handoff reg P2"), HandoffHarness.GameMode->RegisterLanPlayer(TEXT("P2"), false, HD2, HDErr));

    ACityPlayerState* HPS0 = NewObject<ACityPlayerState>(HandoffHarness.World);
    ACityPlayerState* HPS1 = NewObject<ACityPlayerState>(HandoffHarness.World);
    ACityPlayerState* HPS2 = NewObject<ACityPlayerState>(HandoffHarness.World);
    HPS0->CityPlayerId = HD0;
    HPS0->bIsHost = true;
    HPS1->CityPlayerId = HD1;
    HPS1->bIsHost = false;
    HPS2->CityPlayerId = HD2;
    HPS2->bIsHost = false;
    HandoffHarness.GameState->PlayerArray.Add(HPS0);
    HandoffHarness.GameState->PlayerArray.Add(HPS1);
    HandoffHarness.GameState->PlayerArray.Add(HPS2);

    ACityPlayerController* PC1 = NewObject<ACityPlayerController>(HandoffHarness.World);
    ACityPlayerController* PC2 = NewObject<ACityPlayerController>(HandoffHarness.World);
    PC1->PlayerState = HPS1;
    PC2->PlayerState = HPS2;
    PC1->LocalCityPlayerId = HD1;
    PC2->LocalCityPlayerId = HD2;

    TestTrue(TEXT("PC1 syncs initial lobby roster"), PC1->SyncLobbyRosterFromGameState(HandoffHarness.GameState));
    TestTrue(TEXT("PC2 syncs initial lobby roster"), PC2->SyncLobbyRosterFromGameState(HandoffHarness.GameState));
    TestFalse(TEXT("PC1 cannot start before host handoff"), PC1->CanLocalStartLanMatch());
    TestFalse(TEXT("PC2 cannot start before host handoff"), PC2->CanLocalStartLanMatch());

    TestTrue(TEXT("Host P0 leaves lobby"), HandoffHarness.GameMode->HandlePlayerDisconnect(HD0, true));
    TestTrue(TEXT("P1 promoted to host on PlayerState"), HPS1->bIsHost);
    TestFalse(TEXT("P2 remains non-host"), HPS2->bIsHost);
    TestTrue(TEXT("PC1 syncs post-handoff roster"), PC1->SyncLobbyRosterFromGameState(HandoffHarness.GameState));
    TestTrue(TEXT("PC2 syncs post-handoff roster"), PC2->SyncLobbyRosterFromGameState(HandoffHarness.GameState));
    TestTrue(TEXT("PC1 can start after host handoff"), PC1->CanLocalStartLanMatch());
    TestFalse(TEXT("PC2 still cannot start after host handoff"), PC2->CanLocalStartLanMatch());
    TestTrue(TEXT("Match starts after lobby host handoff"), HandoffHarness.GameMode->StartRegisteredLanMatch(500, 40));

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCityReportSaveFailureTest,
    "CityGames.FU5.ReportSaveFailure",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FCityReportSaveFailureTest::RunTest(const FString&)
{
    FCityTestHarness Harness;
    if (!TestTrue(TEXT("SaveFailure harness initialized"), Harness.Initialize(TEXT("CityGamesSaveFailTest"))))
    {
        return false;
    }

    TestFalse(TEXT("Empty path fails SaveTurnLogReportToFile"), Harness.GameState->SaveTurnLogReportToFile(TEXT("")));
    TestFalse(TEXT("Existing directory fails SaveTurnLogReportToFile"), Harness.GameState->SaveTurnLogReportToFile(FPaths::ProjectSavedDir()));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCityNormalDisconnectCleanupTest,
    "CityGames.FU5.NormalDisconnectCleanup",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FCityNormalDisconnectCleanupTest::RunTest(const FString&)
{
    FCityTestHarness Harness;
    if (!TestTrue(TEXT("Disconnect harness initialized"), Harness.Initialize(TEXT("CityGamesNormalDisconnectTest"))))
    {
        return false;
    }

    const TArray<FString> Names = { TEXT("Host"), TEXT("Guest1"), TEXT("Guest2") };
    TestTrue(TEXT("Start 3-player match"), Harness.GameMode->StartMatchWithPlayers(Names, 500, 40));
    TestTrue(TEXT("P0 rolls past tile 2"), Harness.GameMode->HandleRollDiceRequest(0, 1, 1));
    TestEqual(TEXT("Active player is P1"), Harness.GameState->ActivePlayerId, 1);
    TestTrue(TEXT("P1 lands on tile 3"), Harness.GameMode->HandleRollDiceRequest(1, 1, 2));
    TestTrue(TEXT("P1 buys tile 3"), Harness.GameMode->HandlePurchaseDecision(1, true));
    TestEqual(TEXT("Tile 3 owned by P1"), Harness.GameState->TileOwners[3], 1);

    TestTrue(TEXT("P1 disconnects normally"), Harness.GameMode->HandlePlayerDisconnect(1, false));
    TestEqual(TEXT("Match stays InGame after guest disconnect"), Harness.GameState->MatchPhase, ECityMatchPhase::InGame);
    TestEqual(TEXT("Tile 3 released to unowned"), Harness.GameState->TileOwners[3], -1);
    const FCityPlayerSummary* P1 = FindSummary(Harness.GameState, 1);
    TestNotNull(TEXT("P1 summary exists"), P1);
    if (P1 != nullptr)
    {
        TestTrue(TEXT("P1 marked disconnected"), P1->bDisconnected);
        TestEqual(TEXT("P1 owned property count cleared"), P1->OwnedPropertyCount, 0);
    }

    // Calling ServerNotifyDisconnect on a local controller without NetConnection must be safe.
    ACityPlayerController* LocalPC = NewObject<ACityPlayerController>(Harness.World);
    TestNotNull(TEXT("LocalPC created"), LocalPC);
    if (LocalPC != nullptr)
    {
        LocalPC->ServerNotifyDisconnect_Implementation();
    }

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCityNetworkAndTravelFailureCleanupTest,
    "CityGames.FU5.NetworkAndTravelFailureCleanup",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FCityNetworkAndTravelFailureCleanupTest::RunTest(const FString&)
{
    FCityTestHarness Harness;
    if (!TestTrue(TEXT("NetFail harness initialized"), Harness.Initialize(TEXT("CityGamesNetFailTest"))))
    {
        return false;
    }

    Harness.World->SetGameState(Harness.GameState);

    UWorld* OtherWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("CityGamesOtherWorldNetFailTest"));
    if (!TestNotNull(TEXT("OtherWorld created"), OtherWorld))
    {
        return false;
    }

    const TArray<FString> Names = { TEXT("Host"), TEXT("Guest") };
    TestTrue(TEXT("Start 2-player match"), Harness.GameMode->StartMatchWithPlayers(Names, 500, 40));

    ACityPlayerController* PC = Harness.World->SpawnActor<ACityPlayerController>();
    ACityHud* Hud = Harness.World->SpawnActor<ACityHud>();
    if (PC != nullptr && Hud != nullptr)
    {
        PC->MyHUD = Hud;
        PC->DispatchBeginPlay();

        // Event from an unrelated world or nullptr must be ignored.
        PC->HandleNetworkFailure(nullptr, nullptr, ENetworkFailure::ConnectionLost, TEXT("Null world error"));
        TestFalse(TEXT("Null world network failure ignored"), PC->IsInConnectionError());
        TestEqual(TEXT("Match stays InGame on null world failure"), Harness.GameState->MatchPhase, ECityMatchPhase::InGame);

        PC->HandleNetworkFailure(OtherWorld, nullptr, ENetworkFailure::ConnectionLost, TEXT("Other world error"));
        TestFalse(TEXT("Unrelated world network failure ignored"), PC->IsInConnectionError());
        TestEqual(TEXT("Match stays InGame on unrelated world failure"), Harness.GameState->MatchPhase, ECityMatchPhase::InGame);

        // Non-client (NM_Standalone) ConnectionLost must not end an active match.
        PC->HandleNetworkFailure(Harness.World, nullptr, ENetworkFailure::ConnectionLost, TEXT("Standalone ignore"));
        TestFalse(TEXT("Standalone ConnectionLost ignored"), PC->IsInConnectionError());
        TestEqual(TEXT("Match stays InGame on standalone ConnectionLost"), Harness.GameState->MatchPhase, ECityMatchPhase::InGame);

        // Real host network failure transitions InGame -> Finished (HostDisconnected) and opens HUD end screen.
        PC->HandleHostNetworkFailure(TEXT("Host crashed"));
        TestTrue(TEXT("Connection error flagged"), PC->IsInConnectionError());
        TestTrue(TEXT("LastLanError populated"), !PC->GetLastLanError().IsEmpty());
        TestEqual(TEXT("Match finished on network failure"), Harness.GameState->MatchPhase, ECityMatchPhase::Finished);
        TestEqual(TEXT("EndReason is HostDisconnected"), Harness.GameState->EndReason, ECityEndReason::HostDisconnected);
        TestFalse(TEXT("PendingOffer cleared"), Harness.GameState->PendingOffer.bVisible);
        TestTrue(TEXT("HUD end screen visible"), Hud->bShowEndScreen);
        TestTrue(TEXT("HUD return-to-menu enabled"), Hud->bReturnToMenuEnabled);

        // Finished match must NOT have its EndReason or HUD overwritten by late failures.
        Harness.GameState->EndReason = ECityEndReason::LastPlayerStanding;
        Hud->ApplyEndGameSnapshot(ECityEndReason::LastPlayerStanding, Harness.GameState->PlayerSummaries);
        PC->HandleHostNetworkFailure(TEXT("Late disconnect after finish"));
        TestEqual(TEXT("Finished GameState EndReason preserved"), Harness.GameState->EndReason, ECityEndReason::LastPlayerStanding);
        TestEqual(TEXT("Finished HUD EndReason preserved"), Hud->EndReason, ECityEndReason::LastPlayerStanding);

        // Lobby phase must NOT open HUD end screen on network failure.
        Harness.GameState->MatchPhase = ECityMatchPhase::Lobby;
        Harness.GameState->EndReason = ECityEndReason::Ongoing;
        Hud->bShowEndScreen = false;
        Hud->EndReason = ECityEndReason::Ongoing;
        PC->HandleHostNetworkFailure(TEXT("Lobby drop"));
        TestFalse(TEXT("Lobby does not open HUD end screen"), Hud->bShowEndScreen);
        TestEqual(TEXT("Lobby EndReason stays Ongoing"), Harness.GameState->EndReason, ECityEndReason::Ongoing);

        // Standalone PendingConnectionFailure / ClientTravelFailure records error without opening end screen.
        PC->bInConnectionError = false;
        PC->LastLanError.Reset();
        PC->HandleNetworkFailure(Harness.World, nullptr, ENetworkFailure::PendingConnectionFailure, TEXT("Connect refused"));
        TestTrue(TEXT("PendingConnectionFailure records LastLanError"), PC->GetLastLanError().Contains(TEXT("Connect refused")));
        TestEqual(TEXT("PendingConnectionFailure keeps Lobby phase"), Harness.GameState->MatchPhase, ECityMatchPhase::Lobby);
        TestFalse(TEXT("PendingConnectionFailure keeps HUD end screen closed"), Hud->bShowEndScreen);

        PC->HandleTravelFailure(Harness.World, ETravelFailure::ClientTravelFailure, TEXT("Travel lost"));
        TestTrue(TEXT("Connection error stays flagged on travel failure"), PC->IsInConnectionError());
        TestTrue(TEXT("LastLanError updated on travel failure"), PC->GetLastLanError().Contains(TEXT("Travel lost")));
        TestFalse(TEXT("TravelFailure keeps HUD end screen closed in Lobby"), Hud->bShowEndScreen);

        PC->EndPlay(EEndPlayReason::Destroyed);
    }
    else
    {
        TestTrue(TEXT("Spawned PC and Hud"), false);
    }

    OtherWorld->DestroyWorld(false);
    return true;
}

#endif
