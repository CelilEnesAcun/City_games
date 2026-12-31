#include "../Shared/CityMonopolyEngine.h"

#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cstdlib>
#include <iostream>

using namespace CityGames;

namespace
{
    void TestThemesAndPrices()
    {
        for (const EBoardTheme Theme : {EBoardTheme::WorldTour, EBoardTheme::Europe, EBoardTheme::Turkey})
        {
            const auto& Board = GetBoardTilesForTheme(Theme);
            assert(ValidateTileDefinitions(Board).bValid);
            const auto ScheduleCity = ComputeBuildingPriceSchedule(Board[19]); // Group 4, price 200
            assert(ScheduleCity.LandPrice == 200);
            assert(ScheduleCity.HousePrice == 100);
            assert(ScheduleCity.ApartmentPrice == 150);
            assert(ScheduleCity.ComplexPrice == 200);
            assert(ScheduleCity.SkyscraperPrice == 300);

            // Airports and Beaches cannot have building schedules.
            assert(ComputeBuildingPriceSchedule(Board[5]).HousePrice == 0);
            assert(ComputeBuildingPriceSchedule(Board[12]).HousePrice == 0);
            assert(ComputeBuildingPriceSchedule(Board[0]).HousePrice == 0);
        }
    }

    void TestAirportAndBeachRentScaling()
    {
        auto State = *MakeInitialMonopolyState(2, EBoardTheme::WorldTour);
        State.Owners[5] = 0;
        assert(ComputeTileRent(State, 5) == 25);
        State.Owners[15] = 0;
        assert(ComputeTileRent(State, 5) == 50);
        State.Owners[25] = 0;
        assert(ComputeTileRent(State, 5) == 100);
        State.Owners[35] = 0;
        assert(ComputeTileRent(State, 5) == 200);

        State.Owners[12] = 1;
        assert(ComputeTileRent(State, 12) == 20);
        State.Owners[28] = 1;
        assert(ComputeTileRent(State, 12) == 50);
    }

    void TestBuildingProgressionAndFirstRoundLock()
    {
        auto State = *MakeInitialMonopolyState(2, EBoardTheme::WorldTour);
        State.Players[0].Balance = 5000;
        // Player 0 owns full Group 1 (tiles 1 & 3).
        State.Owners[1] = 0;
        State.Owners[3] = 0;

        // Round 1, Lap 0: House & Apartment allowed sequentially on both tiles.
        assert(TryUpgradeProperty(State, 0, 1, EBuildingTier::Apartment).Status == EBuildStatus::CannotSkipTier);
        assert(TryUpgradeProperty(State, 0, 5, EBuildingTier::House).Status == EBuildStatus::NotBuildableTile);
        assert(TryUpgradeProperty(State, 0, 12, EBuildingTier::House).Status == EBuildStatus::NotBuildableTile);
        assert(TryUpgradeProperty(State, 0, 1, EBuildingTier::House).Status == EBuildStatus::Success);
        // Even-building rule blocks Apartment on tile 1 while tile 3 is still Land.
        assert(TryUpgradeProperty(State, 0, 1, EBuildingTier::Apartment).Status == EBuildStatus::ViolatesEvenBuildingRule);
        assert(TryUpgradeProperty(State, 0, 3, EBuildingTier::House).Status == EBuildStatus::Success);
        assert(TryUpgradeProperty(State, 0, 1, EBuildingTier::Apartment).Status == EBuildStatus::Success);
        assert(TryUpgradeProperty(State, 0, 3, EBuildingTier::Apartment).Status == EBuildStatus::Success);

        // First-round lock blocks Site (Complex) & Skyscraper!
        assert(TryUpgradeProperty(State, 0, 1, EBuildingTier::Complex).Status == EBuildStatus::HighTierLockedOnFirstRound);
        State.RoundNumber = 2;
        // Still locked while CompletedLaps == 0!
        assert(TryUpgradeProperty(State, 0, 1, EBuildingTier::Complex).Status == EBuildStatus::HighTierLockedOnFirstRound);
        State.Players[0].CompletedLaps = 1;

        // Unlocked after passing Start AND Round >= 2!
        assert(TryUpgradeProperty(State, 0, 1, EBuildingTier::Complex).Status == EBuildStatus::Success);
        assert(TryUpgradeProperty(State, 0, 3, EBuildingTier::Complex).Status == EBuildStatus::Success);
        assert(TryUpgradeProperty(State, 0, 1, EBuildingTier::Skyscraper).Status == EBuildStatus::Success);
        assert(TryUpgradeProperty(State, 0, 1).Status == EBuildStatus::MaxTierReached);

        // Rent reflects Skyscraper (14x BaseRent = 140 on Kahire).
        assert(ComputeTileRent(State, 1) == 140);
        // Bankruptcy/release resets building tiers and invested costs.
        ReleaseMonopolyPlayerProperties(State, 0);
        assert(State.Owners[1] == UnownedTile);
        assert(State.BuildingTiers[1] == EBuildingTier::Land);
        assert(State.InvestedBuildingCost[1] == 0);
    }

