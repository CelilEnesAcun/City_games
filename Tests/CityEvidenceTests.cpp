#include "../Shared/CityEndGameUi.h"
#include "../Shared/CityGameRules.h"
#include "../Shared/CityPawnVisual.h"

#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>

namespace
{
    using namespace CityGames;
    const auto Evidence = std::filesystem::path(__FILE__).parent_path().parent_path() / "Docs" / "Evidence";

    // Compare generated values at the same precision used by CityGamesMapBuilderTest.
    std::string Position(const FVec3& V)
    {
        std::ostringstream Out;
        Out << std::fixed << std::setprecision(2) << '(' << V.X << ", " << V.Y << ", " << V.Z << ')';
        return Out.str();
    }

    void RequireLine(std::istream& File, const std::string& Expected, bool Prefix = false)
    {
        std::string Line;
        if (!std::getline(File, Line))
        {
            throw std::runtime_error("Missing evidence: " + Expected);
        }
        if (!Line.empty() && Line.back() == '\r')
        {
            Line.pop_back();
        }
        if (Prefix ? Line.compare(0, Expected.size(), Expected) != 0 : Line != Expected)
        {
            throw std::runtime_error("Expected " + Expected + "\nFound " + Line);
        }
    }

    void CheckBoard()
    {
        std::ifstream Report(Evidence / "cu10-board-and-pawns-report.txt");
        RequireLine(Report, "=== CU10 Board", true);
        RequireLine(Report, "TileSize=200.00 | TileHeight=20.00 | NormalInstances=36 | CornerInstances=4", true);
        RequireLine(Report, "--- 40 Kare Merkezi ---");
        for (int Tile = 0; Tile < TileCount; ++Tile)
        {
            std::ostringstream Row;
            Row << "Tile " << std::setw(2) << std::setfill('0') << Tile
                << " | World=" << Position(TileIndexToWorldCenter(Tile).value());
            RequireLine(Report, Row.str());
        }

        RequireLine(Report, "--- Tek Piyon", true);
        for (const int Tile : {0, 1, 10, 39})
        {
            const auto Pawn = ComputePawnPlacement(0, Tile, 0, 1).value();
            std::ostringstream Row;
            Row << "Player 0 (P1) @ Tile " << std::setw(2) << std::setfill('0') << Tile
                << " | Actor=" << Position(Pawn.WorldPosition)
                << " | BottomZ=" << std::fixed << std::setprecision(2) << Pawn.BaseZ;
            RequireLine(Report, Row.str());
        }
        RequireLine(Report, "--- 5 Piyon Ayni Karede", true);
        for (int Id = 0; Id < 5; ++Id)
        {
            const auto Pawn = ComputePawnPlacement(Id, 10, Id, 5).value();
            std::ostringstream Row;
            Row << "Player " << Id << " (" << GetPawnVisualProfile(Id).value().ShortTag << ") | Slot="
                << Id << "/5 | Tile=10 | Actor=" << Position(Pawn.WorldPosition)
                << " | BottomZ=" << std::fixed << std::setprecision(2) << Pawn.BaseZ;
            RequireLine(Report, Row.str());
        }
    }

    void CheckMatch()
    {
        std::ifstream Report(Evidence / "cu10-5player-endgame-log.txt");
        RequireLine(Report, "=== CityGames Mac Raporu ===");
        RequireLine(Report, "Durum: Finished | Tur: 12/12 | AktifOyuncu: -1 | Kazanan: 0 | BitisNedeni: MaxRoundsReached");
        std::string Line;
        while (std::getline(Report, Line) && Line.find("--- Tur Gunlugu ---") != 0) {}

        auto State = MakeInitialGameState(5, 500, 12).value();
        for (int Turn = 1; Turn <= 12; ++Turn)
        {
            if (Turn == 5)
            {
                // The UE harness disconnects P4 between turns, then positions P0 for the wrap test.
                State.Players[4].bDisconnected = true;
                ReleasePlayerProperties(State, 4);
                AdvanceActivePlayerSlot(State);
                State.Players[0].TileIndex = 39;
            }
            const int Id = State.Players.at(static_cast<std::size_t>(State.ActivePlayerSlot)).PlayerId;
            const FDiceRoll Dice = Turn == 3 ? FDiceRoll{2, 3} : FDiceRoll{1, Turn <= 4 ? 2 : 1};
            const auto Result = ProcessTurn(State, {Id, Dice, Turn == 1 || Turn == 3});
            if (!Result.bAccepted || State.CompletedTurns != Turn)
            {
                throw std::runtime_error("Rejected replay at turn " + std::to_string(Turn));
            }
            std::ostringstream Row;
            Row << "Tur " << Turn << " | Oyuncu " << Id << " | Zar=(" << Dice.First << ',' << Dice.Second
                << ") | YeniKare=" << Result.NewTileIndex << " | Players=[";
            for (const auto& Player : State.Players)
            {
                Row << (Player.PlayerId == 0 ? "" : ",") << 'P' << Player.PlayerId << '@'
                    << Player.TileIndex << ":$" << Player.Balance;
            }
            Row << "] | Owners=[";
            for (std::size_t I = 0; I < State.Owners.size(); ++I)
            {
                Row << (I == 0 ? "" : ",") << State.Owners[I];
            }
            RequireLine(Report, Row.str() + "] | ", true);
        }

        const std::array<std::string, 5> Names{"Ali", "Ayse", "Deniz", "Ece", "Mert"};
        std::vector<FPlayerStandingUi> Players;
        for (const auto& P : State.Players)
        {
            const int Property = ComputeNetWorth(State, P.PlayerId) - P.Balance;
            Players.push_back({P.PlayerId, Names.at(static_cast<std::size_t>(P.PlayerId)), P.Balance,
                               Property, 0, P.bBankrupt, P.bDisconnected, 0});
        }
        const auto End = BuildEndGameScreen(EEndGameReasonUi::MaxRoundsReached, Players);
        if (!State.bFinished || State.EndReason != EGameEndReason::MaxRoundsReached ||
            State.WinnerPlayerId != 0 || End.WinnerPlayerId != State.WinnerPlayerId || !End.bShowEndScreen)
        {
            throw std::runtime_error("Server and HUD disagree on the result");
        }
        RequireLine(Report, "");
        RequireLine(Report, "--- ACityHud EndGame Ekrani Siralamasi ---");
        RequireLine(Report, "EndScreenVisible=1 | WinnerPlayerId=0 | ", true);
        for (const auto& P : End.Standings)
        {
            std::ostringstream Row;
            Row << '#' << P.Rank << " P" << P.PlayerId << " [" << P.Name << "] | Nakit=" << P.Balance
                << " | MulkDegeri=" << P.PropertyValue << " | NetDeger=" << P.NetWorth
                << " | Iflas=" << P.bBankrupt << " | Kopuk=" << P.bDisconnected;
            RequireLine(Report, Row.str());
        }
    }
}

int main()
{
    try
    {
        CheckBoard();
        CheckMatch();
        std::cout << "PASS: CU10 40 tiles, 9 pawn placements, 12 turns, ownership, winner and HUD standings.\n";
    }
    catch (const std::exception& Error)
    {
        std::cerr << Error.what() << '\n';
        return 1;
    }
}
