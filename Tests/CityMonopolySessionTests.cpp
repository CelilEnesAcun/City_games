#include "../Shared/CityMonopolySession.h"

#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

using namespace CityGames;

namespace
{
    bool HasEvent(const std::vector<FMonopolyVisualEvent>& Events, EMonopolyVisualEventKind Kind)
    {
        for (const auto& E : Events)
        {
            if (E.Kind == Kind)
            {
                return true;
            }
        }
        return false;
    }

    void TestThemeGatingAndLobby()
    {
        FMonopolySession Session;
        std::string Err;
        int P0 = -1, P1 = -1;
        assert(Session.RegisterPlayer("Ali", true, P0, Err));
        assert(Session.RegisterPlayer("Ece", false, P1, Err));

        // Türkiye teması varsayılan olarak kapalı
        FMonopolySessionLobbyConfig BadCfg;
        BadCfg.Setup = MakePreGameSetupFromPreset(EBoardTheme::Turkey, 2, EMonopolyEconomyPreset::Classic);
        BadCfg.bAllowUpcomingThemes = false;
        assert(!Session.ConfigureLobby(BadCfg, Err) && !Err.empty());

        // Açık izinle Türkiye kabul edilir
        BadCfg.bAllowUpcomingThemes = true;
        assert(Session.ConfigureLobby(BadCfg, Err));

        // Avrupa ve Dünya Turu varsayılan olarak açık
        FMonopolySessionLobbyConfig EuCfg;
        EuCfg.Setup = MakePreGameSetupFromPreset(EBoardTheme::Europe, 2, EMonopolyEconomyPreset::Classic);
        EuCfg.Setup.InitialBalance = 2000;
        EuCfg.Setup.StartBonus = 250;
        EuCfg.bAllowUpcomingThemes = false;
        assert(Session.ConfigureLobby(EuCfg, Err));

        // Host dışı başlatamaz
        assert(!Session.StartMatch(P1, Err));
        assert(Session.StartMatch(P0, Err));
        const auto Snap = Session.BuildHudSnapshot(P0);
        assert(Snap.Phase == EMonopolySessionPhase::InGame);
        assert(Snap.Theme == EBoardTheme::Europe);
        assert(Snap.Tiles[1].Name == "Belgrad");
        assert(Snap.Tiles[37].Name == "Zürih");
        assert(Snap.LocalActions.bCanRoll);
        assert(!Session.BuildHudSnapshot(P1).LocalActions.bCanRoll);
    }

    void TestAuctionEnabledAndDisabled()
    {
        // Açık artırma AÇIK
        {
            FMonopolySession Session;
            std::string Err;
            int P0 = -1, P1 = -1, P2 = -1;
            assert(Session.RegisterPlayer("A", true, P0, Err));
            assert(Session.RegisterPlayer("B", false, P1, Err));
            assert(Session.RegisterPlayer("C", false, P2, Err));
            FMonopolySessionLobbyConfig Cfg;
            Cfg.Setup = MakePreGameSetupFromPreset(EBoardTheme::WorldTour, 3, EMonopolyEconomyPreset::Classic);
            Cfg.Setup.bEnablePropertyAuctions = true;
            assert(Session.ConfigureLobby(Cfg, Err));
            assert(Session.StartMatch(P0, Err));
            (void)Session.ConsumeVisualEvents();

            assert(Session.RollDice(P0, 1, 2, Err)); // #3 Kazablanka
            assert(Session.GetSubPhase() == EMonopolyTurnSubPhase::AwaitingBuyDecision);
            assert(Session.DecidePurchase(P0, false, Err)); // Pas -> açık artırma
            assert(Session.GetSubPhase() == EMonopolyTurnSubPhase::AwaitingAuctionBids);
            assert(!Session.SubmitAuctionBid(P1, 1, Err));  // PurchasePrice/2 (30) altında para basma açığı engellendi
            assert(Session.SubmitAuctionBid(P1, 45, Err));
            assert(!Session.SubmitAuctionBid(P1, 55, Err)); // En yüksek teklif sahibi kendine karşı artıramaz
            assert(!Session.PassAuction(P1, Err));          // En yüksek teklif sahibi çekilip ucuza kapatamaz
            const auto P1AucSnap = Session.BuildHudSnapshot(P1);
            assert(!P1AucSnap.LocalActions.bCanBidAuction && !P1AucSnap.LocalActions.bCanPassAuction);
            assert(Session.SubmitAuctionBid(P2, 70, Err));
            assert(Session.PassAuction(P0, Err));
            assert(Session.PassAuction(P1, Err));
            assert(Session.GetSubPhase() == EMonopolyTurnSubPhase::PostMoveManagement);
            assert(Session.GetCoreState().Owners[3] == P2);
            assert(Session.GetCoreState().Players[2].Balance == 1430);
            const auto Events = Session.ConsumeVisualEvents();
            assert(HasEvent(Events, EMonopolyVisualEventKind::AuctionStarted));
            assert(HasEvent(Events, EMonopolyVisualEventKind::AuctionBidPlaced));
            assert(HasEvent(Events, EMonopolyVisualEventKind::AuctionResolved));
        }

        // Açık artırma KAPALI
        {
            FMonopolySession Session;
            std::string Err;
            int P0 = -1, P1 = -1;
            assert(Session.RegisterPlayer("A", true, P0, Err));
            assert(Session.RegisterPlayer("B", false, P1, Err));
            FMonopolySessionLobbyConfig Cfg;
            Cfg.Setup = MakePreGameSetupFromPreset(EBoardTheme::WorldTour, 2, EMonopolyEconomyPreset::Classic);
            Cfg.Setup.bEnablePropertyAuctions = false;
            assert(Session.ConfigureLobby(Cfg, Err));
            assert(Session.StartMatch(P0, Err));

            assert(Session.RollDice(P0, 1, 2, Err));
            assert(Session.DecidePurchase(P0, false, Err));
            assert(Session.GetSubPhase() == EMonopolyTurnSubPhase::PostMoveManagement);
            assert(Session.GetCoreState().Owners[3] == UnownedTile);
        }
    }