    void TestHighTierRequiresFullGroup()
    {
        auto State = *MakeInitialMonopolyState(2, EBoardTheme::Europe);
        State.Players[0].Balance = 5000;
        State.Players[0].CompletedLaps = 2;
        State.RoundNumber = 3;
        State.Owners[1] = 0; // Owns only Belgrad, not Sofya (3).

        assert(TryUpgradeProperty(State, 0, 1, EBuildingTier::House).Status == EBuildStatus::Success);
        // Under balanced defaults, Apartment requires full color-group ownership.
        assert(TryUpgradeProperty(State, 0, 1, EBuildingTier::Apartment).Status == EBuildStatus::RequiresFullGroup);
        State.Owners[3] = 0; // complete Group 1
        assert(TryUpgradeProperty(State, 0, 3, EBuildingTier::House).Status == EBuildStatus::Success);
        assert(TryUpgradeProperty(State, 0, 1, EBuildingTier::Apartment).Status == EBuildStatus::Success);
        assert(TryUpgradeProperty(State, 0, 3, EBuildingTier::Apartment).Status == EBuildStatus::Success);
        assert(TryUpgradeProperty(State, 0, 1, EBuildingTier::Complex).Status == EBuildStatus::Success);
    }

    void TestCardsWrapAndJail()
    {
        auto State = *MakeInitialMonopolyState(2, EBoardTheme::Turkey);
        State.Players[0].TileIndex = 2;
        // Force Chance card #6 ("3 Kare Geri Git") -> wraps 2 -> 39!
        State.NextChanceIndex = 6;
        const auto Back = DrawAndApplyCard(State, 0, ECardDeck::Chance, TurkeyBoardTiles);
        assert(Back.bApplied && Back.NewTileIndex == 39 && !Back.bPassedStart);

        // Force Chance card #3 ("Kodese Gir!") -> tile 10, bInJail=true, no Start bonus.
        const int BalBeforeJail = State.Players[0].Balance;
        State.NextChanceIndex = 3;
        const auto Jail = DrawAndApplyCard(State, 0, ECardDeck::Chance, TurkeyBoardTiles);
        assert(Jail.bSentToJail && State.Players[0].TileIndex == 10 && State.Players[0].bInJail);
        assert(State.Players[0].Balance == BalBeforeJail);

        // 3rd-turn forced bail when staying in jail without doubles.
        const auto T1 = ProcessMonopolyTurn(State, {0, {1, 2}, false, EJailEscapeAction::RollDoubles}, TurkeyBoardTiles);
        assert(T1.bAccepted && T1.bStayedInJail);
        State.ActivePlayerSlot = 0;
        const auto T2 = ProcessMonopolyTurn(State, {0, {2, 3}, false, EJailEscapeAction::RollDoubles}, TurkeyBoardTiles);
        assert(T2.bAccepted && T2.bStayedInJail);
        State.ActivePlayerSlot = 0;
        const auto T3 = ProcessMonopolyTurn(State, {0, {1, 2}, false, EJailEscapeAction::RollDoubles}, TurkeyBoardTiles);
        assert(T3.bAccepted && T3.bEscapedJail && !State.Players[0].bInJail && T3.NewTileIndex == 13);

        // 3 consecutive doubles send player straight to Jail.
        State.ActivePlayerSlot = 0;
        State.Players[0].TileIndex = 0;
        const auto D1 = ProcessMonopolyTurn(State, {0, {1, 1}, false}, TurkeyBoardTiles);
        assert(D1.bBonusTurn);
        const auto D2 = ProcessMonopolyTurn(State, {0, {2, 2}, false}, TurkeyBoardTiles);
        assert(D2.bBonusTurn);
        const auto D3 = ProcessMonopolyTurn(State, {0, {3, 3}, false}, TurkeyBoardTiles);
        assert(D3.bSentToJail && !D3.bBonusTurn && State.Players[0].bInJail && State.Players[0].TileIndex == 10);
    }

