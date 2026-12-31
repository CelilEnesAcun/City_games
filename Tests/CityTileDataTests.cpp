#include "../Shared/CityTileData.h"

#include <cstdlib>
#include <iostream>
#include <vector>

namespace
{
    using CityGames::DefaultBoardTiles;
    using CityGames::ETileValidationError;
    using CityGames::FindDefaultTile;
    using CityGames::FTileDefinition;
    using CityGames::TileCount;
    using CityGames::ValidateTileDefinitions;

    std::vector<FTileDefinition> MakeDefaultVector()
    {
        return std::vector<FTileDefinition>(DefaultBoardTiles.begin(), DefaultBoardTiles.end());
    }

    bool CheckValidDefaults()
    {
        const auto Result = ValidateTileDefinitions(DefaultBoardTiles);
        if (!Result.bValid || Result.Error != ETileValidationError::None || Result.ProblemIndex != -1)
        {
            std::cerr << "Default board tiles failed validation\n";
            return false;
        }
        if (FindDefaultTile(-1) != nullptr || FindDefaultTile(TileCount) != nullptr)
        {
            std::cerr << "FindDefaultTile accepted out-of-range index\n";
            return false;
        }
        const auto* Tile0 = FindDefaultTile(0);
        const auto* Tile39 = FindDefaultTile(39);
        if (Tile0 == nullptr || Tile0->Index != 0 || Tile39 == nullptr || Tile39->Index != 39)
        {
            std::cerr << "FindDefaultTile failed for boundary indices\n";
            return false;
        }
        return true;
    }

    bool CheckMissingIndex()
    {
        auto Tiles = MakeDefaultVector();
        Tiles.erase(Tiles.begin() + 15);
        const auto Result = ValidateTileDefinitions(Tiles);
        if (Result.bValid || Result.Error != ETileValidationError::MissingIndex || Result.ProblemIndex != 15)
        {
            std::cerr << "Missing index 15 was not rejected properly\n";
            return false;
        }
        return true;
    }

    bool CheckOutOfRange()
    {
        for (int BadIndex : {-1, 40})
        {
            auto Tiles = MakeDefaultVector();
            Tiles[0].Index = BadIndex;
            const auto Result = ValidateTileDefinitions(Tiles);
            if (Result.bValid ||
                Result.Error != ETileValidationError::OutOfRangeIndex ||
                Result.ProblemIndex != BadIndex)
            {
                std::cerr << "Out-of-range index " << BadIndex << " was not rejected\n";
                return false;
            }
        }
        return true;
    }

    bool CheckDuplicateIndex()
    {
        auto Tiles = MakeDefaultVector();
        Tiles[7].Index = 6;
        const auto Result = ValidateTileDefinitions(Tiles);
        if (Result.bValid ||
            Result.Error != ETileValidationError::DuplicateIndex ||
            Result.ProblemIndex != 6)
        {
            std::cerr << "Duplicate index 6 was not rejected\n";
            return false;
        }
        return true;
    }

    bool CheckShuffledTiles()
    {
        auto Tiles = DefaultBoardTiles;
        const auto First = Tiles[1];
        Tiles[1] = Tiles[2];
        Tiles[2] = First;
        const auto Result = ValidateTileDefinitions(Tiles);
        if (Result.bValid || Result.Error != ETileValidationError::MisplacedIndex || Result.ProblemIndex != 1)
        {
            std::cerr << "Swapped tile definitions were accepted\n";
            return false;
        }
        return true;
    }