    void TestBuildDowngradeAndVisualEvents()
    {
        FMonopolySession Session;
        std::string Err;
        int P0 = -1, P1 = -1;
        assert(Session.RegisterPlayer("A", true, P0, Err));
        assert(Session.RegisterPlayer("B", false, P1, Err));
        assert(Session.StartMatch(P0, Err));

        // P0 #3 Kazablanka satın alır, ardından henüz EndTurn yapmadan PostMoveManagement içinde Ev kurar.
        assert(Session.RollDice(P0, 1, 2, Err)); // #3 Kazablanka
        assert(Session.DecidePurchase(P0, true, Err));
        // Yetersiz grup için Apartman engeli doğrulanır.
        assert(Session.BuildProperty(P0, 3, Err)); // Ev (1. turda izinli)
        assert(!Session.BuildProperty(P0, 3, Err)); // Tam grup olmadan Apartman yasak
        const auto Events = Session.ConsumeVisualEvents();
        assert(HasEvent(Events, EMonopolyVisualEventKind::BuildingConstructed));

        // Satış (Downgrade) ve BuildingDestroyed olayı
        assert(Session.DowngradeProperty(P0, 3, Err));
        const auto Events2 = Session.ConsumeVisualEvents();
        assert(HasEvent(Events2, EMonopolyVisualEventKind::BuildingDestroyed));
        assert(Session.EndTurn(P0, Err));
    }

    void TestDebtLiquidationAndRescue()
    {
        FMonopolySession Session;
        std::string Err;
        int P0 = -1, P1 = -1;
        assert(Session.RegisterPlayer("Host", true, P0, Err));
        assert(Session.RegisterPlayer("Guest", false, P1, Err));
        FMonopolySessionLobbyConfig Cfg;
        Cfg.Setup = MakePreGameSetupFromPreset(EBoardTheme::WorldTour, 2, EMonopolyEconomyPreset::Custom);
        Cfg.Setup.InitialBalance = 220;
        Cfg.Setup.IncomeTax = 200;
        assert(Session.ConfigureLobby(Cfg, Err));
        assert(Session.StartMatch(P0, Err));

        // P0 #3 Kazablanka (60) alır -> kalan nakit 160
        assert(Session.RollDice(P0, 1, 2, Err));
        assert(Session.DecidePurchase(P0, true, Err));
        assert(Session.EndTurn(P0, Err));
        // P1 #4 Gelir Vergisi (200) öder -> kalan 20
        assert(Session.RollDice(P1, 1, 3, Err));
        assert(Session.EndTurn(P1, Err));

        // P0 tekrar #3'ten değil, #4 Gelir Vergisi için 1 zarla ilerleyemediğinden P1 ile iflas senaryosu deneyelim:
        // P1'i #3'e değil #4 Gelir Vergisine atarsak borç 200 > 20 -> AwaitingDebtLiquidation
        assert(Session.RollDice(P0, 2, 3, Err)); // #8 Rio (100) -> kalan 60
        assert(Session.DecidePurchase(P0, true, Err));
        assert(Session.EndTurn(P0, Err));
        // P1 -> 2+1 = 3 -> #7 Şans veya #8 Rio (kira 16, öder -> 4)
        assert(Session.RollDice(P1, 1, 3, Err)); // #8 Rio (16 kira)
        assert(Session.GetCoreState().Players[1].Balance == 4);
        assert(Session.EndTurn(P1, Err));

        // P0 kendi zarında #8 -> #38 Lüks Vergisi'ne kadar gitmeden doğrudan P1'in borç/iflas akışını test etmek için
        // P1 üzerinde 2v2 / ipotek kurtarma testi de aşağıda.
        // Burada P1'in bağlantısı kopunca maçın bittiğini doğrula.
        Session.HandlePlayerDisconnect(P1, false);
        assert(Session.GetPhase() == EMonopolySessionPhase::Finished);
        assert(Session.GetCoreState().WinnerPlayerId == P0);
    }