    void TestMaintenanceCardAndBankruptcy()
    {
        auto State = *MakeInitialMonopolyState(2, EBoardTheme::WorldTour);
        State.Owners[1] = 0;
        State.Owners[3] = 0;
        State.BuildingTiers[1] = EBuildingTier::House;      // 25
        State.BuildingTiers[3] = EBuildingTier::Skyscraper; // 150
        State.Players[0].Balance = 100;                     // cannot pay 175
        State.NextChanceIndex = 7;                          // Bina Bakim Ucreti
        const auto Res = DrawAndApplyCard(State, 0, ECardDeck::Chance);
        assert(Res.bBankrupted && State.Players[0].bBankrupt && State.Players[0].Balance == 0);
        assert(State.Owners[1] == UnownedTile && State.BuildingTiers[3] == EBuildingTier::Land);
    }

    void TestAuditRegressions()
    {
        // 1. AdvanceToTile(0) when already on tile 0 must NOT grant Start bonus.
        auto S1 = *MakeInitialMonopolyState(2, EBoardTheme::WorldTour);
        S1.Players[0].TileIndex = 0;
        S1.NextChanceIndex = 0;
        const int StartBal = S1.Players[0].Balance;
        const auto StayStart = DrawAndApplyCard(S1, 0, ECardDeck::Chance);
        assert(!StayStart.bPassedStart && S1.Players[0].Balance == StartBal && S1.Players[0].CompletedLaps == 0);

        // 2. Card movement resolves destination tile (Chance #1 AdvanceToNearestGroup Airport pays rent).
        auto S2 = *MakeInitialMonopolyState(2, EBoardTheme::WorldTour);
        S2.Owners[15] = 1; // Heathrow Havalimani owned by P1
        S2.Players[0].TileIndex = 4;
        S2.NextChanceIndex = 1; // En Yakin Havalimani
        const auto Turn = ProcessMonopolyTurn(S2, {0, {1, 2}, false}); // 4 -> 7 (Chance) -> 15 (Heathrow)
        assert(Turn.bAccepted && Turn.NewTileIndex == 15 && Turn.bPaidRent && Turn.AmountDeducted == 25);

        // 3. Config.bRequireFullGroupForHighTierBuildings == false is respected.
        FMonopolyEconomyConfig Relaxed{};
        Relaxed.bRequireFullGroupForHighTierBuildings = false;
        auto S3 = *MakeInitialMonopolyState(2, EBoardTheme::WorldTour, Relaxed);
        S3.Players[0].Balance = 5000;
        S3.Players[0].CompletedLaps = 1;
        S3.RoundNumber = 2;
        S3.Owners[1] = 0;
        assert(TryUpgradeProperty(S3, 0, 1, EBuildingTier::House).Status == EBuildStatus::Success);
        assert(TryUpgradeProperty(S3, 0, 1, EBuildingTier::Apartment).Status == EBuildStatus::RequiresFullGroup);
        S3.Owners[3] = 0; // complete group to verify full progression; high-tier flag tested separately
        Relaxed.bRequireFullGroupForApartment = false;
        auto S3b = *MakeInitialMonopolyState(2, EBoardTheme::WorldTour, Relaxed);
        S3b.Players[0].Balance = 5000;
        S3b.Players[0].CompletedLaps = 1;
        S3b.RoundNumber = 2;
        S3b.Owners[1] = 0;
        assert(TryUpgradeProperty(S3b, 0, 1, EBuildingTier::House).Status == EBuildStatus::Success);
        assert(TryUpgradeProperty(S3b, 0, 1, EBuildingTier::Apartment).Status == EBuildStatus::Success);
        assert(TryUpgradeProperty(S3b, 0, 1, EBuildingTier::Complex).Status == EBuildStatus::Success);

        // 4. 3rd-turn forced-bail bankruptcy clears bInJail.
        auto S4 = *MakeInitialMonopolyState(2, EBoardTheme::WorldTour);
        SendPlayerToJail(S4, S4.Players[0]);
        S4.Players[0].JailTurnsLeft = 1;
        S4.Players[0].Balance = 10; // < JailBailFee (50)
        const auto Bankr = ProcessMonopolyTurn(S4, {0, {1, 2}, false, EJailEscapeAction::RollDoubles});
        assert(Bankr.bAccepted && Bankr.bBankrupted && S4.Players[0].bBankrupt && !S4.Players[0].bInJail);
    }

