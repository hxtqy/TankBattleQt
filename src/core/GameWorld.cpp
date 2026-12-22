#include "core/GameWorld.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace tank::core {
namespace {

constexpr double kRoundEndDelaySeconds = 0.5;
constexpr double kExplosionDurationSeconds = 0.4;
constexpr int kBulletDamage = 1;
constexpr int kNaturalSanityDrain = 15;
constexpr std::uint32_t kInitialSeed = 0x5EED1234u;
constexpr double kPi = 3.14159265358979323846;

constexpr CardId kNormalCards[6] = {
    CardId::SwiftTreads, CardId::HighVelocity, CardId::RapidFire,
    CardId::ExtraBounce, CardId::ExpandedMag, CardId::TwinBarrel,
};
constexpr CardId kCursedCards[2] = {CardId::WineFrenzy, CardId::AbyssArmor};

} // namespace

GameWorld::GameWorld()
{
    resetMatch();
}

void GameWorld::resetMatch()
{
    scores_ = {0, 0};
    roundNumber_ = 1;
    paused_ = false;
    nextSeed_ = kInitialSeed;
    roundStarted_ = false;
    modifiers_ = {};
    sanity_ = {100, 100};
    clearDraft();
    worldRng_ = kInitialSeed;
    bot_.reset();
    resetRound();
}

void GameWorld::setMode(GameMode mode)
{
    mode_ = mode;
    bot_.reset();
    resetMatch();
}

void GameWorld::setRuleSet(RuleSet ruleSet)
{
    ruleSet_ = ruleSet;
    resetMatch();
}

void GameWorld::updateRules(float fireCooldownSec, int tankMaxHp)
{
    const double cooldown = std::isfinite(fireCooldownSec)
        ? std::max(0.05, static_cast<double>(fireCooldownSec))
        : 0.05;
    config_.fireCooldownSec = cooldown;
    config_.tankMaxHp = std::clamp(tankMaxHp, 1, 10);
}

void GameWorld::resetRound(std::optional<std::uint32_t> seed)
{
    if (roundStarted_ && roundOutcome_ != RoundOutcome::None) {
        ++roundNumber_;
    }

    const std::uint32_t actualSeed = seed.has_value() ? *seed : nextSeed_++;
    maze_ = Maze(actualSeed, config_.mazeCols, config_.mazeRows,
                 config_.mazeCellSize, config_.mazeWallThickness,
                 config_.mazeLoopRatio);
    const auto spawns = maze_.pickSpawnPair(actualSeed);

    if (ruleSet_ != RuleSet::Feast) {
        modifiers_ = {};
        sanity_ = {100, 100};
    }

    for (std::size_t i = 0; i < tanks_.size(); ++i) {
        Tank &t = tanks_[i];
        t.id = static_cast<int>(i) + 1;
        t.pos = i == 0 ? spawns.first : spawns.second;
        t.angle = i == 0 ? 0.0 : kPi;
        const int maxHp = config_.tankMaxHp
            + (ruleSet_ == RuleSet::Feast ? modifiers_[i].bonusMaxHp : 0);
        t.maxHp = maxHp;
        t.hp = maxHp;
        t.alive = true;
        t.fireCooldownSec = 0.0;
        t.activeBullets = 0;
    }

    bullets_.clear();
    explosions_.clear();
    bot_.reset();
    clearDraft();
    roundEndTimerSec_ = 0.0;
    roundOutcome_ = RoundOutcome::None;
    roundStarted_ = true;
}

void GameWorld::togglePause()
{
    paused_ = !paused_;
}

std::size_t GameWorld::tankIndex(PlayerId id)
{
    return id == PlayerId::Player2 ? 1u : 0u;
}

Tank &GameWorld::tank(PlayerId id)
{
    return tanks_[tankIndex(id)];
}

const Tank &GameWorld::tank(PlayerId id) const
{
    return tanks_[tankIndex(id)];
}

void GameWorld::step(double dt, const PlayerInput &p1, const PlayerInput &p2)
{
    if (paused_) {
        return;
    }
    if (dt > MaxFrameDtSeconds) {
        dt = MaxFrameDtSeconds;
    }
    if (!(dt > 0.0)) {
        return;
    }

    updateExplosions(dt);
    if (roundOutcome_ != RoundOutcome::None) {
        return;
    }

    Tank &t1 = tanks_[0];
    Tank &t2 = tanks_[1];

    PlayerInput p2Effective = p2;
    if (mode_ == GameMode::VsBot && t2.alive) {
        p2Effective = bot_.computeInput(static_cast<float>(dt), t2, t1, maze_, config_,
                                        bullets_);
    }

    if (t1.alive) {
        t1.applyMovement(static_cast<float>(dt), p1, config_, maze_.walls(),
                         static_cast<float>(effectiveMoveSpeedMult(0)),
                         static_cast<float>(effectiveTurnSpeedMult(0)));
    }
    if (t2.alive) {
        t2.applyMovement(static_cast<float>(dt), p2Effective, config_, maze_.walls(),
                         static_cast<float>(effectiveMoveSpeedMult(1)),
                         static_cast<float>(effectiveTurnSpeedMult(1)));
    }

    if (t1.alive && t2.alive) {
        Tank::resolveTankOverlap(t1, t2, static_cast<float>(config_.tankRadius),
                                 maze_.walls());
    }

    tryFire(t1, p1);
    tryFire(t2, p2Effective);

    updateBullets(dt);
    updateRoundEnd(dt);
}

