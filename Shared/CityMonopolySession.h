#pragma once

#include "CityMonopolyEngine.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace CityGames
{
    enum class EMonopolySessionPhase : std::uint8_t
    {
        Lobby,
        InGame,
        Finished
    };

    enum class EMonopolyTurnSubPhase : std::uint8_t
    {
        None,
        WaitingForRoll,
        AwaitingBuyDecision,
        AwaitingAuctionBids,
        AwaitingDebtLiquidation,
        PostMoveManagement
    };

    enum class EMonopolyVisualEventKind : std::uint8_t
    {
        MatchStarted,
        PawnMoved,
        PassedStart,
        PropertyPurchased,
        RentPaid,
        TaxPaid,
        CardDrawn,
        BuildingConstructed,
        BuildingDestroyed,
        PropertyMortgaged,
        PropertyUnmortgaged,
        PropertySoldToBank,
        AuctionStarted,
        AuctionBidPlaced,
        AuctionResolved,
        TradeExecuted,
        TeamCashTransferred,
        PlayerJailed,
        PlayerReleasedFromJail,
        PlayerBankrupted,
        PlayerDisconnected,
        MatchFinished
    };

    struct FMonopolyVisualEvent
    {
        std::uint64_t Seq = 0;
        EMonopolyVisualEventKind Kind = EMonopolyVisualEventKind::MatchStarted;
        int PrimaryPlayerId = -1;
        int SecondaryPlayerId = -1;
        int TileIndex = -1;
        int Amount = 0;
        EBuildingTier NewTier = EBuildingTier::Land;
        ECardDeck CardDeck = ECardDeck::Chance;
        int CardId = -1;
        std::string MessageTr;
    };

    struct FMonopolyPendingDebt
    {
        bool bActive = false;
        int DebtorPlayerId = -1;
        int CreditorPlayerId = -1; // -1 = Banka veya çoklu alıcı (RecipientPlayerIds)
        int AmountOwed = 0;
        std::string ReasonTr;
        std::vector<int> RecipientPlayerIds;
        int PerRecipientAmount = 0;
    };

    struct FMonopolyActiveAuction
    {
        bool bActive = false;
        int TileIndex = -1;
        int HighestBidderId = -1;
        int HighestBid = 0;
        std::vector<int> EligibleBidderIds;
        std::vector<int> PassedBidderIds;
    };

    struct FMonopolySessionLobbyConfig
    {
        FMonopolyPreGameSetup Setup{};
        // İlk oynanabilir sürümde yalnızca Dünya Turu ve Avrupa açıktır.
        // Türkiye güncellemesi açılana kadar varsayılan olarak false kalır.
        bool bAllowUpcomingThemes = false;
    };

    struct FMonopolyLobbyPlayer
    {
        int PlayerId = -1;
        std::string DisplayName;
        bool bIsHost = false;
        int PreferredTeamId = UnassignedTeamId;
    };

    struct FMonopolyTileHudView
    {
        int TileIndex = 0;
        std::string_view Name;
        ETileKind Kind = ETileKind::Start;
        int GroupId = 0;
        int PurchasePrice = 0;
        int BaseRent = 0;
        int CurrentRent = 0;
        int OwnerPlayerId = UnownedTile;
        EBuildingTier Tier = EBuildingTier::Land;
        bool bMortgaged = false;
        bool bCanBuild = false;
        int NextUpgradeCost = 0;
        bool bCanDowngrade = false;
    };

    struct FMonopolyPlayerHudView
    {
        int PlayerId = -1;
        std::string DisplayName;
        int TeamId = UnassignedTeamId;
        int TileIndex = 0;
        int Balance = 0;
        int OwnedPropertyCount = 0;
        std::int64_t NetWorth64 = 0;
        bool bIsHost = false;
        bool bInJail = false;
        int JailTurnsLeft = 0;
        int FreeJailCards = 0;
        bool bBankrupt = false;
        bool bDisconnected = false;
        bool bIsActiveTurn = false;
    };

    struct FMonopolyLocalActionFlags
    {
        bool bCanStartMatch = false;
        bool bCanRoll = false;
        bool bCanPayJailBail = false;
        bool bCanUseFreeJailCard = false;
        bool bCanBuyPendingTile = false;
        bool bCanPassPendingTile = false;
        bool bCanBidAuction = false;
        bool bCanPassAuction = false;
        bool bCanManageAssets = false;
        bool bCanLiquidateAssets = false;
        bool bCanTransferCashToTeammate = false;
        bool bCanEndTurn = false;
        bool bMustResolveDebt = false;
        bool bCanDeclareBankruptcy = false;
    };

    struct FMonopolyHudSnapshot
    {
        EMonopolySessionPhase Phase = EMonopolySessionPhase::Lobby;
        EMonopolyTurnSubPhase SubPhase = EMonopolyTurnSubPhase::None;
        EBoardTheme Theme = EBoardTheme::WorldTour;
        EMatchPlayMode PlayMode = EMatchPlayMode::FreeForAll;
        int ActivePlayerId = -1;
        int CompletedTurns = 0;
        int RoundNumber = 1;
        int MaxRounds = 40;
        int LastDie1 = 0;
        int LastDie2 = 0;
        int PendingBuyTileIndex = -1;
        int PendingBuyPrice = 0;
        FMonopolyPendingDebt PendingDebt{};
        bool bHasPendingTrade = false;
        FTradeOffer PendingTradeOffer{};
        FMonopolyActiveAuction ActiveAuction{};
        bool bAuctionsEnabled = true;
        std::string LastBannerTr;
        int WinnerPlayerId = -1;
        int WinningTeamId = UnassignedTeamId;
        EGameEndReason EndReason = EGameEndReason::Ongoing;
        std::array<FMonopolyTileHudView, TileCount> Tiles{};
        std::vector<FMonopolyPlayerHudView> Players;
        FMonopolyLocalActionFlags LocalActions{};
    };

    class FMonopolySession
    {
    public:
        FMonopolySession()
        {
            CoreState.Owners.fill(UnownedTile);
            CoreState.BuildingTiers.fill(EBuildingTier::Land);
            CoreState.InvestedBuildingCost.fill(0);
            CoreState.Mortgaged.fill(false);
            LastBannerTr = "Lobi hazır. Oyuncular bekleniyor.";
        }

        [[nodiscard]] EMonopolySessionPhase GetPhase() const noexcept { return Phase; }
        [[nodiscard]] EMonopolyTurnSubPhase GetSubPhase() const noexcept { return SubPhase; }
        [[nodiscard]] const FMonopolyGameState& GetCoreState() const noexcept { return CoreState; }
        [[nodiscard]] const FMonopolySessionLobbyConfig& GetLobbyConfig() const noexcept { return LobbyConfig; }
        [[nodiscard]] int GetActivePlayerId() const noexcept
        {
            if (Phase != EMonopolySessionPhase::InGame ||
                CoreState.ActivePlayerSlot < 0 ||
                static_cast<std::size_t>(CoreState.ActivePlayerSlot) >= CoreState.Players.size())
            {
                return -1;
            }
            return CoreState.Players[static_cast<std::size_t>(CoreState.ActivePlayerSlot)].PlayerId;
        }

        [[nodiscard]] bool ConfigureLobby(const FMonopolySessionLobbyConfig& Config, std::string& OutError)
        {
            OutError.clear();
            if (Phase != EMonopolySessionPhase::Lobby)
            {
                OutError = "Ayarlar yalnızca lobi aşamasında değiştirilebilir.";
                return false;
            }
            if (!Config.bAllowUpcomingThemes && !IsThemePlayableInCurrentRelease(Config.Setup.Theme))
            {
                OutError = "Seçilen tema bu sürümde henüz aktif değil (Dünya Turu veya Avrupa seçin).";
                return false;
            }
            FMonopolyPreGameSetup Check = Config.Setup;
            // Lobi ayarları oyuncu sayısı tamamlanmadan (1..5 oyuncu) da düzenlenebilmelidir;
            // kesin oyuncu sayısı doğrulaması StartMatch() ve bCanStartMatch içinde yapılır.
            Check.PlayerCount = (Config.Setup.PlayMode == EMatchPlayMode::Teams2v2) ? 4 : 2;
            const auto Valid = ValidatePreGameSetup(Check);
            if (!Valid.bValid)
            {
                OutError = std::string(Valid.ErrorReason);
                return false;
            }
            LobbyConfig = Config;
            if (LobbyConfig.Setup.PlayMode != EMatchPlayMode::Teams2v2)
            {
                for (auto& Lp : LobbyPlayers)
                {
                    Lp.PreferredTeamId = UnassignedTeamId;
                }
            }
            else
            {
                int Team0Count = 0;
                int Team1Count = 0;
                for (const auto& Lp : LobbyPlayers)
                {
                    if (Lp.PreferredTeamId == 0) ++Team0Count;
                    else if (Lp.PreferredTeamId == 1) ++Team1Count;
                }
                for (auto& Lp : LobbyPlayers)
                {
                    if (Lp.PreferredTeamId != 0 && Lp.PreferredTeamId != 1)
                    {
                        if (Team0Count <= Team1Count && Team0Count < 2)
                        {
                            Lp.PreferredTeamId = 0;
                            ++Team0Count;
                        }
                        else if (Team1Count < 2)
                        {
                            Lp.PreferredTeamId = 1;
                            ++Team1Count;
                        }
                        else
                        {
                            Lp.PreferredTeamId = UnassignedTeamId;
                        }
                    }
                }
            }
            LastBannerTr = "Lobi ayarları güncellendi: " + std::string(GetBoardThemeName(Config.Setup.Theme));
            return true;
        }

        [[nodiscard]] bool SetLobbyPlayerTeam(int PlayerId, int TeamId, std::string& OutError)
        {
            OutError.clear();
            if (Phase != EMonopolySessionPhase::Lobby)
            {
                OutError = "Takım seçimi yalnızca lobi aşamasında yapılabilir.";
                return false;
            }
            if (LobbyConfig.Setup.PlayMode != EMatchPlayMode::Teams2v2)
            {
                OutError = "Takım seçimi yalnızca 2v2 modunda aktiftir.";
                return false;
            }
            if (TeamId != 0 && TeamId != 1)
            {
                OutError = "Geçersiz takım numarası (Takım 1 veya Takım 2 seçin).";
                return false;
            }
            auto It = std::find_if(
                LobbyPlayers.begin(),
                LobbyPlayers.end(),
                [PlayerId](const FMonopolyLobbyPlayer& P) { return P.PlayerId == PlayerId; });
            if (It == LobbyPlayers.end())
            {
                OutError = "Oyuncu lobide bulunamadı.";
                return false;
            }
            int SameTeamOthers = 0;
            for (const auto& P : LobbyPlayers)
            {
                if (P.PlayerId != PlayerId && P.PreferredTeamId == TeamId)
                {
                    ++SameTeamOthers;
                }
            }
            if (SameTeamOthers >= 2)
            {
                OutError = "Bu takımda zaten 2 oyuncu var.";
                return false;
            }
            It->PreferredTeamId = TeamId;
            LastBannerTr = It->DisplayName + " → Takım " + std::to_string(TeamId + 1);
            return true;
        }

        [[nodiscard]] bool RegisterPlayer(
            std::string DisplayName,
            bool bIsHost,
            int& OutPlayerId,
            std::string& OutError)
        {
            OutPlayerId = -1;
            OutError.clear();
            if (Phase != EMonopolySessionPhase::Lobby)
            {
                OutError = "Maç başladıktan sonra lobiye katılınamaz.";
                return false;
            }
            if (static_cast<int>(LobbyPlayers.size()) >= MaxPlayers)
            {
                OutError = "Lobi dolu (en fazla 5 oyuncu).";
                return false;
            }
            if (bIsHost)
            {
                for (const auto& P : LobbyPlayers)
                {
                    if (P.bIsHost)
                    {
                        OutError = "Lobide zaten bir kurucu (host) var.";
                        return false;
                    }
                }
            }
            const int AssignedId = NextPlayerId++;
            if (!HasNonWhitespace(DisplayName))
            {
                DisplayName = "Oyuncu " + std::to_string(AssignedId + 1);
            }
            int DefaultTeam = UnassignedTeamId;
            if (LobbyConfig.Setup.PlayMode == EMatchPlayMode::Teams2v2)
            {
                int Team0Count = 0;
                int Team1Count = 0;
                for (const auto& P : LobbyPlayers)
                {
                    if (P.PreferredTeamId == 0) ++Team0Count;
                    else if (P.PreferredTeamId == 1) ++Team1Count;
                }
                if (Team0Count <= Team1Count && Team0Count < 2) DefaultTeam = 0;
                else if (Team1Count < 2) DefaultTeam = 1;
            }
            LobbyPlayers.push_back(FMonopolyLobbyPlayer{AssignedId, std::move(DisplayName), bIsHost, DefaultTeam});
            OutPlayerId = AssignedId;
            LastBannerTr = LobbyPlayers.back().DisplayName + " lobiye katıldı.";
            return true;
        }

        bool UnregisterPlayer(int PlayerId)
        {
            if (Phase != EMonopolySessionPhase::Lobby)
            {
                return false;
            }
            const auto It = std::find_if(
                LobbyPlayers.begin(),
                LobbyPlayers.end(),
                [PlayerId](const FMonopolyLobbyPlayer& P) { return P.PlayerId == PlayerId; });
            if (It == LobbyPlayers.end())
            {
                return false;
            }
            const bool bWasHost = It->bIsHost;
            LobbyPlayers.erase(It);
            if (bWasHost && !LobbyPlayers.empty())
            {
                LobbyPlayers.front().bIsHost = true;
            }
            return true;
        }

        [[nodiscard]] bool StartMatch(int RequestingPlayerId, std::string& OutError)
        {
            OutError.clear();
            if (Phase != EMonopolySessionPhase::Lobby)
            {
                OutError = "Maç zaten başladı veya sona erdi.";
                return false;
            }
            if (!IsLobbyHost(RequestingPlayerId))
            {
                OutError = "Maçı yalnızca kurucu (host) başlatabilir.";
                return false;
            }
            if (!LobbyConfig.bAllowUpcomingThemes && !IsThemePlayableInCurrentRelease(LobbyConfig.Setup.Theme))
            {
                OutError = "Seçilen tema bu sürümde henüz aktif değil.";
                return false;
            }
            FMonopolyPreGameSetup FinalSetup = LobbyConfig.Setup;
            FinalSetup.PlayerCount = static_cast<int>(LobbyPlayers.size());
            const auto Valid = ValidatePreGameSetup(FinalSetup);
            if (!Valid.bValid)
            {
                OutError = std::string(Valid.ErrorReason);
                return false;
            }
            auto Initial = MakeInitialMonopolyStateFromSetup(FinalSetup);
            if (!Initial.has_value())
            {
                OutError = "Başlangıç durumu oluşturulamadı.";
                return false;
            }

            CoreState = std::move(*Initial);
            // Lobi oyuncu adlarını ve kimliklerini TurnOrderSeed karıştırmasını koruyarak eşle.
            const std::size_t Count = (std::min)(CoreState.Players.size(), LobbyPlayers.size());
            bool bHasBalancedPreferredTeams = IsTeams2v2(CoreState) && (LobbyPlayers.size() == 4);
            if (bHasBalancedPreferredTeams)
            {
                int Team0Count = 0;
                int Team1Count = 0;
                for (const auto& Lp : LobbyPlayers)
                {
                    if (Lp.PreferredTeamId == 0) ++Team0Count;
                    else if (Lp.PreferredTeamId == 1) ++Team1Count;
                }
                bHasBalancedPreferredTeams = (Team0Count == 2 && Team1Count == 2);
            }
            for (std::size_t i = 0; i < Count; ++i)
            {
                const int OriginalIdx = CoreState.Players[i].PlayerId;
                const std::size_t LobbySlot = (OriginalIdx >= 0 && static_cast<std::size_t>(OriginalIdx) < LobbyPlayers.size())
                    ? static_cast<std::size_t>(OriginalIdx)
                    : i;
                CoreState.Players[i].PlayerId = LobbyPlayers[LobbySlot].PlayerId;
                CoreState.Players[i].Name = LobbyPlayers[LobbySlot].DisplayName;
                if (IsTeams2v2(CoreState))
                {
                    CoreState.Players[i].TeamId = bHasBalancedPreferredTeams
                        ? LobbyPlayers[LobbySlot].PreferredTeamId
                        : static_cast<int>(i % 2);
                }
            }
            HostPlayerId = RequestingPlayerId;
            Phase = EMonopolySessionPhase::InGame;
            SubPhase = EMonopolyTurnSubPhase::WaitingForRoll;
            LastDie1 = 0;
            LastDie2 = 0;
            PendingBuyTileIndex = -1;
            PendingDebt = FMonopolyPendingDebt{};
            PendingDebtQueue.clear();
            ActiveAuction = FMonopolyActiveAuction{};
            bEarnedExtraRoll = false;
            bPendingForcedBailMove = false;
            PendingRollCardChainDepth = 0;
            VisualEvents.clear();
            NextEventSeq = 1;
            LastBannerTr = std::string(GetBoardThemeName(CoreState.Theme)) + " maçı başladı.";
            EmitEvent(EMonopolyVisualEventKind::MatchStarted, GetActivePlayerId(), -1, -1, 0, EBuildingTier::Land, LastBannerTr);
            return true;
        }

        [[nodiscard]] bool PayJailBail(int PlayerId, std::string& OutError)
        {
            OutError.clear();
            if (!ValidateActiveWaitingForRoll(PlayerId, OutError))
            {
                return false;
            }
            FMonopolyPlayer* Player = FindMonopolyPlayerMutable(CoreState, PlayerId);
            if (Player == nullptr || !Player->bInJail)
            {
                OutError = "Oyuncu hapishanede değil.";
                return false;
            }
            if (Player->Balance < CoreState.Config.JailBailFee)
            {
                OutError = "Kefalet için yeterli nakit yok.";
                return false;
            }
            Player->Balance -= CoreState.Config.JailBailFee;
            Player->bInJail = false;
            Player->JailTurnsLeft = 0;
            LastBannerTr = Player->Name + " kefalet ödeyerek hapishaneden çıktı.";
            EmitEvent(EMonopolyVisualEventKind::PlayerReleasedFromJail, PlayerId, -1, MonopolyJailTileIndex, CoreState.Config.JailBailFee, EBuildingTier::Land, LastBannerTr);
            return true;
        }

        [[nodiscard]] bool UseFreeJailCard(int PlayerId, std::string& OutError)
        {
            OutError.clear();
            if (!ValidateActiveWaitingForRoll(PlayerId, OutError))
            {
                return false;
            }
            FMonopolyPlayer* Player = FindMonopolyPlayerMutable(CoreState, PlayerId);
            if (Player == nullptr || !Player->bInJail)
            {
                OutError = "Oyuncu hapishanede değil.";
                return false;
            }
            if (Player->FreeJailCards <= 0)
            {
                OutError = "Ücretsiz çıkış kartı yok.";
                return false;
            }
            --Player->FreeJailCards;
            Player->bInJail = false;
            Player->JailTurnsLeft = 0;
            LastBannerTr = Player->Name + " ücretsiz çıkış kartı kullandı.";
            EmitEvent(EMonopolyVisualEventKind::PlayerReleasedFromJail, PlayerId, -1, MonopolyJailTileIndex, 0, EBuildingTier::Land, LastBannerTr);
            return true;
        }

        [[nodiscard]] bool RollDice(int PlayerId, int Die1, int Die2, std::string& OutError)
        {
            OutError.clear();
            if (!ValidateActiveWaitingForRoll(PlayerId, OutError))
            {
                return false;
            }
            const FDiceRoll Roll{Die1, Die2};
            if (!IsValidDiceRoll(Roll))
            {
                OutError = "Geçersiz zar değerleri.";
                return false;
            }
            FMonopolyPlayer* Player = FindMonopolyPlayerMutable(CoreState, PlayerId);
            if (Player == nullptr)
            {
                OutError = "Aktif oyuncu bulunamadı.";
                return false;
            }

            LastDie1 = Die1;
            LastDie2 = Die2;
            const bool bIsDouble = (Die1 == Die2);
            bEarnedExtraRoll = false;
            bPendingForcedBailMove = false;
            PendingRollCardChainDepth = 0;

            if (Player->bInJail)
            {
                if (bIsDouble)
                {
                    Player->bInJail = false;
                    Player->JailTurnsLeft = 0;
                    Player->ConsecutiveDoubles = 0;
                    LastBannerTr = Player->Name + " çift zarla hapishaneden çıktı.";
                    EmitEvent(EMonopolyVisualEventKind::PlayerReleasedFromJail, PlayerId, -1, MonopolyJailTileIndex, 0, EBuildingTier::Land, LastBannerTr);
                }
                else
                {
                    if (Player->JailTurnsLeft > 1)
                    {
                        --Player->JailTurnsLeft;
                        SubPhase = EMonopolyTurnSubPhase::PostMoveManagement;
                        LastBannerTr = Player->Name + " hapishanede kaldı.";
                        return true;
                    }
                    // 3. tur zorunlu kefalet: nakit yetmezse tasfiye ekranı açılır (zar hareketi korunur).
                    Player->bInJail = false;
                    Player->JailTurnsLeft = 0;
                    if (Player->Balance < CoreState.Config.JailBailFee)
                    {
                        bPendingForcedBailMove = true;
                        OpenDebt(PlayerId, -1, CoreState.Config.JailBailFee, "Zorunlu hapishane kefaleti");
                        return true;
                    }
                    Player->Balance -= CoreState.Config.JailBailFee;
                    EmitEvent(EMonopolyVisualEventKind::PlayerReleasedFromJail, PlayerId, -1, MonopolyJailTileIndex, CoreState.Config.JailBailFee, EBuildingTier::Land, Player->Name + " 3. tur kefaletle çıktı.");
                }
            }
            else if (bIsDouble)
            {
                ++Player->ConsecutiveDoubles;
                if (Player->ConsecutiveDoubles >= CoreState.Config.MaxConsecutiveDoubles)
                {
                    SendPlayerToJail(CoreState, *Player);
                    SubPhase = EMonopolyTurnSubPhase::PostMoveManagement;
                    LastBannerTr = Player->Name + " üst üste çift zar attığı için hapishaneye gönderildi.";
                    EmitEvent(EMonopolyVisualEventKind::PlayerJailed, PlayerId, -1, MonopolyJailTileIndex, 0, EBuildingTier::Land, LastBannerTr);
                    return true;
                }
                bEarnedExtraRoll = true;
            }
            else
            {
                Player->ConsecutiveDoubles = 0;
            }

            const auto Move = AdvanceTileIndex(Player->TileIndex, Roll);
            if (!Move.has_value())
            {
                OutError = "Tahta hareketi hesaplanamadı.";
                return false;
            }
            Player->TileIndex = Move->NewIndex;
            EmitEvent(EMonopolyVisualEventKind::PawnMoved, PlayerId, -1, Move->NewIndex, Die1 + Die2, EBuildingTier::Land, Player->Name + " ilerledi.");

            if (Move->bPassedStart)
            {
                ++Player->CompletedLaps;
                Player->Balance = SafeAddInt(Player->Balance, CoreState.Config.StartBonus);
                EmitEvent(EMonopolyVisualEventKind::PassedStart, PlayerId, -1, 0, CoreState.Config.StartBonus, EBuildingTier::Land, Player->Name + " Başlangıç geçti.");
            }

            ResolveLandingTile(PlayerId, /*bFromCard=*/false);
            return true;
        }

        [[nodiscard]] bool DecidePurchase(int PlayerId, bool bWantsToBuy, std::string& OutError)
        {
            OutError.clear();
            if (Phase != EMonopolySessionPhase::InGame || SubPhase != EMonopolyTurnSubPhase::AwaitingBuyDecision)
            {
                OutError = "Şu anda satın alma kararı beklenmiyor.";
                return false;
            }
            if (PlayerId != GetActivePlayerId())
            {
                OutError = "Satın alma kararı yalnızca aktif oyuncuya aittir.";
                return false;
            }
            const auto& Board = GetBoardTilesForTheme(CoreState.Theme);
            const int TileIdx = PendingBuyTileIndex;
            if (TileIdx < 0 || TileIdx >= TileCount)
            {
                OutError = "Bekleyen mülk geçersiz.";
                return false;
            }
            FMonopolyPlayer* Player = FindMonopolyPlayerMutable(CoreState, PlayerId);
            if (Player == nullptr)
            {
                OutError = "Oyuncu bulunamadı.";
                return false;
            }
            const auto& Tile = Board[static_cast<std::size_t>(TileIdx)];

            if (bWantsToBuy)
            {
                if (Player->Balance < Tile.PurchasePrice)
                {
                    OutError = "Satın alma için yeterli nakit yok.";
                    return false;
                }
                Player->Balance -= Tile.PurchasePrice;
                CoreState.Owners[static_cast<std::size_t>(TileIdx)] = PlayerId;
                PendingBuyTileIndex = -1;
                SubPhase = EMonopolyTurnSubPhase::PostMoveManagement;
                LastBannerTr = Player->Name + ", " + std::string(Tile.Name) + " mülkünü satın aldı.";
                EmitEvent(EMonopolyVisualEventKind::PropertyPurchased, PlayerId, -1, TileIdx, Tile.PurchasePrice, EBuildingTier::Land, LastBannerTr);
                return true;
            }

            PendingBuyTileIndex = -1;
            if (CoreState.Config.bEnablePropertyAuctions && StartAuction(TileIdx))
            {
                return true;
            }
            SubPhase = EMonopolyTurnSubPhase::PostMoveManagement;
            LastBannerTr = Player->Name + ", " + std::string(Tile.Name) + " mülkünü pas geçti.";
            return true;
        }

        [[nodiscard]] bool SubmitAuctionBid(int BidderId, int Amount, std::string& OutError)
        {
            OutError.clear();
            if (Phase != EMonopolySessionPhase::InGame || SubPhase != EMonopolyTurnSubPhase::AwaitingAuctionBids || !ActiveAuction.bActive)
            {
                OutError = "Aktif açık artırma yok.";
                return false;
            }
            if (!IsAuctionEligible(BidderId))
            {
                OutError = "Bu oyuncu açık artırmaya katılamaz.";
                return false;
            }
            if (HasAuctionPassed(BidderId))
            {
                OutError = "Bu oyuncu açık artırmadan çekildi.";
                return false;
            }
            if (BidderId == ActiveAuction.HighestBidderId)
            {
                OutError = "En yüksek teklif zaten bu oyuncuya ait.";
                return false;
            }
            const int RequiredMin = GetAuctionMinimumBid();
            if (Amount < RequiredMin || Amount <= 0)
            {
                OutError = "Teklif mevcut en yüksek tekliften büyük ve asgari başlangıç bedelinde olmalıdır.";
                return false;
            }
            const FMonopolyPlayer* Bidder = FindMonopolyPlayerConst(CoreState, BidderId);
            if (Bidder == nullptr || Bidder->bBankrupt || Bidder->bDisconnected || Bidder->Balance < Amount)
            {
                OutError = "Teklif için yeterli nakit yok.";
                return false;
            }

            ActiveAuction.HighestBidderId = BidderId;
            ActiveAuction.HighestBid = Amount;
            LastBannerTr = Bidder->Name + " açık artırmada " + std::to_string(Amount) + " teklif verdi.";
            EmitEvent(EMonopolyVisualEventKind::AuctionBidPlaced, BidderId, -1, ActiveAuction.TileIndex, Amount, EBuildingTier::Land, LastBannerTr);
            CheckAuctionResolution();
            return true;
        }

        [[nodiscard]] bool PassAuction(int BidderId, std::string& OutError)
        {
            OutError.clear();
            if (Phase != EMonopolySessionPhase::InGame || SubPhase != EMonopolyTurnSubPhase::AwaitingAuctionBids || !ActiveAuction.bActive)
            {
                OutError = "Aktif açık artırma yok.";
                return false;
            }
            if (!IsAuctionEligible(BidderId))
            {
                OutError = "Bu oyuncu açık artırmada değil.";
                return false;
            }
            if (BidderId == ActiveAuction.HighestBidderId)
            {
                OutError = "En yüksek teklifin sahibi açık artırmadan çekilemez.";
                return false;
            }
            if (HasAuctionPassed(BidderId))
            {
                OutError = "Bu oyuncu açık artırmadan zaten çekildi.";
                return false;
            }
            const FMonopolyPlayer* Bidder = FindMonopolyPlayerConst(CoreState, BidderId);
            if (Bidder == nullptr || Bidder->bBankrupt || Bidder->bDisconnected)
            {
                OutError = "Kopmuş veya iflas etmiş oyuncu açık artırma işlemi yapamaz.";
                return false;
            }
            ActiveAuction.PassedBidderIds.push_back(BidderId);
            CheckAuctionResolution();
            return true;
        }

        [[nodiscard]] bool BuildProperty(int PlayerId, int TileIndex, std::string& OutError)
        {
            OutError.clear();
            if (Phase != EMonopolySessionPhase::InGame || SubPhase != EMonopolyTurnSubPhase::PostMoveManagement)
            {
                OutError = "Bina yalnızca tur sonu yönetim aşamasında kurulabilir.";
                return false;
            }
            if (PlayerId != GetActivePlayerId())
            {
                OutError = "Yalnızca aktif oyuncu bina kurabilir.";
                return false;
            }
            const auto& Board = GetBoardTilesForTheme(CoreState.Theme);
            if (TileIndex < 0 || TileIndex >= TileCount)
            {
                OutError = "Geçersiz kare.";
                return false;
            }
            const auto CurTier = CoreState.BuildingTiers[static_cast<std::size_t>(TileIndex)];
            if (CurTier == EBuildingTier::Skyscraper)
            {
                OutError = "Bu karede zaten Gökdelen var.";
                return false;
            }
            const auto NextTier = static_cast<EBuildingTier>(static_cast<std::uint8_t>(CurTier) + 1);
            const auto Res = TryUpgradeProperty(CoreState, PlayerId, TileIndex, NextTier, Board);
            if (Res.Status != EBuildStatus::Success)
            {
                OutError = BuildStatusToTr(Res.Status);
                return false;
            }
            LastBannerTr = std::string(Board[static_cast<std::size_t>(TileIndex)].Name) + " → " + std::string(GetBuildingTierNameTr(Res.NewTier));
            EmitEvent(EMonopolyVisualEventKind::BuildingConstructed, PlayerId, -1, TileIndex, Res.CostPaid, Res.NewTier, LastBannerTr);
            return true;
        }

        [[nodiscard]] bool DowngradeProperty(int PlayerId, int TileIndex, std::string& OutError)
        {
            OutError.clear();
            if (!CanLiquidateAsset(PlayerId, OutError))
            {
                return false;
            }
            const auto& Board = GetBoardTilesForTheme(CoreState.Theme);
            const auto Res = TryDowngradeProperty(CoreState, PlayerId, TileIndex, Board);
            if (Res.Status != ELiquidationStatus::Success)
            {
                OutError = "Yapı satışı kuralı sağlanamadı.";
                return false;
            }
            LastBannerTr = std::string(Board[static_cast<std::size_t>(TileIndex)].Name) + " kademe düşürüldü (+" + std::to_string(Res.RefundPaid) + ").";
            EmitEvent(EMonopolyVisualEventKind::BuildingDestroyed, PlayerId, -1, TileIndex, Res.RefundPaid, Res.NewTier, LastBannerTr);
            TryAutoSettleDebt();
            return true;
        }

        [[nodiscard]] bool SellPropertyToBank(int PlayerId, int TileIndex, std::string& OutError)
        {
            OutError.clear();
            if (!CanLiquidateAsset(PlayerId, OutError))
            {
                return false;
            }
            const auto& Board = GetBoardTilesForTheme(CoreState.Theme);
            const auto Res = TrySellPropertyToBank(CoreState, PlayerId, TileIndex, Board);
            if (Res.Status != ELiquidationStatus::Success)
            {
                OutError = "Mülk bankaya satılamadı.";
                return false;
            }
            LastBannerTr = std::string(Board[static_cast<std::size_t>(TileIndex)].Name) + " bankaya satıldı (+" + std::to_string(Res.RefundPaid) + ").";
            EmitEvent(EMonopolyVisualEventKind::PropertySoldToBank, PlayerId, -1, TileIndex, Res.RefundPaid, EBuildingTier::Land, LastBannerTr);
            TryAutoSettleDebt();
            return true;
        }

        [[nodiscard]] bool MortgageProperty(int PlayerId, int TileIndex, std::string& OutError)
        {
            OutError.clear();
            if (!CanLiquidateAsset(PlayerId, OutError))
            {
                return false;
            }
            const auto& Board = GetBoardTilesForTheme(CoreState.Theme);
            const auto Res = TryMortgageProperty(CoreState, PlayerId, TileIndex, Board);
            if (Res.Status != EMortgageStatus::Success)
            {
                OutError = "Mülk ipotek edilemedi.";
                return false;
            }
            LastBannerTr = std::string(Board[static_cast<std::size_t>(TileIndex)].Name) + " ipotek edildi (+" + std::to_string(Res.Amount) + ").";
            EmitEvent(EMonopolyVisualEventKind::PropertyMortgaged, PlayerId, -1, TileIndex, Res.Amount, EBuildingTier::Land, LastBannerTr);
            TryAutoSettleDebt();
            return true;
        }

        [[nodiscard]] bool UnmortgageProperty(int PlayerId, int TileIndex, std::string& OutError)
        {
            OutError.clear();
            if (Phase != EMonopolySessionPhase::InGame || SubPhase != EMonopolyTurnSubPhase::PostMoveManagement)
            {
                OutError = "İpotek yalnızca yönetim aşamasında kaldırılabilir.";
                return false;
            }
            if (PlayerId != GetActivePlayerId())
            {
                OutError = "Yalnızca aktif oyuncu işlem yapabilir.";
                return false;
            }
            const auto& Board = GetBoardTilesForTheme(CoreState.Theme);
            const auto Res = TryUnmortgageProperty(CoreState, PlayerId, TileIndex, Board);
            if (Res.Status != EMortgageStatus::Success)
            {
                OutError = "İpotek kaldırılamadı.";
                return false;
            }
            LastBannerTr = std::string(Board[static_cast<std::size_t>(TileIndex)].Name) + " ipoteği kaldırıldı (-" + std::to_string(Res.Amount) + ").";
            EmitEvent(EMonopolyVisualEventKind::PropertyUnmortgaged, PlayerId, -1, TileIndex, Res.Amount, EBuildingTier::Land, LastBannerTr);
            return true;
        }

        // Two-step server-authoritative trade consent (Issue #77 / #74 #2).
        // ProposeTrade stores the offer without transferring assets until ToPlayerId calls RespondTrade(true).
        [[nodiscard]] bool ProposeTrade(const FTradeOffer& Offer, std::string& OutError)
        {
            OutError.clear();
            if (Phase != EMonopolySessionPhase::InGame || SubPhase != EMonopolyTurnSubPhase::PostMoveManagement)
            {
                OutError = "Takas yalnızca yönetim aşamasında teklif edilebilir.";
                return false;
            }
            if (bHasPendingTrade)
            {
                OutError = "Zaten bekleyen bir takas teklifi var.";
                return false;
            }
            if (Offer.FromPlayerId != GetActivePlayerId())
            {
                OutError = "Takas teklifini aktif oyuncu başlatmalıdır.";
                return false;
            }
            if (Offer.ToPlayerId < 0 || Offer.ToPlayerId == Offer.FromPlayerId)
            {
                OutError = "Geçersiz takas hedefi.";
                return false;
            }
            const FMonopolyPlayer* Target = FindMonopolyPlayerConst(CoreState, Offer.ToPlayerId);
            if (Target == nullptr || Target->bBankrupt || Target->bDisconnected)
            {
                OutError = "Takas hedefi oyunda değil.";
                return false;
            }
            if (Offer.OfferCash < 0 || Offer.RequestCash < 0 ||
                Offer.OfferFreeJailCards < 0 || Offer.RequestFreeJailCards < 0)
            {
                OutError = "Takas tutarları negatif olamaz.";
                return false;
            }
            PendingTradeOffer = Offer;
            bHasPendingTrade = true;
            LastBannerTr = "Takas teklifi gönderildi; karşı oyuncunun onayı bekleniyor.";
            return true;
        }

        [[nodiscard]] bool RespondTrade(int RespondingPlayerId, bool bAccept, std::string& OutError)
        {
            OutError.clear();
            if (!bHasPendingTrade)
            {
                OutError = "Bekleyen bir takas teklifi yok.";
                return false;
            }
            if (RespondingPlayerId != PendingTradeOffer.ToPlayerId &&
                !(!bAccept && RespondingPlayerId == PendingTradeOffer.FromPlayerId))
            {
                OutError = "Bu takas teklifine yalnızca hedef oyuncu yanıt verebilir.";
                return false;
            }
            const FTradeOffer Offer = PendingTradeOffer;
            PendingTradeOffer = FTradeOffer{};
            bHasPendingTrade = false;
            if (!bAccept)
            {
                LastBannerTr = "Takas teklifi reddedildi.";
                return true;
            }
            if (Phase != EMonopolySessionPhase::InGame || SubPhase != EMonopolyTurnSubPhase::PostMoveManagement)
            {
                OutError = "Takas yalnızca yönetim aşamasında onaylanabilir.";
                return false;
            }
            const auto& Board = GetBoardTilesForTheme(CoreState.Theme);
            const auto Res = TryExecuteTrade(CoreState, Offer, Board);
            if (Res.Status != ETradeStatus::Success)
            {
                OutError = "Takas koşulları sağlanamadı.";
                return false;
            }
            LastBannerTr = "Takas başarıyla tamamlandı.";
            EmitEvent(EMonopolyVisualEventKind::TradeExecuted, Offer.FromPlayerId, Offer.ToPlayerId, -1, Offer.OfferCash, EBuildingTier::Land, LastBannerTr);
            return true;
        }

        [[nodiscard]] bool HasPendingTrade() const noexcept { return bHasPendingTrade; }
        [[nodiscard]] const FTradeOffer& GetPendingTradeOffer() const noexcept { return PendingTradeOffer; }

        [[nodiscard]] bool ExecuteTrade(const FTradeOffer& Offer, std::string& OutError)
        {
            OutError.clear();
            if (Phase != EMonopolySessionPhase::InGame || SubPhase != EMonopolyTurnSubPhase::PostMoveManagement)
            {
                OutError = "Takas yalnızca yönetim aşamasında yapılabilir.";
                return false;
            }
            if (Offer.FromPlayerId != GetActivePlayerId())
            {
                OutError = "Takas teklifini aktif oyuncu başlatmalıdır.";
                return false;
            }
            const auto& Board = GetBoardTilesForTheme(CoreState.Theme);
            const auto Res = TryExecuteTrade(CoreState, Offer, Board);
            if (Res.Status != ETradeStatus::Success)
            {
                OutError = "Takas koşulları sağlanamadı.";
                return false;
            }
            LastBannerTr = "Takas başarıyla tamamlandı.";
            EmitEvent(EMonopolyVisualEventKind::TradeExecuted, Offer.FromPlayerId, Offer.ToPlayerId, -1, Offer.OfferCash, EBuildingTier::Land, LastBannerTr);
            return true;
        }

        [[nodiscard]] bool TransferCashToTeammate(int FromId, int ToId, int Amount, std::string& OutError)
        {
            OutError.clear();
            if (Phase != EMonopolySessionPhase::InGame ||
                (SubPhase != EMonopolyTurnSubPhase::PostMoveManagement && SubPhase != EMonopolyTurnSubPhase::AwaitingDebtLiquidation))
            {
                OutError = "Takım nakit transferi şu anda yapılamaz.";
                return false;
            }
            // Borç tasfiyesi sırasında yalnızca takım arkadaşının borçluya kurtarma transferi yapmasına izin verilir.
            if (SubPhase == EMonopolyTurnSubPhase::AwaitingDebtLiquidation)
            {
                if (ToId != PendingDebt.DebtorPlayerId || !AreTeammates(CoreState, FromId, ToId))
                {
                    OutError = "Borç tasfiyesi sırasında yalnızca borçlu takım arkadaşına destek gönderilebilir.";
                    return false;
                }
                FMonopolyPlayer* Sender = FindMonopolyPlayerMutable(CoreState, FromId);
                FMonopolyPlayer* Recv = FindMonopolyPlayerMutable(CoreState, ToId);
                if (Sender == nullptr || Recv == nullptr ||
                    Sender->bBankrupt || Sender->bDisconnected ||
                    Recv->bBankrupt || Recv->bDisconnected ||
                    Amount <= 0 || Sender->Balance < Amount)
                {
                    OutError = "Kurtarma transferi için yeterli nakit yok.";
                    return false;
                }
                if (Recv->Balance >= 0 && Amount > (std::numeric_limits<int>::max)() - Recv->Balance)
                {
                    OutError = "Alıcı bakiye sınırını aşıyor.";
                    return false;
                }
                Sender->Balance -= Amount;
                Recv->Balance += Amount;
                LastBannerTr = Sender->Name + " takım arkadaşına " + std::to_string(Amount) + " destek verdi.";
                EmitEvent(EMonopolyVisualEventKind::TeamCashTransferred, FromId, ToId, -1, Amount, EBuildingTier::Land, LastBannerTr);
                TryAutoSettleDebt();
                return true;
            }

            const auto Res = TryTeamCashTransfer(CoreState, FromId, ToId, Amount);
            if (Res.Status != ETeamTransferStatus::Success)
            {
                OutError = "Takım nakit transferi geçersiz.";
                return false;
            }
            LastBannerTr = "Takım içi nakit transferi tamamlandı (" + std::to_string(Amount) + ").";
            EmitEvent(EMonopolyVisualEventKind::TeamCashTransferred, FromId, ToId, -1, Amount, EBuildingTier::Land, LastBannerTr);
            return true;
        }

        [[nodiscard]] bool SettlePendingDebt(int PlayerId, std::string& OutError)
        {
            OutError.clear();
            if (Phase != EMonopolySessionPhase::InGame || SubPhase != EMonopolyTurnSubPhase::AwaitingDebtLiquidation || !PendingDebt.bActive)
            {
                OutError = "Bekleyen borç yok.";
                return false;
            }
            if (PlayerId != PendingDebt.DebtorPlayerId)
            {
                OutError = "Bu borç bu oyuncuya ait değil.";
                return false;
            }
            FMonopolyPlayer* Debtor = FindMonopolyPlayerMutable(CoreState, PlayerId);
            if (Debtor == nullptr || Debtor->Balance < PendingDebt.AmountOwed)
            {
                OutError = "Borç için hâlâ yeterli nakit yok; varlık satın veya iflas ilan edin.";
                return false;
            }
            CompleteDebtPayment(*Debtor);
            return true;
        }

        [[nodiscard]] bool DeclareBankruptcy(int PlayerId, std::string& OutError)
        {
            OutError.clear();
            if (Phase != EMonopolySessionPhase::InGame || SubPhase != EMonopolyTurnSubPhase::AwaitingDebtLiquidation || !PendingDebt.bActive)
            {
                OutError = "Yalnızca ödenemeyen borç varken iflas ilan edilebilir.";
                return false;
            }
            if (PlayerId != PendingDebt.DebtorPlayerId)
            {
                OutError = "Yalnızca borçlu oyuncu iflas ilan edebilir.";
                return false;
            }
            FMonopolyPlayer* Debtor = FindMonopolyPlayerMutable(CoreState, PlayerId);
            if (Debtor == nullptr)
            {
                OutError = "Oyuncu bulunamadı.";
                return false;
            }
            const int Available = Debtor->Balance > 0 ? Debtor->Balance : 0;
            if (!PendingDebt.RecipientPlayerIds.empty() && PendingDebt.PerRecipientAmount > 0)
            {
                int Remaining = Available;
                for (int RecId : PendingDebt.RecipientPlayerIds)
                {
                    if (Remaining <= 0)
                    {
                        break;
                    }
                    if (FMonopolyPlayer* Rec = FindMonopolyPlayerMutable(CoreState, RecId))
                    {
                        if (!Rec->bBankrupt && !Rec->bDisconnected)
                        {
                            const int Share = (std::min)(Remaining, PendingDebt.PerRecipientAmount);
                            Rec->Balance = SafeAddInt(Rec->Balance, Share);
                            Remaining -= Share;
                        }
                    }
                }
            }
            else if (PendingDebt.CreditorPlayerId >= 0)
            {
                if (FMonopolyPlayer* Creditor = FindMonopolyPlayerMutable(CoreState, PendingDebt.CreditorPlayerId))
                {
                    if (!Creditor->bBankrupt && !Creditor->bDisconnected)
                    {
                        Creditor->Balance = SafeAddInt(Creditor->Balance, Available);
                    }
                }
            }
            Debtor->Balance = 0;
            Debtor->bBankrupt = true;
            Debtor->bInJail = false;
            Debtor->JailTurnsLeft = 0;
            ReleaseMonopolyPlayerProperties(CoreState, PlayerId);
            LastBannerTr = Debtor->Name + " iflas etti!";
            EmitEvent(EMonopolyVisualEventKind::PlayerBankrupted, PlayerId, PendingDebt.CreditorPlayerId, -1, Available, EBuildingTier::Land, LastBannerTr);

            const bool bWasActiveDebtor = (PlayerId == GetActivePlayerId());
            PendingDebt = FMonopolyPendingDebt{};
            bPendingForcedBailMove = false;
            if (!bWasActiveDebtor)
            {
                const auto& Board = GetBoardTilesForTheme(CoreState.Theme);
                EvaluateMonopolyGameEnd(CoreState, Board);
                if (CoreState.bFinished)
                {
                    PendingDebtQueue.clear();
                    bEarnedExtraRoll = false;
                    Phase = EMonopolySessionPhase::Finished;
                    SubPhase = EMonopolyTurnSubPhase::None;
                    LastBannerTr = "Maç sona erdi.";
                    EmitEvent(EMonopolyVisualEventKind::MatchFinished, CoreState.WinnerPlayerId, CoreState.WinningTeamId, -1, 0, EBuildingTier::Land, LastBannerTr);
                    return true;
                }
                ActivateNextQueuedDebtOrResume();
                return true;
            }
            PendingDebtQueue.clear();
            bEarnedExtraRoll = false;
            ++CoreState.CompletedTurns;
            FinishTurnOrMatch();
            return true;
        }

        [[nodiscard]] bool EndTurn(int PlayerId, std::string& OutError)
        {
            OutError.clear();
            if (Phase != EMonopolySessionPhase::InGame || SubPhase != EMonopolyTurnSubPhase::PostMoveManagement)
            {
                OutError = "Tur yalnızca yönetim aşamasında bitirilebilir.";
                return false;
            }
            if (PlayerId != GetActivePlayerId())
            {
                OutError = "Turu yalnızca aktif oyuncu bitirebilir.";
                return false;
            }
            const FMonopolyPlayer* Player = FindMonopolyPlayerConst(CoreState, PlayerId);
            bHasPendingTrade = false;
            PendingTradeOffer = FTradeOffer{};
            ++CoreState.CompletedTurns;
            const auto& Board = GetBoardTilesForTheme(CoreState.Theme);
            EvaluateMonopolyGameEnd(CoreState, Board);
            if (CoreState.bFinished)
            {
                Phase = EMonopolySessionPhase::Finished;
                SubPhase = EMonopolyTurnSubPhase::None;
                LastBannerTr = "Maç sona erdi.";
                EmitEvent(EMonopolyVisualEventKind::MatchFinished, CoreState.WinnerPlayerId, CoreState.WinningTeamId, -1, 0, EBuildingTier::Land, LastBannerTr);
                return true;
            }

            if (bEarnedExtraRoll && Player != nullptr && !Player->bInJail && !Player->bBankrupt && !Player->bDisconnected)
            {
                bEarnedExtraRoll = false;
                SubPhase = EMonopolyTurnSubPhase::WaitingForRoll;
                LastBannerTr = Player->Name + " çift zar attığı için tekrar atıyor.";
                return true;
            }

            bEarnedExtraRoll = false;
            AdvanceMonopolyActiveSlot(CoreState);
            EvaluateMonopolyGameEnd(CoreState, Board);
            if (CoreState.bFinished)
            {
                Phase = EMonopolySessionPhase::Finished;
                SubPhase = EMonopolyTurnSubPhase::None;
                LastBannerTr = "Maç sona erdi.";
                EmitEvent(EMonopolyVisualEventKind::MatchFinished, CoreState.WinnerPlayerId, CoreState.WinningTeamId, -1, 0, EBuildingTier::Land, LastBannerTr);
                return true;
            }
            SubPhase = EMonopolyTurnSubPhase::WaitingForRoll;
            if (const FMonopolyPlayer* NextP = FindMonopolyPlayerConst(CoreState, GetActivePlayerId()))
            {
                LastBannerTr = "Sıra: " + NextP->Name;
            }
            return true;
        }

        void HandlePlayerDisconnect(int PlayerId, bool bWasHost)
        {
            if (Phase == EMonopolySessionPhase::Lobby)
            {
                UnregisterPlayer(PlayerId);
                return;
            }
            if (Phase == EMonopolySessionPhase::Finished)
            {
                return;
            }
            FMonopolyPlayer* Player = FindMonopolyPlayerMutable(CoreState, PlayerId);
            if (Player == nullptr || Player->bDisconnected)
            {
                return;
            }
            const bool bWasActive = (PlayerId == GetActivePlayerId());
            Player->bDisconnected = true;
            Player->bInJail = false;
            Player->JailTurnsLeft = 0;
            ReleaseMonopolyPlayerProperties(CoreState, PlayerId);
            EmitEvent(EMonopolyVisualEventKind::PlayerDisconnected, PlayerId, -1, -1, 0, EBuildingTier::Land, Player->Name + " bağlantısı koptu.");

            if (bWasHost || PlayerId == HostPlayerId)
            {
                const auto& Board = GetBoardTilesForTheme(CoreState.Theme);
                // Skor/eşitlik bozma sonucunun hesaplanması için bFinished öncesinde çağır; RoundNumber'ı koru.
                const int SavedRoundNumber = CoreState.RoundNumber;
                CoreState.RoundNumber = CoreState.MaxRounds + 1;
                EvaluateMonopolyGameEnd(CoreState, Board);
                CoreState.RoundNumber = SavedRoundNumber;
                if (CoreState.EndReason != EGameEndReason::LastPlayerStanding)
                {
                    CoreState.EndReason = EGameEndReason::MaxRoundsReached;
                }
                CoreState.bFinished = true;
                Phase = EMonopolySessionPhase::Finished;
                SubPhase = EMonopolyTurnSubPhase::None;
                PendingBuyTileIndex = -1;
                ActiveAuction = FMonopolyActiveAuction{};
                PendingDebt = FMonopolyPendingDebt{};
                PendingDebtQueue.clear();
                bPendingForcedBailMove = false;
                bEarnedExtraRoll = false;
                LastBannerTr = "Kurucu ayrıldığı için maç sona erdi.";
                EmitEvent(EMonopolyVisualEventKind::MatchFinished, CoreState.WinnerPlayerId, CoreState.WinningTeamId, -1, 0, EBuildingTier::Land, LastBannerTr);
                return;
            }

            if (!PendingDebtQueue.empty())
            {
                PendingDebtQueue.erase(
                    std::remove_if(
                        PendingDebtQueue.begin(),
                        PendingDebtQueue.end(),
                        [PlayerId](const FMonopolyPendingDebt& D)
                        {
                            return D.DebtorPlayerId == PlayerId || D.CreditorPlayerId == PlayerId;
                        }),
                    PendingDebtQueue.end());
            }

            if (bHasPendingTrade &&
                (PendingTradeOffer.FromPlayerId == PlayerId || PendingTradeOffer.ToPlayerId == PlayerId))
            {
                bHasPendingTrade = false;
                PendingTradeOffer = FTradeOffer{};
            }

            if (SubPhase == EMonopolyTurnSubPhase::AwaitingDebtLiquidation)
            {
                if (PendingDebt.DebtorPlayerId == PlayerId && !bWasActive)
                {
                    PendingDebt = FMonopolyPendingDebt{};
                    const auto& Board = GetBoardTilesForTheme(CoreState.Theme);
                    EvaluateMonopolyGameEnd(CoreState, Board);
                    if (CoreState.bFinished)
                    {
                        PendingDebtQueue.clear();
                        PendingBuyTileIndex = -1;
                        ActiveAuction = FMonopolyActiveAuction{};
                        bPendingForcedBailMove = false;
                        bEarnedExtraRoll = false;
                        Phase = EMonopolySessionPhase::Finished;
                        SubPhase = EMonopolyTurnSubPhase::None;
                        LastBannerTr = "Maç sona erdi.";
                        EmitEvent(EMonopolyVisualEventKind::MatchFinished, CoreState.WinnerPlayerId, CoreState.WinningTeamId, -1, 0, EBuildingTier::Land, LastBannerTr);
                        return;
                    }
                    ActivateNextQueuedDebtOrResume();
                }
                else if (PendingDebt.CreditorPlayerId == PlayerId &&
                         PendingDebt.RecipientPlayerIds.empty() &&
                         !bPendingForcedBailMove)
                {
                    // Alacaklı koptu ve mülkü serbest bırakıldı: kira borcunu iptal et.
                    PendingDebt = FMonopolyPendingDebt{};
                    ActivateNextQueuedDebtOrResume();
                    if (PendingDebtQueue.empty() && !PendingDebt.bActive)
                    {
                        LastBannerTr = "Alacaklı ayrıldığı için borç iptal edildi.";
                    }
                }
                else if (PendingDebt.CreditorPlayerId == PlayerId)
                {
                    PendingDebt.CreditorPlayerId = -1;
                }
                if (!PendingDebt.RecipientPlayerIds.empty())
                {
                    const auto It = std::remove(
                        PendingDebt.RecipientPlayerIds.begin(),
                        PendingDebt.RecipientPlayerIds.end(),
                        PlayerId);
                    if (It != PendingDebt.RecipientPlayerIds.end())
                    {
                        PendingDebt.RecipientPlayerIds.erase(It, PendingDebt.RecipientPlayerIds.end());
                        PendingDebt.AmountOwed = ClampInt64ToInt(
                            static_cast<std::int64_t>(PendingDebt.PerRecipientAmount) *
                            static_cast<std::int64_t>(PendingDebt.RecipientPlayerIds.size()));
                        if (PendingDebt.AmountOwed <= 0)
                        {
                            PendingDebt = FMonopolyPendingDebt{};
                            ActivateNextQueuedDebtOrResume();
                        }
                        else
                        {
                            TryAutoSettleDebt();
                        }
                    }
                }
            }

            if (SubPhase == EMonopolyTurnSubPhase::AwaitingAuctionBids && ActiveAuction.bActive)
            {
                if (!HasAuctionPassed(PlayerId))
                {
                    ActiveAuction.PassedBidderIds.push_back(PlayerId);
                }
                if (ActiveAuction.HighestBidderId == PlayerId)
                {
                    ActiveAuction.HighestBidderId = -1;
                    ActiveAuction.HighestBid = 0;
                }
                CheckAuctionResolution();
            }

            if (bWasActive)
            {
                if (SubPhase == EMonopolyTurnSubPhase::AwaitingAuctionBids && ActiveAuction.bActive)
                {
                    const int AbortedTile = ActiveAuction.TileIndex;
                    ActiveAuction = FMonopolyActiveAuction{};
                    EmitEvent(EMonopolyVisualEventKind::AuctionResolved, -1, -1, AbortedTile, 0, EBuildingTier::Land, "Aktif oyuncu ayrıldığı için açık artırma iptal edildi.");
                }
                PendingBuyTileIndex = -1;
                PendingDebt = FMonopolyPendingDebt{};
                PendingDebtQueue.clear();
                bPendingForcedBailMove = false;
                bEarnedExtraRoll = false;
                FinishTurnOrMatch();
            }
            else
            {
                const auto& Board = GetBoardTilesForTheme(CoreState.Theme);
                EvaluateMonopolyGameEnd(CoreState, Board);
                if (CoreState.bFinished)
                {
                    Phase = EMonopolySessionPhase::Finished;
                    SubPhase = EMonopolyTurnSubPhase::None;
                    PendingBuyTileIndex = -1;
                    ActiveAuction = FMonopolyActiveAuction{};
                    PendingDebt = FMonopolyPendingDebt{};
                    PendingDebtQueue.clear();
                    bHasPendingTrade = false;
                    PendingTradeOffer = FTradeOffer{};
                    bPendingForcedBailMove = false;
                    bEarnedExtraRoll = false;
                    LastBannerTr = "Maç sona erdi.";
                    EmitEvent(EMonopolyVisualEventKind::MatchFinished, CoreState.WinnerPlayerId, CoreState.WinningTeamId, -1, 0, EBuildingTier::Land, LastBannerTr);
                }
            }
        }

        [[nodiscard]] FMonopolyHudSnapshot BuildHudSnapshot(int ViewingPlayerId) const
        {
            FMonopolyHudSnapshot Snap{};
            Snap.Phase = Phase;
            Snap.SubPhase = SubPhase;
            Snap.Theme = (Phase == EMonopolySessionPhase::Lobby) ? LobbyConfig.Setup.Theme : CoreState.Theme;
            Snap.PlayMode = (Phase == EMonopolySessionPhase::Lobby) ? LobbyConfig.Setup.PlayMode : CoreState.Config.PlayMode;
            Snap.ActivePlayerId = GetActivePlayerId();
            Snap.CompletedTurns = CoreState.CompletedTurns;
            Snap.RoundNumber = CoreState.RoundNumber;
            Snap.MaxRounds = CoreState.MaxRounds;
            Snap.LastDie1 = LastDie1;
            Snap.LastDie2 = LastDie2;
            Snap.PendingBuyTileIndex = PendingBuyTileIndex;
            Snap.bAuctionsEnabled = (Phase == EMonopolySessionPhase::Lobby)
                ? LobbyConfig.Setup.bEnablePropertyAuctions
                : CoreState.Config.bEnablePropertyAuctions;
            Snap.PendingDebt = PendingDebt;
            Snap.ActiveAuction = ActiveAuction;
            Snap.LastBannerTr = LastBannerTr;
            Snap.WinnerPlayerId = CoreState.WinnerPlayerId;
            Snap.WinningTeamId = CoreState.WinningTeamId;
            Snap.EndReason = CoreState.EndReason;

            const auto& Board = GetBoardTilesForTheme(Snap.Theme);
            if (PendingBuyTileIndex >= 0 && PendingBuyTileIndex < TileCount)
            {
                Snap.PendingBuyPrice = Board[static_cast<std::size_t>(PendingBuyTileIndex)].PurchasePrice;
            }

            for (int i = 0; i < TileCount; ++i)
            {
                const std::size_t Slot = static_cast<std::size_t>(i);
                const auto& Def = Board[Slot];
                FMonopolyTileHudView Tv{};
                Tv.TileIndex = Def.Index;
                Tv.Name = Def.Name;
                Tv.Kind = Def.Kind;
                Tv.GroupId = Def.GroupId;
                Tv.PurchasePrice = Def.PurchasePrice;
                Tv.BaseRent = Def.BaseRent;
                Tv.OwnerPlayerId = (Phase == EMonopolySessionPhase::Lobby) ? UnownedTile : CoreState.Owners[Slot];
                Tv.Tier = CoreState.BuildingTiers[Slot];
                Tv.bMortgaged = CoreState.Mortgaged[Slot];
                if (Phase == EMonopolySessionPhase::InGame && Def.Kind == ETileKind::Property)
                {
                    Tv.CurrentRent = ComputeTileRent(CoreState, i, Board);
                    if (Tv.OwnerPlayerId == ViewingPlayerId &&
                        ((ViewingPlayerId == Snap.ActivePlayerId &&
                          SubPhase == EMonopolyTurnSubPhase::PostMoveManagement) ||
                         (ViewingPlayerId == PendingDebt.DebtorPlayerId &&
                          SubPhase == EMonopolyTurnSubPhase::AwaitingDebtLiquidation)))
                    {
                        if (SubPhase == EMonopolyTurnSubPhase::PostMoveManagement &&
                            Tv.Tier != EBuildingTier::Skyscraper)
                        {
                            const auto NextTier = static_cast<EBuildingTier>(static_cast<std::uint8_t>(Tv.Tier) + 1);
                            Tv.NextUpgradeCost = GetBuildingUpgradeCost(ComputeBuildingPriceSchedule(Def), NextTier);
                            FMonopolyGameState Probe = CoreState;
                            Tv.bCanBuild = (TryUpgradeProperty(Probe, ViewingPlayerId, i, NextTier, Board).Status == EBuildStatus::Success);
                        }
                        if (Tv.Tier != EBuildingTier::Land)
                        {
                            FMonopolyGameState Probe = CoreState;
                            Tv.bCanDowngrade = (TryDowngradeProperty(Probe, ViewingPlayerId, i, Board).Status == ELiquidationStatus::Success);
                        }
                    }
                }
                Snap.Tiles[Slot] = Tv;
            }

            if (Phase == EMonopolySessionPhase::Lobby)
            {
                for (const auto& Lp : LobbyPlayers)
                {
                    FMonopolyPlayerHudView Pv{};
                    Pv.PlayerId = Lp.PlayerId;
                    Pv.DisplayName = Lp.DisplayName;
                    Pv.TeamId = (LobbyConfig.Setup.PlayMode == EMatchPlayMode::Teams2v2) ? Lp.PreferredTeamId : UnassignedTeamId;
                    Pv.Balance = LobbyConfig.Setup.InitialBalance;
                    Pv.NetWorth64 = LobbyConfig.Setup.InitialBalance;
                    Pv.bIsHost = Lp.bIsHost;
                    Snap.Players.push_back(std::move(Pv));
                }
            }
            else
            {
                for (const auto& P : CoreState.Players)
                {
                    FMonopolyPlayerHudView Pv{};
                    Pv.PlayerId = P.PlayerId;
                    Pv.DisplayName = P.Name;
                    Pv.TeamId = P.TeamId;
                    Pv.TileIndex = P.TileIndex;
                    Pv.Balance = P.Balance;
                    Pv.OwnedPropertyCount = CountOwnedProperties(P.PlayerId);
                    Pv.NetWorth64 = ComputeMonopolyNetWorth64(CoreState, P.PlayerId, Board);
                    Pv.bIsHost = (P.PlayerId == HostPlayerId);
                    Pv.bInJail = P.bInJail;
                    Pv.JailTurnsLeft = P.JailTurnsLeft;
                    Pv.FreeJailCards = P.FreeJailCards;
                    Pv.bBankrupt = P.bBankrupt;
                    Pv.bDisconnected = P.bDisconnected;
                    Pv.bIsActiveTurn = (Phase == EMonopolySessionPhase::InGame && P.PlayerId == Snap.ActivePlayerId);
                    Snap.Players.push_back(std::move(Pv));
                }
            }

            // LocalActions
            auto& La = Snap.LocalActions;
            if (Phase == EMonopolySessionPhase::Lobby)
            {
                FMonopolyPreGameSetup CheckSetup = LobbyConfig.Setup;
                CheckSetup.PlayerCount = static_cast<int>(LobbyPlayers.size());
                const bool bThemeOk = LobbyConfig.bAllowUpcomingThemes ||
                    IsThemePlayableInCurrentRelease(CheckSetup.Theme);
                La.bCanStartMatch = IsLobbyHost(ViewingPlayerId) &&
                    bThemeOk &&
                    ValidatePreGameSetup(CheckSetup).bValid;
            }
            else if (Phase == EMonopolySessionPhase::InGame)
            {
                const bool bIsActive = (ViewingPlayerId == Snap.ActivePlayerId);
                const FMonopolyPlayer* Viewer = FindMonopolyPlayerConst(CoreState, ViewingPlayerId);
                if (Viewer != nullptr && !Viewer->bBankrupt && !Viewer->bDisconnected)
                {
                    if (bIsActive && SubPhase == EMonopolyTurnSubPhase::WaitingForRoll)
                    {
                        La.bCanRoll = true;
                        La.bCanPayJailBail = Viewer->bInJail && Viewer->Balance >= CoreState.Config.JailBailFee;
                        La.bCanUseFreeJailCard = Viewer->bInJail && Viewer->FreeJailCards > 0;
                    }
                    else if (bIsActive && SubPhase == EMonopolyTurnSubPhase::AwaitingBuyDecision)
                    {
                        La.bCanBuyPendingTile = Viewer->Balance >= Snap.PendingBuyPrice;
                        La.bCanPassPendingTile = true;
                    }
                    else if (SubPhase == EMonopolyTurnSubPhase::AwaitingAuctionBids &&
                             IsAuctionEligible(ViewingPlayerId) &&
                             !HasAuctionPassed(ViewingPlayerId) &&
                             ViewingPlayerId != ActiveAuction.HighestBidderId)
                    {
                        La.bCanBidAuction = Viewer->Balance >= GetAuctionMinimumBid();
                        La.bCanPassAuction = true;
                    }
                    else if (SubPhase == EMonopolyTurnSubPhase::AwaitingDebtLiquidation &&
                             ViewingPlayerId == PendingDebt.DebtorPlayerId)
                    {
                        La.bMustResolveDebt = true;
                        La.bCanManageAssets = false;
                        La.bCanLiquidateAssets = true;
                        La.bCanDeclareBankruptcy = true;
                    }
                    else if (SubPhase == EMonopolyTurnSubPhase::AwaitingDebtLiquidation &&
                             ViewingPlayerId != PendingDebt.DebtorPlayerId &&
                             IsTeams2v2(CoreState) &&
                             AreTeammates(CoreState, ViewingPlayerId, PendingDebt.DebtorPlayerId) &&
                             Viewer->Balance > 0)
                    {
                        La.bCanTransferCashToTeammate = true;
                    }
                    else if (bIsActive && SubPhase == EMonopolyTurnSubPhase::PostMoveManagement)
                    {
                        La.bCanManageAssets = true;
                        La.bCanLiquidateAssets = true;
                        La.bCanEndTurn = true;
                        if (IsTeams2v2(CoreState) && Viewer->Balance > 0)
                        {
                            for (const auto& Other : CoreState.Players)
                            {
                                if (Other.PlayerId != ViewingPlayerId &&
                                    !Other.bBankrupt &&
                                    !Other.bDisconnected &&
                                    AreTeammates(CoreState, ViewingPlayerId, Other.PlayerId))
                                {
                                    La.bCanTransferCashToTeammate = true;
                                    break;
                                }
                            }
                        }
                    }
                }
            }

            return Snap;
        }

        std::vector<FMonopolyVisualEvent> ConsumeVisualEvents()
        {
            std::vector<FMonopolyVisualEvent> Out;
            Out.swap(VisualEvents);
            return Out;
        }

    private:
        [[nodiscard]] bool IsLobbyHost(int PlayerId) const noexcept
        {
            for (const auto& P : LobbyPlayers)
            {
                if (P.PlayerId == PlayerId && P.bIsHost)
                {
                    return true;
                }
            }
            return false;
        }

        [[nodiscard]] bool ValidateActiveWaitingForRoll(int PlayerId, std::string& OutError) const
        {
            if (Phase != EMonopolySessionPhase::InGame || SubPhase != EMonopolyTurnSubPhase::WaitingForRoll)
            {
                OutError = "Şu anda zar atma aşamasında değil.";
                return false;
            }
            if (PlayerId != GetActivePlayerId())
            {
                OutError = "Sıra bu oyuncuda değil.";
                return false;
            }
            return true;
        }

        [[nodiscard]] bool CanLiquidateAsset(int PlayerId, std::string& OutError) const
        {
            if (Phase != EMonopolySessionPhase::InGame)
            {
                OutError = "Maç aktif değil.";
                return false;
            }
            if (SubPhase == EMonopolyTurnSubPhase::PostMoveManagement && PlayerId == GetActivePlayerId())
            {
                return true;
            }
            if (SubPhase == EMonopolyTurnSubPhase::AwaitingDebtLiquidation && PlayerId == PendingDebt.DebtorPlayerId)
            {
                return true;
            }
            OutError = "Şu anda varlık tasfiyesi yapılamaz.";
            return false;
        }

        [[nodiscard]] int CountOwnedProperties(int PlayerId) const noexcept
        {
            int Count = 0;
            for (int Owner : CoreState.Owners)
            {
                if (Owner == PlayerId)
                {
                    ++Count;
                }
            }
            return Count;
        }

        void ResolveLandingTile(int PlayerId, bool bFromCard)
        {
            (void)bFromCard;
            FMonopolyPlayer* Player = FindMonopolyPlayerMutable(CoreState, PlayerId);
            if (Player == nullptr)
            {
                return;
            }
            const auto& Board = GetBoardTilesForTheme(CoreState.Theme);
            const int TileIdx = Player->TileIndex;
            const auto& Tile = Board[static_cast<std::size_t>(TileIdx)];

            switch (Tile.Kind)
            {
            case ETileKind::Start:
            case ETileKind::FreeParking:
            case ETileKind::PenaltyZone:
                SubPhase = EMonopolyTurnSubPhase::PostMoveManagement;
                LastBannerTr = Player->Name + ", " + std::string(Tile.Name) + " karesinde.";
                return;

            case ETileKind::GoToPenalty:
                SendPlayerToJail(CoreState, *Player);
                bEarnedExtraRoll = false;
                SubPhase = EMonopolyTurnSubPhase::PostMoveManagement;
                LastBannerTr = Player->Name + " hapishaneye gönderildi!";
                EmitEvent(EMonopolyVisualEventKind::PlayerJailed, PlayerId, -1, MonopolyJailTileIndex, 0, EBuildingTier::Land, LastBannerTr);
                return;

            case ETileKind::Tax:
            {
                const int Tax = (TileIdx == LuxuryTaxTileIndex) ? CoreState.Config.LuxuryTax : CoreState.Config.IncomeTax;
                if (Player->Balance < Tax)
                {
                    OpenDebt(PlayerId, -1, Tax, std::string(Tile.Name));
                    return;
                }
                Player->Balance -= Tax;
                SubPhase = EMonopolyTurnSubPhase::PostMoveManagement;
                LastBannerTr = Player->Name + " vergi ödedi (-" + std::to_string(Tax) + ").";
                EmitEvent(EMonopolyVisualEventKind::TaxPaid, PlayerId, -1, TileIdx, Tax, EBuildingTier::Land, LastBannerTr);
                return;
            }

            case ETileKind::Chance:
            case ETileKind::Community:
            {
                const int PrevTile = Player->TileIndex;
                const ECardDeck Deck = (Tile.Kind == ETileKind::Chance) ? ECardDeck::Chance : ECardDeck::Community;
                const auto& Cards = (Deck == ECardDeck::Chance) ? DefaultChanceCards : DefaultCommunityCards;
                const auto& Order = (Deck == ECardDeck::Chance) ? CoreState.ChanceOrder : CoreState.CommunityOrder;
                std::size_t& NextIdx = (Deck == ECardDeck::Chance) ? CoreState.NextChanceIndex : CoreState.NextCommunityIndex;
                const std::size_t CardSlot = static_cast<std::size_t>(Order[NextIdx % Order.size()]);
                const FCardDefinition& Card = Cards[CardSlot];

                // Negatif kart bedelleri (CashDelta<0, PayEachPlayer, MaintenancePerBuilding)
                // doğrudan iflas etmek yerine tasfiye akışına (OpenDebt) yönlendirilir.
                if (Card.Effect == ECardEffectType::CashDelta && Card.PrimaryValue < 0)
                {
                    ++NextIdx;
                    const int Cost = (Card.PrimaryValue == (std::numeric_limits<int>::min)())
                        ? (std::numeric_limits<int>::max)()
                        : -Card.PrimaryValue;
                    EmitEvent(EMonopolyVisualEventKind::CardDrawn, PlayerId, -1, Player->TileIndex, -Cost, EBuildingTier::Land, std::string(Card.Title), Deck, Card.CardId);
                    if (Player->Balance < Cost)
                    {
                        OpenDebt(PlayerId, -1, Cost, std::string(Card.Title));
                        return;
                    }
                    Player->Balance -= Cost;
                    SubPhase = EMonopolyTurnSubPhase::PostMoveManagement;
                    LastBannerTr = Player->Name + ": " + std::string(Card.Title);
                    return;
                }
                if (Card.Effect == ECardEffectType::MaintenancePerBuilding)
                {
                    ++NextIdx;
                    std::int64_t TotalCost = 0;
                    for (std::size_t Slot = 0; Slot < CoreState.Owners.size(); ++Slot)
                    {
                        if (CoreState.Owners[Slot] != PlayerId)
                        {
                            continue;
                        }
                        switch (CoreState.BuildingTiers[Slot])
                        {
                        case EBuildingTier::House: TotalCost += static_cast<std::int64_t>(Card.PrimaryValue); break;
                        case EBuildingTier::Apartment: TotalCost += static_cast<std::int64_t>(Card.SecondaryValue); break;
                        case EBuildingTier::Complex: TotalCost += static_cast<std::int64_t>(Card.TertiaryValue); break;
                        case EBuildingTier::Skyscraper: TotalCost += static_cast<std::int64_t>(Card.QuaternaryValue); break;
                        case EBuildingTier::Land: break;
                        }
                    }
                    const int Cost = ClampInt64ToInt(TotalCost);
                    EmitEvent(EMonopolyVisualEventKind::CardDrawn, PlayerId, -1, Player->TileIndex, -Cost, EBuildingTier::Land, std::string(Card.Title), Deck, Card.CardId);
                    if (Player->Balance < Cost)
                    {
                        OpenDebt(PlayerId, -1, Cost, std::string(Card.Title));
                        return;
                    }
                    Player->Balance -= Cost;
                    SubPhase = EMonopolyTurnSubPhase::PostMoveManagement;
                    LastBannerTr = Player->Name + ": " + std::string(Card.Title);
                    return;
                }
                if (Card.Effect == ECardEffectType::PayEachPlayer)
                {
                    ++NextIdx;
                    std::vector<int> Recipients;
                    for (const auto& Other : CoreState.Players)
                    {
                        if (Other.PlayerId != PlayerId && !Other.bBankrupt && !Other.bDisconnected)
                        {
                            Recipients.push_back(Other.PlayerId);
                        }
                    }
                    const int TotalCost = ClampInt64ToInt(
                        static_cast<std::int64_t>(Card.PrimaryValue) * static_cast<std::int64_t>(Recipients.size()));
                    EmitEvent(EMonopolyVisualEventKind::CardDrawn, PlayerId, -1, Player->TileIndex, -TotalCost, EBuildingTier::Land, std::string(Card.Title), Deck, Card.CardId);
                    if (Player->Balance < TotalCost)
                    {
                        PendingDebt = FMonopolyPendingDebt{
                            true,
                            PlayerId,
                            -1,
                            TotalCost,
                            std::string(Card.Title),
                            std::move(Recipients),
                            Card.PrimaryValue
                        };
                        SubPhase = EMonopolyTurnSubPhase::AwaitingDebtLiquidation;
                        LastBannerTr = "Yetersiz nakit! " + std::to_string(TotalCost) + " borç için varlık satın veya iflas ilan edin.";
                        return;
                    }
                    Player->Balance -= TotalCost;
                    for (int RecId : Recipients)
                    {
                        if (FMonopolyPlayer* Other = FindMonopolyPlayerMutable(CoreState, RecId))
                        {
                            Other->Balance = SafeAddInt(Other->Balance, Card.PrimaryValue);
                        }
                    }
                    SubPhase = EMonopolyTurnSubPhase::PostMoveManagement;
                    LastBannerTr = Player->Name + ": " + std::string(Card.Title);
                    return;
                }
                if (Card.Effect == ECardEffectType::CollectFromEachPlayer)
                {
                    ++NextIdx;
                    int TotalCollected = 0;
                    for (auto& Other : CoreState.Players)
                    {
                        if (Other.PlayerId == PlayerId || Other.bBankrupt || Other.bDisconnected)
                        {
                            continue;
                        }
                        if (Other.Balance >= Card.PrimaryValue)
                        {
                            Other.Balance -= Card.PrimaryValue;
                            Player->Balance = SafeAddInt(Player->Balance, Card.PrimaryValue);
                            TotalCollected = SafeAddInt(TotalCollected, Card.PrimaryValue);
                        }
                        else
                        {
                            PendingDebtQueue.push_back(FMonopolyPendingDebt{
                                true,
                                Other.PlayerId,
                                PlayerId,
                                Card.PrimaryValue,
                                std::string(Card.Title),
                                {},
                                0
                            });
                        }
                    }
                    EmitEvent(EMonopolyVisualEventKind::CardDrawn, PlayerId, -1, Player->TileIndex, TotalCollected, EBuildingTier::Land, std::string(Card.Title), Deck, Card.CardId);
                    if (!PendingDebtQueue.empty())
                    {
                        ActivateNextQueuedDebtOrResume();
                        return;
                    }
                    SubPhase = EMonopolyTurnSubPhase::PostMoveManagement;
                    LastBannerTr = Player->Name + ": " + std::string(Card.Title);
                    return;
                }

                const auto CardRes = DrawAndApplyCard(CoreState, PlayerId, Deck, Board);
                EmitEvent(EMonopolyVisualEventKind::CardDrawn, PlayerId, -1, Player->TileIndex, CardRes.CashDeltaNet, EBuildingTier::Land, std::string(CardRes.Title), Deck, CardRes.CardId);
                if (CardRes.bPassedStart)
                {
                    EmitEvent(EMonopolyVisualEventKind::PassedStart, PlayerId, -1, 0, CoreState.Config.StartBonus, EBuildingTier::Land, Player->Name + " Başlangıç geçti.");
                }
                if (CardRes.bBankrupted)
                {
                    LastBannerTr = Player->Name + " kart sonrası iflas etti!";
                    EmitEvent(EMonopolyVisualEventKind::PlayerBankrupted, PlayerId, -1, Player->TileIndex, 0, EBuildingTier::Land, LastBannerTr);
                    bEarnedExtraRoll = false;
                    ++CoreState.CompletedTurns;
                    FinishTurnOrMatch();
                    return;
                }
                if (CardRes.bSentToJail)
                {
                    bEarnedExtraRoll = false;
                    SubPhase = EMonopolyTurnSubPhase::PostMoveManagement;
                    LastBannerTr = Player->Name + " kartla hapishaneye gönderildi!";
                    EmitEvent(EMonopolyVisualEventKind::PlayerJailed, PlayerId, -1, MonopolyJailTileIndex, 0, EBuildingTier::Land, LastBannerTr);
                    return;
                }
                if (Player->TileIndex != PrevTile && PendingRollCardChainDepth < 2)
                {
                    ++PendingRollCardChainDepth;
                    ResolveLandingTile(PlayerId, /*bFromCard=*/true);
                    return;
                }
                SubPhase = EMonopolyTurnSubPhase::PostMoveManagement;
                LastBannerTr = Player->Name + ": " + std::string(CardRes.Title);
                return;
            }

            case ETileKind::Property:
            {
                const int OwnerId = CoreState.Owners[static_cast<std::size_t>(TileIdx)];
                if (OwnerId == UnownedTile)
                {
                    PendingBuyTileIndex = TileIdx;
                    SubPhase = EMonopolyTurnSubPhase::AwaitingBuyDecision;
                    LastBannerTr = Player->Name + ", " + std::string(Tile.Name) + " satın alma kararı bekleniyor.";
                    return;
                }
                if (OwnerId == PlayerId || AreTeammates(CoreState, OwnerId, PlayerId))
                {
                    SubPhase = EMonopolyTurnSubPhase::PostMoveManagement;
                    LastBannerTr = Player->Name + " kendi/takım mülkünde.";
                    return;
                }
                const int Rent = ComputeTileRent(CoreState, TileIdx, Board);
                if (Rent <= 0)
                {
                    SubPhase = EMonopolyTurnSubPhase::PostMoveManagement;
                    LastBannerTr = std::string(Tile.Name) + " ipotekli olduğu için kira yok.";
                    return;
                }
                if (Player->Balance < Rent)
                {
                    OpenDebt(PlayerId, OwnerId, Rent, std::string(Tile.Name) + " kirası");
                    return;
                }
                Player->Balance -= Rent;
                if (FMonopolyPlayer* Owner = FindMonopolyPlayerMutable(CoreState, OwnerId))
                {
                    Owner->Balance = SafeAddInt(Owner->Balance, Rent);
                }
                SubPhase = EMonopolyTurnSubPhase::PostMoveManagement;
                LastBannerTr = Player->Name + " kira ödedi (-" + std::to_string(Rent) + ").";
                EmitEvent(EMonopolyVisualEventKind::RentPaid, PlayerId, OwnerId, TileIdx, Rent, EBuildingTier::Land, LastBannerTr);
                return;
            }
            }
        }

        void OpenDebt(int DebtorId, int CreditorId, int AmountOwed, std::string ReasonTr)
        {
            PendingDebt = FMonopolyPendingDebt{true, DebtorId, CreditorId, AmountOwed, std::move(ReasonTr), {}, 0};
            SubPhase = EMonopolyTurnSubPhase::AwaitingDebtLiquidation;
            LastBannerTr = "Yetersiz nakit! " + std::to_string(AmountOwed) + " borç için varlık satın veya iflas ilan edin.";
        }

        void TryAutoSettleDebt()
        {
            if (SubPhase != EMonopolyTurnSubPhase::AwaitingDebtLiquidation || !PendingDebt.bActive)
            {
                return;
            }
            FMonopolyPlayer* Debtor = FindMonopolyPlayerMutable(CoreState, PendingDebt.DebtorPlayerId);
            if (Debtor != nullptr && Debtor->Balance >= PendingDebt.AmountOwed)
            {
                CompleteDebtPayment(*Debtor);
            }
        }

        void CompleteDebtPayment(FMonopolyPlayer& Debtor)
        {
            const int Amount = PendingDebt.AmountOwed;
            const int CreditorId = PendingDebt.CreditorPlayerId;
            const std::vector<int> Recipients = PendingDebt.RecipientPlayerIds;
            const int PerRecipient = PendingDebt.PerRecipientAmount;
            Debtor.Balance -= Amount;
            if (!Recipients.empty() && PerRecipient > 0)
            {
                for (int RecId : Recipients)
                {
                    if (FMonopolyPlayer* Rec = FindMonopolyPlayerMutable(CoreState, RecId))
                    {
                        if (!Rec->bBankrupt && !Rec->bDisconnected)
                        {
                            Rec->Balance = SafeAddInt(Rec->Balance, PerRecipient);
                        }
                    }
                }
                EmitEvent(EMonopolyVisualEventKind::RentPaid, Debtor.PlayerId, -1, Debtor.TileIndex, Amount, EBuildingTier::Land, "Kart borcu oyunculara ödendi.");
            }
            else if (CreditorId >= 0)
            {
                if (FMonopolyPlayer* Creditor = FindMonopolyPlayerMutable(CoreState, CreditorId))
                {
                    if (!Creditor->bBankrupt && !Creditor->bDisconnected)
                    {
                        Creditor->Balance = SafeAddInt(Creditor->Balance, Amount);
                    }
                }
                EmitEvent(EMonopolyVisualEventKind::RentPaid, Debtor.PlayerId, CreditorId, Debtor.TileIndex, Amount, EBuildingTier::Land, "Borç ödendi.");
            }
            else
            {
                EmitEvent(EMonopolyVisualEventKind::TaxPaid, Debtor.PlayerId, -1, Debtor.TileIndex, Amount, EBuildingTier::Land, "Banka borcu ödendi.");
            }
            const bool bResumeJailMove = bPendingForcedBailMove;
            bPendingForcedBailMove = false;
            PendingDebt = FMonopolyPendingDebt{};
            if (bResumeJailMove && IsValidDiceRoll(FDiceRoll{LastDie1, LastDie2}))
            {
                const auto Move = AdvanceTileIndex(Debtor.TileIndex, FDiceRoll{LastDie1, LastDie2});
                if (Move.has_value())
                {
                    Debtor.TileIndex = Move->NewIndex;
                    EmitEvent(EMonopolyVisualEventKind::PawnMoved, Debtor.PlayerId, -1, Move->NewIndex, LastDie1 + LastDie2, EBuildingTier::Land, Debtor.Name + " kefalet sonrası ilerledi.");
                    if (Move->bPassedStart)
                    {
                        ++Debtor.CompletedLaps;
                        Debtor.Balance = SafeAddInt(Debtor.Balance, CoreState.Config.StartBonus);
                        EmitEvent(EMonopolyVisualEventKind::PassedStart, Debtor.PlayerId, -1, 0, CoreState.Config.StartBonus, EBuildingTier::Land, Debtor.Name + " Başlangıç geçti.");
                    }
                    ResolveLandingTile(Debtor.PlayerId, /*bFromCard=*/false);
                    return;
                }
            }
            if (!PendingDebtQueue.empty())
            {
                ActivateNextQueuedDebtOrResume();
                return;
            }
            SubPhase = EMonopolyTurnSubPhase::PostMoveManagement;
            LastBannerTr = Debtor.Name + " borcunu ödedi.";
        }

        void ActivateNextQueuedDebtOrResume()
        {
            while (!PendingDebtQueue.empty())
            {
                FMonopolyPendingDebt Next = std::move(PendingDebtQueue.front());
                PendingDebtQueue.erase(PendingDebtQueue.begin());
                FMonopolyPlayer* Debtor = FindMonopolyPlayerMutable(CoreState, Next.DebtorPlayerId);
                if (Debtor == nullptr || Debtor->bBankrupt || Debtor->bDisconnected)
                {
                    continue;
                }
                if (Debtor->Balance >= Next.AmountOwed)
                {
                    Debtor->Balance -= Next.AmountOwed;
                    if (Next.CreditorPlayerId >= 0)
                    {
                        if (FMonopolyPlayer* Creditor = FindMonopolyPlayerMutable(CoreState, Next.CreditorPlayerId))
                        {
                            if (!Creditor->bBankrupt && !Creditor->bDisconnected)
                            {
                                Creditor->Balance = SafeAddInt(Creditor->Balance, Next.AmountOwed);
                            }
                        }
                        EmitEvent(EMonopolyVisualEventKind::RentPaid, Debtor->PlayerId, Next.CreditorPlayerId, Debtor->TileIndex, Next.AmountOwed, EBuildingTier::Land, "Kart borcu ödendi.");
                    }
                    continue;
                }
                PendingDebt = std::move(Next);
                SubPhase = EMonopolyTurnSubPhase::AwaitingDebtLiquidation;
                LastBannerTr = Debtor->Name + " için yetersiz nakit! " + std::to_string(PendingDebt.AmountOwed) + " borç için varlık satın veya iflas ilan edin.";
                return;
            }
            PendingDebt = FMonopolyPendingDebt{};
            SubPhase = EMonopolyTurnSubPhase::PostMoveManagement;
        }

        [[nodiscard]] int GetAuctionMinimumBid() const noexcept
        {
            if (ActiveAuction.HighestBid > 0)
            {
                return (ActiveAuction.HighestBid < (std::numeric_limits<int>::max)())
                    ? (ActiveAuction.HighestBid + 1)
                    : (std::numeric_limits<int>::max)();
            }
            const auto& Board = GetBoardTilesForTheme(CoreState.Theme);
            const int TileIdx = ActiveAuction.TileIndex;
            if (TileIdx >= 0 && TileIdx < TileCount)
            {
                return (std::max)(1, Board[static_cast<std::size_t>(TileIdx)].PurchasePrice / 2);
            }
            return 1;
        }

        bool StartAuction(int TileIdx)
        {
            ActiveAuction = FMonopolyActiveAuction{};
            ActiveAuction.TileIndex = TileIdx;
            const auto& Board = GetBoardTilesForTheme(CoreState.Theme);
            const int MinFloor = (TileIdx >= 0 && TileIdx < TileCount)
                ? (std::max)(1, Board[static_cast<std::size_t>(TileIdx)].PurchasePrice / 2)
                : 1;
            for (const auto& P : CoreState.Players)
            {
                if (!P.bBankrupt && !P.bDisconnected && P.Balance >= MinFloor)
                {
                    ActiveAuction.EligibleBidderIds.push_back(P.PlayerId);
                }
            }
            if (ActiveAuction.EligibleBidderIds.size() < 2)
            {
                return false;
            }
            ActiveAuction.bActive = true;
            SubPhase = EMonopolyTurnSubPhase::AwaitingAuctionBids;
            LastBannerTr = "Açık artırma başladı!";
            EmitEvent(EMonopolyVisualEventKind::AuctionStarted, GetActivePlayerId(), -1, TileIdx, 0, EBuildingTier::Land, LastBannerTr);
            return true;
        }

        [[nodiscard]] bool IsAuctionEligible(int PlayerId) const noexcept
        {
            return std::find(ActiveAuction.EligibleBidderIds.begin(), ActiveAuction.EligibleBidderIds.end(), PlayerId) !=
                ActiveAuction.EligibleBidderIds.end();
        }

        [[nodiscard]] bool HasAuctionPassed(int PlayerId) const noexcept
        {
            return std::find(ActiveAuction.PassedBidderIds.begin(), ActiveAuction.PassedBidderIds.end(), PlayerId) !=
                ActiveAuction.PassedBidderIds.end();
        }

        void CheckAuctionResolution()
        {
            int Remaining = 0;
            for (int Id : ActiveAuction.EligibleBidderIds)
            {
                if (!HasAuctionPassed(Id))
                {
                    ++Remaining;
                }
            }
            const bool bSingleWinner = (ActiveAuction.HighestBidderId >= 0 && Remaining <= 1);
            const bool bAllPassed = (Remaining == 0);
            if (!bSingleWinner && !bAllPassed)
            {
                return;
            }

            const int TileIdx = ActiveAuction.TileIndex;
            const int WinnerId = ActiveAuction.HighestBidderId;
            const int WinBid = ActiveAuction.HighestBid;
            if (WinnerId >= 0 && WinBid > 0)
            {
                const auto& Board = GetBoardTilesForTheme(CoreState.Theme);
                const std::vector<FAuctionBid> Bids{{WinnerId, WinBid}};
                const auto Res = ResolvePropertyAuction(CoreState, TileIdx, Bids, 1, Board);
                if (Res.Status == EAuctionStatus::Success)
                {
                    const FMonopolyPlayer* Winner = FindMonopolyPlayerConst(CoreState, WinnerId);
                    const std::string WinnerName = (Winner != nullptr) ? Winner->Name : ("Oyuncu " + std::to_string(WinnerId + 1));
                    LastBannerTr = "Açık artırmayı " + WinnerName + " kazandı (" + std::to_string(WinBid) + ").";
                    EmitEvent(EMonopolyVisualEventKind::AuctionResolved, WinnerId, -1, TileIdx, WinBid, EBuildingTier::Land, LastBannerTr);
                }
                else
                {
                    LastBannerTr = "Açık artırma tamamlanamadı.";
                    EmitEvent(EMonopolyVisualEventKind::AuctionResolved, -1, -1, TileIdx, 0, EBuildingTier::Land, LastBannerTr);
                }
            }
            else
            {
                LastBannerTr = "Açık artırmada teklif gelmedi.";
                EmitEvent(EMonopolyVisualEventKind::AuctionResolved, -1, -1, TileIdx, 0, EBuildingTier::Land, LastBannerTr);
            }
            ActiveAuction = FMonopolyActiveAuction{};
            SubPhase = EMonopolyTurnSubPhase::PostMoveManagement;
        }

        void FinishTurnOrMatch()
        {
            const auto& Board = GetBoardTilesForTheme(CoreState.Theme);
            EvaluateMonopolyGameEnd(CoreState, Board);
            if (CoreState.bFinished)
            {
                Phase = EMonopolySessionPhase::Finished;
                SubPhase = EMonopolyTurnSubPhase::None;
                EmitEvent(EMonopolyVisualEventKind::MatchFinished, CoreState.WinnerPlayerId, CoreState.WinningTeamId, -1, 0, EBuildingTier::Land, "Maç sona erdi.");
                return;
            }
            AdvanceMonopolyActiveSlot(CoreState);
            EvaluateMonopolyGameEnd(CoreState, Board);
            if (CoreState.bFinished)
            {
                Phase = EMonopolySessionPhase::Finished;
                SubPhase = EMonopolyTurnSubPhase::None;
                EmitEvent(EMonopolyVisualEventKind::MatchFinished, CoreState.WinnerPlayerId, CoreState.WinningTeamId, -1, 0, EBuildingTier::Land, "Maç sona erdi.");
                return;
            }
            SubPhase = EMonopolyTurnSubPhase::WaitingForRoll;
        }

        void EmitEvent(
            EMonopolyVisualEventKind Kind,
            int PrimaryPlayerId,
            int SecondaryPlayerId,
            int TileIndex,
            int Amount,
            EBuildingTier NewTier,
            std::string MessageTr,
            ECardDeck CardDeck = ECardDeck::Chance,
            int CardId = -1)
        {
            VisualEvents.push_back(FMonopolyVisualEvent{
                NextEventSeq++,
                Kind,
                PrimaryPlayerId,
                SecondaryPlayerId,
                TileIndex,
                Amount,
                NewTier,
                CardDeck,
                CardId,
                std::move(MessageTr)
            });
        }

        [[nodiscard]] static std::string BuildStatusToTr(EBuildStatus Status)
        {
            switch (Status)
            {
            case EBuildStatus::HighTierLockedOnFirstRound:
                return "İlk turda Site ve Gökdelen kurulamaz.";
            case EBuildStatus::RequiresFullGroup:
                return "Bu kademe için renk grubunun tamamı gerekir.";
            case EBuildStatus::ViolatesEvenBuildingRule:
                return "Dengeli yapılaşma kuralı nedeniyle önce diğer arsaları yükseltin.";
            case EBuildStatus::GroupHasMortgagedTile:
                return "Grupta ipotekli mülk varken bina kurulamaz.";
            case EBuildStatus::InsufficientFunds:
                return "Yeterli nakit yok.";
            default:
                return "Bina kurulamadı.";
            }
        }

        EMonopolySessionPhase Phase = EMonopolySessionPhase::Lobby;
        EMonopolyTurnSubPhase SubPhase = EMonopolyTurnSubPhase::None;
        FMonopolySessionLobbyConfig LobbyConfig{};
        std::vector<FMonopolyLobbyPlayer> LobbyPlayers;
        int NextPlayerId = 0;
        int HostPlayerId = -1;
        FMonopolyGameState CoreState{};
        int LastDie1 = 0;
        int LastDie2 = 0;
        int PendingBuyTileIndex = -1;
        FMonopolyPendingDebt PendingDebt{};
        std::vector<FMonopolyPendingDebt> PendingDebtQueue;
        bool bHasPendingTrade = false;
        FTradeOffer PendingTradeOffer{};
        FMonopolyActiveAuction ActiveAuction{};
        bool bEarnedExtraRoll = false;
        bool bPendingForcedBailMove = false;
        int PendingRollCardChainDepth = 0;
        std::string LastBannerTr;
        std::uint64_t NextEventSeq = 1;
        std::vector<FMonopolyVisualEvent> VisualEvents;
    };
}