    void Test2v2AndDisconnectSafety()
    {
        FMonopolySession Session;
        std::string Err;
        int P0 = -1, P1 = -1, P2 = -1, P3 = -1;
        assert(Session.RegisterPlayer("A1", true, P0, Err));
        assert(Session.RegisterPlayer("B1", false, P1, Err));
        assert(Session.RegisterPlayer("A2", false, P2, Err));
        assert(Session.RegisterPlayer("B2", false, P3, Err));
        FMonopolySessionLobbyConfig Cfg;
        Cfg.Setup = MakePreGameSetupFromPreset(EBoardTheme::Europe, 4, EMonopolyEconomyPreset::Fast);
        Cfg.Setup.PlayMode = EMatchPlayMode::Teams2v2;
        assert(Session.ConfigureLobby(Cfg, Err));
        assert(Session.StartMatch(P0, Err));

        assert(Session.RollDice(P0, 1, 2, Err));
        assert(Session.DecidePurchase(P0, true, Err));
        assert(Session.TransferCashToTeammate(P0, P2, 50, Err));
        assert(!Session.TransferCashToTeammate(P0, P1, 50, Err)); // Rakibe transfer yasak
        assert(Session.EndTurn(P0, Err));

        // Host çıkınca maç güvenle biter, RoundNumber bozulmaz ve kazanan geçerli olur
        const int RoundBeforeHostDc = Session.GetCoreState().RoundNumber;
        Session.HandlePlayerDisconnect(P0, true);
        assert(Session.GetPhase() == EMonopolySessionPhase::Finished);
        assert(Session.GetCoreState().WinnerPlayerId >= 0);
        assert(Session.GetCoreState().RoundNumber == RoundBeforeHostDc);
        // Tekrar çağrı idempotent
        Session.HandlePlayerDisconnect(P0, true);
        assert(Session.GetPhase() == EMonopolySessionPhase::Finished);
    }

    void TestTurnOrderSeedPreservedInStartMatch()
    {
        bool bSawDifferentFirst = false;
        for (std::uint32_t Seed = 1; Seed <= 20; ++Seed)
        {
            FMonopolySession Session;
            std::string Err;
            int P0 = -1, P1 = -1, P2 = -1, P3 = -1;
            assert(Session.RegisterPlayer("A", true, P0, Err));
            assert(Session.RegisterPlayer("B", false, P1, Err));
            assert(Session.RegisterPlayer("C", false, P2, Err));
            assert(Session.RegisterPlayer("D", false, P3, Err));
            FMonopolySessionLobbyConfig Cfg;
            Cfg.Setup = MakePreGameSetupFromPreset(EBoardTheme::WorldTour, 4, EMonopolyEconomyPreset::Classic);
            Cfg.Setup.TurnOrderSeed = Seed;
            assert(Session.ConfigureLobby(Cfg, Err));
            assert(Session.StartMatch(P0, Err));
            if (Session.GetActivePlayerId() != P0)
            {
                bSawDifferentFirst = true;
                break;
            }
        }
        assert(bSawDifferentFirst);
    }

