// Games. Every game is an original NOU implementation of a classic design; the intro screen of
// each one credits the people who created the original.
#pragma once
#include <memory>

#include "Core/Screen.h"

std::unique_ptr<Screen> makeSnake(AppContext& ctx);
std::unique_ptr<Screen> makePong(AppContext& ctx);
std::unique_ptr<Screen> makeBlocks(AppContext& ctx);
std::unique_ptr<Screen> makeBreakout(AppContext& ctx);
std::unique_ptr<Screen> makeFlap(AppContext& ctx);
std::unique_ptr<Screen> makeGame2048(AppContext& ctx);
std::unique_ptr<Screen> makeMinesweeper(AppContext& ctx);
std::unique_ptr<Screen> makeLife(AppContext& ctx);
std::unique_ptr<Screen> makeTicTacToe(AppContext& ctx);
std::unique_ptr<Screen> makeConnectFour(AppContext& ctx);
std::unique_ptr<Screen> makeMemory(AppContext& ctx);
std::unique_ptr<Screen> makeReaction(AppContext& ctx);
std::unique_ptr<Screen> makeLightsOut(AppContext& ctx);