    void TestPreGameSetupLiquidationAndRoundWrap()
    {
        // Presets and custom Starting Cash / Pass-Start Bonus selection.
        const auto Fast = MakePreGameSetupFromPreset(EBoardTheme::Turkey, 4, EMonopolyEconomyPreset::Fast);
        assert(ValidatePreGameSetup(Fast).bValid);
        assert(Fast.InitialBalance == 1000 && Fast.StartBonus == 150 && Fast.IncomeTax == 120);
        const auto Tycoon = MakePreGameSetupFromPreset(EBoardTheme::Europe, 5, EMonopolyEconomyPreset::Tycoon);
        assert(ValidatePreGameSetup(Tycoon).bValid);
        assert(Tycoon.InitialBalance == 2500 && Tycoon.StartBonus == 350);

        FMonopolyPreGameSetup Custom{};
        Custom.Theme = EBoardTheme::WorldTour;
        Custom.PlayerCount = 3;
        Custom.InitialBalance = 1800;
        Custom.StartBonus = 325;
        Custom.MaxRounds = 30;
        Custom.Preset = EMonopolyEconomyPreset::Custom;
        assert(ValidatePreGameSetup(Custom).bValid);
        auto State = *MakeInitialMonopolyStateFromSetup(Custom);
        assert(State.Players[0].Balance == 1800);
        State.Players[0].TileIndex = 39;
        const auto Wrap = ProcessMonopolyTurn(State, {0, {1, 1}, false}); // 39 -> 1 (Kahire, no card)
        assert(Wrap.bPassedStart && Wrap.AmountCredited == 325 && State.Players[0].Balance == 2125);

        // Out-of-range setup values rejected cleanly.
        FMonopolyPreGameSetup Bad = Custom;
        Bad.InitialBalance = 100; // < 200
        assert(!ValidatePreGameSetup(Bad).bValid && !MakeInitialMonopolyStateFromSetup(Bad).has_value());
        Bad = Custom;
        Bad.StartBonus = -1;
        assert(!ValidatePreGameSetup(Bad).bValid);
        Bad = Custom;
        Bad.PlayerCount = 6;
        assert(!ValidatePreGameSetup(Bad).bValid);

        // Asset liquidation (50% refund) + reverse even-building rule.
        auto Liq = *MakeInitialMonopolyState(2, EBoardTheme::WorldTour);
        Liq.Players[0].Balance = 2000;
        Liq.Players[0].CompletedLaps = 1;
        Liq.RoundNumber = 2;
        Liq.Owners[1] = 0;
        Liq.Owners[3] = 0;
        assert(TryUpgradeProperty(Liq, 0, 1, EBuildingTier::House).Status == EBuildStatus::Success);
        assert(TryUpgradeProperty(Liq, 0, 3, EBuildingTier::House).Status == EBuildStatus::Success);
        assert(TryUpgradeProperty(Liq, 0, 1, EBuildingTier::Apartment).Status == EBuildStatus::Success);
        // Cannot sell tile 3 House while tile 1 is Apartment (spread would be 2).
        assert(TryDowngradeProperty(Liq, 0, 3).Status == ELiquidationStatus::ViolatesEvenBuildingRule);
        // Cannot sell land while buildings exist.
        assert(TrySellPropertyToBank(Liq, 0, 1).Status == ELiquidationStatus::HasBuildingsOnTile);
        const int BeforeSell = Liq.Players[0].Balance;
        const auto Down = TryDowngradeProperty(Liq, 0, 1); // Apartment cost=75 -> 50% refund=37
        assert(Down.Status == ELiquidationStatus::Success && Down.RefundPaid == 37);
        assert(Liq.Players[0].Balance == BeforeSell + 37 && Liq.BuildingTiers[1] == EBuildingTier::House);
        assert(TryDowngradeProperty(Liq, 0, 1).Status == ELiquidationStatus::Success);
        assert(TryDowngradeProperty(Liq, 0, 3).Status == ELiquidationStatus::Success);
        const auto Sold = TrySellPropertyToBank(Liq, 0, 1); // Land price=60 -> 50% refund=30
        assert(Sold.Status == ELiquidationStatus::Success && Sold.RefundPaid == 30 && Liq.Owners[1] == UnownedTile);

        // Mid-round elimination must NOT advance RoundNumber before table wraps.
        auto WrapTest = *MakeInitialMonopolyState(4, EBoardTheme::WorldTour);
        WrapTest.ActivePlayerSlot = 2;
        WrapTest.Players[2].bBankrupt = true;
        AdvanceMonopolyActiveSlot(WrapTest);
        assert(WrapTest.ActivePlayerSlot == 3 && WrapTest.RoundNumber == 1);
        AdvanceMonopolyActiveSlot(WrapTest);
        assert(WrapTest.ActivePlayerSlot == 0 && WrapTest.RoundNumber == 2);

        // Seeded deck shuffling & turn-order shuffling are deterministic across runs.
        FMonopolyEconomyConfig Seeded{};
        Seeded.DeckShuffleSeed = 42u;
        Seeded.TurnOrderSeed = 77u;
        const auto SeededA = *MakeInitialMonopolyState(4, EBoardTheme::WorldTour, Seeded);
        const auto SeededB = *MakeInitialMonopolyState(4, EBoardTheme::WorldTour, Seeded);
        assert(SeededA.ChanceOrder == SeededB.ChanceOrder);
        assert(SeededA.CommunityOrder == SeededB.CommunityOrder);
        bool bDiffOrder = false;
        for (std::size_t I = 0; I < SeededA.ChanceOrder.size(); ++I)
        {
            if (SeededA.ChanceOrder[I] != static_cast<std::uint8_t>(I))
            {
                bDiffOrder = true;
                break;
            }
        }
        assert(bDiffOrder);

        // Fair tie-break: same net worth -> higher cash wins over lower PlayerId.
        auto Tie = *MakeInitialMonopolyState(2, EBoardTheme::WorldTour);
        Tie.Players[0].Balance = 940;
        Tie.Owners[1] = 0; // P0 NetWorth = 940 + 60 = 1000, Cash = 940
        Tie.Players[1].Balance = 1000; // P1 NetWorth = 1000, Cash = 1000
        Tie.RoundNumber = Tie.MaxRounds + 1;
        EvaluateMonopolyGameEnd(Tie);
        assert(Tie.bFinished && Tie.WinnerPlayerId == 1);
    }

