#include "../Shared/CityNetworkDiff.h"

#include <cstdlib>
#include <iostream>
#include <vector>

namespace
{
    using CityGames::EDiffField;
    using CityGames::FindFirstTurnDiff;
    using CityGames::FTurnSnapshot;

    std::vector<FTurnSnapshot> MakeSampleLog()
    {
        FTurnSnapshot T1{};
        T1.TurnNumber = 1;
        T1.ActivePlayerId = 0;
        T1.Owners.fill(-1);
        T1.Players = {
            {0, 6, 1400},
            {1, 0, 1500}
        };
        T1.Owners[6] = 0;

        FTurnSnapshot T2 = T1;
        T2.TurnNumber = 2;
        T2.ActivePlayerId = 1;
        T2.Players[1].TileIndex = 6;
        T2.Players[1].Balance = 1484;
        T2.Players[0].Balance = 1416;

        return {T1, T2};
    }

    bool CheckMatchingLogs()
    {
        const auto A = MakeSampleLog();
        const auto B = MakeSampleLog();
        if (FindFirstTurnDiff(A, B).has_value())
        {
            std::cerr << "Matching logs reported a diff\n";
            return false;
        }
        return true;
    }

    bool CheckFieldDiffs()
    {
        // Active player (turn order) diff.
        {
            const auto A = MakeSampleLog();
            auto B = MakeSampleLog();
            B[1].ActivePlayerId = 0;
            const auto Diff = FindFirstTurnDiff(A, B);
            if (!Diff || Diff->Field != EDiffField::ActivePlayer || Diff->RecordIndex != 1 ||
                Diff->ExpectedValue != 1 || Diff->ActualValue != 0)
            {
                std::cerr << "Failed to detect ActivePlayer diff\n";
                return false;
            }
        }
        // Player ID diff.
        {
            const auto A = MakeSampleLog();
            auto B = MakeSampleLog();
            B[0].Players[1].PlayerId = 2;
            const auto Diff = FindFirstTurnDiff(A, B);
            if (!Diff || Diff->Field != EDiffField::PlayerId || Diff->RecordIndex != 0 ||
                Diff->ExpectedValue != 1 || Diff->ActualValue != 2)
            {
                std::cerr << "Failed to detect PlayerId diff\n";
                return false;
            }
        }
        // Tile index diff.
        {
            const auto A = MakeSampleLog();
            auto B = MakeSampleLog();
            B[1].Players[1].TileIndex = 7;
            const auto Diff = FindFirstTurnDiff(A, B);
            if (!Diff || Diff->Field != EDiffField::TileIndex || Diff->RecordIndex != 1 ||
                Diff->SubjectId != 1 || Diff->ExpectedValue != 6 || Diff->ActualValue != 7)
            {
                std::cerr << "Failed to detect TileIndex diff\n";
                return false;
            }
        }
        // Balance diff.
        {
            const auto A = MakeSampleLog();
            auto B = MakeSampleLog();
            B[1].Players[0].Balance = 1400;
            const auto Diff = FindFirstTurnDiff(A, B);
            if (!Diff || Diff->Field != EDiffField::Balance || Diff->RecordIndex != 1 ||
                Diff->SubjectId != 0 || Diff->ExpectedValue != 1416 || Diff->ActualValue != 1400)
            {
                std::cerr << "Failed to detect Balance diff\n";
                return false;
            }
        }
        // Ownership diff.
        {
            const auto A = MakeSampleLog();
            auto B = MakeSampleLog();
            B[0].Owners[6] = 1;
            const auto Diff = FindFirstTurnDiff(A, B);
            if (!Diff || Diff->Field != EDiffField::Ownership || Diff->RecordIndex != 0 ||
                Diff->TurnNumber != 1 || Diff->SubjectId != 6 ||
                Diff->ExpectedValue != 0 || Diff->ActualValue != 1 || Diff->Message.empty())
            {
                std::cerr << "Failed to detect Ownership diff\n";
                return false;
            }
        }
        // Multiple diffs -> must return the earliest one.
        {
            const auto A = MakeSampleLog();
            auto B = MakeSampleLog();
            B[0].Players[0].Balance = 999;
            B[1].Owners[6] = 1;
            const auto Diff = FindFirstTurnDiff(A, B);
            if (!Diff || Diff->Field != EDiffField::Balance || Diff->RecordIndex != 0)
            {
                std::cerr << "Did not report earliest diff first\n";
                return false;
            }
        }
        // Turn count diff.
        {
            const auto A = MakeSampleLog();
            auto B = MakeSampleLog();
            B.pop_back();
            const auto Diff = FindFirstTurnDiff(A, B);
            if (!Diff || Diff->Field != EDiffField::TurnCount ||
                Diff->ExpectedValue != 2 || Diff->ActualValue != 1)
            {
                std::cerr << "Failed to detect TurnCount diff\n";
                return false;
            }
        }
        return true;
    }
}

int main()
{
    if (!CheckMatchingLogs() || !CheckFieldDiffs())
    {
        return EXIT_FAILURE;
    }
    std::cout << "PASS: network turn log comparator detects first diff in player, turn, index, balance, and ownership.\n";
    return EXIT_SUCCESS;
}
