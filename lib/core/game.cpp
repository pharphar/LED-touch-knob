#include "game.h"

namespace mtg {

namespace {
int16_t clampI(int32_t v, int32_t lo, int32_t hi) {
  return static_cast<int16_t>(v < lo ? lo : (v > hi ? hi : v));
}
}  // namespace

GameConfig makeConfig(Format f, uint8_t players, uint8_t customLife) {
  GameConfig c{};
  c.format = f;
  c.players = static_cast<uint8_t>(clampI(players, 2, kMaxPlayers));
  switch (f) {
    case Format::Standard: c.startLife = 20; break;
    case Format::Commander: c.startLife = 40; break;
    default: c.startLife = static_cast<uint8_t>(clampI(customLife, 1, 99)); break;
  }
  return c;
}

GameState newGame(const GameConfig& c) {
  GameState g{};
  g.config = c;
  for (auto& pl : g.p) pl.life = c.startLife;
  return g;
}

bool commanderEnabled(const GameConfig& c) { return c.format == Format::Commander; }

bool validTarget(const GameState& g, Target t) {
  if (t.player >= g.config.players) return false;
  switch (t.kind) {
    case CounterKind::Life:
    case CounterKind::Poison: return true;
    case CounterKind::Commander:
      return commanderEnabled(g.config) && t.source < g.config.players && t.source != t.player;
  }
  return false;
}

int16_t counterValue(const GameState& g, Target t) {
  if (!validTarget(g, t)) return 0;
  const Player& p = g.p[t.player];
  switch (t.kind) {
    case CounterKind::Life: return p.life;
    case CounterKind::Poison: return p.poison;
    case CounterKind::Commander: return p.cmd[t.source];
  }
  return 0;
}

int16_t counterMin(Target t) { return t.kind == CounterKind::Life ? kLifeMin : 0; }
int16_t counterMax(Target t) { return t.kind == CounterKind::Life ? kLifeMax : kCounterMax; }

ApplyResult apply(GameState& g, Target t, int16_t delta) {
  ApplyResult r{0, false, false, false};
  if (!validTarget(g, t)) return r;
  const bool wasLethal = isLethal(g, t.player);
  Player& p = g.p[t.player];
  const int16_t before = counterValue(g, t);
  const int16_t after = clampI(int32_t(before) + delta, counterMin(t), counterMax(t));
  r.applied = static_cast<int16_t>(after - before);
  r.hitLimit = after != before + delta;
  switch (t.kind) {
    case CounterKind::Life: p.life = after; break;
    case CounterKind::Poison: p.poison = static_cast<uint8_t>(after); break;
    case CounterKind::Commander: {
      p.cmd[t.source] = static_cast<uint8_t>(after);
      const int16_t oldLife = p.life;
      p.life = clampI(int32_t(p.life) - r.applied, kLifeMin, kLifeMax);
      r.lifeAlsoChanged = p.life != oldLife;
      break;
    }
  }
  r.becameLethal = !wasLethal && isLethal(g, t.player);
  return r;
}

bool isLethal(const GameState& g, uint8_t player) {
  if (player >= g.config.players) return false;
  const Player& p = g.p[player];
  if (p.poison >= kPoisonLethal) return true;
  for (uint8_t s = 0; s < g.config.players; s++)
    if (p.cmd[s] >= kCmdLethal) return true;
  return false;
}

bool cmdWarning(const GameState& g, uint8_t player) {
  if (player >= g.config.players) return false;
  for (uint8_t s = 0; s < g.config.players; s++)
    if (g.p[player].cmd[s] >= kCmdWarning) return true;
  return false;
}

}  // namespace mtg