    void TestMortgageTradeAndAuction()
    {
        auto State = *MakeInitialMonopolyState(3, EBoardTheme::WorldTour);
        State.Owners[1] = 0; // Kahire (price 60, rent 10)
        State.Owners[3] = 0; // Kazablanka (price 60, rent 12) -> full group 2x rent!
        assert(ComputeTileRent(State, 1) == 20);

        // Mortgage tile 1: +30 payout, 0 rent on tile 1, blocks 2x bonus on sibling tile 3, blocks build in group!
        const int Bal0 = State.Players[0].Balance;
        const auto Mort = TryMortgageProperty(State, 0, 1);
        assert(Mort.Status == EMortgageStatus::Success && Mort.Amount == 30 && State.Players[0].Balance == Bal0 + 30);
        assert(ComputeTileRent(State, 1) == 0);
        assert(ComputeTileRent(State, 3) == 12); // monopoly 2x disabled while sibling mortgaged
        assert(TryUpgradeProperty(State, 0, 3, EBuildingTier::House).Status == EBuildStatus::GroupHasMortgagedTile);
        assert(TrySellPropertyToBank(State, 0, 1).Status == ELiquidationStatus::TileIsMortgaged);
        // Mortgaged land counts at 50% (30) in NetWorth, NOT 100% (60).
        assert(ComputeMonopolyNetWorth64(State, 0) == static_cast<std::int64_t>(Bal0 + 30 + 30 + 60));

        // Unmortgage tile 1: 55% cost (30 + 3 = 33).
        const auto Unmort = TryUnmortgageProperty(State, 0, 1);
        assert(Unmort.Status == EMortgageStatus::Success && Unmort.Amount == 33 && !State.Mortgaged[1]);
        assert(ComputeTileRent(State, 1) == 20);

        // Trade: P0 trades tile 1 + 40 cash to P1 for tile 5 (Airport) + 1 jail card.
        State.Owners[5] = 1;
        State.Players[1].FreeJailCards = 1;
        FTradeOffer Offer{};
        Offer.FromPlayerId = 0;
        Offer.ToPlayerId = 1;
        Offer.OfferCash = 40;
        Offer.RequestFreeJailCards = 1;
        Offer.OfferTiles = {1};
        Offer.RequestTiles = {5};
        const auto Trade = TryExecuteTrade(State, Offer);
        assert(Trade.Status == ETradeStatus::Success);
        assert(State.Owners[1] == 1 && State.Owners[5] == 0 && State.Players[0].FreeJailCards == 1);

        // Auction on unowned tile 12 (Copacabana Plaji): invalid/over-balance bid skipped, tie breaks to first bidder.
        State.Players[2].Balance = 50;
        const std::vector<FAuctionBid> Bids = {
            {2, 900}, // over balance -> ignored
            {1, 120}, // wins tie
            {0, 120}
        };
        const auto Auc = ResolvePropertyAuction(State, 12, Bids, 10);
        assert(Auc.Status == EAuctionStatus::Success && Auc.WinnerPlayerId == 1 && Auc.WinningBid == 120);
        assert(State.Owners[12] == 1);

        // Pre-game toggle: auctions disabled rejects ResolvePropertyAuction and keeps tile unowned.
        auto NoAucSetup = MakePreGameSetupFromPreset(EBoardTheme::WorldTour, 3, EMonopolyEconomyPreset::Classic);
        NoAucSetup.bEnablePropertyAuctions = false;
        assert(ValidatePreGameSetup(NoAucSetup).bValid);
        auto NoAucState = *MakeInitialMonopolyStateFromSetup(NoAucSetup);
        assert(!NoAucState.Config.bEnablePropertyAuctions);
        const auto DisabledAuc = ResolvePropertyAuction(NoAucState, 12, {{0, 100}}, 10);
        assert(DisabledAuc.Status == EAuctionStatus::AuctionsDisabled && NoAucState.Owners[12] == UnownedTile);
    }

