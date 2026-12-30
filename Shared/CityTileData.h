#pragma once

#include "CityRoute.h"

#include <array>
#include <cstddef>
#include <string_view>
#include <vector>

namespace CityGames
{
    enum class ETileKind
    {
        Start,
        Property,
        Tax,
        Chance,
        Community,
        FreeParking,
        GoToPenalty,
        PenaltyZone
    };

    struct FTileDefinition
    {
        int Index;
        std::string_view Name;
        ETileKind Kind;
        int GroupId;
        int PurchasePrice;
        int BaseRent;
    };

    enum class ETileValidationError
    {
        None,
        WrongCount,
        OutOfRangeIndex,
        DuplicateIndex,
        MissingIndex,
        EmptyName,
        NegativeAmount,
        MisplacedIndex,
        InvalidPrice
    };

    struct FTileValidationResult
    {
        bool bValid;
        ETileValidationError Error;
        int ProblemIndex;
    };

    // Original temporary tile definitions for the 40-tile clockwise city route.
    inline constexpr std::array<FTileDefinition, TileCount> DefaultBoardTiles = {{
        {0,  "Baslangic Meydani",   ETileKind::Start,       0,   0,   0},
        {1,  "Kiyi Sokagi",         ETileKind::Property,    1,  60,  10},
        {2,  "Sehir Fonu 1",        ETileKind::Community,   0,   0,   0},
        {3,  "Liman Yolu",          ETileKind::Property,    1,  60,  12},
        {4,  "Belediye Vergisi",    ETileKind::Tax,         0,   0,   0},
        {5,  "Kuzey Istasyonu",     ETileKind::Property,    9, 200,  25},
        {6,  "Cinarcik Caddesi",    ETileKind::Property,    2, 100,  16},
        {7,  "Sans Karti 1",        ETileKind::Chance,      0,   0,   0},
        {8,  "Dereboyu Sokagi",     ETileKind::Property,    2, 100,  16},
        {9,  "Kemerli Meydan",      ETileKind::Property,    2, 120,  20},

        {10, "Bekleme Alani",       ETileKind::PenaltyZone, 0,   0,   0},
        {11, "Gunesli Bulvari",     ETileKind::Property,    3, 140,  22},
        {12, "Elektrik Dagitim",    ETileKind::Property,   10, 150,  20},
        {13, "Zeytinlik Yolu",      ETileKind::Property,    3, 140,  22},
        {14, "Tepelik Caddesi",     ETileKind::Property,    3, 160,  26},
        {15, "Dogu Istasyonu",      ETileKind::Property,    9, 200,  25},
        {16, "Palmiye Sokagi",      ETileKind::Property,    4, 180,  28},
        {17, "Sehir Fonu 2",        ETileKind::Community,   0,   0,   0},
        {18, "Sahil Bulvari",       ETileKind::Property,    4, 180,  28},
        {19, "Fenerli Yokus",       ETileKind::Property,    4, 200,  32},

        {20, "Sehir Parki",         ETileKind::FreeParking, 0,   0,   0},
        {21, "Kiziltepe Caddesi",   ETileKind::Property,    5, 220,  36},
        {22, "Sans Karti 2",        ETileKind::Chance,      0,   0,   0},
        {23, "Ruzgarli Sokak",      ETileKind::Property,    5, 220,  36},
        {24, "Kale Meydani",        ETileKind::Property,    5, 240,  40},
        {25, "Guney Istasyonu",     ETileKind::Property,    9, 200,  25},
        {26, "Lalezar Bulvari",     ETileKind::Property,    6, 260,  44},
        {27, "Cicekci Yolu",        ETileKind::Property,    6, 260,  44},
        {28, "Su Isleri",           ETileKind::Property,   10, 150,  20},
        {29, "Koru Caddesi",        ETileKind::Property,    6, 280,  48},

        {30, "Trafik Cezasi",       ETileKind::GoToPenalty, 0,   0,   0},
        {31, "Atolyeler Caddesi",   ETileKind::Property,    7, 300,  52},
        {32, "Tasarim Sokagi",      ETileKind::Property,    7, 300,  52},
        {33, "Sehir Fonu 3",        ETileKind::Community,   0,   0,   0},
        {34, "Merkez Bulvari",      ETileKind::Property,    7, 320,  56},
        {35, "Bati Istasyonu",      ETileKind::Property,    9, 200,  25},
        {36, "Sans Karti 3",        ETileKind::Chance,      0,   0,   0},
        {37, "Kule Meydani",        ETileKind::Property,    8, 350,  64},
        {38, "Hizmet Vergisi",      ETileKind::Tax,         0,   0,   0},
        {39, "Panorama Tepesi",     ETileKind::Property,    8, 400,  80}
    }};