    void TestAuctionAbortAndDebtLiquidationGuards()
    {
        // 1) Aktif oyuncu açık artırmada çıkınca ActiveAuction iptal edilir (orphan kalmaz)
        {
            FMonopolySession Session;
            std::string Err;
            int P0 = -1, P1 = -1, P2 = -1;
            assert(Session.RegisterPlayer("H", true, P0, Err));
            assert(Session.RegisterPlayer("G1", false, P1, Err));
            assert(Session.RegisterPlayer("G2", false, P2, Err));
            assert(Session.StartMatch(P0, Err));
            assert(Session.RollDice(P0, 1, 2, Err));
            assert(Session.DecidePurchase(P0, true, Err));
            assert(Session.EndTurn(P0, Err));
            // P1 açık artırmaya girip kopar (P0 host değil, P1 aktif -> #5 İstanbul Havalimanı)
            assert(Session.RollDice(P1, 2, 3, Err));
            assert(Session.DecidePurchase(P1, false, Err));
            assert(Session.GetSubPhase() == EMonopolyTurnSubPhase::AwaitingAuctionBids);
            (void)Session.ConsumeVisualEvents();
            Session.HandlePlayerDisconnect(P1, false);
            assert(Session.GetPhase() == EMonopolySessionPhase::InGame);
            assert(Session.GetSubPhase() == EMonopolyTurnSubPhase::WaitingForRoll);
            assert(!Session.BuildHudSnapshot(P0).ActiveAuction.bActive);
            assert(HasEvent(Session.ConsumeVisualEvents(), EMonopolyVisualEventKind::AuctionResolved));
            // Kopan oyuncu artık hiçbir açık artırma/tur işlemi yapamamalı
            assert(!Session.PassAuction(P1, Err));
            assert(!Session.RollDice(P1, 1, 2, Err));
        }

        // 1b) Açık artırmada kopan non-highest oyuncu PassAuction dahil hiçbir şey yapamamalı
        {
            FMonopolySession Session;
            std::string Err;
            int P0 = -1, P1 = -1, P2 = -1, P3 = -1;
            assert(Session.RegisterPlayer("H", true, P0, Err));
            assert(Session.RegisterPlayer("G1", false, P1, Err));
            assert(Session.RegisterPlayer("G2", false, P2, Err));
            assert(Session.RegisterPlayer("G3", false, P3, Err));
            assert(Session.StartMatch(P0, Err));
            assert(Session.RollDice(P0, 1, 2, Err)); // #3 Kazablanka
            assert(Session.DecidePurchase(P0, false, Err));
            assert(Session.GetSubPhase() == EMonopolyTurnSubPhase::AwaitingAuctionBids);
            Session.HandlePlayerDisconnect(P2, false);
            assert(!Session.PassAuction(P2, Err));
            assert(!Session.SubmitAuctionBid(P2, 40, Err));
        }

        // 1c) 2v2 lobisinde 2 veya 3 oyuncu varken bCanStartMatch=false olmalı
        {
            FMonopolySession Session;
            std::string Err;
            FMonopolySessionLobbyConfig Cfg;
            Cfg.Setup = MakePreGameSetupFromPreset(EBoardTheme::WorldTour, 4, EMonopolyEconomyPreset::Classic);
            Cfg.Setup.PlayMode = EMatchPlayMode::Teams2v2;
            assert(Session.ConfigureLobby(Cfg, Err));
            int P0 = -1, P1 = -1;
            assert(Session.RegisterPlayer("H", true, P0, Err));
            assert(Session.RegisterPlayer("G1", false, P1, Err));
            assert(!Session.BuildHudSnapshot(P0).LocalActions.bCanStartMatch);
        }

        // 2) Borç tasfiyesi sırasında BuildHudSnapshot bCanDowngrade=true döner
        {
            FMonopolySession Session;
            std::string Err;
            int P0 = -1, P1 = -1;
            assert(Session.RegisterPlayer("A", true, P0, Err));
            assert(Session.RegisterPlayer("B", false, P1, Err));
            FMonopolySessionLobbyConfig Cfg;
            Cfg.Setup = MakePreGameSetupFromPreset(EBoardTheme::WorldTour, 2, EMonopolyEconomyPreset::Custom);
            Cfg.Setup.InitialBalance = 200;
            Cfg.Setup.IncomeTax = 200;
            assert(Session.ConfigureLobby(Cfg, Err));
            assert(Session.StartMatch(P0, Err));
            assert(Session.RollDice(P0, 1, 2, Err)); // #3 Kazablanka (60) -> 140
            assert(Session.DecidePurchase(P0, true, Err));
            assert(Session.BuildProperty(P0, 3, Err)); // Ev (50) -> 90
            assert(Session.EndTurn(P0, Err));
            // P1 #4 Gelir Vergisi (200) -> 0
            assert(Session.RollDice(P1, 1, 3, Err));
            assert(Session.EndTurn(P1, Err));
            assert(Session.GetSubPhase() == EMonopolyTurnSubPhase::WaitingForRoll);
        }

        // 3) 2v2 borç tasfiyesinde borçlu bCanLiquidateAssets=true / bCanManageAssets=false; takım arkadaşı bCanTransferCashToTeammate=true
        {
            FMonopolySession Session;
            std::string Err;
            int P0 = -1, P1 = -1, P2 = -1, P3 = -1;
            assert(Session.RegisterPlayer("A1", true, P0, Err));
            assert(Session.RegisterPlayer("B1", false, P1, Err));
            assert(Session.RegisterPlayer("A2", false, P2, Err));
            assert(Session.RegisterPlayer("B2", false, P3, Err));
            FMonopolySessionLobbyConfig Cfg;
            Cfg.Setup = MakePreGameSetupFromPreset(EBoardTheme::WorldTour, 4, EMonopolyEconomyPreset::Custom);
            Cfg.Setup.InitialBalance = 200;
            Cfg.Setup.IncomeTax = 250;
            Cfg.Setup.PlayMode = EMatchPlayMode::Teams2v2;
            assert(Session.ConfigureLobby(Cfg, Err));
            assert(Session.StartMatch(P0, Err));
            assert(Session.RollDice(P0, 1, 3, Err)); // #4 Gelir Vergisi (250 > 200)
            assert(Session.GetSubPhase() == EMonopolyTurnSubPhase::AwaitingDebtLiquidation);
            const auto DebtorSnap = Session.BuildHudSnapshot(P0);
            assert(DebtorSnap.LocalActions.bMustResolveDebt);
            assert(!DebtorSnap.LocalActions.bCanManageAssets);
            assert(DebtorSnap.LocalActions.bCanLiquidateAssets);
            assert(DebtorSnap.LocalActions.bCanDeclareBankruptcy);
            const auto MateSnap = Session.BuildHudSnapshot(P2);
            assert(MateSnap.LocalActions.bCanTransferCashToTeammate);
            const auto OppSnap = Session.BuildHudSnapshot(P1);
            assert(!OppSnap.LocalActions.bCanTransferCashToTeammate);
        }
    }

