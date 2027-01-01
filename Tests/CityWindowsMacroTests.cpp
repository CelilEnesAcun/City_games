#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// Simulate Windows <windows.h> min/max macros defined after standard headers
// and before including all Shared headers.
#define min(a, b) (((a) < (b)) ? (a) : (b))
#define max(a, b) (((a) > (b)) ? (a) : (b))

#include "../Shared/CityAnimationEffects.h"
#include "../Shared/CityAudioModel.h"
#include "../Shared/CityCardUiModel.h"
#include "../Shared/CityDiceMovement.h"
#include "../Shared/CityEconomy.h"
#include "../Shared/CityGameRules.h"
#include "../Shared/CityLanDiscoveryProtocol.h"
#include "../Shared/CityMatchAnalytics.h"
#include "../Shared/CityMonopolyEngine.h"
#include "../Shared/CityMonopolySession.h"
#include "../Shared/CityNetworkDiff.h"
#include "../Shared/CityRoute.h"
#include "../Shared/CityTileData.h"
#include "../Shared/CityUiResults.h"

int main()
{
    if (!CityGames::GetTileCenter(0, 200.0) ||
        CityGames::GetTileCenter(0, (std::numeric_limits<double>::max)()))
    {
        std::cerr << "CityRoute macro compatibility check failed\n";
        return EXIT_FAILURE;
    }
    if (!CityGames::ValidateTileDefinitions(CityGames::DefaultBoardTiles).bValid)
    {
        std::cerr << "CityTileData macro compatibility check failed\n";
        return EXIT_FAILURE;
    }
    const auto Move = CityGames::AdvanceTileIndex(39, CityGames::FDiceRoll{1, 1});
    if (!Move || Move->NewIndex != 1)
    {
        std::cerr << "CityDiceMovement macro compatibility check failed\n";
        return EXIT_FAILURE;
    }
    auto Eco = CityGames::MakeEconomyState(2, 500);
    if (CityGames::SafeAddInt((std::numeric_limits<int>::max)(), 1) != (std::numeric_limits<int>::max)() ||
        Eco.TotalMoney() != 1000)
    {
        std::cerr << "CityEconomy macro compatibility check failed\n";
        return EXIT_FAILURE;
    }
    const auto BuyTx = CityGames::PurchaseProperty(Eco, 0, 3);
    const auto RentTx = CityGames::PayRent(Eco, 1, 3);
    const auto UiBuy = CityGames::MakeEconomyUiResult(CityGames::EUiActionType::PurchaseProperty, BuyTx);
    if (!UiBuy.bSucceeded || RentTx.Amount != 12)
    {
        std::cerr << "CityUiResults macro compatibility check failed\n";
        return EXIT_FAILURE;
    }
    CityGames::FTurnSnapshot Snap{};
    Snap.Owners.fill(CityGames::UnownedTile);
    if (CityGames::FindFirstTurnDiff({Snap}, {Snap}).has_value())
    {
        std::cerr << "CityNetworkDiff macro compatibility check failed\n";
        return EXIT_FAILURE;
    }
    auto Game = *CityGames::MakeInitialGameState(2, 500, 10);
    const auto Turn = CityGames::ProcessTurn(Game, CityGames::FTurnInput{0, {1, 2}, true, false});
    CityGames::EvaluateGameEnd(Game);
    if (!Turn.bAccepted || !Turn.bPurchased || CityGames::ComputeNetWorth(Game, 0) != 500)
    {
        std::cerr << "CityGameRules macro compatibility check failed\n";
        return EXIT_FAILURE;
    }
    auto Monopoly = *CityGames::MakeInitialMonopolyState(2, CityGames::EBoardTheme::WorldTour);
    const auto MonTurn = CityGames::ProcessMonopolyTurn(Monopoly, CityGames::FMonopolyTurnInput{0, {1, 2}, true});
    if (!MonTurn.bAccepted || !MonTurn.bBoughtProperty ||
        CityGames::ComputeMonopolyNetWorth64(Monopoly, 0) != 1500)
    {
        std::cerr << "CityMonopolyEngine macro compatibility check failed\n";
        return EXIT_FAILURE;
    }
    CityGames::FMonopolySession Session;
    std::string SessionErr;
    int SessionP0 = -1;
    int SessionP1 = -1;
    if (!Session.RegisterPlayer("Host", true, SessionP0, SessionErr) ||
        !Session.RegisterPlayer("Guest", false, SessionP1, SessionErr) ||
        !Session.StartMatch(SessionP0, SessionErr))
    {
        std::cerr << "CityMonopolySession macro compatibility check failed\n";
        return EXIT_FAILURE;
    }
    CityGames::FCameraViewState Cam;
    Cam.ToggleMode();
    Cam.ResetToIsometric();
    const auto SurfaceSpecs = CityGames::BuildBoardSurfaceSpecs(CityGames::EBoardTheme::WorldTour);
    const auto RollPrompt = CityGames::BuildTurnRollPromptModel(true, 0, 0, "Cüneyt", true);
    if (SurfaceSpecs[0].TileIndex != 0 || !RollPrompt.bVisible || RollPrompt.ActivePlayerNumber != 1)
    {
        std::cerr << "Issue #83 macro compatibility check failed\n";
        return EXIT_FAILURE;
    }
    const auto DiscPkt = CityGames::EncodeLanDiscoveryMessage({42u, 7777});
    CityGames::FLanDiscoveryMessage DiscMsg{};
    if (!CityGames::DecodeLanDiscoveryMessage(DiscPkt.data(), DiscPkt.size(), DiscMsg) || DiscMsg.GamePort != 7777)
    {
        std::cerr << "CityLanDiscoveryProtocol macro compatibility check failed\n";
        return EXIT_FAILURE;
    }
    CityGames::FAudioMixConfig AudioCfg;
    CityGames::FAudioCueScheduler AudioSched;
    float AudioGain = 0.0f;
    if (CityGames::MapVisualEventToSfx(CityGames::EMonopolyVisualEventKind::PropertyPurchased) != CityGames::ECitySfxKind::BuyProperty ||
        !AudioSched.TryAcceptCue(CityGames::ECitySfxKind::BuyProperty, 0.5, AudioCfg, AudioGain) ||
        AudioGain <= 0.0f)
    {
        std::cerr << "CityAudioModel macro compatibility check failed\n";
        return EXIT_FAILURE;
    }
    CityGames::FMatchAnalyticsAccumulator AnalyticsAcc;
    AnalyticsAcc.Reset(99);
    AnalyticsAcc.RecordDiceRoll(0, 3, 4);
    CityGames::FMonopolyHudSnapshot AnalyticsSnap{};
    const auto AnalyticsRep = AnalyticsAcc.BuildReport(AnalyticsSnap);
    if (!AnalyticsRep.bValid || AnalyticsRep.GlobalMostRolledSum != 7)
    {
        std::cerr << "CityMatchAnalytics macro compatibility check failed\n";
        return EXIT_FAILURE;
    }
    const auto DiceDrop = CityGames::EvaluateDiceDropBounce(0.5f, 200.0f, 0.05f);
    const auto BuildUp = CityGames::EvaluateBuildingActionSample(CityGames::EBuildingAnimKind::Upgrade, 0.5f);
    if (DiceDrop.BounceCount < 1 || BuildUp.RingHeightFactor <= 0.0f)
    {
        std::cerr << "CityAnimationEffects macro compatibility check failed\n";
        return EXIT_FAILURE;
    }
    std::cout << "PASS: all 14 shared headers compile and pass with Windows min/max macros defined.\n";
    return EXIT_SUCCESS;
}
