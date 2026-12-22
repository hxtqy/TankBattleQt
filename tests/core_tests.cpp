#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <vector>

#include "core/Bullet.h"
#include "core/BotController.h"
#include "core/GameConfig.h"
#include "core/GameWorld.h"
#include "core/Maze.h"
#include "core/Tank.h"

using namespace tank::core;

namespace {

bool approx(double a, double b, double epsilon = 1e-6)
{
    return std::fabs(a - b) <= epsilon;
}

bool finiteVec(const Vec2 &value)
{
    return std::isfinite(value.x) && std::isfinite(value.y);
}

bool circleClearOfWall(const Vec2 &pos, double radius, const WallRect &wall)
{
    const double closestX = std::clamp(pos.x, wall.x, wall.x + wall.w);
    const double closestY = std::clamp(pos.y, wall.y, wall.y + wall.h);
    const double dx = pos.x - closestX;
    const double dy = pos.y - closestY;
    return dx * dx + dy * dy >= radius * radius - 1e-9;
}

bool circleClearOfWalls(const Vec2 &pos, double radius, const std::vector<WallRect> &walls)
{
    for (const WallRect &wall : walls) {
        if (!circleClearOfWall(pos, radius, wall)) {
            return false;
        }
    }
    return true;
}

GameConfig oneCellConfig()
{
    GameConfig cfg;
    cfg.mazeCols = 1;
    cfg.mazeRows = 1;
    cfg.mazeCellSize = 480.0;
    return cfg;
}

bool neutralModifiers(const TankModifiers &mod)
{
    return mod.moveSpeedMult == 1.0f && mod.turnSpeedMult == 1.0f
           && mod.bulletSpeedMult == 1.0f && mod.cooldownMult == 1.0f
           && mod.bonusMaxBounces == 0 && mod.bonusMaxBullets == 0
           && mod.bonusMaxHp == 0 && mod.barrelLevel == 0;
}

bool sameModifiers(const TankModifiers &a, const TankModifiers &b)
{
    return a.moveSpeedMult == b.moveSpeedMult && a.turnSpeedMult == b.turnSpeedMult
           && a.bulletSpeedMult == b.bulletSpeedMult && a.cooldownMult == b.cooldownMult
           && a.bonusMaxBounces == b.bonusMaxBounces
           && a.bonusMaxBullets == b.bonusMaxBullets
           && a.bonusMaxHp == b.bonusMaxHp && a.barrelLevel == b.barrelLevel;
}

void testMazeSeedsAndSpawns()
{
    const GameConfig cfg;
    for (std::uint32_t seed = 1; seed <= 20; ++seed) {
        Maze maze(seed);
        assert(maze.isFullyConnected());

        const auto spawns = maze.pickSpawnPair(seed);
        const Vec2 first = spawns.first;
        const Vec2 second = spawns.second;
        assert(finiteVec(first));
        assert(finiteVec(second));
        assert(length(first - second) > 1e-9);
        assert(circleClearOfWalls(first, cfg.tankRadius, maze.walls()));
        assert(circleClearOfWalls(second, cfg.tankRadius, maze.walls()));
    }
}

void testFastBulletDoesNotTunnel()
{
    const GameConfig cfg;
    assert(cfg.bulletSpeed * 0.05 > cfg.mazeWallThickness);

    const std::vector<WallRect> walls{{100.0, 0.0, 8.0, 200.0}};
    Bullet bullet;
    bullet.radius = cfg.bulletRadius;
    bullet.pos = {90.0, 50.0};
    bullet.vel = {cfg.bulletSpeed, 0.0};

    bullet.step(0.05f, cfg, walls);

    assert(bullet.alive);
    assert(bullet.bounces >= 1);
    assert(bullet.pos.x <= 100.0 - cfg.bulletRadius + 1e-9);
    assert(bullet.pos.x < 100.0 + 8.0);
    assert(bullet.vel.x < 0.0);
}

void testBouncePreservesSpeedAndFlipsAxis()
{
    const GameConfig cfg;
    const double speed = cfg.bulletSpeed;

    const std::vector<WallRect> verticalWalls{{100.0, 0.0, 8.0, 200.0}};
    Bullet xBullet;
    xBullet.radius = cfg.bulletRadius;
    xBullet.pos = {90.0, 50.0};
    xBullet.vel = {speed, 0.0};
    xBullet.step(0.05f, cfg, verticalWalls);
    assert(approx(length(xBullet.vel), speed, 1e-6));
    assert(xBullet.vel.x < 0.0);
    assert(approx(xBullet.vel.y, 0.0, 1e-12));

    const std::vector<WallRect> horizontalWalls{{0.0, 100.0, 200.0, 8.0}};
    Bullet yBullet;
    yBullet.radius = cfg.bulletRadius;
    yBullet.pos = {50.0, 90.0};
    yBullet.vel = {0.0, speed};
    yBullet.step(0.05f, cfg, horizontalWalls);
    assert(approx(length(yBullet.vel), speed, 1e-6));
    assert(yBullet.vel.y < 0.0);
    assert(approx(yBullet.vel.x, 0.0, 1e-12));
}

void testSelfDamageGraceAndBouncedOwnerHit()
{
    const GameConfig cfg;

    Tank owner;
    owner.id = 1;
    owner.pos = {50.0, 50.0};
    Bullet bullet;
    bullet.ownerId = owner.id;
    bullet.radius = cfg.bulletRadius;
    bullet.pos = {60.0, 50.0};
    bullet.age = 0.0;
    assert(!bullet.canHitTank(owner, cfg));
    bullet.age = cfg.bulletSelfGraceSec + 0.001;
    assert(bullet.canHitTank(owner, cfg));

    GameWorld world;
    GameConfig worldCfg = oneCellConfig();
    worldCfg.tankMaxHp = 2;
    world.config() = worldCfg;
    world.setMode(GameMode::Local2P);
    world.resetRound(42);

    Tank &p1 = world.tank(PlayerId::Player1);
    Tank &p2 = world.tank(PlayerId::Player2);
    p1.pos = {100.0, 100.0};
    p1.angle = 0.0;
    p2.pos = {400.0, 400.0};

    PlayerInput fire;
    fire.fire = true;
    const PlayerInput idle;
    world.step(0.05, fire, idle);
    fire.fire = false;

    int guard = 0;
    while (p1.hp == 2 && guard++ < 400) {
        world.step(0.05, fire, idle);
    }
    assert(p1.hp == 1);
    assert(p1.alive);
    assert(world.bullets().empty());
}

void testMuzzleSpawnAgainstWall()
{
    const GameConfig cfg;
    Tank tank;
    tank.pos = {100.0, 100.0};
    tank.angle = 0.0;

    const WallRect wall{116.0, 0.0, 8.0, 200.0};
    const std::vector<WallRect> walls{wall};

    const Vec2 spawn = Bullet::computeMuzzleSpawn(tank, cfg, walls);
    assert(finiteVec(spawn));
    assert(spawn.x <= wall.x - cfg.bulletRadius + 1e-9);
    assert(circleClearOfWall(spawn, cfg.bulletRadius, wall));
    assert(spawn.x <= wall.x);
}

void testTankWallCollision()
{
    const GameConfig cfg;
    const std::vector<WallRect> walls{{100.0, 0.0, 8.0, 200.0}};

    Tank overlapping;
    overlapping.pos = {90.0, 50.0};
    overlapping.angle = 0.0;
    overlapping.applyMovement(0.05f, PlayerInput{}, cfg, walls);
    assert(finiteVec(overlapping.pos));
    assert(overlapping.pos.x <= 100.0 - cfg.tankRadius + 1e-9);
    assert(circleClearOfWall(overlapping.pos, cfg.tankRadius, walls[0]));

    Tank mover;
    mover.pos = {80.0, 50.0};
    mover.angle = 0.0;
    PlayerInput drive;
    drive.moveY = 1.0;
    mover.applyMovement(0.05f, drive, cfg, walls);
    assert(finiteVec(mover.pos));
    assert(mover.pos.x <= 100.0 - cfg.tankRadius + 1e-9);
    assert(mover.pos.x < 100.0 + 8.0);

    Tank inside;
    inside.pos = {104.0, 50.0};
    inside.angle = 0.0;
    inside.applyMovement(0.05f, PlayerInput{}, cfg, walls);
    assert(finiteVec(inside.pos));
    assert(circleClearOfWall(inside.pos, cfg.tankRadius, walls[0]));
}

void testWorldBulletExpiryReleasesActiveBullets()
{
    GameWorld world;
    world.config() = oneCellConfig();
    world.setMode(GameMode::Local2P);
    world.resetRound(7);

    Tank &p1 = world.tank(PlayerId::Player1);
    Tank &p2 = world.tank(PlayerId::Player2);
    p1.pos = {100.0, 100.0};
    p1.angle = 0.0;
    p2.pos = {400.0, 300.0};

    PlayerInput fire;
    fire.fire = true;
    const PlayerInput idle;
    world.step(0.05, fire, idle);
    fire.fire = false;
    assert(p1.activeBullets == 1);
    assert(world.bullets().size() == 1);

    // Move the owner away so the ricocheting bullet cannot hit it.
    p1.pos = {400.0, 400.0};
    p2.pos = {400.0, 440.0};

    int guard = 0;
    while (p1.activeBullets > 0 && guard++ < 400) {
        world.step(0.05, fire, idle);
    }
    assert(p1.activeBullets == 0);
    assert(world.bullets().empty());
}

void testWorldTankMaxHpAndSecondHit()
{
    GameWorld world;
    GameConfig cfg = oneCellConfig();
    cfg.tankMaxHp = 2;
    world.config() = cfg;
    world.setMode(GameMode::Local2P);
    world.resetRound(11);

    Tank &p1 = world.tank(PlayerId::Player1);
    Tank &p2 = world.tank(PlayerId::Player2);
    assert(p1.maxHp == 2 && p1.hp == 2);
    assert(p2.maxHp == 2 && p2.hp == 2);

    p1.pos = {100.0, 100.0};
    p1.angle = 0.0;
    p2.pos = {300.0, 100.0};
    p2.angle = 0.0;

    PlayerInput fire;
    fire.fire = true;
    const PlayerInput idle;
    world.step(0.05, fire, idle);
    fire.fire = false;

    int guard = 0;
    while (p2.hp == 2 && guard++ < 200) {
        world.step(0.05, fire, idle);
    }
    assert(p2.hp == 1);
    assert(p2.alive);
    assert(p1.activeBullets == 0);

    fire.fire = true;
    world.step(0.05, fire, idle);
    fire.fire = false;

    guard = 0;
    while (p2.alive && guard++ < 200) {
        world.step(0.05, fire, idle);
    }
    assert(p2.hp == 0);
    assert(!p2.alive);

    guard = 0;
    while (world.roundOutcome() == RoundOutcome::None && guard++ < 50) {
        world.step(0.05, fire, idle);
    }
    assert(world.roundOutcome() == RoundOutcome::Player1Wins);
    assert(world.scores()[0] == 1);
    assert(world.scores()[1] == 0);
}

void testWorldSimultaneousKillIsDraw()
{
    GameWorld world;
    GameConfig cfg = oneCellConfig();
    cfg.tankMaxHp = 1;
    world.config() = cfg;
    world.setMode(GameMode::Local2P);
    world.resetRound(13);

    Tank &p1 = world.tank(PlayerId::Player1);
    Tank &p2 = world.tank(PlayerId::Player2);
    p1.pos = {100.0, 100.0};
    p1.angle = 0.0;
    p2.pos = {380.0, 100.0};
    p2.angle = 3.14159265358979323846;

    PlayerInput p1Input;
    PlayerInput p2Input;
    p1Input.fire = true;
    p2Input.fire = true;
    world.step(0.05, p1Input, p2Input);
    p1Input.fire = false;
    p2Input.fire = false;

    int guard = 0;
    while ((p1.alive || p2.alive) && guard++ < 200) {
        world.step(0.05, p1Input, p2Input);
    }
    assert(!p1.alive && !p2.alive);
    assert(world.scores()[0] == 0);
    assert(world.scores()[1] == 0);

    guard = 0;
    while (world.roundOutcome() == RoundOutcome::None && guard++ < 50) {
        world.step(0.05, p1Input, p2Input);
    }
    assert(world.roundOutcome() == RoundOutcome::Draw);
    assert(world.scores()[0] == 0);
    assert(world.scores()[1] == 0);
}

void testWorldGraceWindowDrawAndWin()
{
    GameConfig cfg = oneCellConfig();
    cfg.tankMaxHp = 1;
    const PlayerInput idle;

    // P2 dies; its in-flight bullet kills P1 inside the 0.5s grace window.
    GameWorld world;
    world.setMode(GameMode::Local2P);
    world.setRuleSet(RuleSet::Feast);
    world.config() = cfg;
    world.resetRound(17);
    Tank &p1 = world.tank(PlayerId::Player1);
    Tank &p2 = world.tank(PlayerId::Player2);

    p1.pos = {80.0, 300.0};
    p2.pos = {80.0, 100.0};
    p2.angle = 0.0;
    PlayerInput p2Fire;
    p2Fire.fire = true;
    world.step(0.05, idle, p2Fire);
    assert(world.bullets().size() == 1);

    p1.pos = {100.0, 300.0};
    p1.angle = 0.0;
    p2.pos = {160.0, 300.0};
    PlayerInput p1Fire;
    p1Fire.fire = true;
    world.step(0.05, p1Fire, idle);
    assert(!p2.alive && p1.alive);
    assert(world.roundOutcome() == RoundOutcome::None);
    assert(world.roundEndTimerSec() > 0.0);

    // Still inside the grace window: P1 is vulnerable to P2's live bullet.
    assert(world.bullets().size() == 1);
    const Vec2 incoming = world.bullets()[0].pos;
    p1.pos = {incoming.x + 10.0, incoming.y};
    world.step(0.05, idle, p2Fire); // dead P2's fire input is ignored
    assert(!p1.alive);
    assert(world.bullets().empty());
    bool p1Exploded = false;
    for (const ExplosionEffect &explosion : world.explosions()) {
        if (approx(explosion.position.x, p1.pos.x)
            && approx(explosion.position.y, p1.pos.y)) {
            p1Exploded = true;
        }
    }
    assert(p1Exploded);

    int guard = 0;
    while (world.roundOutcome() == RoundOutcome::None && guard++ < 20) {
        world.step(0.05, idle, idle);
    }
    assert(world.roundOutcome() == RoundOutcome::Draw);
    assert(world.scores()[0] == 0 && world.scores()[1] == 0);
    assert(world.playerSanity(PlayerId::Player1) == 100);
    assert(world.playerSanity(PlayerId::Player2) == 100);
    assert(!world.hasPendingDraft());
    assert(world.draftStage() == DraftStage::None);

    // No second hit: the same window locks as P1Win once 0.5s elapses.
    GameWorld winWorld;
    winWorld.setMode(GameMode::Local2P);
    winWorld.setRuleSet(RuleSet::Feast);
    winWorld.config() = cfg;
    winWorld.resetRound(19);
    Tank &w1 = winWorld.tank(PlayerId::Player1);
    Tank &w2 = winWorld.tank(PlayerId::Player2);
    w1.pos = {100.0, 300.0};
    w1.angle = 0.0;
    w2.pos = {160.0, 300.0};
    winWorld.step(0.05, p1Fire, idle);
    assert(!w2.alive && w1.alive);
    assert(winWorld.roundOutcome() == RoundOutcome::None);
    for (int i = 0; i < 4; ++i) {
        winWorld.step(0.05, idle, idle);
    }
    assert(winWorld.roundOutcome() == RoundOutcome::None);
    guard = 0;
    while (winWorld.roundOutcome() == RoundOutcome::None && guard++ < 20) {
        winWorld.step(0.05, idle, idle);
    }
    assert(winWorld.roundOutcome() == RoundOutcome::Player1Wins);
    assert(winWorld.scores()[0] == 1 && winWorld.scores()[1] == 0);
}

void testBotPathAcrossMazeSeeds()
{
    for (std::uint32_t seed = 1; seed <= 10; ++seed) {
        Maze maze(seed);
        const auto spawns = maze.pickSpawnPair(seed);
        const std::vector<Vec2> path =
            BotController::findPath(maze, spawns.first, spawns.second);

        assert(!path.empty());
        assert(maze.posToCell(path.front()) == maze.posToCell(spawns.first));
        assert(maze.posToCell(path.back()) == maze.posToCell(spawns.second));

        for (std::size_t i = 1; i < path.size(); ++i) {
            const int from = maze.posToCell(path[i - 1]);
            const int to = maze.posToCell(path[i]);
            const int fromCol = from % maze.cols();
            const int fromRow = from / maze.cols();
            const int toCol = to % maze.cols();
            const int toRow = to / maze.cols();
            const int manhattan =
                std::abs(fromCol - toCol) + std::abs(fromRow - toRow);
            assert(manhattan == 1);
            assert(maze.canMoveBetween(from, to));
        }
    }
}

void testBotAimsMovesAndFiresWhenAligned()
{
    const GameConfig cfg;
    const Maze maze(1, 1, 1, 480.0, 8.0, 0.2);

    Tank self;
    self.pos = {100.0, 240.0};
    self.angle = 0.5;
    Tank target;
    target.pos = {240.0, 240.0};

    BotController turningBot;
    const PlayerInput turning = turningBot.computeInput(
        1.0f / 60.0f, self, target, maze, cfg);
    assert(turning.moveX < 0.0);
    assert(turning.moveY > 0.0);
    assert(!turning.fire);

    self.angle = 0.0;
    BotController alignedBot;
    const PlayerInput aligned = alignedBot.computeInput(
        1.0f / 60.0f, self, target, maze, cfg);
    assert(std::fabs(aligned.moveX) < 1e-6);
    assert(aligned.moveY > 0.0);
    assert(aligned.fire);
}

void testBotBlocksFireBehindWallOrOffTarget()
{
    const GameConfig cfg;

    Maze wallMaze(1, 3, 3, 96.0, 8.0, 0.0);
    Vec2 selfPos;
    Vec2 targetPos;
    bool foundWall = false;
    for (std::uint32_t seed = 1; seed <= 200 && !foundWall; ++seed) {
        Maze candidate(seed, 3, 3, 96.0, 8.0, 0.0);
        for (int cell = 0; cell < 9 && !foundWall; ++cell) {
            const int col = cell % 3;
            if (col + 1 < 3 && !candidate.canMoveBetween(cell, cell + 1)) {
                wallMaze = candidate;
                selfPos = candidate.cellCenter(cell);
                targetPos = candidate.cellCenter(cell + 1);
                foundWall = true;
            }
        }
    }
    assert(foundWall);

    Tank self;
    self.pos = selfPos;
    self.angle = 0.0;
    Tank target;
    target.pos = targetPos;

    BotController blockedBot;
    const PlayerInput blocked = blockedBot.computeInput(
        1.0f / 60.0f, self, target, wallMaze, cfg);
    assert(!blocked.fire);

    const Maze openMaze(1, 1, 1, 480.0, 8.0, 0.2);
    self.pos = {100.0, 240.0};
    self.angle = 3.14159265358979323846;
    target.pos = {240.0, 240.0};

    BotController offTargetBot;
    const PlayerInput offTarget = offTargetBot.computeInput(
        1.0f / 60.0f, self, target, openMaze, cfg);
    assert(!offTarget.fire);
}

void testWorldVsBotDrivesP2()
{
    GameWorld world;
    world.config() = oneCellConfig();
    world.setMode(GameMode::VsBot);
    assert(world.mode() == GameMode::VsBot);
    world.resetRound(21);

    Tank &p1 = world.tank(PlayerId::Player1);
    Tank &p2 = world.tank(PlayerId::Player2);
    p1.pos = {100.0, 240.0};
    p2.pos = {240.0, 240.0};
    p2.angle = 3.14159265358979323846;

    const Vec2 initialP2Pos = p2.pos;
    const double initialP2Angle = p2.angle;
    const PlayerInput p1Input;
    const PlayerInput p2Input; // zero human P2 input

    for (int tick = 0; tick < 120; ++tick) {
        world.step(1.0 / 60.0, p1Input, p2Input);
        assert(std::isfinite(p1.pos.x) && std::isfinite(p1.pos.y));
        assert(std::isfinite(p2.pos.x) && std::isfinite(p2.pos.y));
        assert(std::isfinite(p2.angle));
    }

    assert(length(p2.pos - initialP2Pos) > 0.01
           || std::fabs(p2.angle - initialP2Angle) > 0.01);
}

void testTankDeathDropsAlive()
{
    GameWorld world;
    GameConfig cfg = oneCellConfig();
    cfg.tankMaxHp = 2;
    world.config() = cfg;
    world.setMode(GameMode::Local2P);
    world.resetRound(17);

    Tank &p1 = world.tank(PlayerId::Player1);
    Tank &p2 = world.tank(PlayerId::Player2);
    assert(p1.maxHp == cfg.tankMaxHp);
    assert(p2.maxHp == cfg.tankMaxHp);

    p1.pos = {100.0, 100.0};
    p1.angle = 0.0;
    p2.pos = {300.0, 100.0};
    p2.angle = 0.0;

    PlayerInput fire;
    fire.fire = true;
    const PlayerInput idle;
    world.step(0.05, fire, idle);
    fire.fire = false;

    int guard = 0;
    while (p2.hp == cfg.tankMaxHp && guard++ < 200) {
        world.step(0.05, fire, idle);
    }
    assert(p2.alive);
    assert(p2.hp == 1);

    fire.fire = true;
    world.step(0.05, fire, idle);
    fire.fire = false;
    guard = 0;
    while (p2.alive && guard++ < 200) {
        world.step(0.05, fire, idle);
    }
    assert(!p2.alive);
    assert(p2.hp == 0);
}

void testFiringIntoWallBackfires()
{
    GameWorld world;
    GameConfig cfg = oneCellConfig();
    assert(cfg.tankMaxHp == 1);
    world.config() = cfg;
    world.setMode(GameMode::Local2P);
    world.resetRound(23);

    Tank &p1 = world.tank(PlayerId::Player1);
    Tank &p2 = world.tank(PlayerId::Player2);
    // Right border wall spans x = 476..484; with bulletRadius 4 the barrel
    // is blocked at x = 472, inside the 24px barrel length from x = 460.
    p1.pos = {460.0, 240.0};
    p1.angle = 0.0;
    p2.pos = {100.0, 400.0};
    p2.angle = 0.0;

    PlayerInput fire;
    fire.fire = true;
    // A trigger with no free bullet slot must not even test for backfire.
    p1.activeBullets = cfg.maxActiveBullets;
    world.step(0.05, fire, PlayerInput{});
    assert(p1.alive && p1.hp == 1);
    assert(p1.fireCooldownSec == 0.0);
    assert(world.explosions().empty() && world.bullets().empty());
    p1.activeBullets = 0;

    world.step(0.05, fire, PlayerInput{});

    assert(p1.hp == 0);
    assert(!p1.alive);
    assert(p1.activeBullets == 0);
    assert(world.bullets().empty());
    bool muzzleExplosion = false;
    for (const ExplosionEffect &explosion : world.explosions()) {
        if (explosion.position.x > 460.0 && explosion.position.x <= 476.0) {
            muzzleExplosion = true;
        }
    }
    assert(muzzleExplosion);
}

void testFiringInOpenSpaceSpawnsBullet()
{
    GameWorld world;
    world.config() = oneCellConfig();
    world.setMode(GameMode::Local2P);
    world.resetRound(29);

    Tank &p1 = world.tank(PlayerId::Player1);
    Tank &p2 = world.tank(PlayerId::Player2);
    p1.pos = {100.0, 240.0};
    p1.angle = 0.0;
    p2.pos = {400.0, 400.0};
    p2.angle = 0.0;

    PlayerInput fire;
    fire.fire = true;
    world.step(0.05, fire, PlayerInput{});

    assert(p1.hp == 1);
    assert(p1.alive);
    assert(p1.activeBullets == 1);
    assert(world.bullets().size() == 1);
    assert(world.explosions().empty());
}

void testBotBlocksFireWhenFacingWallInMuzzleRange()
{
    const GameConfig cfg;
    const Maze maze(1, 1, 1, 480.0, 8.0, 0.2);

    Tank self;
    self.pos = {460.0, 240.0}; // touching the right border wall (x = 476)
    self.angle = 0.0;
    Tank target;
    target.pos = {470.0, 240.0}; // clear line of sight, before the wall

    assert(Bullet::isMuzzleBlocked(self, cfg, maze.walls(), nullptr));

    BotController bot;
    const PlayerInput input = bot.computeInput(
        1.0f / 60.0f, self, target, maze, cfg);
    assert(!input.fire);
}

void testBotBankShotAndBulletDodge()
{
    const GameConfig cfg;
    constexpr double kPi = 3.14159265358979323846;

    // 3x3 maze with a vertical wall segment between the two tanks but open
    // cells above it so a shot can bank off the top (perpendicular) wall.
    Maze bankMaze(1, 3, 3, 96.0, 8.0, 0.0);
    bool found = false;
    for (std::uint32_t seed = 1; seed <= 500 && !found; ++seed) {
        Maze candidate(seed, 3, 3, 96.0, 8.0, 0.0);
        if (!candidate.canMoveBetween(4, 5)
            && candidate.canMoveBetween(1, 2)
            && candidate.canMoveBetween(1, 4)
            && candidate.canMoveBetween(2, 5)) {
            bankMaze = candidate;
            found = true;
        }
    }
    assert(found);

    Tank bankShooter;
    bankShooter.pos = {120.0, 144.0};
    bankShooter.angle = -7.0 * kPi / 18.0; // -70 deg, on the 10 deg scan grid
    const double bounceDx =
        (bankShooter.pos.y - 4.0) / std::tan(70.0 * kPi / 180.0);
    Tank bankTarget;
    bankTarget.pos = {bankShooter.pos.x + 2.0 * bounceDx, 144.0};
    BotController bankBot;
    const PlayerInput bankInput = bankBot.computeInput(
        1.0f / 60.0f, bankShooter, bankTarget, bankMaze, cfg);
    assert(bankInput.fire);

    const Maze openMaze(1, 1, 1, 480.0, 8.0, 0.2);
    Tank dodgeTank;
    dodgeTank.pos = {240.0, 240.0};
    dodgeTank.angle = 0.0;
    Tank dodgeTarget;
    dodgeTarget.pos = {400.0, 400.0};
    std::vector<Bullet> incoming;
    Bullet straightBullet;
    straightBullet.ownerId = 1;
    straightBullet.pos = {360.0, 240.0};
    straightBullet.vel = {-cfg.bulletSpeed, 0.0};
    straightBullet.radius = cfg.bulletRadius;
    incoming.push_back(straightBullet);
    BotController dodgeBot;
    const PlayerInput dodgeInput = dodgeBot.computeInput(
        1.0f / 60.0f, dodgeTank, dodgeTarget, openMaze, cfg, incoming);
    assert(dodgeInput.moveX != 0.0 || dodgeInput.moveY != 0.0);

    Tank wallTank;
    wallTank.pos = {460.0, 240.0};
    wallTank.angle = 0.0;
    Tank wallTarget;
    wallTarget.pos = {470.0, 240.0};
    std::vector<Bullet> wallIncoming;
    Bullet wallBullet;
    wallBullet.ownerId = 1;
    wallBullet.pos = {300.0, 240.0};
    wallBullet.vel = {cfg.bulletSpeed, 0.0};
    wallBullet.radius = cfg.bulletRadius;
    wallIncoming.push_back(wallBullet);
    BotController wallDodgeBot;
    const PlayerInput wallDodge = wallDodgeBot.computeInput(
        1.0f / 60.0f, wallTank, wallTarget, openMaze, cfg, wallIncoming);
    assert(wallDodge.moveX != 0.0 || wallDodge.moveY != 0.0);
    assert(!wallDodge.fire);
}

void testMuzzleCornerSkimDoesNotFalseBackfire()
{
    const GameConfig cfg;
    // Horizontal wall 100..180 x 100..108. Tank sits right of the right
    // end-cap and aims diagonally up-left past the top-right corner.
    const std::vector<WallRect> walls{{100.0, 100.0, 80.0, 8.0}};
    Tank tank;
    tank.pos = {197.0, 111.0};
    tank.angle = 3.9269908169872414; // 225 degrees: up-left (-X, -Y)

    // A point on the barrel centerline (182.86, 96.86) lies inside the old
    // square-expanded AABB corner (180..184 x 96..100) but is > bulletRadius
    // from the real corner (180, 100), so the true circle clears the corner.
    Vec2 hit;
    assert(!Bullet::isMuzzleBlocked(tank, cfg, walls, &hit));

    const Vec2 expectedMuzzle = tank.pos
        + Vec2{std::cos(tank.angle), std::sin(tank.angle)} * cfg.tankBarrelLength;
    const Vec2 spawn = Bullet::computeMuzzleSpawn(tank, cfg, walls);
    assert(approx(spawn.x, expectedMuzzle.x, 1e-6));
    assert(approx(spawn.y, expectedMuzzle.y, 1e-6));

    Bullet bullet;
    bullet.radius = cfg.bulletRadius;
    bullet.pos = spawn;
    bullet.vel = Vec2{std::cos(tank.angle), std::sin(tank.angle)} * cfg.bulletSpeed;
    const Vec2 initialVel = bullet.vel;
    bullet.step(0.05f, cfg, walls);
    assert(bullet.alive);
    assert(bullet.bounces == 0);
    assert(approx(bullet.vel.x, initialVel.x, 1e-9));
    assert(approx(bullet.vel.y, initialVel.y, 1e-9));
    assert(bullet.pos.x < spawn.x && bullet.pos.y < spawn.y);
    assert(approx(length(bullet.vel), cfg.bulletSpeed, 1e-6));
}

void testFlatWallReflectionRegression()
{
    const GameConfig cfg;

    // Head-on vertical wall.
    const std::vector<WallRect> vertical{{100.0, 0.0, 8.0, 200.0}};
    Bullet headOn;
    headOn.radius = cfg.bulletRadius;
    headOn.pos = {90.0, 50.0};
    headOn.vel = {cfg.bulletSpeed, 0.0};
    headOn.step(0.05f, cfg, vertical);
    assert(headOn.alive);
    assert(headOn.bounces == 1);
    assert(approx(headOn.vel.x, -cfg.bulletSpeed, 1e-6));
    assert(approx(headOn.vel.y, 0.0, 1e-12));
    assert(headOn.pos.x <= 100.0 - cfg.bulletRadius + 1e-9);

    // 45-degree incidence on a vertical flat face: X flips, Y is preserved.
    Bullet diagonalVertical;
    diagonalVertical.radius = cfg.bulletRadius;
    diagonalVertical.pos = {90.0, 60.0};
    diagonalVertical.vel = {200.0, 100.0};
    diagonalVertical.step(0.05f, cfg, vertical);
    assert(diagonalVertical.bounces == 1);
    assert(approx(diagonalVertical.vel.x, -200.0, 1e-6));
    assert(approx(diagonalVertical.vel.y, 100.0, 1e-6));

    // 45-degree incidence on a horizontal flat face: Y flips, X is preserved.
    const std::vector<WallRect> horizontal{{0.0, 100.0, 200.0, 8.0}};
    Bullet diagonalHorizontal;
    diagonalHorizontal.radius = cfg.bulletRadius;
    diagonalHorizontal.pos = {60.0, 90.0};
    diagonalHorizontal.vel = {100.0, 200.0};
    diagonalHorizontal.step(0.05f, cfg, horizontal);
    assert(diagonalHorizontal.bounces == 1);
    assert(approx(diagonalHorizontal.vel.x, 100.0, 1e-6));
    assert(approx(diagonalHorizontal.vel.y, -200.0, 1e-6));
}

void testGenuineWallPenetrationStillBackfires()
{
    const GameConfig cfg;
    const std::vector<WallRect> walls{{116.0, 0.0, 8.0, 200.0}};
    Tank tank;
    tank.pos = {100.0, 100.0};
    tank.angle = 0.0;
    Vec2 hit;
    assert(Bullet::isMuzzleBlocked(tank, cfg, walls, &hit));
    assert(approx(hit.x, 116.0, 1e-6));
    assert(approx(hit.y, 100.0, 1e-6));

    GameWorld world;
    world.config() = oneCellConfig();
    world.setMode(GameMode::Local2P);
    world.resetRound(37);
    Tank &p1 = world.tank(PlayerId::Player1);
    Tank &p2 = world.tank(PlayerId::Player2);
    p1.pos = {460.0, 240.0}; // barrel crosses the right border wall (x = 476..484)
    p1.angle = 0.0;
    p2.pos = {100.0, 400.0};
    p2.angle = 0.0;

    PlayerInput fire;
    fire.fire = true;
    world.step(0.05, fire, PlayerInput{});
    assert(p1.hp == 0);
    assert(!p1.alive);
    assert(p1.activeBullets == 0);
    assert(world.bullets().empty());
}

void testFeastClassicNeutrality()
{
    GameWorld world;
    world.config() = oneCellConfig();
    world.setMode(GameMode::Local2P);
    assert(world.ruleSet() == RuleSet::Classic);
    world.resetRound(31);

    assert(world.playerSanity(PlayerId::Player1) == 100);
    assert(world.playerSanity(PlayerId::Player2) == 100);
    assert(world.distortionLevel(PlayerId::Player1) == 0.0f);
    assert(world.distortionLevel(PlayerId::Player2) == 0.0f);
    assert(neutralModifiers(world.playerModifiers(PlayerId::Player1)));
    assert(neutralModifiers(world.playerModifiers(PlayerId::Player2)));
    assert(!world.hasPendingDraft());
    assert(world.draftChoices().empty());

    Tank &p1 = world.tank(PlayerId::Player1);
    Tank &p2 = world.tank(PlayerId::Player2);
    p1.pos = {100.0, 100.0};
    p1.angle = 0.0;
    p2.pos = {140.0, 100.0};
    p2.angle = 0.0;

    PlayerInput fire;
    fire.fire = true;
    const PlayerInput idle;
    for (int i = 0; i < 100 && world.roundOutcome() == RoundOutcome::None; ++i) {
        world.step(0.05, fire, idle);
    }
    assert(world.roundOutcome() == RoundOutcome::Player1Wins);
    assert(!world.hasPendingDraft());
    assert(world.draftChoices().empty());
    assert(!world.selectDraftCard(CardId::AbyssArmor));
    assert(!world.skipDraft());
}

void testFeastSanityPacing()
{
    // Direct cursed card sanity costs: -30 and -28.
    int sanity = 85;
    TankModifiers frenzyMod;
    applyCard(CardId::WineFrenzy, frenzyMod, sanity);
    assert(sanity == 55);
    TankModifiers armorMod;
    sanity = 85;
    applyCard(CardId::AbyssArmor, armorMod, sanity);
    assert(sanity == 57);

    GameWorld world;
    world.config() = oneCellConfig();
    world.setMode(GameMode::Local2P);
    world.setRuleSet(RuleSet::Feast);
    world.resetRound(43);
    assert(world.playerSanity(PlayerId::Player1) == 100);
    assert(world.playerSanity(PlayerId::Player2) == 100);
    assert(world.draftStage() == DraftStage::None);
    assert(!world.hasPendingDraft());

    // Non-draw Feast round: both players lose 15 sanity (100 -> 85).
    Tank &p1 = world.tank(PlayerId::Player1);
    Tank &p2 = world.tank(PlayerId::Player2);
    p1.pos = {100.0, 100.0};
    p1.angle = 0.0;
    p2.pos = {140.0, 100.0};
    p2.angle = 0.0;
    PlayerInput fire;
    fire.fire = true;
    const PlayerInput idle;
    int guard = 0;
    while (world.roundOutcome() == RoundOutcome::None && guard++ < 200) {
        world.step(0.05, fire, idle);
    }
    assert(world.roundOutcome() == RoundOutcome::Player1Wins);
    assert(world.playerSanity(PlayerId::Player1) == 85);
    assert(world.playerSanity(PlayerId::Player2) == 85);
    assert(world.distortionLevel(PlayerId::Player1) == 0.0f);
    assert(world.distortionLevel(PlayerId::Player2) == 0.0f);
    assert(world.draftStage() == DraftStage::LoserNormal);
    assert(world.pendingDraftPlayer() == PlayerId::Player2);

    // Loser normal card leaves sanity at 85; the winner's WineFrenzy then
    // drops 85 -> 55 (< 60), which raises distortion above zero.
    assert(world.selectDraftCard(world.draftChoices()[0]));
    assert(world.playerSanity(PlayerId::Player2) == 85);
    assert(world.draftStage() == DraftStage::WinnerPact);
    assert(world.pendingDraftPlayer() == PlayerId::Player1);
    assert(world.selectDraftCard(CardId::WineFrenzy));
    assert(world.playerSanity(PlayerId::Player1) == 55);
    assert(world.playerSanity(PlayerId::Player2) == 85);
    const float distortion = world.distortionLevel(PlayerId::Player1);
    assert(distortion > 0.0f);
    assert(approx(distortion, (60.0 - 55.0) / 60.0, 1e-5));
    assert(!world.hasPendingDraft());
    assert(world.roundOutcome() == RoundOutcome::None);
}

void testFeastDraftSchemeB()
{
    GameWorld local;
    local.config() = oneCellConfig();
    local.setMode(GameMode::Local2P);
    local.setRuleSet(RuleSet::Feast);
    local.resetRound(53);

    auto playPlayer2Win = [&local]() {
        Tank &p1 = local.tank(PlayerId::Player1);
        Tank &p2 = local.tank(PlayerId::Player2);
        p2.pos = {100.0, 100.0};
        p2.angle = 0.0;
        p1.pos = {140.0, 100.0};
        p1.angle = 0.0;
        PlayerInput p2Fire;
        p2Fire.fire = true;
        const PlayerInput idle;
        int guard = 0;
        while (local.roundOutcome() == RoundOutcome::None && guard++ < 400) {
            local.step(0.05, idle, p2Fire);
        }
        assert(local.roundOutcome() == RoundOutcome::Player2Wins);
        assert(local.draftStage() == DraftStage::LoserNormal);
        assert(local.pendingDraftPlayer() == PlayerId::Player1);
        assert(local.draftChoices().size() == 3);
        for (CardId card : local.draftChoices()) {
            assert(!isCursedCard(card));
        }
    };

    playPlayer2Win();
    assert(local.playerSanity(PlayerId::Player1) == 85);
    assert(local.playerSanity(PlayerId::Player2) == 85);

    // Invalid picks are rejected without consuming the stage.
    CardId absent = CardId::SwiftTreads;
    for (int i = 0; i < 6; ++i) {
        const CardId candidate = static_cast<CardId>(i);
        bool offered = false;
        for (CardId card : local.draftChoices()) {
            if (card == candidate) {
                offered = true;
                break;
            }
        }
        if (!offered) {
            absent = candidate;
            break;
        }
    }
    assert(!local.selectDraftCard(absent));
    assert(local.draftStage() == DraftStage::LoserNormal);
    assert(local.hasPendingDraft());

    const TankModifiers p1Before = local.playerModifiers(PlayerId::Player1);
    const TankModifiers p2Before = local.playerModifiers(PlayerId::Player2);
    const int roundBefore = local.roundNumber();
    assert(local.selectDraftCard(local.draftChoices()[0]));

    // Stage 1 -> Stage 2: no resetRound yet; choices swap to the two curses.
    assert(local.hasPendingDraft());
    assert(local.draftStage() == DraftStage::WinnerPact);
    assert(local.pendingDraftPlayer() == PlayerId::Player2);
    assert(local.roundOutcome() == RoundOutcome::Player2Wins);
    assert(local.roundNumber() == roundBefore);
    assert(!sameModifiers(p1Before, local.playerModifiers(PlayerId::Player1)));
    assert(sameModifiers(p2Before, local.playerModifiers(PlayerId::Player2)));
    assert(local.draftChoices().size() == 2);
    assert(local.draftChoices()[0] == CardId::WineFrenzy);
    assert(local.draftChoices()[1] == CardId::AbyssArmor);
    assert(isCursedCard(local.draftChoices()[0]));
    assert(isCursedCard(local.draftChoices()[1]));

    // Winner picks AbyssArmor: -28 sanity, then the next round starts.
    assert(local.selectDraftCard(CardId::AbyssArmor));
    assert(!local.hasPendingDraft());
    assert(local.draftStage() == DraftStage::None);
    assert(local.draftChoices().empty());
    assert(local.roundOutcome() == RoundOutcome::None);
    assert(local.roundNumber() == roundBefore + 1);
    assert(local.playerSanity(PlayerId::Player2) == 85 - 28);
    assert(local.distortionLevel(PlayerId::Player2) > 0.0f);
    const TankModifiers &p2After = local.playerModifiers(PlayerId::Player2);
    assert(p2After.bonusMaxHp == 1 && p2After.bonusMaxBounces == 1);
    assert(local.tank(PlayerId::Player2).maxHp == local.config().tankMaxHp + 1);

    // Second round: skip the loser draft -> winner pact stage -> skip pact.
    playPlayer2Win();
    assert(local.playerSanity(PlayerId::Player1) == 70);
    assert(local.playerSanity(PlayerId::Player2) == 57 - 15);
    const TankModifiers p1SecondBefore = local.playerModifiers(PlayerId::Player1);
    assert(local.skipDraft());
    assert(local.draftStage() == DraftStage::WinnerPact);
    assert(local.pendingDraftPlayer() == PlayerId::Player2);
    assert(local.draftChoices().size() == 2);
    assert(sameModifiers(p1SecondBefore, local.playerModifiers(PlayerId::Player1)));
    assert(local.skipDraft());
    assert(!local.hasPendingDraft());
    assert(local.roundOutcome() == RoundOutcome::None);

    local.resetMatch();
    assert(local.playerSanity(PlayerId::Player1) == 100);
    assert(local.playerSanity(PlayerId::Player2) == 100);
    assert(neutralModifiers(local.playerModifiers(PlayerId::Player1)));
    assert(neutralModifiers(local.playerModifiers(PlayerId::Player2)));
    assert(local.draftStage() == DraftStage::None);
    assert(local.ruleSet() == RuleSet::Feast);

    // VsBot, P1 wins: bot (loser) auto-takes one normal card, P1 gets pact.
    GameWorld botWorld;
    botWorld.config() = oneCellConfig();
    botWorld.setMode(GameMode::VsBot);
    botWorld.setRuleSet(RuleSet::Feast);
    botWorld.resetRound(41);

    auto playP1Win = [&botWorld]() {
        Tank &p1 = botWorld.tank(PlayerId::Player1);
        Tank &p2 = botWorld.tank(PlayerId::Player2);
        p1.pos = {100.0, 100.0};
        p1.angle = 0.0;
        p2.pos = {140.0, 100.0};
        p2.angle = 0.0; // bot faces away and needs ~0.9s to aim back
        PlayerInput fire;
        fire.fire = true;
        const PlayerInput idle;
        int guard = 0;
        while (botWorld.roundOutcome() == RoundOutcome::None && guard++ < 300) {
            botWorld.step(0.05, fire, idle);
        }
        assert(botWorld.roundOutcome() == RoundOutcome::Player1Wins);
    };

    playP1Win();
    assert(botWorld.draftStage() == DraftStage::WinnerPact);
    assert(botWorld.pendingDraftPlayer() == PlayerId::Player1);
    assert(botWorld.playerSanity(PlayerId::Player1) == 85);
    assert(botWorld.playerSanity(PlayerId::Player2) == 85);
    assert(!neutralModifiers(botWorld.playerModifiers(PlayerId::Player2)));
    assert(botWorld.draftChoices().size() == 2);
    assert(botWorld.draftChoices()[0] == CardId::WineFrenzy);
    assert(botWorld.draftChoices()[1] == CardId::AbyssArmor);

    const TankModifiers botBeforePick = botWorld.playerModifiers(PlayerId::Player2);
    assert(botWorld.selectDraftCard(CardId::WineFrenzy));
    assert(botWorld.playerSanity(PlayerId::Player1) == 85 - 30);
    assert(botWorld.distortionLevel(PlayerId::Player1) > 0.0f);
    assert(sameModifiers(botBeforePick, botWorld.playerModifiers(PlayerId::Player2)));
    assert(!botWorld.hasPendingDraft());
    assert(botWorld.roundOutcome() == RoundOutcome::None);

    // VsBot, P1 loses: P1 gets LoserNormal; Bot rolls 50% for a cursed card.
    botWorld.resetMatch();
    assert(botWorld.playerSanity(PlayerId::Player1) == 100);
    assert(botWorld.playerSanity(PlayerId::Player2) == 100);
    {
        Tank &p1 = botWorld.tank(PlayerId::Player1);
        Tank &p2 = botWorld.tank(PlayerId::Player2);
        p1.pos = {100.0, 100.0};
        p1.angle = 0.0;
        p2.pos = {180.0, 100.0};
        p2.angle = 3.14159265358979323846; // bot starts aimed at P1
        const PlayerInput idle;
        int guard = 0;
        while (botWorld.roundOutcome() == RoundOutcome::None && guard++ < 300) {
            botWorld.step(0.05, idle, idle);
        }
        assert(botWorld.roundOutcome() == RoundOutcome::Player2Wins);
    }
    assert(botWorld.playerSanity(PlayerId::Player1) == 85);
    assert(botWorld.playerSanity(PlayerId::Player2) == 85);
    assert(botWorld.draftStage() == DraftStage::LoserNormal);
    assert(botWorld.pendingDraftPlayer() == PlayerId::Player1);
    assert(botWorld.draftChoices().size() == 3);
    for (CardId card : botWorld.draftChoices()) {
        assert(!isCursedCard(card));
    }

    const TankModifiers botBeforeLoss = botWorld.playerModifiers(PlayerId::Player2);
    assert(botWorld.selectDraftCard(botWorld.draftChoices()[0]));
    assert(!botWorld.hasPendingDraft());
    assert(botWorld.draftStage() == DraftStage::None);
    assert(botWorld.roundOutcome() == RoundOutcome::None);
    assert(!neutralModifiers(botWorld.playerModifiers(PlayerId::Player1)));
    const int botSanityAfterRoll = botWorld.playerSanity(PlayerId::Player2);
    assert(botSanityAfterRoll == 85 || botSanityAfterRoll == 55
           || botSanityAfterRoll == 57);
    if (botSanityAfterRoll == 85) {
        assert(sameModifiers(botBeforeLoss, botWorld.playerModifiers(PlayerId::Player2)));
    } else {
        assert(!sameModifiers(botBeforeLoss, botWorld.playerModifiers(PlayerId::Player2)));
    }
}

void testFeastLowSanityRecoil()
{
    const GameConfig cfg;
    // Classic: firing in open space never displaces the tank.
    {
        GameWorld classic;
        classic.config() = oneCellConfig();
        classic.setMode(GameMode::Local2P);
        classic.resetRound(71);
        Tank &p1 = classic.tank(PlayerId::Player1);
        Tank &p2 = classic.tank(PlayerId::Player2);
        p1.pos = {100.0, 240.0};
        p1.angle = 0.0;
        p2.pos = {400.0, 400.0};
        p2.angle = 0.0;
        PlayerInput fire;
        fire.fire = true;
        classic.step(0.05, fire, PlayerInput{});
        assert(classic.bullets().size() == 1);
        assert(approx(p1.pos.x, 100.0, 1e-9));
        assert(approx(p1.pos.y, 240.0, 1e-9));
    }

    GameWorld world;
    world.config() = oneCellConfig();
    world.setMode(GameMode::Local2P);
    world.setRuleSet(RuleSet::Feast);
    world.resetRound(73);
    Tank &p1 = world.tank(PlayerId::Player1);
    Tank &p2 = world.tank(PlayerId::Player2);

    // Sanity 100 (>= 60): firing in open space does not displace.
    p1.pos = {100.0, 240.0};
    p1.angle = 0.0;
    p2.pos = {400.0, 400.0};
    p2.angle = 0.0;
    assert(world.playerSanity(PlayerId::Player1) == 100);
    PlayerInput fire;
    fire.fire = true;
    const PlayerInput idle;
    world.step(0.05, fire, idle);
    assert(world.bullets().size() == 1);
    assert(approx(p1.pos.x, 100.0, 1e-9));
    assert(approx(p1.pos.y, 240.0, 1e-9));

    // Drop P1 sanity below 60 via Feast draft: P1 wins a round, P2's loser
    // pick is skipped, then P1 takes WineFrenzy as the winner pact.
    world.resetRound(77);
    p1.pos = {100.0, 100.0};
    p1.angle = 0.0;
    p2.pos = {140.0, 100.0};
    p2.angle = 0.0;
    int guard = 0;
    while (world.roundOutcome() == RoundOutcome::None && guard++ < 300) {
        world.step(0.05, fire, idle);
    }
    assert(world.roundOutcome() == RoundOutcome::Player1Wins);
    assert(world.playerSanity(PlayerId::Player1) == 85);
    assert(world.draftStage() == DraftStage::LoserNormal);
    assert(world.pendingDraftPlayer() == PlayerId::Player2);
    assert(world.skipDraft());
    assert(world.draftStage() == DraftStage::WinnerPact);
    assert(world.pendingDraftPlayer() == PlayerId::Player1);
    assert(world.selectDraftCard(CardId::WineFrenzy));
    assert(world.playerSanity(PlayerId::Player1) == 55);
    assert(!world.hasPendingDraft());

    // Low sanity (55 < 60) in open space: backward recoil opposite barrel.
    p1.pos = {240.0, 240.0};
    p1.angle = 0.0;
    p1.fireCooldownSec = 0.0;
    p2.pos = {400.0, 400.0};
    p2.angle = 0.0;
    const float distortion = world.distortionLevel(PlayerId::Player1);
    const double expectedDist = 6.0 + 10.0 * static_cast<double>(distortion);
    world.step(0.05, fire, idle);
    assert(world.bullets().size() == 1);
    assert(p1.alive);
    assert(approx(p1.pos.x, 240.0 - expectedDist, 1e-4));
    assert(approx(p1.pos.y, 240.0, 1e-9));

    // Firing with the back against the left wall keeps the tank in bounds.
    p1.pos = {20.0, 240.0};
    p1.angle = 0.0;
    p1.fireCooldownSec = 0.0;
    world.step(0.05, fire, idle);
    assert(p1.alive);
    assert(approx(p1.pos.x, 20.0, 1e-6));
    assert(approx(p1.pos.y, 240.0, 1e-9));
    assert(circleClearOfWalls(p1.pos, cfg.tankRadius, world.maze().walls()));

    // Blocked-muzzle backfire does not recoil (and still deals 1 damage).
    p1.pos = {460.0, 240.0};
    p1.angle = 0.0;
    p1.fireCooldownSec = 0.0;
    p1.maxHp = 3;
    p1.hp = 3;
    const int bulletsBefore = static_cast<int>(world.bullets().size());
    world.step(0.05, fire, idle);
    assert(p1.alive);
    assert(p1.hp == 2);
    assert(approx(p1.pos.x, 460.0, 1e-9));
    assert(approx(p1.pos.y, 240.0, 1e-9));
    assert(static_cast<int>(world.bullets().size()) == bulletsBefore);
}

void testFeastClampingAndDoubleShot()
{
    TankModifiers mod;
    int sanity = 100;
    const CardId allCards[8] = {
        CardId::SwiftTreads, CardId::HighVelocity, CardId::RapidFire,
        CardId::ExtraBounce, CardId::ExpandedMag, CardId::TwinBarrel,
        CardId::WineFrenzy, CardId::AbyssArmor,
    };
    for (int repeat = 0; repeat < 50; ++repeat) {
        for (CardId card : allCards) {
            applyCard(card, mod, sanity);
        }
    }
    assert(sanity == -180);
    assert(mod.moveSpeedMult >= 0.6f && mod.moveSpeedMult <= 1.8f);
    assert(mod.turnSpeedMult >= 0.6f && mod.turnSpeedMult <= 1.8f);
    assert(mod.bulletSpeedMult >= 0.7f && mod.bulletSpeedMult <= 1.8f);
    assert(mod.cooldownMult >= 0.45f && mod.cooldownMult <= 1.5f);
    assert(mod.bonusMaxBounces >= 0 && mod.bonusMaxBounces <= 5);
    assert(mod.bonusMaxBullets >= 0 && mod.bonusMaxBullets <= 5);
    assert(mod.bonusMaxHp >= 0 && mod.bonusMaxHp <= 4);
    assert(mod.barrelLevel == 3);
    assert(isCursedCard(CardId::WineFrenzy) && isCursedCard(CardId::AbyssArmor));
    assert(!isCursedCard(CardId::TwinBarrel));

    TankModifiers frenzyMod;
    int frenzySanity = 100;
    for (int i = 0; i < 20; ++i) {
        applyCard(CardId::WineFrenzy, frenzyMod, frenzySanity);
    }
    assert(approx(frenzyMod.cooldownMult, 0.45, 1e-6));
    assert(approx(frenzyMod.bulletSpeedMult, 1.8, 1e-6));
    assert(frenzySanity == -180);

    TankModifiers armorMod;
    int armorSanity = 100;
    for (int i = 0; i < 20; ++i) {
        applyCard(CardId::AbyssArmor, armorMod, armorSanity);
    }
    assert(armorMod.bonusMaxHp == 4);
    assert(armorMod.bonusMaxBounces == 5);
    assert(armorSanity == -180);

    GameWorld world;
    GameConfig cfg = oneCellConfig();
    cfg.tankMaxHp = 3;
    world.config() = cfg;
    world.setMode(GameMode::Local2P);
    world.setRuleSet(RuleSet::Feast);
    world.resetRound(61);

    auto playLoserRound = [&world]() {
        Tank &p1 = world.tank(PlayerId::Player1);
        Tank &p2 = world.tank(PlayerId::Player2);
        p2.pos = {100.0, 100.0};
        p2.angle = 0.0;
        p1.pos = {140.0, 100.0};
        p1.angle = 0.0;
        PlayerInput p2Fire;
        p2Fire.fire = true;
        const PlayerInput idle;
        int guard = 0;
        while (world.roundOutcome() == RoundOutcome::None && guard++ < 600) {
            world.step(0.05, idle, p2Fire);
        }
        assert(world.roundOutcome() == RoundOutcome::Player2Wins);
        assert(world.hasPendingDraft());
        assert(world.pendingDraftPlayer() == PlayerId::Player1);
    };

    auto completeDraft = [&world]() {
        int guard = 0;
        while (world.hasPendingDraft() && guard++ < 4) {
            assert(world.skipDraft());
        }
        assert(!world.hasPendingDraft());
    };

    auto givePlayerCard = [&](CardId wanted) {
        for (int attempt = 0; attempt < 100; ++attempt) {
            playLoserRound();
            bool offered = false;
            for (CardId card : world.draftChoices()) {
                if (card == wanted) {
                    offered = true;
                    break;
                }
            }
            if (offered) {
                assert(world.selectDraftCard(wanted));
                completeDraft();
                return;
            }
            completeDraft();
        }
        assert(false);
    };

    givePlayerCard(CardId::ExpandedMag);
    assert(world.playerModifiers(PlayerId::Player1).bonusMaxBullets == 2);
    Tank &p1 = world.tank(PlayerId::Player1);
    Tank &p2 = world.tank(PlayerId::Player2);
    p1.pos = {100.0, 100.0};
    p1.angle = 0.0;
    p2.pos = {400.0, 400.0};
    p2.angle = 0.0;

    PlayerInput fire;
    fire.fire = true;
    const PlayerInput idle;
    const int ammoCap = world.config().maxActiveBullets
                        + world.playerModifiers(PlayerId::Player1).bonusMaxBullets;
    int maxSeen = 0;
    for (int i = 0; i < 40; ++i) {
        world.step(0.05, fire, idle);
        const int count = static_cast<int>(world.bullets().size());
        assert(count <= ammoCap);
        maxSeen = std::max(maxSeen, count);
    }
    assert(p1.alive);
    assert(maxSeen == ammoCap);

    givePlayerCard(CardId::TwinBarrel);
    assert(world.playerModifiers(PlayerId::Player1).barrelLevel);
    assert(world.roundOutcome() == RoundOutcome::None);

    world.config().fireCooldownSec = 0.001; // effective cooldown must clamp to >= 0.05s
    p1.pos = {460.0, 240.0};
    p1.angle = 0.0;
    p2.pos = {100.0, 400.0};
    p2.angle = 0.0;
    assert(p1.hp == 3 && p1.maxHp == 3);
    world.step(0.05, fire, idle);
    assert(p1.hp == 2); // doubleShot still deals at most 1 HP on a blocked muzzle
    assert(p1.alive);
    assert(world.bullets().empty());
    assert(p1.activeBullets == 0);
    assert(p1.fireCooldownSec >= 0.05 - 1e-6);

    // Open-space doubleShot spawns two angled bullets.
    p1.fireCooldownSec = 0.0;
    p1.pos = {100.0, 240.0};
    p1.angle = 0.0;
    world.step(0.05, fire, idle);
    assert(world.bullets().size() == 2);
    assert(p1.activeBullets == 2);

    for (int level : {2, 3}) {
        world.resetRound();
        world.config().fireCooldownSec = .25;
        givePlayerCard(CardId::TwinBarrel);
        assert(world.barrelLevel(PlayerId::Player1) == level);
        p1.pos = {100,240};
        p2.pos = {400,400};
        world.step(.01, fire, idle);
        if (level == 2) {
            assert(p1.activeBullets == 4);
        } else {
            assert(world.bullets().empty() && p1.activeBullets == 0);
            assert(world.lasers()[0].remaining > 0 && p1.fireCooldownSec >= .45);
            assert(approx(world.lasers()[0].points[1].x, 476., .001));
            world.resetRound();
            assert(world.lasers()[0].remaining == 0);
            p1.pos = {100,240};
            p2.pos = {300,240};
            p1.angle = 0;
            world.step(.01, fire, idle);
            assert(p2.hp == 2 && approx(world.lasers()[0].points[1].x,284.,.001));
            for (int i=0;i<5;++i) world.step(.05, fire, idle);
            assert(p2.hp == 2 && world.lasers()[0].remaining == 0);
            world.resetRound();
            p1.pos = {460,240};
            p1.angle = 0;
            p2.pos = {110,240};
            world.step(.01, fire, idle);
            assert(p1.hp == 2 && world.lasers()[0].remaining == 0);
        }
    }
    world.resetRound();
    playLoserRound();
    for (auto c : world.draftChoices()) assert(c != CardId::TwinBarrel);
}

void testLaserPath()
{
    Maze arena(1, 1, 1, 480, 8);
    std::array<Tank,2> cars{};
    cars[0].alive = cars[1].alive = true;
    cars[0].pos = {100,100};
    cars[1].pos = {376,338};
    // Bounce at (476,288), then encounter P2 on the reflected leg.
    const auto bank = traceLaser({124,112}, normalized({2,1}), arena, cars, 0,16);
    assert(bank.count == 3 && bank.hitIndex == 1);
    assert(approx(bank.points[1].x,476) && approx(bank.points[1].y,288));
    const auto back = traceLaser({124,100},{1,0},arena,cars,0,16);
    assert(back.hitIndex == 0 && approx(back.points[2].x,116));
    cars[0].alive = cars[1].alive = false;
    const auto corner = traceLaser({240,240},normalized({1,1}),arena,cars,0,16);
    assert(corner.count == 3 && corner.points[2].x < 240 && corner.points[2].y < 240);
    double total = 0;
    for (int i = 1; i < corner.count; ++i) total += length(corner.points[i]-corner.points[i-1]);
    assert(approx(total,1.25*std::hypot(480.,480.),1e-5));
    Maze narrow(1,1,10,96,8);
    const auto shortLegs = traceLaser({48,48},{1,0},narrow,cars,0,16);
    assert(shortLegs.count == 5);
    // A tank behind the first wall cannot be hit through it.
    Maze corridor(4, 3, 3, 96, 8, 0);
    cars[1].alive = true;
    for (const auto &wall : corridor.walls()) {
        if (wall.w >= wall.h || wall.x <= 0 || wall.x > 240) continue;
        cars[1].pos = {wall.x + 48, wall.y + 48};
        const auto blocked = traceLaser({wall.x - 24, wall.y + 48},{1,0},corridor,cars,0,16);
        assert(blocked.hitIndex == -1);
    }
}

void testSuppliesAndLightning()
{
    GameWorld w;
    w.setMode(GameMode::Local2P);
    auto &a = w.tank(PlayerId::Player1);
    auto &b = w.tank(PlayerId::Player2);
    const auto tick = [&](int n) { while (n-- > 0) w.step(.05, {}, {}); };
    assert(w.supplies().size() == 2);
    const auto items = w.supplies();
    w.resetRound(w.maze().seed());
    assert(length(items[0].pos - w.supplies()[0].pos) < .01);
    a.pos = items[0].pos;
    b.pos = items[1].pos;
    tick(1);
    assert(w.supplies().empty() && a.hp == a.maxHp + 1);
    assert(w.ammoLimit(PlayerId::Player2) == 8);
    w.togglePause();
    tick(200);
    assert(w.overdrive(PlayerId::Player2) == 8);
    w.togglePause();
    tick(165);
    assert(w.ammoLimit(PlayerId::Player2) == 5);
    tick(450);
    assert(w.supplies().size() == 2 && !w.lightning());
    w.setRuleSet(RuleSet::Feast);
    for (int round = 0; round < 7; ++round) {
        assert(!w.hellMode());
        b.alive = false;
        tick(12);
        assert(w.skipDraft());
        assert(w.selectDraftCard(CardId::WineFrenzy));
    }
    assert(w.hellMode() && w.playerSanity(PlayerId::Player1) == -180);
    assert(w.playerSanity(PlayerId::Player2) > -180);
    tick(118);
    assert(!w.lightning());
    tick(4);
    assert(w.lightning() && w.lightning()->remaining > 2);
    auto &victim = length(a.pos - w.lightning()->pos) < 1 ? a : b;
    victim.hp = 3;
    tick(39);
    assert(victim.hp == 3);
    tick(10);
    assert(victim.hp == 2);
    tick(20);
    assert(!w.lightning() && victim.hp == 2);
    w.resetMatch();
    assert(!w.hellMode() && !w.lightning());
}

} // namespace