    bool CheckMalformedFields()
    {
        {
            auto Tiles = DefaultBoardTiles;
            Tiles[1].PurchasePrice = 0;
            if (ValidateTileDefinitions(Tiles).Error != ETileValidationError::InvalidPrice)
            {
                std::cerr << "Zero purchase price was accepted\n";
                return false;
            }
        }
        {
            auto Tiles = MakeDefaultVector();
            Tiles[1].Name = "";
            const auto Result = ValidateTileDefinitions(Tiles);
            if (Result.bValid ||
                Result.Error != ETileValidationError::EmptyName ||
                Result.ProblemIndex != 1)
            {
                std::cerr << "Empty tile name was not rejected\n";
                return false;
            }
        }
        {
            auto Tiles = MakeDefaultVector();
            Tiles[3].PurchasePrice = -50;
            const auto Result = ValidateTileDefinitions(Tiles);
            if (Result.bValid ||
                Result.Error != ETileValidationError::NegativeAmount ||
                Result.ProblemIndex != 3)
            {
                std::cerr << "Negative purchase price was not rejected\n";
                return false;
            }
        }
        {
            auto Tiles = MakeDefaultVector();
            Tiles[6].BaseRent = -5;
            const auto Result = ValidateTileDefinitions(Tiles);
            if (Result.bValid ||
                Result.Error != ETileValidationError::NegativeAmount ||
                Result.ProblemIndex != 6)
            {
                std::cerr << "Negative base rent was not rejected\n";
                return false;
            }
        }
        {
            auto Tiles = MakeDefaultVector();
            Tiles[1].Name = "   ";
            const auto Result = ValidateTileDefinitions(Tiles);
            if (Result.bValid ||
                Result.Error != ETileValidationError::EmptyName ||
                Result.ProblemIndex != 1)
            {
                std::cerr << "Whitespace-only tile name was not rejected\n";
                return false;
            }
        }
        {
            auto Tiles = MakeDefaultVector();
            Tiles[1].GroupId = -1;
            const auto Result = ValidateTileDefinitions(Tiles);
            if (Result.bValid ||
                Result.Error != ETileValidationError::NegativeAmount ||
                Result.ProblemIndex != 1)
            {
                std::cerr << "Negative GroupId was not rejected\n";
                return false;
            }
        }
        {
            auto Tiles = MakeDefaultVector();
            Tiles[0].PurchasePrice = 100;
            if (ValidateTileDefinitions(Tiles).Error != ETileValidationError::InvalidPrice)
            {
                std::cerr << "Non-property tile with positive price was accepted\n";
                return false;
            }
        }
        {
            auto Tiles = MakeDefaultVector();
            Tiles[0].BaseRent = 25;
            if (ValidateTileDefinitions(Tiles).Error != ETileValidationError::InvalidPrice)
            {
                std::cerr << "Non-property tile with positive rent was accepted\n";
                return false;
            }
        }
        return true;
    }
    bool CheckThemes()
    {
        using CityGames::EBoardTheme;
        using CityGames::GetBoardThemeName;
        using CityGames::GetBoardTilesForTheme;
        using CityGames::IsThemePlayableInCurrentRelease;
        using CityGames::PlayableReleaseThemes;
        using CityGames::WorldTourBoardTiles;
        using CityGames::EuropeBoardTiles;
        static_assert(PlayableReleaseThemes.size() == 2);
        static_assert(IsThemePlayableInCurrentRelease(EBoardTheme::WorldTour));
        static_assert(IsThemePlayableInCurrentRelease(EBoardTheme::Europe));
        static_assert(!IsThemePlayableInCurrentRelease(EBoardTheme::Turkey));
        const EBoardTheme Themes[3] = {
            EBoardTheme::WorldTour,
            EBoardTheme::Europe,
            EBoardTheme::Turkey
        };
        for (const EBoardTheme Theme : Themes)
        {
            const auto& Board = GetBoardTilesForTheme(Theme);
            if (GetBoardThemeName(Theme).empty() || !ValidateTileDefinitions(Board).bValid)
            {
                std::cerr << "Invalid board theme: " << GetBoardThemeName(Theme) << '\n';
                return false;
            }
            for (std::size_t Slot = 0; Slot < Board.size(); ++Slot)
            {
                if (Board[Slot].Index != DefaultBoardTiles[Slot].Index ||
                    Board[Slot].Kind != DefaultBoardTiles[Slot].Kind ||
                    Board[Slot].GroupId != DefaultBoardTiles[Slot].GroupId ||
                    Board[Slot].PurchasePrice != DefaultBoardTiles[Slot].PurchasePrice ||
                    Board[Slot].BaseRent != DefaultBoardTiles[Slot].BaseRent)
                {
                    std::cerr << "Theme mismatch at slot " << Slot << '\n';
                    return false;
                }
                for (std::size_t Other = Slot + 1; Other < Board.size(); ++Other)
                {
                    if (Board[Slot].Name == Board[Other].Name)
                    {
                        std::cerr << "Duplicate tile name in theme " << GetBoardThemeName(Theme) << '\n';
                        return false;
                    }
                }
            }
        }
        for (const std::string_view Required : {"Londra", "Paris", "İstanbul", "Roma", "Tokyo"})
        {
            bool bFound = false;
            for (const auto& Tile : WorldTourBoardTiles)
            {
                if (Tile.Name == Required)
                {
                    bFound = true;
                    break;
                }
            }
            if (!bFound)
            {
                std::cerr << "Missing required WorldTour city: " << Required << '\n';
                return false;
            }
        }
        return true;
    }
}

int main()
{
    static_assert(DefaultBoardTiles.size() == static_cast<std::size_t>(TileCount));
    if (!CheckValidDefaults() ||
        !CheckThemes() ||
        !CheckMissingIndex() ||
        !CheckOutOfRange() ||
        !CheckDuplicateIndex() ||
        !CheckShuffledTiles() ||
        !CheckMalformedFields())
    {
        return EXIT_FAILURE;
    }
    std::cout << "PASS: 40 valid tiles accepted; missing, out-of-range, duplicate, and malformed records rejected.\n";
    return EXIT_SUCCESS;
}
