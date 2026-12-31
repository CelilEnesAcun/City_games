#pragma once

#include "CityRoute.h"

#include <array>
#include <cstddef>
#include <cstdint>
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

    enum class EBoardTheme
    {
        WorldTour,
        Europe,
        Turkey
    };

    [[nodiscard]] constexpr std::string_view GetBoardThemeName(EBoardTheme Theme)
    {
        switch (Theme)
        {
        case EBoardTheme::WorldTour:
            return "Dünya Turu";
        case EBoardTheme::Europe:
            return "Avrupa";
        case EBoardTheme::Turkey:
            return "Türkiye";
        }
        return "Dünya Turu";
    }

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

    // Dünya Turu (varsayılan) — tüm 40 karenin indeks, tür, grup, fiyat ve kira değerleri korunur.
    inline constexpr std::array<FTileDefinition, TileCount> WorldTourBoardTiles = {{
        {0,  "Başlangıç",            ETileKind::Start,       0,   0,   0},
        {1,  "Kahire",               ETileKind::Property,    1,  60,  10},
        {2,  "Topluluk Kasası 1",    ETileKind::Community,   0,   0,   0},
        {3,  "Kazablanka",           ETileKind::Property,    1,  60,  12},
        {4,  "Gelir Vergisi",        ETileKind::Tax,         0,   0,   0},
        {5,  "İstanbul Havalimanı",  ETileKind::Property,    9, 200,  25},
        {6,  "Buenos Aires",         ETileKind::Property,    2, 100,  16},
        {7,  "Şans Kartı 1",         ETileKind::Chance,      0,   0,   0},
        {8,  "Rio de Janeiro",       ETileKind::Property,    2, 100,  16},
        {9,  "Santiago",             ETileKind::Property,    2, 120,  20},

        {10, "Hapishane / Ziyaretçi", ETileKind::PenaltyZone, 0,   0,   0},
        {11, "Bangkok",              ETileKind::Property,    3, 140,  22},
        {12, "Copacabana Plajı",     ETileKind::Property,   10, 150,  20},
        {13, "Mumbai",               ETileKind::Property,    3, 140,  22},
        {14, "Seul",                 ETileKind::Property,    3, 160,  26},
        {15, "Heathrow Havalimanı",  ETileKind::Property,    9, 200,  25},
        {16, "Atina",                ETileKind::Property,    4, 180,  28},
        {17, "Topluluk Kasası 2",    ETileKind::Community,   0,   0,   0},
        {18, "Roma",                 ETileKind::Property,    4, 180,  28},
        {19, "İstanbul",             ETileKind::Property,    4, 200,  32},

        {20, "Ücretsiz Park",        ETileKind::FreeParking, 0,   0,   0},
        {21, "Sidney",               ETileKind::Property,    5, 220,  36},
        {22, "Şans Kartı 2",         ETileKind::Chance,      0,   0,   0},
        {23, "Auckland",             ETileKind::Property,    5, 220,  36},
        {24, "Singapur",             ETileKind::Property,    5, 240,  40},
        {25, "JFK Havalimanı",       ETileKind::Property,    9, 200,  25},
        {26, "Toronto",              ETileKind::Property,    6, 260,  44},
        {27, "Chicago",              ETileKind::Property,    6, 260,  44},
        {28, "Waikiki Sahili",       ETileKind::Property,   10, 150,  20},
        {29, "New York",             ETileKind::Property,    6, 280,  48},

        {30, "Hapishaneye Git",      ETileKind::GoToPenalty, 0,   0,   0},
        {31, "Amsterdam",            ETileKind::Property,    7, 300,  52},
        {32, "Paris",                ETileKind::Property,    7, 300,  52},
        {33, "Topluluk Kasası 3",    ETileKind::Community,   0,   0,   0},
        {34, "Londra",               ETileKind::Property,    7, 320,  56},
        {35, "Haneda Havalimanı",    ETileKind::Property,    9, 200,  25},
        {36, "Şans Kartı 3",         ETileKind::Chance,      0,   0,   0},
        {37, "Dubai",                ETileKind::Property,    8, 350,  64},
        {38, "Lüks Vergisi",         ETileKind::Tax,         0,   0,   0},
        {39, "Tokyo",                ETileKind::Property,    8, 400,  80}
    }};

    // Avrupa teması — aynı indeks, tür, grup, fiyat ve kira yapısı.
    inline constexpr std::array<FTileDefinition, TileCount> EuropeBoardTiles = {{
        {0,  "Başlangıç",                    ETileKind::Start,       0,   0,   0},
        {1,  "Belgrad",                      ETileKind::Property,    1,  60,  10},
        {2,  "Topluluk Kasası 1",            ETileKind::Community,   0,   0,   0},
        {3,  "Sofya",                        ETileKind::Property,    1,  60,  12},
        {4,  "Gelir Vergisi",                ETileKind::Tax,         0,   0,   0},
        {5,  "Frankfurt Havalimanı",         ETileKind::Property,    9, 200,  25},
        {6,  "Varşova",                      ETileKind::Property,    2, 100,  16},
        {7,  "Şans Kartı 1",                 ETileKind::Chance,      0,   0,   0},
        {8,  "Budapeşte",                    ETileKind::Property,    2, 100,  16},
        {9,  "Prag",                         ETileKind::Property,    2, 120,  20},

        {10, "Hapishane / Ziyaretçi",        ETileKind::PenaltyZone, 0,   0,   0},
        {11, "Lizbon",                       ETileKind::Property,    3, 140,  22},
        {12, "Amalfi Sahili",                ETileKind::Property,   10, 150,  20},
        {13, "Barselona",                    ETileKind::Property,    3, 140,  22},
        {14, "Madrid",                       ETileKind::Property,    3, 160,  26},
        {15, "Charles de Gaulle Havalimanı", ETileKind::Property,    9, 200,  25},
        {16, "Atina",                        ETileKind::Property,    4, 180,  28},
        {17, "Topluluk Kasası 2",            ETileKind::Community,   0,   0,   0},
        {18, "Milano",                       ETileKind::Property,    4, 180,  28},
        {19, "Roma",                         ETileKind::Property,    4, 200,  32},

        {20, "Ücretsiz Park",                ETileKind::FreeParking, 0,   0,   0},
        {21, "Kopenhag",                     ETileKind::Property,    5, 220,  36},
        {22, "Şans Kartı 2",                 ETileKind::Chance,      0,   0,   0},
        {23, "Stockholm",                    ETileKind::Property,    5, 220,  36},
        {24, "Oslo",                         ETileKind::Property,    5, 240,  40},
        {25, "Schiphol Havalimanı",          ETileKind::Property,    9, 200,  25},
        {26, "Viyana",                       ETileKind::Property,    6, 260,  44},
        {27, "Münih",                        ETileKind::Property,    6, 260,  44},
        {28, "Costa del Sol Plajı",          ETileKind::Property,   10, 150,  20},
        {29, "Berlin",                       ETileKind::Property,    6, 280,  48},

        {30, "Hapishaneye Git",              ETileKind::GoToPenalty, 0,   0,   0},
        {31, "Brüksel",                      ETileKind::Property,    7, 300,  52},
        {32, "Amsterdam",                    ETileKind::Property,    7, 300,  52},
        {33, "Topluluk Kasası 3",            ETileKind::Community,   0,   0,   0},
        {34, "Paris",                        ETileKind::Property,    7, 320,  56},
        {35, "Fiumicino Havalimanı",         ETileKind::Property,    9, 200,  25},
        {36, "Şans Kartı 3",                 ETileKind::Chance,      0,   0,   0},
        {37, "Zürih",                        ETileKind::Property,    8, 350,  64},
        {38, "Lüks Vergisi",                 ETileKind::Tax,         0,   0,   0},
        {39, "Londra",                       ETileKind::Property,    8, 400,  80}
    }};

    // Türkiye teması — aynı indeks, tür, grup, fiyat ve kira yapısı.
    inline constexpr std::array<FTileDefinition, TileCount> TurkeyBoardTiles = {{
        {0,  "Başlangıç",                 ETileKind::Start,       0,   0,   0},
        {1,  "Rize",                      ETileKind::Property,    1,  60,  10},
        {2,  "Topluluk Kasası 1",         ETileKind::Community,   0,   0,   0},
        {3,  "Trabzon",                   ETileKind::Property,    1,  60,  12},
        {4,  "Gelir Vergisi",             ETileKind::Tax,         0,   0,   0},
        {5,  "İstanbul Havalimanı",       ETileKind::Property,    9, 200,  25},
        {6,  "Erzurum",                   ETileKind::Property,    2, 100,  16},
        {7,  "Şans Kartı 1",              ETileKind::Chance,      0,   0,   0},
        {8,  "Mardin",                    ETileKind::Property,    2, 100,  16},
        {9,  "Gaziantep",                 ETileKind::Property,    2, 120,  20},

        {10, "Hapishane / Ziyaretçi",     ETileKind::PenaltyZone, 0,   0,   0},
        {11, "Kapadokya",                 ETileKind::Property,    3, 140,  22},
        {12, "Ölüdeniz Plajı",            ETileKind::Property,   10, 150,  20},
        {13, "Konya",                     ETileKind::Property,    3, 140,  22},
        {14, "Eskişehir",                 ETileKind::Property,    3, 160,  26},
        {15, "Esenboğa Havalimanı",       ETileKind::Property,    9, 200,  25},
        {16, "Çanakkale",                 ETileKind::Property,    4, 180,  28},
        {17, "Topluluk Kasası 2",         ETileKind::Community,   0,   0,   0},
        {18, "Edirne",                    ETileKind::Property,    4, 180,  28},
        {19, "Bursa",                     ETileKind::Property,    4, 200,  32},

        {20, "Ücretsiz Park",             ETileKind::FreeParking, 0,   0,   0},
        {21, "Kaş",                       ETileKind::Property,    5, 220,  36},
        {22, "Şans Kartı 2",              ETileKind::Chance,      0,   0,   0},
        {23, "Fethiye",                   ETileKind::Property,    5, 220,  36},
        {24, "Antalya",                   ETileKind::Property,    5, 240,  40},
        {25, "Adnan Menderes Havalimanı", ETileKind::Property,    9, 200,  25},
        {26, "Çeşme",                     ETileKind::Property,    6, 260,  44},
        {27, "Bodrum",                    ETileKind::Property,    6, 260,  44},
        {28, "Konyaaltı Sahili",          ETileKind::Property,   10, 150,  20},
        {29, "İzmir",                     ETileKind::Property,    6, 280,  48},

        {30, "Hapishaneye Git",           ETileKind::GoToPenalty, 0,   0,   0},
        {31, "Ankara",                    ETileKind::Property,    7, 300,  52},
        {32, "Kadıköy",                   ETileKind::Property,    7, 300,  52},
        {33, "Topluluk Kasası 3",         ETileKind::Community,   0,   0,   0},
        {34, "Beşiktaş",                  ETileKind::Property,    7, 320,  56},
        {35, "Antalya Havalimanı",        ETileKind::Property,    9, 200,  25},
        {36, "Şans Kartı 3",              ETileKind::Chance,      0,   0,   0},
        {37, "Beyoğlu",                   ETileKind::Property,    8, 350,  64},
        {38, "Lüks Vergisi",              ETileKind::Tax,         0,   0,   0},
        {39, "İstanbul",                  ETileKind::Property,    8, 400,  80}
    }};

    inline constexpr const std::array<FTileDefinition, TileCount>& DefaultBoardTiles =
        WorldTourBoardTiles;

    // Türkiye teması oynanabilir ilk sürüm sonrası güncellemeye ertelendi.
    inline constexpr std::array<EBoardTheme, 2> PlayableReleaseThemes = {{
        EBoardTheme::WorldTour,
        EBoardTheme::Europe
    }};

    [[nodiscard]] constexpr bool IsThemePlayableInCurrentRelease(EBoardTheme Theme) noexcept
    {
        return Theme == EBoardTheme::WorldTour || Theme == EBoardTheme::Europe;
    }

    [[nodiscard]] constexpr const std::array<FTileDefinition, TileCount>& GetBoardTilesForTheme(
        EBoardTheme Theme)
    {
        switch (Theme)
        {
        case EBoardTheme::WorldTour:
            return WorldTourBoardTiles;
        case EBoardTheme::Europe:
            return EuropeBoardTiles;
        case EBoardTheme::Turkey:
            return TurkeyBoardTiles;
        }
        return WorldTourBoardTiles;
    }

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

    enum class EBoardTileIconKind : std::uint8_t
    {
        Start,
        City,
        Airport,
        Beach,
        Chance,
        Community,
        IncomeTax,
        LuxuryTax,
        Jail,
        FreeParking,
        GoToJail
    };

    struct FBoardTileSurfaceSpec
    {
        int TileIndex = 0;
        ETileKind Kind = ETileKind::Start;
        int GroupId = 0;
        std::uint32_t GroupColorHex = 0xD8D4C8u;
        EBoardTileIconKind IconKind = EBoardTileIconKind::City;
        std::string_view ShortTitle;
        int DisplayPrice = 0;
        bool bHasColorBand = false;
    };

    [[nodiscard]] constexpr std::uint32_t GetTileGroupColorHex(ETileKind Kind, int GroupId) noexcept
    {
        switch (Kind)
        {
        case ETileKind::Property:
            switch (GroupId)
            {
            case 1:  return 0x8D5524u; // Kahverengi
            case 2:  return 0x38A3D1u; // Açık Mavi
            case 3:  return 0xD63E88u; // Pembe
            case 4:  return 0xE87E24u; // Turuncu
            case 5:  return 0xD63830u; // Kırmızı
            case 6:  return 0xE6B82Eu; // Sarı
            case 7:  return 0x2E9E5Bu; // Yeşil
            case 8:  return 0x255CC4u; // Lacivert
            case 9:  return 0x3B4D61u; // Havalimanı
            case 10: return 0x22A6A8u; // Plaj / Sahil
            default: return 0x7F8C8Du;
            }
        case ETileKind::Start:       return 0x27AE60u;
        case ETileKind::Chance:      return 0xF39C12u;
        case ETileKind::Community:   return 0x2980B9u;
        case ETileKind::Tax:         return 0xC0392Bu;
        case ETileKind::PenaltyZone: return 0x5D6D7Eu;
        case ETileKind::FreeParking: return 0x16A085u;
        case ETileKind::GoToPenalty: return 0xB03A2Eu;
        }
        return 0xD8D4C8u;
    }

    [[nodiscard]] constexpr EBoardTileIconKind ResolveTileIconKind(const FTileDefinition& Tile) noexcept
    {
        switch (Tile.Kind)
        {
        case ETileKind::Start:       return EBoardTileIconKind::Start;
        case ETileKind::Chance:      return EBoardTileIconKind::Chance;
        case ETileKind::Community:   return EBoardTileIconKind::Community;
        case ETileKind::FreeParking: return EBoardTileIconKind::FreeParking;
        case ETileKind::GoToPenalty: return EBoardTileIconKind::GoToJail;
        case ETileKind::PenaltyZone: return EBoardTileIconKind::Jail;
        case ETileKind::Tax:
            return (Tile.Index == 38) ? EBoardTileIconKind::LuxuryTax : EBoardTileIconKind::IncomeTax;
        case ETileKind::Property:
            if (Tile.GroupId == 9) return EBoardTileIconKind::Airport;
            if (Tile.GroupId == 10) return EBoardTileIconKind::Beach;
            return EBoardTileIconKind::City;
        }
        return EBoardTileIconKind::City;
    }

    [[nodiscard]] inline std::array<FBoardTileSurfaceSpec, TileCount> BuildBoardSurfaceSpecs(EBoardTheme Theme)
    {
        const auto& Tiles = GetBoardTilesForTheme(Theme);
        std::array<FBoardTileSurfaceSpec, TileCount> Specs{};
        for (int i = 0; i < TileCount; ++i)
        {
            const auto Slot = static_cast<std::size_t>(i);
            const FTileDefinition& Tile = Tiles[Slot];
            int DisplayPrice = 0;
            if (Tile.Kind == ETileKind::Property)
            {
                DisplayPrice = Tile.PurchasePrice;
            }
            else if (Tile.Kind == ETileKind::Tax)
            {
                DisplayPrice = (Tile.Index == 38) ? 100 : 200;
            }
            Specs[Slot] = FBoardTileSurfaceSpec{
                Tile.Index,
                Tile.Kind,
                Tile.GroupId,
                GetTileGroupColorHex(Tile.Kind, Tile.GroupId),
                ResolveTileIconKind(Tile),
                Tile.Name,
                DisplayPrice,
                (Tile.Kind == ETileKind::Property && Tile.GroupId >= 1 && Tile.GroupId <= 8)
            };
        }
        return Specs;
    }
}