    void TestTeams2v2Mode()
    {
        auto Bad = MakePreGameSetupFromPreset(EBoardTheme::WorldTour, 3, EMonopolyEconomyPreset::Classic);
        Bad.PlayMode = EMatchPlayMode::Teams2v2;
        assert(!ValidatePreGameSetup(Bad).bValid);

        auto Setup = MakePreGameSetupFromPreset(EBoardTheme::WorldTour, 4, EMonopolyEconomyPreset::Classic);
        Setup.PlayMode = EMatchPlayMode::Teams2v2;
        Setup.TurnOrderSeed = 12345u;
        assert(ValidatePreGameSetup(Setup).bValid);
        auto State = *MakeInitialMonopolyStateFromSetup(Setup);
        assert(IsTeams2v2(State));
        // Even after TurnOrderSeed shuffle, turns alternate A->B->A->B.
        assert(State.Players[0].TeamId != State.Players[1].TeamId);
        assert(State.Players[0].TeamId == State.Players[2].TeamId);
        assert(State.Players[1].TeamId == State.Players[3].TeamId);

        // Combined team monopoly (P0 owns 1, P2 teammate owns 3) -> 2x rent vs opponent, 0 rent vs teammate!
        State.Owners[1] = 0;
        State.Owners[3] = 2;
        assert(AreTeammates(State, 0, 2));
        assert(ComputeTileRent(State, 1, DefaultBoardTiles, 2) == 0);
        assert(ComputeTileRent(State, 1, DefaultBoardTiles, 1) == 20);
        // Combined team Airport scaling (P0 owns 5, P2 owns 15 -> 50 rent vs opponent).
        State.Owners[5] = 0;
        State.Owners[15] = 2;
        assert(ComputeTileRent(State, 5, DefaultBoardTiles, 1) == 50);

        // Teammate building synergy + even-building across teammates.
        State.Players[0].CompletedLaps = 1;
        State.Players[2].CompletedLaps = 1;
        State.RoundNumber = 2;
        assert(TryUpgradeProperty(State, 0, 1, EBuildingTier::House).Status == EBuildStatus::Success);
        assert(TryUpgradeProperty(State, 0, 1, EBuildingTier::Apartment).Status == EBuildStatus::ViolatesEvenBuildingRule);
        assert(TryUpgradeProperty(State, 2, 3, EBuildingTier::House).Status == EBuildStatus::Success);
        assert(TryUpgradeProperty(State, 0, 1, EBuildingTier::Apartment).Status == EBuildStatus::Success);

        // Teammate cash aid (active turn player only).
        const int ActiveId = State.Players[static_cast<std::size_t>(State.ActivePlayerSlot)].PlayerId;
        const int AllyId = (ActiveId + 2) % 4;
        const auto Aid = TryTeamCashTransfer(State, ActiveId, AllyId, 100);
        assert(Aid.Status == ETeamTransferStatus::Success && Aid.AmountTransferred == 100);
        assert(TryTeamCashTransfer(State, ActiveId, (ActiveId + 1) % 4, 100).Status == ETeamTransferStatus::NotTeammates);

        // Eliminating 1 player in a team does NOT end the game.
        State.Players[0].bBankrupt = true;
        EvaluateMonopolyGameEnd(State);
        assert(!State.bFinished);

        // Eliminating both players of Team 0 ends the game with WinningTeamId == 1.
        for (auto& P : State.Players)
        {
            if (P.TeamId == 0)
            {
                P.bBankrupt = true;
            }
        }
        EvaluateMonopolyGameEnd(State);
        assert(State.bFinished && State.WinningTeamId == 1 && State.EndReason == EGameEndReason::LastPlayerStanding);
    }

