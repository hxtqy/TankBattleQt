#include "core/Raycast.h"
#include "core/GameWorld.h"

#include <algorithm>
#include <cmath>
#include <random>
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

    hell_ = ruleSet_ == RuleSet::Feast && std::min(sanity_[0], sanity_[1]) <= kMinSanity;
    fieldSeed_ = actualSeed;
    boost_ = {};
    lasers_ = {};
    laserHits_ = {};
    refill_ = 10;
    strike_ = 6;
    lightning_.reset();
    supplies_.clear();
    spawnSupply(SupplyKind::Repair);
    spawnSupply(SupplyKind::Overdrive);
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

    for (auto &beam : lasers_) beam.remaining = std::max(0., beam.remaining - dt);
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

    updateField(dt);
    laserHits_ = {};
    const auto beforeRecoil = tanks_;
    tryFire(t1, p1, beforeRecoil);
    tryFire(t2, p2Effective, beforeRecoil);
    // Apply hits together so neither input gets priority in a laser duel.
    if (laserHits_[0]) damageTank(t1, laserHits_[0]);
    if (laserHits_[1]) damageTank(t2, laserHits_[1]);

    updateBullets(dt);
    updateRoundEnd(dt);
}

int GameWorld::ammoLimit(PlayerId id) const
{
    return config_.maxActiveBullets + playerModifiers(id).bonusMaxBullets
           + (overdrive(id) > 0 ? 3 : 0);
}

void GameWorld::spawnSupply(SupplyKind kind)
{
    if (supplies_.size() >= 2 || maze_.cellSize() < 56) return;
    std::vector<Vec2> candidates;
    for (int y = 0; y < maze_.rows(); ++y) {
        for (int x = 0; x < maze_.cols(); ++x) {
            const Vec2 pos{(x + .5) * maze_.cellSize(), (y + .5) * maze_.cellSize()};
            if (length(pos - tanks_[0].pos) < 120 || length(pos - tanks_[1].pos) < 120)
                continue;
            if (!supplies_.empty() && length(pos - supplies_.front().pos) < 180) continue;
            if (lightning_ && length(pos - lightning_->pos) < 90) continue;
            candidates.push_back(pos);
        }
    }
    if (candidates.empty()) return;
    std::mt19937 rng(fieldSeed_++);
    supplies_.push_back({candidates[rng() % candidates.size()], kind});
}

void GameWorld::updateField(double dt)
{
    for (double &time : boost_) time = std::max(0.0, time - dt);
    if (lightning_) {
        const bool warning = lightning_->remaining > 0;
        lightning_->remaining -= dt;
        if (warning && lightning_->remaining <= 0) {
            for (auto &t : tanks_)
                if (length(t.pos - lightning_->pos) <= Lightning::radius) damageTank(t, 1);
        }
        if (lightning_->remaining <= -.32) lightning_.reset();
    }
    if (!tanks_[0].alive || !tanks_[1].alive) return;
    if (hell_ && !lightning_ && (strike_ -= dt) <= 0) {
        // Lock one cell near a player. The warning never tracks movement.
        std::mt19937 rng(fieldSeed_++);
        const Vec2 target = tanks_[rng() % 2].pos;
        const double size = maze_.cellSize();
        const Vec2 center{(std::floor(target.x / size) + .5) * size,
                          (std::floor(target.y / size) + .5) * size};
        lightning_ = Lightning{center, Lightning::warning};
        strike_ = 10 + rng() % 5;
    }
    for (auto it = supplies_.begin(); it != supplies_.end();) {
        bool taken = false;
        for (std::size_t i = 0; i < tanks_.size(); ++i) {
            auto &t = tanks_[i];
            if (length(t.pos - it->pos) > config_.tankRadius + 12) continue;
            if (it->kind == SupplyKind::Repair) {
                if (t.hp >= t.maxHp + 1) continue;
                ++t.hp;
            } else {
                boost_[i] = 8;
            }
            taken = true;
            break;
        }
        if (taken) it = supplies_.erase(it);
        else ++it;
    }
    if (supplies_.size() < 2 && (refill_ -= dt) <= 0) {
        spawnSupply(supplies_.empty() || supplies_.front().kind == SupplyKind::Overdrive
                        ? SupplyKind::Repair : SupplyKind::Overdrive);
        refill_ = 10;
    }
}

