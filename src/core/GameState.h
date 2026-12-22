#pragma once

#include <algorithm>

#include "core/Vec2.h"

namespace tank::core {

enum class GameScreen {
    MainMenu,
    Playing,
    Settings,
    GameOver,
};

enum class GameMode {
    Local2P,
    VsBot,
};

struct InputState {
    bool up = false;
    bool down = false;
    bool left = false;
    bool right = false;
    bool fire = false;
};

struct FrameInput {
    InputState player1;
    InputState player2;
    bool mouseLeftDown = false;
    int mouseX = 0;
    int mouseY = 0;
    bool mouseInsideCanvas = false;
    bool paused = false;
};

enum class PlayerId {
    Player1,
    Player2,
};

enum class RoundOutcome {
    None,
    Player1Wins,
    Player2Wins,
    Draw,
};

struct PlayerInput {
    PlayerId player = PlayerId::Player1;
    double moveX = 0.0;
    double moveY = 0.0;
    double aimRadians = 0.0;
    bool fire = false;
};

struct ExplosionEffect {
    Vec2 position;
    double radius = 0.0;
    double ageSeconds = 0.0;
    double durationSeconds = 0.4;
};

enum class RuleSet {
    Classic,
    Feast,
};

// Neutral defaults; every field is clamped whenever a card is applied.
inline constexpr int kMinSanity = -180;
enum class SupplyKind { Repair, Overdrive };
struct Supply {
    Vec2 pos;
    SupplyKind kind;
};
struct Lightning {
    Vec2 pos;
    double remaining;
    static constexpr double warning = 2.2;
    static constexpr double radius = 35.0;
};

struct TankModifiers {
    float moveSpeedMult = 1.0f;   // 0.6..1.8
    float turnSpeedMult = 1.0f;   // 0.6..1.8
    float bulletSpeedMult = 1.0f; // 0.7..1.8
    float cooldownMult = 1.0f;    // 0.45..1.5
    int bonusMaxBounces = 0;      // 0..5
    int bonusMaxBullets = 0;      // 0..5
    int bonusMaxHp = 0;           // 0..4
    int barrelLevel = 0;
};

enum class CardId {
    SwiftTreads,
    HighVelocity,
    RapidFire,
    ExtraBounce,
    ExpandedMag,
    TwinBarrel,
    WineFrenzy,
    AbyssArmor,
};

// Scheme B draft stages: the loser picks a catch-up normal card first, then
// the winner may take a cursed pact.
enum class DraftStage {
    None,
    LoserNormal,
    WinnerPact,
};

inline bool isCursedCard(CardId card)
{
    return card == CardId::WineFrenzy || card == CardId::AbyssArmor;
}

inline void applyCard(CardId card, TankModifiers &mod, int &sanity)
{
    switch (card) {
    case CardId::SwiftTreads:
        mod.moveSpeedMult *= 1.20f;
        mod.turnSpeedMult *= 1.20f;
        break;
    case CardId::HighVelocity:
        mod.bulletSpeedMult *= 1.25f;
        break;
    case CardId::RapidFire:
        mod.cooldownMult *= 0.78f;
        break;
    case CardId::ExtraBounce:
        mod.bonusMaxBounces += 2;
        break;
    case CardId::ExpandedMag:
        mod.bonusMaxBullets += 2;
        break;
    case CardId::TwinBarrel:
        if (mod.barrelLevel == 0) mod.cooldownMult *= 1.15f;
        mod.barrelLevel = std::min(3, mod.barrelLevel + 1);
        break;
    case CardId::WineFrenzy:
        mod.cooldownMult *= 0.72f;
        mod.bulletSpeedMult *= 1.15f;
        sanity -= 30;
        break;
    case CardId::AbyssArmor:
        mod.bonusMaxHp += 1;
        mod.bonusMaxBounces += 1;
        sanity -= 28;
        break;
    }

    mod.moveSpeedMult = std::clamp(mod.moveSpeedMult, 0.6f, 1.8f);
    mod.turnSpeedMult = std::clamp(mod.turnSpeedMult, 0.6f, 1.8f);
    mod.bulletSpeedMult = std::clamp(mod.bulletSpeedMult, 0.7f, 1.8f);
    mod.cooldownMult = std::clamp(mod.cooldownMult, 0.45f, 1.5f);
    mod.bonusMaxBounces = std::clamp(mod.bonusMaxBounces, 0, 5);
    mod.bonusMaxBullets = std::clamp(mod.bonusMaxBullets, 0, 5);
    mod.bonusMaxHp = std::clamp(mod.bonusMaxHp, 0, 4);
    sanity = std::clamp(sanity, kMinSanity, 100);
}

} // namespace tank::core