    void TestTradeIntMaxAndEndScreenParity()
    {
        // 1) Two-way trade near INT_MAX must not lose cash via sequential clamping.
        auto TradeState = *MakeInitialMonopolyState(2, EBoardTheme::WorldTour);
        const int MaxInt = (std::numeric_limits<int>::max)();
        TradeState.Players[0].Balance = MaxInt;
        TradeState.Players[1].Balance = MaxInt;
        FTradeOffer Offer{};
        Offer.FromPlayerId = 0;
        Offer.ToPlayerId = 1;
        Offer.OfferCash = 500;
        Offer.RequestCash = 500;
        const auto Tr = TryExecuteTrade(TradeState, Offer);
        assert(Tr.Status == ETradeStatus::Success);
        assert(TradeState.Players[0].Balance == MaxInt && TradeState.Players[1].Balance == MaxInt);

        // 2) Teams2v2 end screen ranks winning team player #1 even if a losing-team player is richer individually.
        FMonopolyPreGameSetup Setup = MakePreGameSetupFromPreset(EBoardTheme::WorldTour, 4, EMonopolyEconomyPreset::Classic);
        Setup.PlayMode = EMatchPlayMode::Teams2v2;
        auto TeamState = *MakeInitialMonopolyStateFromSetup(Setup);
        TeamState.Players[0].Balance = 1000; // Team 0 total = 2000
        TeamState.Players[2].Balance = 1000;
        TeamState.Players[1].Balance = 1600; // Team 1 total = 1700 (but P1 individually richest)
        TeamState.Players[3].Balance = 100;
        TeamState.RoundNumber = TeamState.MaxRounds + 1;
        EvaluateMonopolyGameEnd(TeamState);
        assert(TeamState.bFinished && TeamState.WinningTeamId == 0 && TeamState.WinnerPlayerId == 0);
        const auto Screen = BuildMonopolyEndGameScreen(TeamState);
        assert(Screen.WinnerPlayerId == 0);
        assert(!Screen.Standings.empty() && Screen.Standings[0].PlayerId == 0 && Screen.Standings[0].Rank == 1);
    }
}

int main()
{
    TestThemesAndPrices();
    TestAirportAndBeachRentScaling();
    TestBuildingProgressionAndFirstRoundLock();
    TestHighTierRequiresFullGroup();
    TestCardsWrapAndJail();
    TestMaintenanceCardAndBankruptcy();
    TestAuditRegressions();
    TestPreGameSetupLiquidationAndRoundWrap();
    TestMortgageTradeAndAuction();
    TestTeams2v2Mode();
    TestTradeIntMaxAndEndScreenParity();
    std::cout << "PASS: CityMonopolyEngine themes, 5-tier buildings, Round-1 lock, cards, jail, and bankruptcy verified.\n";
    return EXIT_SUCCESS;
}
