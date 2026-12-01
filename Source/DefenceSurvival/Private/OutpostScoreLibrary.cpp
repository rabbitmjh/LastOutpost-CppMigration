#include "OutpostScoreLibrary.h"

void UOutpostScoreLibrary::CalculateVictoryScore(
    int32 AssaultAmmo, int32 PistolAmmo, int32 ShotgunAmmo, int32 GrenadeCount, int32 AirStrikeCount,
    int32& AssaultScore, int32& PistolScore, int32& ShotgunScore, int32& GrenadeScore, int32& AirStrikeScore,
    int32& TotalScore)
{
    // Preserve the Blueprint's 32-bit integer results even when a supplied count wraps.
    const uint32 Assault = static_cast<uint32>(AssaultAmmo) * 2u;
    const uint32 Pistol = static_cast<uint32>(PistolAmmo) * 3u;
    const uint32 Shotgun = static_cast<uint32>(ShotgunAmmo) * 6u;
    const uint32 Grenade = static_cast<uint32>(GrenadeCount) * 300u;
    const uint32 AirStrike = static_cast<uint32>(AirStrikeCount) * 1000u;

    AssaultScore = static_cast<int32>(Assault);
    PistolScore = static_cast<int32>(Pistol);
    ShotgunScore = static_cast<int32>(Shotgun);
    GrenadeScore = static_cast<int32>(Grenade);
    AirStrikeScore = static_cast<int32>(AirStrike);
    TotalScore = static_cast<int32>(Assault + Pistol + Shotgun + Grenade + AirStrike);
}
