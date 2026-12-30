#include "../Shared/CityDiceMovement.h"

#include <cstdlib>
#include <iostream>

namespace
{
    using CityGames::AdvanceBySteps;
    using CityGames::AdvanceTileIndex;
    using CityGames::FDiceRoll;
    using CityGames::IsValidDiceRoll;
    using CityGames::IsValidDieValue;
    using CityGames::TileCount;

    bool CheckDiceValidation()
    {
        for (int Value = 1; Value <= 6; ++Value)
        {
            if (!IsValidDieValue(Value))
            {
                std::cerr << "Rejected valid die value " << Value << '\n';
                return false;
            }
        }
        for (int Bad : {-1, 0, 7, 100})
        {
            if (IsValidDieValue(Bad) ||
                IsValidDiceRoll(FDiceRoll{Bad, 3}) ||
                IsValidDiceRoll(FDiceRoll{3, Bad}) ||
                AdvanceTileIndex(0, FDiceRoll{Bad, 2}) ||
                AdvanceTileIndex(0, FDiceRoll{2, Bad}))
            {
                std::cerr << "Accepted invalid die value " << Bad << '\n';
                return false;
            }
        }
        return true;
    }

    bool CheckMovement()
    {
        // 39 + 2 (1 + 1) -> 1, crossing start.
        const auto WrapMove = AdvanceTileIndex(39, FDiceRoll{1, 1});
        if (!WrapMove || WrapMove->TotalSteps != 2 || WrapMove->PreviousIndex != 39 ||
            WrapMove->NewIndex != 1 || !WrapMove->bPassedStart || !WrapMove->bIsDouble)
        {
            std::cerr << "Wrap move 39 + {1, 1} failed\n";
            return false;
        }

        // Normal move without crossing start.
        const auto NormalMove = AdvanceTileIndex(0, FDiceRoll{3, 4});
        if (!NormalMove || NormalMove->TotalSteps != 7 || NormalMove->NewIndex != 7 ||
            NormalMove->bPassedStart || NormalMove->bIsDouble)
        {
            std::cerr << "Normal move 0 + {3, 4} failed\n";
            return false;
        }

        // Landing exactly on start (index 0).
        const auto ExactStart = AdvanceTileIndex(35, FDiceRoll{2, 3});
        if (!ExactStart || ExactStart->NewIndex != 0 || !ExactStart->bPassedStart)
        {
            std::cerr << "Exact start landing 35 + {2, 3} failed\n";
            return false;
        }

        // Maximum roll from 39.
        const auto MaxWrap = AdvanceTileIndex(39, FDiceRoll{6, 6});
        if (!MaxWrap || MaxWrap->TotalSteps != 12 || MaxWrap->NewIndex != 11 ||
            !MaxWrap->bPassedStart || !MaxWrap->bIsDouble)
        {
            std::cerr << "Max roll wrap 39 + {6, 6} failed\n";
            return false;
        }

        // Invalid current indices and step counts.
        if (AdvanceTileIndex(-1, FDiceRoll{2, 2}) ||
            AdvanceTileIndex(TileCount, FDiceRoll{2, 2}) ||
            AdvanceBySteps(-1, 2) ||
            AdvanceBySteps(TileCount, 2) ||
            AdvanceBySteps(0, -1))
        {
            std::cerr << "Accepted invalid index or step count\n";
            return false;
        }

        if (AdvanceBySteps(39, 2) != 1)
        {
            std::cerr << "AdvanceBySteps(39, 2) != 1\n";
            return false;
        }

        return true;
    }
}

int main()
{
    if (!CheckDiceValidation() || !CheckMovement())
    {
        return EXIT_FAILURE;
    }
    std::cout << "PASS: dice validation, sum, wrap-around (39 + 2 -> 1), and invalid values verified.\n";
    return EXIT_SUCCESS;
}
