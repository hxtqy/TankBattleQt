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

struct LaserBeam {
    static constexpr int maxReflections = 3;
    static constexpr double duration = .18;
    std::array<Vec2, maxReflections + 2> points{};
    int count = 0;
    int hitIndex = -1;
    double remaining = 0;
};

LaserBeam traceLaser(Vec2 start, Vec2 dir, const Maze &maze,
                     const std::array<Tank, 2> &tanks, std::size_t shooter, double radius);

// Owns one running match: maze, tanks, bullets, explosions, scores, and round
// state. Pure C++17; render code reads it through the const getters.
class GameWorld final {
public:
    GameWorld();

    void resetRound(std::optional<std::uint32_t> seed = std::nullopt);
    void resetMatch();
    void setMode(GameMode mode);
    GameMode mode() const { return mode_; }
    void setRuleSet(RuleSet ruleSet);
    RuleSet ruleSet() const { return ruleSet_; }
    void updateRules(float fireCooldownSec, int tankMaxHp);
    void togglePause();
    void step(double dt, const PlayerInput &p1, const PlayerInput &p2);

    const TankModifiers &playerModifiers(PlayerId id) const;
    int playerSanity(PlayerId id) const;
    float distortionLevel(PlayerId id) const;

    bool hasPendingDraft() const { return draftStage_ != DraftStage::None; }
    DraftStage draftStage() const { return draftStage_; }
    PlayerId pendingDraftPlayer() const { return pendingDraftPlayer_; }
    const std::vector<CardId> &draftChoices() const { return draftChoices_; }
    bool selectDraftCard(CardId card);
    bool skipDraft();

    GameConfig &config() { return config_; }
    const GameConfig &config() const { return config_; }
    const Maze &maze() const { return maze_; }
    Tank &tank(PlayerId id);
    const Tank &tank(PlayerId id) const;
    const std::vector<Bullet> &bullets() const { return bullets_; }
    const std::vector<ExplosionEffect> &explosions() const { return explosions_; }
    const std::array<int, 2> &scores() const { return scores_; }
    const std::array<LaserBeam, 2> &lasers() const { return lasers_; }
    bool hellMode() const { return hell_; }
    const std::vector<Supply> &supplies() const { return supplies_; }
    const std::optional<Lightning> &lightning() const { return lightning_; }
    double overdrive(PlayerId id) const { return boost_[tankIndex(id)]; }
    int ammoLimit(PlayerId id) const;
    int barrelLevel(PlayerId id) const { return playerModifiers(id).barrelLevel; }
    int roundNumber() const { return roundNumber_; }
    bool paused() const { return paused_; }
    RoundOutcome roundOutcome() const { return roundOutcome_; }
    double roundEndTimerSec() const { return roundEndTimerSec_; }

private:
    static std::size_t tankIndex(PlayerId id);
    void tryFire(Tank &tank, const PlayerInput &input, const std::array<Tank, 2> &beforeRecoil);
    void releaseBullet(int ownerId);
    void damageTank(Tank &tank, int amount);
    void spawnSupply(SupplyKind kind);
    void updateField(double dt);
    void updateBullets(double dt);
    void updateExplosions(double dt);
    void updateRoundEnd(double dt);
    void lockRoundOutcome();
    std::uint32_t nextRandom();
    void generateNormalDraftChoices();
    void generatePactDraftChoices();
    void autoPickBotNormalCard();
    bool advanceDraft();
    void clearDraft();
    double effectiveMoveSpeedMult(std::size_t index) const;
    double effectiveTurnSpeedMult(std::size_t index) const;
    double effectiveBulletSpeedMult(std::size_t index) const;
    double effectiveCooldownSec(std::size_t index) const;

    std::array<LaserBeam, 2> lasers_{};
    std::array<int, 2> laserHits_{};
    bool hell_ = false;
    std::vector<Supply> supplies_;
    std::optional<Lightning> lightning_;
    std::array<double, 2> boost_{};
    double refill_ = 0, strike_ = 0;
    std::uint32_t fieldSeed_ = 0;
    GameConfig config_;
    GameMode mode_ = GameMode::VsBot;
    RuleSet ruleSet_ = RuleSet::Classic;
    BotController bot_;
    Maze maze_;
    std::array<Tank, 2> tanks_;
    std::vector<Bullet> bullets_;
    std::vector<ExplosionEffect> explosions_;
    std::array<int, 2> scores_{0, 0};
    std::array<TankModifiers, 2> modifiers_{};
    std::array<int, 2> sanity_{100, 100};
    DraftStage draftStage_ = DraftStage::None;
    PlayerId pendingDraftPlayer_ = PlayerId::Player1;
    std::vector<CardId> draftChoices_;
    std::uint32_t worldRng_ = 0x5EED1234u;
    int roundNumber_ = 1;
    bool paused_ = false;
    RoundOutcome roundOutcome_ = RoundOutcome::None;
    double roundEndTimerSec_ = 0.0;
    std::uint32_t nextSeed_ = 0;
    bool roundStarted_ = false;
};

} // namespace tank::core