void GameWorld::tryFire(Tank &tank, const PlayerInput &input)
{
    if (!tank.alive || !input.fire) {
        return;
    }
    if (tank.fireCooldownSec > 0.0) {
        return;
    }

    const std::size_t index = tank.id == tanks_[1].id ? 1u : 0u;
    const TankModifiers &mod = modifiers_[index];
    const double cooldownSec = effectiveCooldownSec(index);
    const double bulletSpeed =
        static_cast<double>(config_.bulletSpeed) * effectiveBulletSpeedMult(index);
    const int ammoCap = config_.maxActiveBullets + mod.bonusMaxBullets;
    const int bounceLimit = config_.bulletMaxBounces + mod.bonusMaxBounces;

    // No shot means no backfire. Each barrel still checks the remaining slots.
    if (tank.activeBullets >= ammoCap) {
        return;
    }
    Vec2 muzzleHit;
    if (Bullet::isMuzzleBlocked(tank, config_, maze_.walls(), &muzzleHit)) {
        // Barrel is pressed into a wall: the shot backfires instead of
        // spawning a bullet that would bounce off the wall. Checked once on
        // the center barrel even when doubleShot is active, so one trigger
        // press never deals double self-damage.
        ExplosionEffect explosion;
        explosion.position = muzzleHit;
        explosion.radius = std::max(config_.tankRadius, config_.bulletRadius * 3.0);
        explosion.ageSeconds = 0.0;
        explosion.durationSeconds = kExplosionDurationSeconds;
        explosions_.push_back(explosion);

        tank.fireCooldownSec = cooldownSec;
        damageTank(tank, kBulletDamage);
        return;
    }

    auto fireAtAngle = [&](double angle) -> bool {
        if (tank.activeBullets >= ammoCap) {
            return false;
        }
        Tank aimed = tank;
        aimed.angle = angle;
        if (Bullet::isMuzzleBlocked(aimed, config_, maze_.walls(), nullptr)) {
            return false;
        }
        const Vec2 muzzle = Bullet::computeMuzzleSpawn(aimed, config_, maze_.walls());
        const Vec2 direction{std::cos(angle), std::sin(angle)};

        Bullet bullet;
        bullet.ownerId = tank.id;
        bullet.pos = muzzle;
        bullet.vel = direction * bulletSpeed;
        bullet.radius = config_.bulletRadius;
        bullet.age = 0.0;
        bullet.bounces = 0;
        bullet.maxBounces = bounceLimit;
        bullet.alive = true;

        bullets_.push_back(bullet);
        ++tank.activeBullets;
        return true;
    };

    int fired = 0;
    if (mod.doubleShot) {
        constexpr double kTwinSpreadRadians = 0.10;
        if (fireAtAngle(tank.angle - kTwinSpreadRadians)) {
            ++fired;
        }
        if (fireAtAngle(tank.angle + kTwinSpreadRadians)) {
            ++fired;
        }
    } else if (fireAtAngle(tank.angle)) {
        ++fired;
    }

    if (fired > 0) {
        tank.fireCooldownSec = cooldownSec;

        // Low-sanity recoil (Feast only, never on a blocked-muzzle backfire):
        // pushes the tank backward in wall/bounds-safe substeps.
        if (ruleSet_ == RuleSet::Feast && sanity_[index] < 60) {
            const PlayerId shooterId =
                index == 0 ? PlayerId::Player1 : PlayerId::Player2;
            float dist = 6.0f + 10.0f * distortionLevel(shooterId);
            if (mod.doubleShot) {
                dist = std::min(dist * 1.25f, 20.0f);
            }
            const Vec2 backward{-std::cos(tank.angle), -std::sin(tank.angle)};
            tank.applyDisplacement(backward * static_cast<double>(dist),
                                   static_cast<float>(config_.tankRadius),
                                   maze_.walls(), maze_.worldWidth(),
                                   maze_.worldHeight());
        }
    }
}

void GameWorld::releaseBullet(int ownerId)
{
    for (Tank &tank : tanks_) {
        if (tank.id == ownerId) {
            if (tank.activeBullets > 0) {
                --tank.activeBullets;
            }
            return;
        }
    }
}