LaserBeam traceLaser(Vec2 start, Vec2 dir, const Maze &maze,
                     const std::array<Tank, 2> &tanks, std::size_t shooter, double radius)
{
    LaserBeam beam;
    beam.remaining = LaserBeam::duration;
    beam.points[beam.count++] = start;
    double budget = 1.25 * std::hypot(maze.worldWidth(), maze.worldHeight());
    for (int leg = 0; leg <= LaserBeam::maxReflections && budget > 1e-7; ++leg) {
        const auto wall = raycastWalls(start, dir, budget, maze.walls(),
                                       maze.worldWidth(), maze.worldHeight());
        double travel = wall.t;
        for (std::size_t i = 0; i < tanks.size(); ++i) {
            if (!tanks[i].alive || (i == shooter && leg == 0)) continue;
            const Vec2 delta = tanks[i].pos - start;
            const double along = dot(delta, dir);
            const double chordSq = radius * radius - (lengthSquared(delta) - along * along);
            if (chordSq < 0) continue;
            const double chord = std::sqrt(chordSq);
            const double entry = std::max(0., along - chord);
            if (along + chord >= 0 && entry < travel) {
                travel = entry;
                beam.hitIndex = static_cast<int>(i);
            }
        }
        start += dir * travel;
        beam.points[beam.count++] = start;
        if (beam.hitIndex >= 0 || !wall.hit) break;
        budget -= travel;
        dir -= wall.normal * (2 * dot(dir, wall.normal));
    }
    return beam;
}

void GameWorld::tryFire(Tank &tank, const PlayerInput &input,
                        const std::array<Tank, 2> &beforeRecoil)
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
    const int ammoCap = ammoLimit(index == 0 ? PlayerId::Player1 : PlayerId::Player2);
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
    if (mod.barrelLevel == 3) {
        const Vec2 dir{std::cos(tank.angle), std::sin(tank.angle)};
        lasers_[index] = traceLaser(tank.pos + dir * config_.tankBarrelLength, dir,
                                    maze_, beforeRecoil, index, config_.tankRadius);
        const int victim = lasers_[index].hitIndex;
        if (victim >= 0) ++laserHits_[victim];
        fired = 1;
    } else if (mod.barrelLevel > 0) {
        const double kTwinSpreadRadians = mod.barrelLevel == 1 ? .10 : .065;
        if (fireAtAngle(tank.angle - kTwinSpreadRadians)) {
            ++fired;
        }
        if (fireAtAngle(tank.angle + kTwinSpreadRadians)) {
            ++fired;
        }
        if (mod.barrelLevel >= 2) {
            fired += fireAtAngle(tank.angle - .195);
            fired += fireAtAngle(tank.angle + .195);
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
            if (mod.barrelLevel > 0) {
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
        sanity_[0] = std::clamp(sanity_[0] - kNaturalSanityDrain, kMinSanity, 100);
        sanity_[1] = std::clamp(sanity_[1] - kNaturalSanityDrain, kMinSanity, 100);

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
        if (card == CardId::TwinBarrel && barrelLevel(pendingDraftPlayer_) >= 3) continue;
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
    const auto count = barrelLevel(PlayerId::Player2) >= 3 ? 5u : 6u;
    const CardId card = kNormalCards[nextRandom() % count];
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
    if (boost_[index] > 0) mult *= .60;
    if (modifiers_[index].barrelLevel == 3)
        return std::max(.45, static_cast<double>(config_.fireCooldownSec) * mult * 2.5);
    return std::max(0.05, static_cast<double>(config_.fireCooldownSec) * mult);
}

} // namespace tank::core
