#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "core/BotController.h"
#include "core/Bullet.h"
#include "core/GameConfig.h"
#include "core/GameState.h"
#include "core/Maze.h"
#include "core/Tank.h"

namespace tank::core {

// Owns one running match: maze, tanks, bullets, explosions, scores, and round
// state. Pure C++17; render code reads it through the const getters.
class GameWorld final {
public:
    GameWorld();

    void resetRound(std::optional<std::uint32_t> seed = std::nullopt);
    void resetMatch();
    void setMode(GameMode mode);
    GameMode mode() const { return mode_; }
    void updateRules(float fireCooldownSec, int tankMaxHp);
    void togglePause();
    void step(double dt, const PlayerInput &p1, const PlayerInput &p2);

    GameConfig &config() { return config_; }
    const GameConfig &config() const { return config_; }
    const Maze &maze() const { return maze_; }
    Tank &tank(PlayerId id);
    const Tank &tank(PlayerId id) const;
    const std::vector<Bullet> &bullets() const { return bullets_; }
    const std::vector<ExplosionEffect> &explosions() const { return explosions_; }
    const std::array<int, 2> &scores() const { return scores_; }
    int roundNumber() const { return roundNumber_; }
    bool paused() const { return paused_; }
    RoundOutcome roundOutcome() const { return roundOutcome_; }
    double roundEndTimerSec() const { return roundEndTimerSec_; }

private:
    static std::size_t tankIndex(PlayerId id);
    void tryFire(Tank &tank, const PlayerInput &input);
    void releaseBullet(int ownerId);
    void damageTank(Tank &tank, int amount);
    void updateBullets(double dt);
    void updateExplosions(double dt);
    void updateRoundEnd(double dt);
    void lockRoundOutcome();

    GameConfig config_;
    GameMode mode_ = GameMode::VsBot;
    BotController bot_;
    Maze maze_;
    std::array<Tank, 2> tanks_;
    std::vector<Bullet> bullets_;
    std::vector<ExplosionEffect> explosions_;
    std::array<int, 2> scores_{0, 0};
    int roundNumber_ = 1;
    bool paused_ = false;
    RoundOutcome roundOutcome_ = RoundOutcome::None;
    double roundEndTimerSec_ = 0.0;
    std::uint32_t nextSeed_ = 0;
    bool roundStarted_ = false;
};

} // namespace tank::core