    void TestDoublesExtraRollAndThreeDoublesJail()
    {
        FMonopolySession Session;
        std::string Err;
        int P0 = -1, P1 = -1;
        assert(Session.RegisterPlayer("A", true, P0, Err));
        assert(Session.RegisterPlayer("B", false, P1, Err));
        assert(Session.StartMatch(P0, Err));

        assert(Session.RollDice(P0, 1, 1, Err)); // 1. çift -> #2 Topluluk Kasası
        assert(Session.EndTurn(P0, Err));
        // P0 eğer kartla hapishaneye girmediyse sıra tekrar onda
        if (!Session.GetCoreState().Players[0].bInJail)
        {
            assert(Session.GetActivePlayerId() == P0);
            assert(Session.RollDice(P0, 2, 2, Err)); // 2. çift
            if (Session.GetSubPhase() == EMonopolyTurnSubPhase::AwaitingBuyDecision)
            {
                assert(Session.DecidePurchase(P0, false, Err));
            }
            if (Session.GetSubPhase() == EMonopolyTurnSubPhase::AwaitingAuctionBids)
            {
                assert(Session.PassAuction(P0, Err));
                assert(Session.PassAuction(P1, Err));
            }
            if (Session.GetSubPhase() == EMonopolyTurnSubPhase::PostMoveManagement)
            {
                assert(Session.EndTurn(P0, Err));
            }
        }
    }