int main()
{
    testLaserPath();
    testSuppliesAndLightning();
    testMazeSeedsAndSpawns();
    testFastBulletDoesNotTunnel();
    testBouncePreservesSpeedAndFlipsAxis();
    testSelfDamageGraceAndBouncedOwnerHit();
    testMuzzleSpawnAgainstWall();
    testTankWallCollision();
    testWorldBulletExpiryReleasesActiveBullets();
    testWorldTankMaxHpAndSecondHit();
    testWorldSimultaneousKillIsDraw();
    testWorldGraceWindowDrawAndWin();
    testBotPathAcrossMazeSeeds();
    testBotAimsMovesAndFiresWhenAligned();
    testBotBlocksFireBehindWallOrOffTarget();
    testFiringIntoWallBackfires();
    testFiringInOpenSpaceSpawnsBullet();
    testBotBlocksFireWhenFacingWallInMuzzleRange();
    testBotBankShotAndBulletDodge();
    testMuzzleCornerSkimDoesNotFalseBackfire();
    testFlatWallReflectionRegression();
    testGenuineWallPenetrationStillBackfires();
    testWorldVsBotDrivesP2();
    testTankDeathDropsAlive();
    testFeastClassicNeutrality();
    testFeastSanityPacing();
    testFeastDraftSchemeB();
    testFeastLowSanityRecoil();
    testFeastClampingAndDoubleShot();

    std::cout << "TankCoreTests: all tests passed\n";
    return 0;
}