void GameWorld::damageTank(Tank &tank, int amount)
{
    if (!tank.alive) {
        return;
    }

    tank.hp -= amount;
    if (tank.hp > 0) {
        return;
    }

    tank.hp = 0;
    tank.alive = false;

    ExplosionEffect explosion;
    explosion.position = tank.pos;
    explosion.radius = config_.tankRadius * 2.0;
    explosion.ageSeconds = 0.0;
    explosion.durationSeconds = kExplosionDurationSeconds;
    explosions_.push_back(explosion);
}

void GameWorld::updateBullets(double dt)
{
    for (Bullet &bullet : bullets_) {
        if (!bullet.alive) {
            continue;
        }

        bullet.step(static_cast<float>(dt), config_, maze_.walls());
        if (!bullet.alive) {
            releaseBullet(bullet.ownerId);
            continue;
        }

        for (Tank &tank : tanks_) {
            if (!bullet.canHitTank(tank, config_)) {
                continue;
            }
            damageTank(tank, kBulletDamage);
            bullet.alive = false;
            releaseBullet(bullet.ownerId);
            break;
        }
    }

    bullets_.erase(
        std::remove_if(bullets_.begin(), bullets_.end(),
                       [](const Bullet &bullet) { return !bullet.alive; }),
        bullets_.end());
}

void GameWorld::updateExplosions(double dt)
{
    for (ExplosionEffect &explosion : explosions_) {
        explosion.ageSeconds += dt;
    }
    explosions_.erase(
        std::remove_if(explosions_.begin(), explosions_.end(),
                       [](const ExplosionEffect &explosion) {
                           return explosion.ageSeconds >= explosion.durationSeconds;
                       }),
        explosions_.end());
}

void GameWorld::updateRoundEnd(double dt)
{
    if (roundOutcome_ != RoundOutcome::None) {
        return;
    }

    const bool anyDead = !tanks_[0].alive || !tanks_[1].alive;
    if (!anyDead) {
        roundEndTimerSec_ = 0.0;
        return;
    }

    if (roundEndTimerSec_ <= 0.0) {
        roundEndTimerSec_ = kRoundEndDelaySeconds;
    }
    roundEndTimerSec_ -= dt;
    if (roundEndTimerSec_ <= 0.0) {
        roundEndTimerSec_ = 0.0;
        lockRoundOutcome();
    }
}

void GameWorld::lockRoundOutcome()
{
    if (roundOutcome_ != RoundOutcome::None) {
        return;
    }

    const bool p1Alive = tanks_[0].alive;
    const bool p2Alive = tanks_[1].alive;
    if (!p1Alive && !p2Alive) {
        roundOutcome_ = RoundOutcome::Draw;
    } else if (!p2Alive) {
        roundOutcome_ = RoundOutcome::Player1Wins;
    } else if (!p1Alive) {
        roundOutcome_ = RoundOutcome::Player2Wins;
    } else {
        return;
    }

    if (roundOutcome_ == RoundOutcome::Player1Wins) {
        ++scores_[0];
    } else if (roundOutcome_ == RoundOutcome::Player2Wins) {
        ++scores_[1];
    }
    roundEndTimerSec_ = 0.0;

    if (ruleSet_ == RuleSet::Feast && roundOutcome_ != RoundOutcome::Draw) {
        // Every non-draw Feast round drains sanity from both players.
        sanity_[0] = std::clamp(sanity_[0] - kNaturalSanityDrain, 0, 100);
        sanity_[1] = std::clamp(sanity_[1] - kNaturalSanityDrain, 0, 100);

        const bool p1Won = roundOutcome_ == RoundOutcome::Player1Wins;
        const PlayerId winner = p1Won ? PlayerId::Player1 : PlayerId::Player2;
        const PlayerId loser = p1Won ? PlayerId::Player2 : PlayerId::Player1;

        if (mode_ == GameMode::Local2P) {
            // Scheme B: loser picks a normal catch-up card first, then the
            // winner decides on a cursed pact.
            draftStage_ = DraftStage::LoserNormal;
            pendingDraftPlayer_ = loser;
            generateNormalDraftChoices();
        } else if (!p1Won) {
            // VsBot, P1 lost: P1 gets the normal catch-up draft; the bot's
            // winner-side pact roll happens when P1's draft resolves.
            draftStage_ = DraftStage::LoserNormal;
            pendingDraftPlayer_ = PlayerId::Player1;
            generateNormalDraftChoices();
        } else {
            // VsBot, P1 won: the bot (loser) immediately takes one random
            // normal card to catch up, then P1 decides on a cursed pact.
            autoPickBotNormalCard();
            draftStage_ = DraftStage::WinnerPact;
            pendingDraftPlayer_ = PlayerId::Player1;
            generatePactDraftChoices();
        }
    }
}

