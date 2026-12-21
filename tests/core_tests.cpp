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
           && mod.bonusMaxHp == 0 && !mod.doubleShot;
}

bool sameModifiers(const TankModifiers &a, const TankModifiers &b)
{
    return a.moveSpeedMult == b.moveSpeedMult && a.turnSpeedMult == b.turnSpeedMult
           && a.bulletSpeedMult == b.bulletSpeedMult && a.cooldownMult == b.cooldownMult
           && a.bonusMaxBounces == b.bonusMaxBounces
           && a.bonusMaxBullets == b.bonusMaxBullets
           && a.bonusMaxHp == b.bonusMaxHp && a.doubleShot == b.doubleShot;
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

void testFeastDraftFlow()
{
    GameWorld world;
    world.config() = oneCellConfig();
    world.setMode(GameMode::VsBot);
    world.setRuleSet(RuleSet::Feast);
    assert(world.ruleSet() == RuleSet::Feast);
    world.resetRound(41);

    auto playBotRound = [&world]() {
        Tank &p1 = world.tank(PlayerId::Player1);
        Tank &p2 = world.tank(PlayerId::Player2);
        p1.pos = {100.0, 100.0};
        p1.angle = 0.0;
        p2.pos = {140.0, 100.0};
        p2.angle = 0.0; // bot faces away and needs ~0.9s to aim back
        PlayerInput fire;
        fire.fire = true;
        const PlayerInput idle;
        int guard = 0;
        while (world.roundOutcome() == RoundOutcome::None && guard++ < 300) {
            world.step(0.05, fire, idle);
        }
        assert(world.roundOutcome() == RoundOutcome::Player1Wins);
    };

    const int firstRound = world.roundNumber();
    for (int round = 0; round < 3; ++round) {
        playBotRound();

        assert(world.hasPendingDraft());
        assert(world.pendingDraftPlayer() == PlayerId::Player1);
        const std::vector<CardId> choices = world.draftChoices();
        assert(choices.size() == 3);
        assert(choices[0] != choices[1] && choices[0] != choices[2]
               && choices[1] != choices[2]);
        int cursedCount = 0;
        for (CardId card : choices) {
            cursedCount += isCursedCard(card) ? 1 : 0;
        }
        assert(cursedCount >= 1);

        CardId chosen = choices[0];
        for (CardId card : choices) {
            if (isCursedCard(card)) {
                chosen = card;
                break;
            }
        }

        const int sanityBefore = world.playerSanity(PlayerId::Player1);
        const TankModifiers p1Before = world.playerModifiers(PlayerId::Player1);
        const TankModifiers botBefore = world.playerModifiers(PlayerId::Player2);
        const int botSanityBefore = world.playerSanity(PlayerId::Player2);

        assert(world.selectDraftCard(chosen));

        const TankModifiers &botAfter = world.playerModifiers(PlayerId::Player2);
        assert(world.playerSanity(PlayerId::Player1)
               == sanityBefore - (chosen == CardId::WineFrenzy ? 22 : 20));
        assert(!sameModifiers(p1Before, world.playerModifiers(PlayerId::Player1)));
        if (round == 0) {
            assert(!sameModifiers(botBefore, botAfter)
                   || world.playerSanity(PlayerId::Player2) < botSanityBefore);
        }
        assert(world.mode() == GameMode::VsBot);
        assert(!world.hasPendingDraft());
        assert(world.draftChoices().empty());
        assert(world.roundOutcome() == RoundOutcome::None);
        assert(world.roundNumber() == firstRound + round + 1);

        const Tank &p1 = world.tank(PlayerId::Player1);
        const int expectedHp =
            world.config().tankMaxHp + world.playerModifiers(PlayerId::Player1).bonusMaxHp;
        assert(p1.maxHp == expectedHp && p1.hp == expectedHp && p1.alive);
    }
    assert(world.playerSanity(PlayerId::Player1) < 60);
    const float distortion = world.distortionLevel(PlayerId::Player1);
    assert(distortion > 0.0f && distortion <= 1.0f);
    assert(approx(distortion, (60.0 - world.playerSanity(PlayerId::Player1)) / 60.0, 1e-5));
    assert(!world.selectDraftCard(CardId::SwiftTreads));

    // Local 2P: the loser gets the catch-up draft.
    GameWorld local;
    local.config() = oneCellConfig();
    local.setMode(GameMode::Local2P);
    local.setRuleSet(RuleSet::Feast);
    local.resetRound(53);

    auto playLocalLoss = [&local]() {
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
        assert(local.hasPendingDraft());
        assert(local.pendingDraftPlayer() == PlayerId::Player1);
        assert(local.draftChoices().size() == 3);
    };

    playLocalLoss();
    assert(local.skipDraft());
    assert(!local.hasPendingDraft());
    assert(local.roundOutcome() == RoundOutcome::None);

    playLocalLoss();
    CardId absent = CardId::SwiftTreads;
    for (int i = 0; i < 8; ++i) {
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
    assert(local.hasPendingDraft());

    const CardId pick = local.draftChoices()[0];
    assert(local.selectDraftCard(pick));
    assert(!neutralModifiers(local.playerModifiers(PlayerId::Player1)));
    assert(neutralModifiers(local.playerModifiers(PlayerId::Player2)));
    assert(local.roundOutcome() == RoundOutcome::None);
    assert(!local.hasPendingDraft());

    local.resetMatch();
    assert(local.playerSanity(PlayerId::Player1) == 100);
    assert(local.playerSanity(PlayerId::Player2) == 100);
    assert(neutralModifiers(local.playerModifiers(PlayerId::Player1)));
    assert(neutralModifiers(local.playerModifiers(PlayerId::Player2)));
    assert(local.distortionLevel(PlayerId::Player1) == 0.0f);
    assert(!local.hasPendingDraft());
    assert(local.ruleSet() == RuleSet::Feast);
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
    assert(sanity == 0);
    assert(mod.moveSpeedMult >= 0.6f && mod.moveSpeedMult <= 1.8f);
    assert(mod.turnSpeedMult >= 0.6f && mod.turnSpeedMult <= 1.8f);
    assert(mod.bulletSpeedMult >= 0.7f && mod.bulletSpeedMult <= 1.8f);
    assert(mod.cooldownMult >= 0.45f && mod.cooldownMult <= 1.5f);
    assert(mod.bonusMaxBounces >= 0 && mod.bonusMaxBounces <= 5);
    assert(mod.bonusMaxBullets >= 0 && mod.bonusMaxBullets <= 5);
    assert(mod.bonusMaxHp >= 0 && mod.bonusMaxHp <= 4);
    assert(mod.doubleShot);
    assert(isCursedCard(CardId::WineFrenzy) && isCursedCard(CardId::AbyssArmor));
    assert(!isCursedCard(CardId::TwinBarrel));

    TankModifiers frenzyMod;
    int frenzySanity = 100;
    for (int i = 0; i < 20; ++i) {
        applyCard(CardId::WineFrenzy, frenzyMod, frenzySanity);
    }
    assert(approx(frenzyMod.cooldownMult, 0.45, 1e-6));
    assert(approx(frenzyMod.bulletSpeedMult, 1.8, 1e-6));
    assert(frenzySanity == 0);

    TankModifiers armorMod;
    int armorSanity = 100;
    for (int i = 0; i < 20; ++i) {
        applyCard(CardId::AbyssArmor, armorMod, armorSanity);
    }
    assert(armorMod.bonusMaxHp == 4);
    assert(armorMod.bonusMaxBounces == 5);
    assert(armorSanity == 0);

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
                return;
            }
            assert(world.skipDraft());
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
    assert(world.playerModifiers(PlayerId::Player1).doubleShot);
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
}

} // namespace

int main()
{
    testMazeSeedsAndSpawns();
    testFastBulletDoesNotTunnel();
    testBouncePreservesSpeedAndFlipsAxis();
    testSelfDamageGraceAndBouncedOwnerHit();
    testMuzzleSpawnAgainstWall();
    testTankWallCollision();
    testWorldBulletExpiryReleasesActiveBullets();
    testWorldTankMaxHpAndSecondHit();
    testWorldSimultaneousKillIsDraw();
    testBotPathAcrossMazeSeeds();
    testBotAimsMovesAndFiresWhenAligned();
    testBotBlocksFireBehindWallOrOffTarget();
    testFiringIntoWallBackfires();
    testFiringInOpenSpaceSpawnsBullet();
    testBotBlocksFireWhenFacingWallInMuzzleRange();
    testMuzzleCornerSkimDoesNotFalseBackfire();
    testFlatWallReflectionRegression();
    testGenuineWallPenetrationStillBackfires();
    testWorldVsBotDrivesP2();
    testTankDeathDropsAlive();
    testFeastClassicNeutrality();
    testFeastDraftFlow();
    testFeastClampingAndDoubleShot();

    std::cout << "TankCoreTests: all tests passed\n";
    return 0;
}
