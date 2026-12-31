#include "../Shared/CityAudioModel.h"

#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>

using namespace CityGames;

int main()
{
    // Event mapping checks
    assert(MapVisualEventToSfx(EMonopolyVisualEventKind::PropertyPurchased) == ECitySfxKind::BuyProperty);
    assert(MapVisualEventToSfx(EMonopolyVisualEventKind::RentPaid) == ECitySfxKind::RentPay);
    assert(MapVisualEventToSfx(EMonopolyVisualEventKind::TaxPaid) == ECitySfxKind::RentPay);
    assert(MapVisualEventToSfx(EMonopolyVisualEventKind::TeamCashTransferred) == ECitySfxKind::RentPay);
    assert(MapVisualEventToSfx(EMonopolyVisualEventKind::BuildingConstructed) == ECitySfxKind::BuildUpgrade);
    assert(MapVisualEventToSfx(EMonopolyVisualEventKind::BuildingDestroyed) == ECitySfxKind::BuildDowngrade);
    assert(MapVisualEventToSfx(EMonopolyVisualEventKind::CardDrawn) == ECitySfxKind::CardDraw);
    assert(MapVisualEventToSfx(EMonopolyVisualEventKind::AuctionStarted) == ECitySfxKind::AuctionBid);
    assert(MapVisualEventToSfx(EMonopolyVisualEventKind::AuctionBidPlaced) == ECitySfxKind::AuctionBid);
    assert(MapVisualEventToSfx(EMonopolyVisualEventKind::AuctionResolved) == ECitySfxKind::AuctionWin);
    assert(MapVisualEventToSfx(EMonopolyVisualEventKind::PlayerJailed) == ECitySfxKind::JailBuzzer);
    assert(MapVisualEventToSfx(EMonopolyVisualEventKind::PlayerBankrupted) == ECitySfxKind::Bankrupt);
    assert(MapVisualEventToSfx(EMonopolyVisualEventKind::MatchFinished) == ECitySfxKind::Victory);
    assert(MapVisualEventToSfx(EMonopolyVisualEventKind::PassedStart) == ECitySfxKind::StartPass);
    assert(MapVisualEventToSfx(EMonopolyVisualEventKind::PawnMoved) == ECitySfxKind::None);

    FAudioMixConfig Cfg;
    FAudioCueScheduler Sched;
    float Gain = 0.0f;

    // First cue accepted with valid positive gain
    assert(Sched.TryAcceptCue(ECitySfxKind::BuyProperty, 1.0, Cfg, Gain));
    assert(Gain > 0.0f && Gain <= 1.0f);

    // Anti-spam cooldown blocks immediate duplicate
    assert(!Sched.TryAcceptCue(ECitySfxKind::BuyProperty, 1.01, Cfg, Gain));
    assert(Gain == 0.0f);

    // Different SFX kind is accepted immediately
    assert(Sched.TryAcceptCue(ECitySfxKind::DiceRoll, 1.01, Cfg, Gain));
    assert(Gain > 0.0f);

    // After cooldown, same kind accepted again
    assert(Sched.TryAcceptCue(ECitySfxKind::BuyProperty, 1.10, Cfg, Gain));

    // Mute blocks all cues
    assert(ToggleAudioMute(Cfg));
    assert(!Sched.TryAcceptCue(ECitySfxKind::Victory, 2.0, Cfg, Gain));
    assert(!ToggleAudioMute(Cfg));
    assert(Sched.TryAcceptCue(ECitySfxKind::Victory, 2.0, Cfg, Gain));

    // NaN / negative time / None rejected
    assert(!Sched.TryAcceptCue(ECitySfxKind::None, 3.0, Cfg, Gain));
    assert(!Sched.TryAcceptCue(ECitySfxKind::CardDraw, -1.0, Cfg, Gain));
    assert(!Sched.TryAcceptCue(ECitySfxKind::CardDraw, std::numeric_limits<double>::quiet_NaN(), Cfg, Gain));

    // Volume clamping & NaN rejection
    Cfg.MasterVolume = 5.0f;
    Cfg.SfxVolume = 2.0f;
    assert(Sched.TryAcceptCue(ECitySfxKind::CardDraw, 3.0, Cfg, Gain));
    assert(std::fabs(Gain - GetSfxBaseBalance(ECitySfxKind::CardDraw)) < 1e-5f);

    Cfg.MasterVolume = std::numeric_limits<float>::quiet_NaN();
    assert(!Sched.TryAcceptCue(ECitySfxKind::PawnHop, 4.0, Cfg, Gain));

    Cfg.MasterVolume = 1.0f;
    Cfg.SfxVolume = 0.85f;
    Sched.Reset();
    assert(Sched.TryAcceptCue(ECitySfxKind::BuyProperty, 0.0, Cfg, Gain));

    std::cout << "PASS: all CityAudioModel unit tests succeeded.\n";
    return EXIT_SUCCESS;
}
