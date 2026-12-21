#include "core/GameWorld.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace tank::core {
namespace {

constexpr double kRoundEndDelaySeconds = 0.35;
constexpr double kExplosionDurationSeconds = 0.4;
constexpr int kBulletDamage = 1;
constexpr std::uint32_t kInitialSeed = 0x5EED1234u;
constexpr double kPi = 3.14159265358979323846;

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
    bot_.reset();
    resetRound();
}

void GameWorld::setMode(GameMode mode)
{
    mode_ = mode;
    bot_.reset();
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

    for (std::size_t i = 0; i < tanks_.size(); ++i) {
        Tank &t = tanks_[i];
        t.id = static_cast<int>(i) + 1;
        t.pos = i == 0 ? spawns.first : spawns.second;
        t.angle = i == 0 ? 0.0 : kPi;
        t.maxHp = config_.tankMaxHp;
        t.hp = config_.tankMaxHp;
        t.alive = true;
        t.fireCooldownSec = 0.0;
        t.activeBullets = 0;
    }

    bullets_.clear();
    explosions_.clear();
    bot_.reset();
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
        p2Effective = bot_.computeInput(static_cast<float>(dt), t2, t1, maze_, config_);
    }

    if (t1.alive) {
        t1.applyMovement(static_cast<float>(dt), p1, config_, maze_.walls());
    }
    if (t2.alive) {
        t2.applyMovement(static_cast<float>(dt), p2Effective, config_, maze_.walls());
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

    Vec2 muzzleHit;
    if (Bullet::isMuzzleBlocked(tank, config_, maze_.walls(), &muzzleHit)) {
        // Barrel is pressed into a wall: the shot backfires instead of
        // spawning a bullet that would bounce off the wall.
        ExplosionEffect explosion;
        explosion.position = muzzleHit;
        explosion.radius = std::max(config_.tankRadius, config_.bulletRadius * 3.0);
        explosion.ageSeconds = 0.0;
        explosion.durationSeconds = kExplosionDurationSeconds;
        explosions_.push_back(explosion);

        tank.fireCooldownSec = config_.fireCooldownSec;
        damageTank(tank, kBulletDamage);
        return;
    }

    if (tank.activeBullets >= config_.maxActiveBullets) {
        return;
    }

    const Vec2 muzzle = Bullet::computeMuzzleSpawn(tank, config_, maze_.walls());
    const Vec2 direction{std::cos(tank.angle), std::sin(tank.angle)};

    Bullet bullet;
    bullet.ownerId = tank.id;
    bullet.pos = muzzle;
    bullet.vel = direction * config_.bulletSpeed;
    bullet.radius = config_.bulletRadius;
    bullet.age = 0.0;
    bullet.bounces = 0;
    bullet.alive = true;

    bullets_.push_back(bullet);
    ++tank.activeBullets;
    tank.fireCooldownSec = config_.fireCooldownSec;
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
}

} // namespace tank::core