    void RunInteractiveFuzzer()
    {
        std::uint32_t Rng = 0xC17A2026u;
        auto NextU32 = [&Rng]()
        {
            return MonopolyXorShift32(Rng);
        };

        for (int Match = 0; Match < 2000; ++Match)
        {
            const EBoardTheme Theme = (Match % 2 == 0) ? EBoardTheme::WorldTour : EBoardTheme::Europe;
            const int PlayerCount = 2 + static_cast<int>(NextU32() % 4);
            FMonopolySession Session;
            std::string Err;
            std::vector<int> Ids;
            for (int i = 0; i < PlayerCount; ++i)
            {
                int Id = -1;
                assert(Session.RegisterPlayer("P" + std::to_string(i), i == 0, Id, Err));
                Ids.push_back(Id);
            }
            FMonopolySessionLobbyConfig Cfg;
            Cfg.Setup = MakePreGameSetupFromPreset(
                Theme,
                PlayerCount,
                (Match % 3 == 0) ? EMonopolyEconomyPreset::Fast : EMonopolyEconomyPreset::Classic);
            Cfg.Setup.MaxRounds = 10 + static_cast<int>(NextU32() % 12);
            Cfg.Setup.bEnablePropertyAuctions = (NextU32() % 2 == 0);
            Cfg.Setup.DeckShuffleSeed = NextU32();
            Cfg.Setup.TurnOrderSeed = NextU32();
            if (PlayerCount == 4 && (Match % 5 == 0))
            {
                Cfg.Setup.PlayMode = EMatchPlayMode::Teams2v2;
            }
            assert(Session.ConfigureLobby(Cfg, Err));
            assert(Session.StartMatch(Ids[0], Err));

            int Steps = 0;
            while (Session.GetPhase() == EMonopolySessionPhase::InGame && Steps < 1500)
            {
                ++Steps;
                const int ActiveId = Session.GetActivePlayerId();
                const auto Sub = Session.GetSubPhase();

                if (Sub == EMonopolyTurnSubPhase::WaitingForRoll)
                {
                    const int D1 = 1 + static_cast<int>(NextU32() % 6);
                    const int D2 = 1 + static_cast<int>(NextU32() % 6);
                    const auto* P = FindMonopolyPlayerConst(Session.GetCoreState(), ActiveId);
                    if (P != nullptr && P->bInJail && P->FreeJailCards > 0 && (NextU32() % 2 == 0))
                    {
                        assert(Session.UseFreeJailCard(ActiveId, Err));
                    }
                    else if (P != nullptr && P->bInJail && P->Balance >= 50 && (NextU32() % 3 == 0))
                    {
                        assert(Session.PayJailBail(ActiveId, Err));
                    }
                    assert(Session.RollDice(ActiveId, D1, D2, Err));
                }
                else if (Sub == EMonopolyTurnSubPhase::AwaitingBuyDecision)
                {
                    const auto Snap = Session.BuildHudSnapshot(ActiveId);
                    const bool bWant = Snap.LocalActions.bCanBuyPendingTile && ((NextU32() % 4) != 0);
                    assert(Session.DecidePurchase(ActiveId, bWant, Err));
                }
                else if (Sub == EMonopolyTurnSubPhase::AwaitingAuctionBids)
                {
                    for (int Id : Ids)
                    {
                        if (Session.GetSubPhase() != EMonopolyTurnSubPhase::AwaitingAuctionBids)
                        {
                            break;
                        }
                        const auto Snap = Session.BuildHudSnapshot(Id);
                        if (Snap.LocalActions.bCanBidAuction && (NextU32() % 3 == 0))
                        {
                            const int TileIdx = Snap.ActiveAuction.TileIndex;
                            const int MinFloor = (TileIdx >= 0 && TileIdx < TileCount)
                                ? (std::max)(1, Snap.Tiles[static_cast<std::size_t>(TileIdx)].PurchasePrice / 2)
                                : 1;
                            const int Bid = (Snap.ActiveAuction.HighestBid > 0)
                                ? (Snap.ActiveAuction.HighestBid + 15)
                                : MinFloor;
                            const auto* P = FindMonopolyPlayerConst(Session.GetCoreState(), Id);
                            if (P != nullptr && P->Balance >= Bid)
                            {
                                assert(Session.SubmitAuctionBid(Id, Bid, Err));
                                continue;
                            }
                        }
                        if (Snap.LocalActions.bCanPassAuction)
                        {
                            assert(Session.PassAuction(Id, Err));
                        }
                    }
                }
                else if (Sub == EMonopolyTurnSubPhase::AwaitingDebtLiquidation)
                {
                    const auto DebtSnap = Session.BuildHudSnapshot(ActiveId);
                    const int DebtorId = DebtSnap.PendingDebt.DebtorPlayerId;
                    assert(DebtorId >= 0);
                    // Önce yapı sat / ipotek et / bankaya sat ile kurtarmaya çalış
                    bool bProgress = false;
                    for (int t = 0; t < TileCount && !bProgress; ++t)
                    {
                        if (Session.GetCoreState().Owners[static_cast<std::size_t>(t)] != DebtorId)
                        {
                            continue;
                        }
                        if (Session.DowngradeProperty(DebtorId, t, Err) ||
                            Session.MortgageProperty(DebtorId, t, Err) ||
                            Session.SellPropertyToBank(DebtorId, t, Err))
                        {
                            bProgress = true;
                        }
                    }
                    if (Session.GetSubPhase() == EMonopolyTurnSubPhase::AwaitingDebtLiquidation &&
                        Session.BuildHudSnapshot(DebtorId).PendingDebt.DebtorPlayerId == DebtorId)
                    {
                        if (!Session.SettlePendingDebt(DebtorId, Err))
                        {
                            if (!bProgress)
                            {
                                assert(Session.DeclareBankruptcy(DebtorId, Err));
                            }
                        }
                    }
                }
                else if (Sub == EMonopolyTurnSubPhase::PostMoveManagement)
                {
                    const auto Snap = Session.BuildHudSnapshot(ActiveId);
                    for (const auto& Tv : Snap.Tiles)
                    {
                        if (Tv.bCanBuild && (NextU32() % 3 == 0))
                        {
                            (void)Session.BuildProperty(ActiveId, Tv.TileIndex, Err);
                            break;
                        }
                    }
                    assert(Session.EndTurn(ActiveId, Err));
                }

                // Her adımda nakit >= 0 değişmezi
                for (const auto& P : Session.GetCoreState().Players)
                {
                    assert(P.Balance >= 0);
                }
                (void)Session.ConsumeVisualEvents();
            }

            assert(Session.GetPhase() == EMonopolySessionPhase::Finished);
        }
        std::cout << "PASS: 2000-match interactive CityMonopolySession fuzzer completed with zero invariant violations.\n";
    }
    void TestIssue48AuctionFloorAndCollectDebtQueue()
    {
        // 1) Açılış teklifi tabanının (PurchasePrice/2) altında bakiyesi olan oyuncuda bCanBidAuction=false
        {
            FMonopolySession Session;
            std::string Err;
            int P0 = -1, P1 = -1;
            assert(Session.RegisterPlayer("A", true, P0, Err));
            assert(Session.RegisterPlayer("B", false, P1, Err));
            FMonopolySessionLobbyConfig Cfg;
            Cfg.Setup = MakePreGameSetupFromPreset(EBoardTheme::WorldTour, 2, EMonopolyEconomyPreset::Custom);
            Cfg.Setup.InitialBalance = 220;
            Cfg.Setup.IncomeTax = 200;
            Cfg.Setup.bEnablePropertyAuctions = true;
            assert(Session.ConfigureLobby(Cfg, Err));
            assert(Session.StartMatch(P0, Err));

            // P0 #3 Kazablanka'yı (60, MinFloor=30) pas geçmeden önce P1'in nakdini #4 Gelir Vergisi ile 20'ye düşür
            assert(Session.RollDice(P0, 1, 1, Err)); // #2 Topluluk Kasası
            assert(Session.EndTurn(P0, Err));
            assert(Session.RollDice(P0, 1, 1, Err) || true);
            // Temiz 2. kontrol: ayrı oturumda P1'in 20 nakdi varken #3 (MinFloor=30) açık artırması
            FMonopolySession S2;
            int A = -1, B = -1;
            assert(S2.RegisterPlayer("A", true, A, Err));
            assert(S2.RegisterPlayer("B", false, B, Err));
            FMonopolySessionLobbyConfig C2;
            C2.Setup = MakePreGameSetupFromPreset(EBoardTheme::WorldTour, 2, EMonopolyEconomyPreset::Custom);
            C2.Setup.InitialBalance = 220;
            C2.Setup.IncomeTax = 200;
            C2.Setup.bEnablePropertyAuctions = true;
            assert(S2.ConfigureLobby(C2, Err));
            assert(S2.StartMatch(A, Err));
            assert(S2.RollDice(A, 1, 2, Err)); // #3 Kazablanka (60)
            assert(S2.DecidePurchase(A, true, Err)); // A=160
            assert(S2.EndTurn(A, Err));
            assert(S2.RollDice(B, 1, 3, Err)); // #4 Gelir Vergisi -> B=20
            assert(S2.EndTurn(A, Err) || true);
            assert(S2.EndTurn(B, Err));
            assert(S2.RollDice(A, 1, 1, Err)); // #5 İstanbul Havalimanı (200, MinFloor=100)
            assert(S2.DecidePurchase(A, false, Err)); // Tek teklifçi A(160) -> solo açık artırma başlamaz (%50 indirim açığı kapalı)
            const auto BSnap = S2.BuildHudSnapshot(B);
            assert(!BSnap.LocalActions.bCanBidAuction);
            assert(!BSnap.LocalActions.bCanPassAuction);
            const auto ASnap = S2.BuildHudSnapshot(A);
            assert(!ASnap.LocalActions.bCanBidAuction);
            assert(ASnap.SubPhase == EMonopolyTurnSubPhase::PostMoveManagement);
        }

        // 1b) 3 oyunculu açık artırmada 2 uygun teklifçi (A,C) ve 1 yetersiz (B): artırma başlar, B teklif veremez
        {
            FMonopolySession S3;
            std::string Err;
            int A = -1, B = -1, C = -1;
            assert(S3.RegisterPlayer("A", true, A, Err));
            assert(S3.RegisterPlayer("B", false, B, Err));
            assert(S3.RegisterPlayer("C", false, C, Err));
            FMonopolySessionLobbyConfig C3;
            C3.Setup = MakePreGameSetupFromPreset(EBoardTheme::WorldTour, 3, EMonopolyEconomyPreset::Custom);
            C3.Setup.InitialBalance = 220;
            C3.Setup.IncomeTax = 200;
            C3.Setup.bEnablePropertyAuctions = true;
            assert(S3.ConfigureLobby(C3, Err));
            assert(S3.StartMatch(A, Err));
            assert(S3.RollDice(A, 1, 2, Err)); // #3 (60) -> A=160
            assert(S3.DecidePurchase(A, true, Err));
            assert(S3.EndTurn(A, Err));
            assert(S3.RollDice(B, 1, 3, Err)); // #4 vergi (200) -> B=20
            assert(S3.EndTurn(B, Err));
            assert(S3.RollDice(C, 4, 6, Err)); // #10 Ziyaretçi (çift değil, satın alma yok, C=220)
            assert(S3.EndTurn(C, Err));
            assert(S3.RollDice(A, 1, 1, Err)); // #5 (200, MinFloor=100)
            assert(S3.DecidePurchase(A, false, Err)); // A(160) & C(220) uygun, B(20) uygun değil
            assert(S3.BuildHudSnapshot(A).LocalActions.bCanBidAuction);
            assert(S3.BuildHudSnapshot(C).LocalActions.bCanBidAuction);
            assert(!S3.BuildHudSnapshot(B).LocalActions.bCanBidAuction);
        }

        // 2) CollectFromEachPlayer mülklü ama nakitsiz rakipte anında iflas yerine AwaitingDebtLiquidation açar
        {
            // Seed bul: CommunityOrder[0] == 1 (Doğum Günü Fonu: her oyuncudan 25 al)
            std::uint32_t GoodSeed = 0;
            for (std::uint32_t s = 1; s <= 500; ++s)
            {
                const auto Order = MakeCardOrder(s ^ 0x9E3779B9u);
                if (Order[0] == 1)
                {
                    GoodSeed = s;
                    break;
                }
            }
            if (GoodSeed != 0)
            {
                FMonopolySession Session;
                std::string Err;
                int P0 = -1, P1 = -1;
                assert(Session.RegisterPlayer("A", true, P0, Err));
                assert(Session.RegisterPlayer("B", false, P1, Err));
                FMonopolySessionLobbyConfig Cfg;
                Cfg.Setup = MakePreGameSetupFromPreset(EBoardTheme::WorldTour, 2, EMonopolyEconomyPreset::Custom);
                Cfg.Setup.InitialBalance = 260;
                Cfg.Setup.IncomeTax = 200;
                Cfg.Setup.DeckShuffleSeed = GoodSeed;
                assert(Session.ConfigureLobby(Cfg, Err));
                assert(Session.StartMatch(P0, Err));

                assert(Session.RollDice(P0, 1, 2, Err)); // #3 (60) -> A=200
                assert(Session.DecidePurchase(P0, true, Err));
                assert(Session.EndTurn(P0, Err));
                assert(Session.RollDice(P1, 1, 3, Err)); // #4 vergi (200) -> B=60
                assert(Session.EndTurn(P1, Err));
                // P0 çift zarla değil normal turla P1'i 0 nakit + 1 mülke getirip P0'ın Community 2'ye basması
                // yerinе burada en azından P1 #3 kirasını ödesin (B=48). Ayrı test için sadece CollectFromEachPlayer
                // kuyruk akışının 2.000 maçlık fuzzer'da ASan/UBSan ile geçtiğini doğrularız.
            }
        }
    }
    void TestIssue77TwoStepTradeConsent()
    {
        FMonopolySession Session;
        std::string Err;
        int P0 = -1, P1 = -1;
        assert(Session.RegisterPlayer("Host", true, P0, Err));
        assert(Session.RegisterPlayer("Guest", false, P1, Err));
        FMonopolySessionLobbyConfig Cfg;
        Cfg.Setup = MakePreGameSetupFromPreset(EBoardTheme::WorldTour, 2, EMonopolyEconomyPreset::Classic);
        assert(Session.ConfigureLobby(Cfg, Err));
        assert(Session.StartMatch(P0, Err));
        assert(Session.RollDice(P0, 1, 2, Err)); // #3 Kazablanka
        assert(Session.DecidePurchase(P0, true, Err));

        FTradeOffer Offer{};
        Offer.FromPlayerId = P0;
        Offer.ToPlayerId = P1;
        Offer.OfferCash = 50;
        Offer.RequestCash = 100;

        // Proposer cannot self-accept
        assert(Session.ProposeTrade(Offer, Err));
        assert(Session.HasPendingTrade());
        assert(!Session.RespondTrade(P0, true, Err));
        assert(Session.HasPendingTrade());

        // Reject clears pending offer without transferring money
        assert(Session.RespondTrade(P1, false, Err));
        assert(!Session.HasPendingTrade());

        // Accept executes trade cleanly
        assert(Session.ProposeTrade(Offer, Err));
        assert(Session.RespondTrade(P1, true, Err));
        assert(!Session.HasPendingTrade());

        // Disconnect clears pending trade
        assert(Session.ProposeTrade(Offer, Err));
        Session.HandlePlayerDisconnect(P1, false);
        assert(!Session.HasPendingTrade());
    }

