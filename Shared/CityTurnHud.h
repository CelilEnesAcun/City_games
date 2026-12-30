#pragma once

#include "CityRoute.h"

#include <optional>
#include <string>
#include <vector>

namespace CityGames
{
    struct FTurnHudState
    {
        int LocalPlayerId = -1;
        int ActivePlayerId = -1;
        int TurnNumber = 1;
        bool bDiceRollInFlight = false;
        bool bRollButtonEnabled = false;
        int LastDie1 = 0;
        int LastDie2 = 0;
        std::string StatusText;
    };

    struct FRollDiceRequest
    {
        int RequestingPlayerId = -1;
        int TurnNumber = 0;
        bool bAuthorized = false;
    };

    [[nodiscard]] inline FTurnHudState BuildTurnHudState(
        int LocalPlayerId,
        int ActivePlayerId,
        int TurnNumber,
        bool bDiceRollInFlight,
        int LastDie1 = 0,
        int LastDie2 = 0)
    {
        FTurnHudState Hud;
        Hud.LocalPlayerId = LocalPlayerId;
        Hud.ActivePlayerId = ActivePlayerId;
        Hud.TurnNumber = TurnNumber;
        Hud.bDiceRollInFlight = bDiceRollInFlight;
        Hud.LastDie1 = LastDie1;
        Hud.LastDie2 = LastDie2;
        Hud.bRollButtonEnabled = (LocalPlayerId >= 0) && (LocalPlayerId == ActivePlayerId) && !bDiceRollInFlight;

        if (bDiceRollInFlight)
        {
            Hud.StatusText = "Zar atılıyor...";
        }
        else if (Hud.bRollButtonEnabled)
        {
            Hud.StatusText = "Sıra sende! Zar atabilirsin.";
        }
        else if (LocalPlayerId < 0)
        {
            Hud.StatusText = "Oyuncu bağlantısı bekleniyor.";
        }
        else if (ActivePlayerId >= 0)
        {
            Hud.StatusText = "Oyuncu " + std::to_string(ActivePlayerId) + " bekleniyor.";
        }
        else
        {
            Hud.StatusText = "Diğer oyuncu bekleniyor.";
        }

        return Hud;
    }

    [[nodiscard]] inline std::optional<FRollDiceRequest> TryCreateRollRequest(const FTurnHudState& Hud)
    {
        if (!Hud.bRollButtonEnabled ||
            Hud.LocalPlayerId < 0 ||
            Hud.LocalPlayerId != Hud.ActivePlayerId ||
            Hud.bDiceRollInFlight)
        {
            return std::nullopt;
        }

        return FRollDiceRequest{Hud.LocalPlayerId, Hud.TurnNumber, true};
    }

    [[nodiscard]] inline std::vector<int> BuildClockwiseStepPath(int FromTileIndex, int TargetTileIndex)
    {
        if (FromTileIndex < 0 || FromTileIndex >= TileCount ||
            TargetTileIndex < 0 || TargetTileIndex >= TileCount ||
            FromTileIndex == TargetTileIndex)
        {
            return {};
        }

        std::vector<int> Path;
        int Current = FromTileIndex;
        while (Current != TargetTileIndex)
        {
            Current = (Current + 1) % TileCount;
            Path.push_back(Current);
        }

        return Path;
    }
}
