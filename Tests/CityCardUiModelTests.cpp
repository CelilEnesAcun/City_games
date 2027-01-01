// Simulate Windows min/max macros for MSVC safety.
#ifndef min
#define min(a, b) (((a) < (b)) ? (a) : (b))
#endif
#ifndef max
#define max(a, b) (((a) > (b)) ? (a) : (b))
#endif

#include "CityCardUiModel.h"

#include <cmath>
#include <cstdlib>
#include <iostream>

using namespace CityGames;

static void Expect(bool Cond, const char* Msg)
{
    if (!Cond)
    {
        std::cerr << "FAIL: " << Msg << "\n";
        std::exit(1);
    }
}

int main()
{
    const std::array<int, BuildingTierCount> Costs = {160, 100, 120, 160, 220};
    const std::array<int, BuildingTierCount> Rents = {24, 70, 180, 320, 560};

    // 1. Purchase card (affordable vs insufficient)
    {
        const auto Afford = BuildPropertyCardModel(19, "Paris", 0xE63946u, 0, 0, false, 1, 500, Costs, Rents, false, true);
        Expect(Afford.Mode == EPropertyCardMode::Purchase, "Purchase mode");
        Expect(Afford.bCanBuy && Afford.bCanPass, "Affordable purchase allows Buy and Pass");
        Expect(Afford.BuyPrice == 160 && Afford.MortgageValue == 80, "Prices computed");

        const auto Poor = BuildPropertyCardModel(19, "Paris", 0xE63946u, 0, 0, false, 1, 100, Costs, Rents, false, true);
        Expect(!Poor.bCanBuy && Poor.bCanPass, "Insufficient balance allows only Pass");
    }

    // 2. Upgrade & Sell/Mortgage card
    {
        const auto Up = BuildPropertyCardModel(19, "Paris", 0xE63946u, 2, 1, false, 2, 400, Costs, Rents, true, false);
        Expect(Up.Mode == EPropertyCardMode::Upgrade, "Upgrade mode for owner");
        Expect(Up.Tiers[0].bUnlocked && Up.Tiers[1].bIsCurrent && Up.Tiers[2].bIsNextUpgrade, "Tier flags match");
        Expect(Up.NextUpgradeCost == 120 && Up.bCanUpgrade, "Next upgrade cost and afford check");
        Expect(Up.SellValue == 130 && !Up.bCanMortgage, "Sell value computed; cannot mortgage with house");

        const auto Maxed = BuildPropertyCardModel(19, "Paris", 0xE63946u, 2, 4, false, 2, 400, Costs, Rents, true, false);
        Expect(Maxed.Mode == EPropertyCardMode::SellOrMortgage && !Maxed.bCanUpgrade && Maxed.bCanSell,
               "Max tier shows sell mode");
    }

    // 3. Toast queue & event card modal
    {
        FToastQueue Toasts;
        for (int i = 0; i < 6; ++i)
        {
            Toasts.Push(ENotificationIcon::Rent, "Msg " + std::to_string(i), 1, 2.0f);
        }
        Expect(Toasts.GetActive().size() == static_cast<std::size_t>(MaxToastNotifications), "FIFO cap enforced");
        Toasts.Tick(2.5f);
        Expect(Toasts.GetActive().empty(), "Toasts expire cleanly");

        FEventCardModal Modal;
        Modal.Show("Şans", "+200 kazandın", ENotificationIcon::Chance, 200, 3.0f);
        Expect(Modal.bVisible, "Event modal visible");
        Modal.Tick(3.5f);
        Expect(!Modal.bVisible, "Event modal auto-dismisses");
    }

    // 4. Camera state contract (FixedIsometric <-> FreeOrbit)
    {
        FCameraViewState Cam;
        Expect(Cam.Mode == ECameraViewMode::FixedIsometric, "Default FixedIsometric");
        Cam.ApplyOrbitDelta(30.0f, -10.0f, 0.2f);
        Expect(std::fabs(Cam.YawDeg - 45.0f) < 0.001f, "FixedIsometric ignores orbit delta");

        Cam.ToggleMode();
        Expect(Cam.Mode == ECameraViewMode::FreeOrbit, "Switched to FreeOrbit");
        Cam.ApplyOrbitDelta(330.0f, -100.0f, 5.0f);
        Expect(Cam.YawDeg >= 0.0f && Cam.YawDeg < 360.0f, "Yaw wrapped [0,360)");
        Expect(std::fabs(Cam.PitchDeg - FCameraViewState::MinPitchDeg) < 0.001f, "Pitch clamped");
        Expect(std::fabs(Cam.Zoom - FCameraViewState::MaxZoom) < 0.001f, "Zoom clamped");

        Cam.ResetToIsometric();
        Expect(Cam.Mode == ECameraViewMode::FixedIsometric && std::fabs(Cam.YawDeg - 45.0f) < 0.001f,
               "Reset restores FixedIsometric");
    }

    // 5. Dice roll & hop-by-hop pawn animations (wrap 39 -> 0 -> 1)
    {
        FDiceRollAnimState Dice;
        Dice.Start(3, 5, 0.5f);
        Expect(Dice.bPlaying && Dice.FinalDie1 == 3 && Dice.FinalDie2 == 5, "Dice started");
        Dice.Tick(0.6f);
        Expect(!Dice.bPlaying && std::fabs(Dice.GetNormalizedProgress() - 1.0f) < 0.001f, "Dice settled");

        FPawnHopAnimState Hop;
        Hop.StartHop(38, 4, 40, 0.16f, 32.0f);
        const auto S1 = Hop.Tick(0.08f);
        Expect(!S1.bFinished && S1.FromTile == 38 && S1.ToTile == 39 && S1.ArcHeight > 30.0f, "Hop peak mid-step");
        const auto S2 = Hop.Tick(0.24f); // elapsed 0.32 -> step 2 (0 -> 1)
        Expect(!S2.bFinished && S2.FromTile == 0 && S2.ToTile == 1 && S2.bPassedStart, "Hop wraps past Start");
        const auto S3 = Hop.Tick(1.0f);
        Expect(S3.bFinished && S3.ToTile == 2 && S3.bPassedStart, "Hop lands cleanly on tile 2");
    }

    // 6. Issue #83: 1-based player numbers and "Sıra Sende!" turn roll prompt model
    {
        Expect(ToDisplayPlayerNumber(-1) == 0, "Invalid ID maps to 0");
        Expect(ToDisplayPlayerNumber(0) == 1 && ToDisplayPlayerNumber(4) == 5, "0..4 maps to 1..5");

        const auto LocalPrompt = BuildTurnRollPromptModel(true, 0, 0, "Cüneyt", true, false, 3, 40, 2, 4);
        Expect(LocalPrompt.bVisible && LocalPrompt.bCanRoll, "Local player turn shows roll prompt");
        Expect(LocalPrompt.ActivePlayerNumber == 1 && LocalPrompt.LocalPlayerNumber == 1, "1-based numbers");
        Expect(LocalPrompt.Title == "Sıra Sende!", "Title is Sıra Sende!");
        Expect(LocalPrompt.RollButtonLabel == "Zar At [Boşluk]", "Roll button label matches");

        const auto JailPrompt = BuildTurnRollPromptModel(true, 1, 1, "Celil", true, true, 5, 40, 0, 0);
        Expect(JailPrompt.bVisible && JailPrompt.bInJail, "Jail prompt visible");
        Expect(JailPrompt.Subtitle.find("Hapistesin") != std::string::npos, "Jail subtitle mentions jail");

        const auto RemotePrompt = BuildTurnRollPromptModel(true, 1, 0, "Celil", true, false, 5, 40, 3, 3);
        Expect(!RemotePrompt.bVisible && !RemotePrompt.bCanRoll, "Opponent turn hides roll prompt");
        Expect(RemotePrompt.ActivePlayerNumber == 2 && RemotePrompt.Title == "Sıra: Celil", "Opponent title uses name");

        const auto LobbyPrompt = BuildTurnRollPromptModel(false, 0, 0, "Cüneyt", true);
        Expect(!LobbyPrompt.bVisible && !LobbyPrompt.bCanRoll, "Lobby hides roll prompt");
    }

    // 7. Issue #112: toast anti-spam deduplication for identical & camera status messages
    {
        FToastQueue Q;
        Q.Push(ENotificationIcon::DiceRoll, "Kamera: Serbest Döndürme", 0, 2.0f);
        Q.Push(ENotificationIcon::DiceRoll, "Kamera: Sabit İzometrik", 0, 2.0f);
        Q.Push(ENotificationIcon::DiceRoll, "Kamera sıfırlandı: Sabit İzometrik", 0, 1.6f);
        Expect(Q.GetActive().size() == 1, "Camera toasts replace in-place");
        Expect(Q.GetActive()[0].Text == "Kamera sıfırlandı: Sabit İzometrik", "Latest camera toast kept");

        Q.Push(ENotificationIcon::DiceRoll, "Aynı mesaj", 1, 2.0f);
        Q.Push(ENotificationIcon::DiceRoll, "Aynı mesaj", 1, 3.0f);
        Expect(Q.GetActive().size() == 2, "Duplicate identical toast replaces in-place");

        Q.Push(ENotificationIcon::DiceRoll, "T1", 1, 2.0f);
        Q.Push(ENotificationIcon::DiceRoll, "T2", 1, 2.0f);
        Q.Push(ENotificationIcon::DiceRoll, "T3", 1, 2.0f);
        Q.Push(ENotificationIcon::DiceRoll, "T4", 1, 2.0f);
        Q.Push(ENotificationIcon::DiceRoll, "T5", 1, 2.0f);
        Expect(Q.GetActive().size() == static_cast<std::size_t>(MaxToastNotifications), "Distinct toasts still cap at 4");
    }

    std::cout << "PASS: Issue #67 + #83 CityCardUiModel, turn prompt, toast queue, camera, dice and hop animations verified.\n";
    return 0;
}
