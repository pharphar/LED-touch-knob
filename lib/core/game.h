#pragma once
#include <cstdint>

namespace mtg {

constexpr uint8_t kMaxPlayers = 4;
constexpr int16_t kLifeMin = -99, kLifeMax = 999;
constexpr uint8_t kCounterMax = 99;
constexpr uint8_t kPoisonLethal = 10, kCmdLethal = 21, kCmdWarning = 15;

enum class Format : uint8_t { Standard, Commander, Custom };
struct GameConfig { Format format; uint8_t startLife; uint8_t players; };
struct Player { int16_t life; uint8_t poison; uint8_t cmd[kMaxPlayers]; };  // cmd[source]
struct GameState { GameConfig config; Player p[kMaxPlayers]; };
enum class CounterKind : uint8_t { Life, Poison, Commander };
struct Target { CounterKind kind; uint8_t player; uint8_t source; };  // source only for Commander
struct ApplyResult { int16_t applied; bool hitLimit; bool lifeAlsoChanged; bool becameLethal; };

GameConfig makeConfig(Format f, uint8_t players, uint8_t customLife = 20);
GameState newGame(const GameConfig& c);
bool commanderEnabled(const GameConfig& c);
bool validTarget(const GameState& g, Target t);
int16_t counterValue(const GameState& g, Target t);
int16_t counterMin(Target t);
int16_t counterMax(Target t);
ApplyResult apply(GameState& g, Target t, int16_t delta);
bool isLethal(const GameState& g, uint8_t player);
bool cmdWarning(const GameState& g, uint8_t player);

}  // namespace mtg