    [[nodiscard]] constexpr bool HasNonWhitespace(std::string_view Text)
    {
        for (char Ch : Text)
        {
            if (Ch != ' ' && Ch != '\t' && Ch != '\n' &&
                Ch != '\r' && Ch != '\v' && Ch != '\f')
            {
                return true;
            }
        }
        return false;
    }

    [[nodiscard]] inline FTileValidationResult ValidateTileDefinitions(
        const std::vector<FTileDefinition>& Tiles)
    {
        std::array<bool, TileCount> Seen{};
        for (const auto& Tile : Tiles)
        {
            if (Tile.Index < 0 || Tile.Index >= TileCount)
            {
                return FTileValidationResult{false, ETileValidationError::OutOfRangeIndex, Tile.Index};
            }
            if (!HasNonWhitespace(Tile.Name))
            {
                return FTileValidationResult{false, ETileValidationError::EmptyName, Tile.Index};
            }
            if (Tile.GroupId < 0 || Tile.PurchasePrice < 0 || Tile.BaseRent < 0)
            {
                return FTileValidationResult{false, ETileValidationError::NegativeAmount, Tile.Index};
            }
            if (Tile.Kind == ETileKind::Property && Tile.PurchasePrice == 0)
            {
                return FTileValidationResult{false, ETileValidationError::InvalidPrice, Tile.Index};
            }
            if (Tile.Kind != ETileKind::Property && (Tile.PurchasePrice > 0 || Tile.BaseRent > 0))
            {
                return FTileValidationResult{false, ETileValidationError::InvalidPrice, Tile.Index};
            }
            const auto Slot = static_cast<std::size_t>(Tile.Index);
            if (Seen[Slot])
            {
                return FTileValidationResult{false, ETileValidationError::DuplicateIndex, Tile.Index};
            }
            Seen[Slot] = true;
        }

        for (int Index = 0; Index < TileCount; ++Index)
        {
            if (!Seen[static_cast<std::size_t>(Index)])
            {
                return FTileValidationResult{false, ETileValidationError::MissingIndex, Index};
            }
        }

        if (Tiles.size() != static_cast<std::size_t>(TileCount))
        {
            return FTileValidationResult{false, ETileValidationError::WrongCount, static_cast<int>(Tiles.size())};
        }

        // Purchases and movement address the array by slot, not by searching for Index.
        for (int Index = 0; Index < TileCount; ++Index)
        {
            if (Tiles[static_cast<std::size_t>(Index)].Index != Index)
            {
                return FTileValidationResult{false, ETileValidationError::MisplacedIndex, Index};
            }
        }
        return FTileValidationResult{true, ETileValidationError::None, -1};
    }

    [[nodiscard]] inline FTileValidationResult ValidateTileDefinitions(
        const std::array<FTileDefinition, TileCount>& Tiles)
    {
        return ValidateTileDefinitions(std::vector<FTileDefinition>(Tiles.begin(), Tiles.end()));
    }

    [[nodiscard]] constexpr const FTileDefinition* FindDefaultTile(int TileIndex)
    {
        if (TileIndex < 0 || TileIndex >= TileCount)
        {
            return nullptr;
        }
        return &DefaultBoardTiles[static_cast<std::size_t>(TileIndex)];
    }
}