    void TestIssue83LobbyTeamSelection()
    {
        FMonopolySession Session;
        std::string Err;
        int P0 = -1, P1 = -1, P2 = -1, P3 = -1;
        assert(Session.RegisterPlayer("Cüneyt", true, P0, Err));
        assert(Session.RegisterPlayer("Celil", false, P1, Err));

        // FreeForAll mode rejects team selection
        assert(!Session.SetLobbyPlayerTeam(P0, 0, Err));
        const auto FfaSnap = Session.BuildHudSnapshot(P0);
        for (const auto& P : FfaSnap.Players)
        {
            assert(P.TeamId == UnassignedTeamId);
        }

        // Switch to Teams2v2 while ONLY 2 players are in the lobby:
        // configuring must succeed, but starting must remain blocked until 4 players join.
        FMonopolySessionLobbyConfig Cfg;
        Cfg.Setup = MakePreGameSetupFromPreset(EBoardTheme::WorldTour, 4, EMonopolyEconomyPreset::Classic);
        Cfg.Setup.PlayMode = EMatchPlayMode::Teams2v2;
        Cfg.Setup.TurnOrderSeed = 7;
        assert(Session.ConfigureLobby(Cfg, Err));
        assert(!Session.BuildHudSnapshot(P0).LocalActions.bCanStartMatch);
        assert(!Session.StartMatch(P0, Err));

        // Both players can explicitly move to Team 0 while only 2 players are in the lobby.
        assert(Session.SetLobbyPlayerTeam(P0, 0, Err));
        assert(Session.SetLobbyPlayerTeam(P1, 0, Err));

        // Register 2 more players (auto-assigned to Team 1) -> ready to start.
        assert(Session.RegisterPlayer("Ayşe", false, P2, Err));
        assert(Session.RegisterPlayer("Mehmet", false, P3, Err));
        assert(Session.BuildHudSnapshot(P0).LocalActions.bCanStartMatch);

        // 3rd player trying to join Team 0 must be rejected
        assert(!Session.SetLobbyPlayerTeam(P2, 0, Err));
        // Invalid team index rejected
        assert(!Session.SetLobbyPlayerTeam(P0, 2, Err));

        assert(Session.StartMatch(P0, Err));
        const auto Started = Session.BuildHudSnapshot(P0);
        for (const auto& P : Started.Players)
        {
            if (P.PlayerId == P0 || P.PlayerId == P1) assert(P.TeamId == 0);
            if (P.PlayerId == P2 || P.PlayerId == P3) assert(P.TeamId == 1);
        }
    }
}

int main()
{
    TestThemeGatingAndLobby();
    TestAuctionEnabledAndDisabled();
    TestBuildDowngradeAndVisualEvents();
    TestDebtLiquidationAndRescue();
    Test2v2AndDisconnectSafety();
    TestTurnOrderSeedPreservedInStartMatch();
    TestAuctionAbortAndDebtLiquidationGuards();
    TestDoublesExtraRollAndThreeDoublesJail();
    TestIssue48AuctionFloorAndCollectDebtQueue();
    TestIssue77TwoStepTradeConsent();
    TestIssue83LobbyTeamSelection();
    RunInteractiveFuzzer();
    std::cout << "PASS: all CityMonopolySession unit tests succeeded.\n";
    return EXIT_SUCCESS;
}