const TankModifiers &GameWorld::playerModifiers(PlayerId id) const
{
    return modifiers_[tankIndex(id)];
}

int GameWorld::playerSanity(PlayerId id) const
{
    return sanity_[tankIndex(id)];
}

float GameWorld::distortionLevel(PlayerId id) const
{
    if (ruleSet_ != RuleSet::Feast) {
        return 0.0f;
    }
    const int sanity = sanity_[tankIndex(id)];
    if (sanity >= 60) {
        return 0.0f;
    }
    return std::clamp(static_cast<float>(60 - sanity) / 60.0f, 0.0f, 1.0f);
}

bool GameWorld::selectDraftCard(CardId card)
{
    if (draftStage_ == DraftStage::None) {
        return false;
    }
    if (std::find(draftChoices_.begin(), draftChoices_.end(), card) == draftChoices_.end()) {
        return false;
    }

    const std::size_t index = tankIndex(pendingDraftPlayer_);
    applyCard(card, modifiers_[index], sanity_[index]);
    return advanceDraft();
}

bool GameWorld::skipDraft()
{
    if (draftStage_ == DraftStage::None) {
        return false;
    }
    return advanceDraft();
}

bool GameWorld::advanceDraft()
{
    if (draftStage_ == DraftStage::LoserNormal) {
        if (mode_ == GameMode::Local2P) {
            // Stage 2: the winner gets the cursed pact choice.
            draftStage_ = DraftStage::WinnerPact;
            pendingDraftPlayer_ = roundOutcome_ == RoundOutcome::Player1Wins
                ? PlayerId::Player1 : PlayerId::Player2;
            generatePactDraftChoices();
            return true;
        }

        // VsBot, P1 lost: the bot (winner) rolls 50% for one random cursed
        // card or skips it.
        if ((nextRandom() % 2u) == 0u) {
            const CardId cursed = kCursedCards[nextRandom() % 2u];
            const std::size_t botIndex = tankIndex(PlayerId::Player2);
            applyCard(cursed, modifiers_[botIndex], sanity_[botIndex]);
        }
    }

    // WinnerPact resolved, or VsBot's loser draft finished: start next round.
    clearDraft();
    resetRound();
    return true;
}

void GameWorld::clearDraft()
{
    draftStage_ = DraftStage::None;
    pendingDraftPlayer_ = PlayerId::Player1;
    draftChoices_.clear();
}

std::uint32_t GameWorld::nextRandom()
{
    worldRng_ ^= worldRng_ << 13;
    worldRng_ ^= worldRng_ >> 17;
    worldRng_ ^= worldRng_ << 5;
    return worldRng_;
}

void GameWorld::generateNormalDraftChoices()
{
    std::vector<CardId> pool;
    for (CardId card : kNormalCards) {
        pool.push_back(card);
    }
    draftChoices_.clear();
    for (int pick = 0; pick < 3; ++pick) {
        const std::size_t idx = static_cast<std::size_t>(
            nextRandom() % static_cast<std::uint32_t>(pool.size()));
        draftChoices_.push_back(pool[idx]);
        pool.erase(pool.begin() + static_cast<std::ptrdiff_t>(idx));
    }
}

void GameWorld::generatePactDraftChoices()
{
    draftChoices_.clear();
    draftChoices_.push_back(CardId::WineFrenzy);
    draftChoices_.push_back(CardId::AbyssArmor);
}

void GameWorld::autoPickBotNormalCard()
{
    const CardId card = kNormalCards[nextRandom() % 6u];
    const std::size_t botIndex = tankIndex(PlayerId::Player2);
    applyCard(card, modifiers_[botIndex], sanity_[botIndex]);
}

double GameWorld::effectiveMoveSpeedMult(std::size_t index) const
{
    double mult = static_cast<double>(modifiers_[index].moveSpeedMult);
    if (ruleSet_ == RuleSet::Feast && sanity_[index] < 60) {
        mult *= 1.10;
    }
    return mult;
}

double GameWorld::effectiveTurnSpeedMult(std::size_t index) const
{
    return static_cast<double>(modifiers_[index].turnSpeedMult);
}

double GameWorld::effectiveBulletSpeedMult(std::size_t index) const
{
    double mult = static_cast<double>(modifiers_[index].bulletSpeedMult);
    if (ruleSet_ == RuleSet::Feast && sanity_[index] < 60) {
        mult *= 1.10;
    }
    return mult;
}

double GameWorld::effectiveCooldownSec(std::size_t index) const
{
    double mult = static_cast<double>(modifiers_[index].cooldownMult);
    if (ruleSet_ == RuleSet::Feast && sanity_[index] < 30) {
        mult *= 0.85;
    }
    return std::max(0.05, static_cast<double>(config_.fireCooldownSec) * mult);
}

} // namespace tank::core
