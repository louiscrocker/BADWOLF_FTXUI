// Copyright 2026 Lou Crocker / BADWOLF Software LLC. All rights reserved.
// Use of this source code is governed by the MIT license that can be found in
// the LICENSE file.

/// @file ftchess/main.cpp
/// Chess against a small engine, drawn on an ftxui::Canvas.
///
/// The game starts with the engine playing itself; press Enter to take the
/// white pieces. Arrow keys (or hjkl) move the cursor and Enter picks up and
/// puts down a piece; the mouse works too. u takes a move back, s swaps
/// sides, n starts again, q quits.
///
/// The board is one canvas. Squares are cells with a background colour, and
/// on a terminal with room for it the pieces are braille sprites that slide
/// from square to square. A smaller terminal gets letters instead.
///
/// The rules are complete except for one simplification: a pawn always
/// promotes to a queen. Draws by stalemate, threefold repetition, the
/// fifty-move rule and insufficient material are recognised.
///
/// The engine is an iterative-deepening alpha-beta search with a capture
/// search at the leaves. It runs on the main loop inside a time budget, so
/// there is no thread and no lock.

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <random>
#include <string>
#include <vector>

#include "ftxui/component/animation.hpp"
#include "ftxui/component/app.hpp"
#include "ftxui/component/component.hpp"
#include "ftxui/component/component_base.hpp"
#include "ftxui/component/event.hpp"
#include "ftxui/component/mouse.hpp"
#include "ftxui/dom/canvas.hpp"
#include "ftxui/dom/elements.hpp"
#include "ftxui/screen/box.hpp"
#include "ftxui/screen/color.hpp"

using namespace ftxui;

namespace {

// ---------------------------------------------------------------------------
// The rules
// ---------------------------------------------------------------------------

// Pieces are 1..6 for white and -1..-6 for black; 0 is an empty square.
enum Piece : int8_t { kPawn = 1, kKnight, kBishop, kRook, kQueen, kKing };

// A square is rank * 8 + file, so a1 is 0, h1 is 7 and h8 is 63.
int File(int square) {
  return square & 7;
}
int Rank(int square) {
  return square >> 3;
}

struct Move {
  int8_t from = 0;
  int8_t to = 0;
  bool operator==(const Move& other) const {
    return from == other.from && to == other.to;
  }
};

struct MoveList {
  std::array<Move, 256> moves;
  int size = 0;
  void Add(int from, int to) {
    moves[size_t(size++)] = {int8_t(from), int8_t(to)};
  }
};

struct Position {
  std::array<int8_t, 64> board{};
  bool white = true;                // White is to move.
  std::array<bool, 4> castle{};     // White short, white long, black short,
                                    // black long.
  int8_t en_passant = -1;           // The square a pawn just skipped, or -1.
  int16_t quiet_plies = 0;          // Since the last capture or pawn move.

  // Two positions repeat when the same moves are available in both.
  bool SameAs(const Position& other) const {
    return board == other.board && white == other.white &&
           castle == other.castle && en_passant == other.en_passant;
  }
};

Position StartPosition() {
  Position p;
  const int8_t back[8] = {kRook, kKnight, kBishop, kQueen,
                          kKing, kBishop, kKnight, kRook};
  for (int file = 0; file < 8; ++file) {
    p.board[size_t(file)] = back[file];
    p.board[size_t(8 + file)] = kPawn;
    p.board[size_t(48 + file)] = -kPawn;
    p.board[size_t(56 + file)] = int8_t(-back[file]);
  }
  p.castle = {true, true, true, true};
  return p;
}

const int kKnightSteps[8][2] = {{1, 2},   {2, 1},   {2, -1}, {1, -2},
                                {-1, -2}, {-2, -1}, {-2, 1}, {-1, 2}};
const int kKingSteps[8][2] = {{1, 0},  {1, 1},   {0, 1},  {-1, 1},
                              {-1, 0}, {-1, -1}, {0, -1}, {1, -1}};

bool OnBoard(int file, int rank) {
  return file >= 0 && file < 8 && rank >= 0 && rank < 8;
}

/// Whether a piece of the given colour attacks the square.
bool Attacked(const Position& p, int square, bool by_white) {
  const int sign = by_white ? 1 : -1;
  const int file = File(square);
  const int rank = Rank(square);

  // A white pawn attacks upwards, so it stands one rank below its target.
  const int pawn_rank = rank - sign;
  for (int df : {-1, 1}) {
    if (OnBoard(file + df, pawn_rank) &&
        p.board[size_t(pawn_rank * 8 + file + df)] == sign * kPawn) {
      return true;
    }
  }
  for (const auto& step : kKnightSteps) {
    const int f = file + step[0];
    const int r = rank + step[1];
    if (OnBoard(f, r) && p.board[size_t(r * 8 + f)] == sign * kKnight) {
      return true;
    }
  }
  for (int i = 0; i < 8; ++i) {
    const int df = kKingSteps[i][0];
    const int dr = kKingSteps[i][1];
    int f = file + df;
    int r = rank + dr;
    if (OnBoard(f, r) && p.board[size_t(r * 8 + f)] == sign * kKing) {
      return true;
    }
    const bool diagonal = df != 0 && dr != 0;
    while (OnBoard(f, r)) {
      const int piece = p.board[size_t(r * 8 + f)];
      if (piece != 0) {
        if (piece == sign * kQueen ||
            piece == sign * (diagonal ? kBishop : kRook)) {
          return true;
        }
        break;
      }
      f += df;
      r += dr;
    }
  }
  return false;
}

int KingSquare(const Position& p, bool white) {
  const int8_t king = int8_t(white ? kKing : -kKing);
  for (int square = 0; square < 64; ++square) {
    if (p.board[size_t(square)] == king) {
      return square;
    }
  }
  return -1;
}

bool InCheck(const Position& p, bool white) {
  const int king = KingSquare(p, white);
  return king >= 0 && Attacked(p, king, !white);
}

/// The moves of the side to move, without asking whether they leave its own
/// king in check. With captures_only, just the captures and promotions.
void Generate(const Position& p, MoveList& out, bool captures_only) {
  const int sign = p.white ? 1 : -1;
  for (int from = 0; from < 64; ++from) {
    const int piece = p.board[size_t(from)] * sign;
    if (piece <= 0) {
      continue;
    }
    const int file = File(from);
    const int rank = Rank(from);

    auto step_to = [&](int f, int r) {
      if (!OnBoard(f, r)) {
        return;
      }
      const int target = p.board[size_t(r * 8 + f)] * sign;
      if (target > 0 || (captures_only && target == 0)) {
        return;
      }
      out.Add(from, r * 8 + f);
    };
    auto slide = [&](int df, int dr) {
      int f = file + df;
      int r = rank + dr;
      while (OnBoard(f, r)) {
        const int target = p.board[size_t(r * 8 + f)] * sign;
        if (target > 0) {
          break;
        }
        if (target < 0 || !captures_only) {
          out.Add(from, r * 8 + f);
        }
        if (target < 0) {
          break;
        }
        f += df;
        r += dr;
      }
    };

    switch (piece) {
      case kPawn: {
        const int next = rank + sign;
        if (next < 0 || next > 7) {
          break;
        }
        const bool promotes = next == 0 || next == 7;
        if (p.board[size_t(next * 8 + file)] == 0) {
          if (!captures_only || promotes) {
            out.Add(from, next * 8 + file);
          }
          const int home = p.white ? 1 : 6;
          if (!captures_only && rank == home &&
              p.board[size_t((next + sign) * 8 + file)] == 0) {
            out.Add(from, (next + sign) * 8 + file);
          }
        }
        for (int df : {-1, 1}) {
          if (!OnBoard(file + df, next)) {
            continue;
          }
          const int to = next * 8 + file + df;
          if (p.board[size_t(to)] * sign < 0 || to == p.en_passant) {
            out.Add(from, to);
          }
        }
        break;
      }
      case kKnight:
        for (const auto& step : kKnightSteps) {
          step_to(file + step[0], rank + step[1]);
        }
        break;
      case kKing:
        for (const auto& step : kKingSteps) {
          step_to(file + step[0], rank + step[1]);
        }
        break;
      default:
        for (const auto& step : kKingSteps) {
          const bool diagonal = step[0] != 0 && step[1] != 0;
          if (piece == kQueen || (piece == kBishop) == diagonal) {
            slide(step[0], step[1]);
          }
        }
        break;
    }
  }

  if (captures_only) {
    return;
  }
  // Castling: the squares between are empty, and the king is not in check,
  // does not pass through check and does not land in it.
  const int home = p.white ? 0 : 56;
  const size_t rights = p.white ? 0 : 2;
  auto empty = [&](int square) { return p.board[size_t(square)] == 0; };
  auto safe = [&](int square) { return !Attacked(p, square, !p.white); };
  if (p.castle[rights] && empty(home + 5) && empty(home + 6) &&
      safe(home + 4) && safe(home + 5) && safe(home + 6)) {
    out.Add(home + 4, home + 6);
  }
  if (p.castle[rights + 1] && empty(home + 1) && empty(home + 2) &&
      empty(home + 3) && safe(home + 4) && safe(home + 3) && safe(home + 2)) {
    out.Add(home + 4, home + 2);
  }
}

/// The position after a move.
Position Make(const Position& p, Move m) {
  Position n = p;
  const int8_t piece = p.board[size_t(m.from)];
  const int8_t target = p.board[size_t(m.to)];
  const int kind = std::abs(piece);
  n.board[size_t(m.from)] = 0;
  n.board[size_t(m.to)] = piece;
  n.en_passant = -1;
  n.quiet_plies = (kind == kPawn || target != 0) ? 0 : int16_t(p.quiet_plies + 1);

  if (kind == kPawn) {
    const int back = piece > 0 ? -8 : 8;
    if (m.to == p.en_passant) {
      n.board[size_t(m.to + back)] = 0;
    }
    if (std::abs(m.to - m.from) == 16) {
      n.en_passant = int8_t((m.from + m.to) / 2);
    }
    if (Rank(m.to) == 0 || Rank(m.to) == 7) {
      n.board[size_t(m.to)] = int8_t(piece > 0 ? kQueen : -kQueen);
    }
  }
  if (kind == kKing && std::abs(m.to - m.from) == 2) {
    const int home = m.from - 4;
    const bool is_short = m.to > m.from;
    const int rook_from = home + (is_short ? 7 : 0);
    const int rook_to = home + (is_short ? 5 : 3);
    n.board[size_t(rook_to)] = n.board[size_t(rook_from)];
    n.board[size_t(rook_from)] = 0;
  }

  // A right to castle is lost when its king or rook moves, or the rook is
  // taken: either way the move touches one of these squares.
  for (int square : {int(m.from), int(m.to)}) {
    if (square == 4 || square == 7) {
      n.castle[0] = false;
    }
    if (square == 4 || square == 0) {
      n.castle[1] = false;
    }
    if (square == 60 || square == 63) {
      n.castle[2] = false;
    }
    if (square == 60 || square == 56) {
      n.castle[3] = false;
    }
  }
  n.white = !p.white;
  return n;
}

/// The moves that do not leave the mover's own king in check.
std::vector<Move> LegalMoves(const Position& p) {
  MoveList all;
  Generate(p, all, false);
  std::vector<Move> legal;
  for (int i = 0; i < all.size; ++i) {
    const Move m = all.moves[size_t(i)];
    if (!InCheck(Make(p, m), p.white)) {
      legal.push_back(m);
    }
  }
  return legal;
}

/// Neither side has the pieces to give mate.
bool InsufficientMaterial(const Position& p) {
  int minor = 0;
  for (int8_t piece : p.board) {
    const int kind = std::abs(piece);
    if (kind == kPawn || kind == kRook || kind == kQueen) {
      return false;
    }
    minor += (kind == kKnight || kind == kBishop) ? 1 : 0;
  }
  return minor <= 1;
}

// ---------------------------------------------------------------------------
// The engine
// ---------------------------------------------------------------------------

constexpr int kValue[7] = {0, 100, 320, 330, 500, 900, 0};
constexpr int kMate = 30000;
constexpr int kInfinity = 32000;

// Where each piece likes to stand, from white's side. Index 0 holds the
// king's table for the endgame.
struct Tables {
  int square[7][64];
  Tables() {
    for (int s = 0; s < 64; ++s) {
      const int file = File(s);
      const int rank = Rank(s);
      // 0 at the edge of the board, 6 in the middle.
      const int centre = (file < 4 ? file : 7 - file) + (rank < 4 ? rank : 7 - rank);
      square[kPawn][s] = (rank - 1) * 6 +
                         ((file == 3 || file == 4) && rank >= 3 ? 14 : 0) -
                         ((file == 3 || file == 4) && rank == 1 ? 12 : 0);
      square[kKnight][s] = centre * 7 - 20;
      square[kBishop][s] = centre * 3 - (rank == 0 ? 8 : 0);
      square[kRook][s] = (rank == 6 ? 20 : 0) + (file == 3 || file == 4 ? 6 : 0);
      square[kQueen][s] = centre;
      square[kKing][s] = -centre * 8 + (rank == 0 ? 16 : 0) +
                         (rank == 0 && (file <= 2 || file >= 6) ? 14 : 0);
      square[0][s] = centre * 8;
    }
  }
};

const Tables& GetTables() {
  static const Tables tables;
  return tables;
}

/// The position's worth to the side to move, in hundredths of a pawn.
int Evaluate(const Position& p) {
  const Tables& tables = GetTables();
  int score = 0;
  int pieces = 0;  // Everything but pawns and kings, both sides.
  int white_king = 0;
  int black_king = 0;
  for (int s = 0; s < 64; ++s) {
    const int piece = p.board[size_t(s)];
    if (piece == 0) {
      continue;
    }
    const int kind = std::abs(piece);
    if (kind == kKing) {
      (piece > 0 ? white_king : black_king) = s;
      continue;
    }
    if (kind != kPawn) {
      pieces += kValue[kind];
    }
    if (piece > 0) {
      score += kValue[kind] + tables.square[kind][s];
    } else {
      score -= kValue[kind] + tables.square[kind][s ^ 56];
    }
  }
  // The kings hide while there are pieces about, and come out afterwards.
  const int king_table = pieces <= 2600 ? 0 : int(kKing);
  score += tables.square[king_table][white_king];
  score -= tables.square[king_table][black_king ^ 56];
  return p.white ? score : -score;
}

class Engine {
 public:
  /// The move to play, or from == to when there is none.
  Move Choose(const Position& p, float seconds) {
    std::vector<Move> moves = LegalMoves(p);
    if (moves.empty()) {
      return {};
    }
    // Equal moves are tried in a random order, so games differ.
    std::shuffle(moves.begin(), moves.end(), random_);

    deadline_ = Clock::now() + std::chrono::duration_cast<Clock::duration>(
                                   std::chrono::duration<float>(seconds));
    stopped_ = false;
    nodes_ = 0;

    Move best = moves.front();
    for (int depth = 1; depth <= 6; ++depth) {
      int alpha = -kInfinity;
      Move best_here = moves.front();
      for (const Move& m : moves) {
        const int score = -Search(Make(p, m), depth - 1, -kInfinity, -alpha, 1);
        if (stopped_) {
          break;
        }
        if (score > alpha) {
          alpha = score;
          best_here = m;
        }
      }
      if (stopped_) {
        break;  // An unfinished depth is not to be trusted.
      }
      best = best_here;
      // The best move goes first at the next depth.
      std::stable_partition(moves.begin(), moves.end(),
                            [&](const Move& m) { return m == best; });
      if (alpha > kMate - 100 || alpha < -kMate + 100) {
        break;
      }
    }
    return best;
  }

 private:
  using Clock = std::chrono::steady_clock;

  bool OutOfTime() {
    if ((++nodes_ & 1023) == 0 && Clock::now() >= deadline_) {
      stopped_ = true;
    }
    return stopped_;
  }

  // Captures first, the most valuable victim by the least valuable attacker.
  static void Order(const Position& p, MoveList& list) {
    std::array<int, 256> key;
    for (int i = 0; i < list.size; ++i) {
      const Move m = list.moves[size_t(i)];
      const int victim = std::abs(p.board[size_t(m.to)]);
      const int attacker = std::abs(p.board[size_t(m.from)]);
      key[size_t(i)] = victim != 0 ? victim * 16 - attacker : 0;
    }
    for (int i = 1; i < list.size; ++i) {
      const Move m = list.moves[size_t(i)];
      const int k = key[size_t(i)];
      int j = i - 1;
      while (j >= 0 && key[size_t(j)] < k) {
        list.moves[size_t(j + 1)] = list.moves[size_t(j)];
        key[size_t(j + 1)] = key[size_t(j)];
        --j;
      }
      list.moves[size_t(j + 1)] = m;
      key[size_t(j + 1)] = k;
    }
  }

  // The search does not check that a move is legal. A side that leaves its
  // king to be taken loses it on the next move, which scores as a mate.
  int Search(const Position& p, int depth, int alpha, int beta, int ply) {
    if (depth <= 0) {
      return Quiesce(p, alpha, beta, ply);
    }
    if (OutOfTime()) {
      return 0;
    }
    MoveList list;
    Generate(p, list, false);
    Order(p, list);
    int best = -kInfinity;
    for (int i = 0; i < list.size; ++i) {
      const Move m = list.moves[size_t(i)];
      if (std::abs(p.board[size_t(m.to)]) == kKing) {
        return kMate - ply;
      }
      const int score = -Search(Make(p, m), depth - 1, -beta, -alpha, ply + 1);
      if (stopped_) {
        return 0;
      }
      best = std::max(best, score);
      alpha = std::max(alpha, score);
      if (alpha >= beta) {
        break;
      }
    }
    // Every move loses the king at once. Without a check, that is stalemate.
    if (best <= -(kMate - ply - 1) && !InCheck(p, p.white)) {
      return 0;
    }
    return best;
  }

  // Captures only, until the position is quiet enough to evaluate.
  int Quiesce(const Position& p, int alpha, int beta, int ply) {
    if (OutOfTime()) {
      return 0;
    }
    const int stand = Evaluate(p);
    if (stand >= beta || ply > 24) {
      return stand;
    }
    alpha = std::max(alpha, stand);
    MoveList list;
    Generate(p, list, true);
    Order(p, list);
    for (int i = 0; i < list.size; ++i) {
      const Move m = list.moves[size_t(i)];
      if (std::abs(p.board[size_t(m.to)]) == kKing) {
        return kMate - ply;
      }
      const int score = -Quiesce(Make(p, m), -beta, -alpha, ply + 1);
      if (stopped_) {
        return 0;
      }
      alpha = std::max(alpha, score);
      if (alpha >= beta) {
        break;
      }
    }
    return alpha;
  }

  Clock::time_point deadline_;
  bool stopped_ = false;
  uint32_t nodes_ = 0;
  std::mt19937 random_{std::random_device{}()};
};

// ---------------------------------------------------------------------------
// The pieces, 12 dots square
// ---------------------------------------------------------------------------

constexpr int kSpriteSize = 12;

const char* const kSprites[7][kSpriteSize] = {
    {},
    {
        "............",
        "............",
        ".....##.....",
        "....####....",
        "....####....",
        ".....##.....",
        "....####....",
        ".....##.....",
        "....####....",
        "...######...",
        "..########..",
        "............",
    },
    {
        "............",
        "....##.#....",
        "...######...",
        "..###.####..",
        "..#########.",
        "..####.####.",
        "...#..#####.",
        ".....#####..",
        "....#####...",
        "...######...",
        "..########..",
        "............",
    },
    {
        "............",
        ".....##.....",
        "....####....",
        "...##.###...",
        "...#.####...",
        "...######...",
        "....####....",
        ".....##.....",
        "....####....",
        "...######...",
        "..########..",
        "............",
    },
    {
        "............",
        "..##.##.##..",
        "..########..",
        "..########..",
        "...######...",
        "...######...",
        "...######...",
        "...######...",
        "...######...",
        "..########..",
        "..########..",
        "............",
    },
    {
        "............",
        ".#..#..#..#.",
        ".#..#..#..#.",
        ".##.####.##.",
        ".##########.",
        "..########..",
        "..########..",
        "...######...",
        "...######...",
        "..########..",
        "..########..",
        "............",
    },
    {
        ".....##.....",
        "...######...",
        ".....##.....",
        "..##.##.##..",
        ".####..####.",
        ".##########.",
        ".##########.",
        "..########..",
        "...######...",
        "..########..",
        "..########..",
        "............",
    },
};

const char kLetters[] = " PNBRQK";

// ---------------------------------------------------------------------------
// The game
// ---------------------------------------------------------------------------

enum class Outcome { Playing, WhiteWins, BlackWins, Stalemate, Draw };

// A piece on its way from one square to another.
struct Slide {
  int8_t piece = 0;
  int from = 0;
  int to = 0;
  float progress = 0.F;
};

constexpr float kSlideSeconds = 0.22F;

class Chess : public ComponentBase {
 public:
  Chess() { NewGame(true, true); }

  bool Focusable() const override { return true; }

  Element OnRender() override {
    animation::RequestAnimationFrame();

    auto board = canvas([this](Canvas& c) { DrawBoard(c); });
    return vbox({
        hbox({
            text(" ftchess ") | bold | color(Color::RGB(150, 200, 255)),
            text(demo_ ? " DEMO  press Enter to play " : "") | bold |
                color(Color::RGB(0, 0, 0)) | bgcolor(Color::RGB(150, 200, 255)),
            filler(),
            text(StatusLine() + " ") | bold,
        }),
        hbox({
            board | flex | reflect(box_),
            separator(),
            SidePanel() | size(WIDTH, EQUAL, 24),
        }) | flex,
        text(" arrows + Enter or mouse move   u undo   s swap sides   n new   "
             "q quit ") |
            dim,
    });
  }

  bool OnEvent(Event event) override {
    if (event.is_mouse()) {
      return OnMouse(event.mouse());
    }
    if (event == Event::Character('q')) {
      Quit();
      return true;
    }
    if (event == Event::Escape) {
      if (selected_ >= 0) {
        selected_ = -1;
      } else {
        Quit();
      }
      return true;
    }
    if (event == Event::Character('n')) {
      NewGame(false, human_white_);
      return true;
    }
    if (event == Event::Character('s')) {
      NewGame(false, demo_ ? true : !human_white_);
      return true;
    }
    if (event == Event::Character('u')) {
      Undo();
      return true;
    }
    if (event == Event::Return || event == Event::Character(' ')) {
      if (demo_) {
        NewGame(false, true);
      } else if (outcome_ != Outcome::Playing) {
        NewGame(false, human_white_);
      } else {
        Activate(CursorSquare());
      }
      return true;
    }

    int dx = 0;
    int dy = 0;
    if (event == Event::ArrowLeft || event == Event::Character('h')) {
      dx = -1;
    } else if (event == Event::ArrowRight || event == Event::Character('l')) {
      dx = 1;
    } else if (event == Event::ArrowUp || event == Event::Character('k')) {
      dy = -1;
    } else if (event == Event::ArrowDown || event == Event::Character('j')) {
      dy = 1;
    } else {
      return false;
    }
    if (demo_) {
      NewGame(false, true);
    }
    cursor_x_ = std::clamp(cursor_x_ + dx, 0, 7);
    cursor_y_ = std::clamp(cursor_y_ + dy, 0, 7);
    return true;
  }

  void OnAnimation(animation::Params& params) override {
    animation::RequestAnimationFrame();
    const float dt = std::min(params.duration().count(), 0.1F);

    for (Slide& slide : slides_) {
      slide.progress += dt / kSlideSeconds;
    }
    slides_.erase(std::remove_if(slides_.begin(), slides_.end(),
                                 [](const Slide& s) { return s.progress >= 1.F; }),
                  slides_.end());
    if (!slides_.empty()) {
      return;
    }

    if (outcome_ != Outcome::Playing) {
      // The demo starts another game; a player's game waits for Enter.
      over_for_ += dt;
      if (demo_ && over_for_ > 4.F) {
        NewGame(true, true);
      }
      return;
    }
    if (!EngineToMove()) {
      return;
    }
    // A short pause, so that the engine's reply does not land on top of the
    // move it answers.
    waited_ += dt;
    if (waited_ >= (demo_ ? 0.45F : 0.25F)) {
      waited_ = 0.F;
      Play(engine_.Choose(Now(), demo_ ? 0.06F : 0.15F));
    }
  }

 private:
  const Position& Now() const { return positions_.back(); }

  bool EngineToMove() const { return demo_ || Now().white != human_white_; }

  static void Quit() {
    if (App* app = App::Active()) {
      app->Exit();
    }
  }

  void NewGame(bool demo, bool human_white) {
    demo_ = demo;
    human_white_ = human_white;
    positions_.assign(1, StartPosition());
    notation_.clear();
    slides_.clear();
    selected_ = -1;
    targets_.clear();
    last_from_ = last_to_ = -1;
    outcome_ = Outcome::Playing;
    over_for_ = 0.F;
    waited_ = 0.F;
    cursor_x_ = 4;
    cursor_y_ = 6;
  }

  // -- Moves ---------------------------------------------------------------

  void Play(Move m) {
    if (m.from == m.to) {
      return;
    }
    const Position before = Now();
    const Position after = Make(before, m);
    const int8_t piece = before.board[size_t(m.from)];

    slides_.push_back({piece, m.from, m.to, 0.F});
    if (std::abs(piece) == kKing && std::abs(m.to - m.from) == 2) {
      const int home = m.from - 4;
      const bool is_short = m.to > m.from;
      slides_.push_back({int8_t(piece > 0 ? kRook : -kRook),
                         home + (is_short ? 7 : 0), home + (is_short ? 5 : 3),
                         0.F});
    }

    positions_.push_back(after);
    last_from_ = m.from;
    last_to_ = m.to;
    selected_ = -1;
    targets_.clear();

    const bool check = InCheck(after, after.white);
    const bool stuck = LegalMoves(after).empty();
    if (stuck) {
      outcome_ = !check ? Outcome::Stalemate
                        : before.white ? Outcome::WhiteWins : Outcome::BlackWins;
    } else if (after.quiet_plies >= 100 || InsufficientMaterial(after) ||
               Repetitions() >= 3) {
      outcome_ = Outcome::Draw;
    }
    over_for_ = 0.F;
    notation_.push_back(Notation(before, m) +
                        (check ? (stuck ? "#" : "+") : ""));
  }

  int Repetitions() const {
    int count = 0;
    for (const Position& p : positions_) {
      count += p.SameAs(Now()) ? 1 : 0;
    }
    return count;
  }

  static std::string SquareName(int square) {
    return std::string(1, char('a' + File(square))) +
           std::string(1, char('1' + Rank(square)));
  }

  static std::string Notation(const Position& before, Move m) {
    const int kind = std::abs(before.board[size_t(m.from)]);
    if (kind == kKing && std::abs(m.to - m.from) == 2) {
      return m.to > m.from ? "O-O" : "O-O-O";
    }
    const bool takes = before.board[size_t(m.to)] != 0 ||
                       (kind == kPawn && m.to == before.en_passant);
    std::string out;
    if (kind != kPawn) {
      out += kLetters[kind];
    }
    out += SquareName(m.from) + (takes ? "x" : "-") + SquareName(m.to);
    if (kind == kPawn && (Rank(m.to) == 0 || Rank(m.to) == 7)) {
      out += "=Q";
    }
    return out;
  }

  // Takes back the player's last move, and the engine's reply to it.
  void Undo() {
    if (demo_) {
      return;
    }
    size_t plies = EngineToMove() ? 1 : 2;
    if (positions_.size() <= plies) {
      return;
    }
    while (plies-- > 0) {
      positions_.pop_back();
      notation_.pop_back();
    }
    slides_.clear();
    selected_ = -1;
    targets_.clear();
    last_from_ = last_to_ = -1;
    outcome_ = Outcome::Playing;
    waited_ = 0.F;
  }

  // -- Input ---------------------------------------------------------------

  // The board is drawn from the player's side: black at the top for white.
  int ViewToSquare(int x, int y) const {
    return human_white_ ? (7 - y) * 8 + x : y * 8 + (7 - x);
  }
  int SquareToViewX(int square) const {
    return human_white_ ? File(square) : 7 - File(square);
  }
  int SquareToViewY(int square) const {
    return human_white_ ? 7 - Rank(square) : Rank(square);
  }
  int CursorSquare() const { return ViewToSquare(cursor_x_, cursor_y_); }

  // Enter or a click on a square: pick a piece up, or put it down.
  void Activate(int square) {
    if (demo_ || outcome_ != Outcome::Playing || EngineToMove() ||
        !slides_.empty()) {
      return;
    }
    if (selected_ >= 0 &&
        std::find(targets_.begin(), targets_.end(), square) != targets_.end()) {
      Play({int8_t(selected_), int8_t(square)});
      return;
    }
    const int piece = Now().board[size_t(square)];
    const bool own = Now().white ? piece > 0 : piece < 0;
    selected_ = -1;
    targets_.clear();
    if (!own) {
      return;
    }
    selected_ = square;
    for (const Move& m : LegalMoves(Now())) {
      if (m.from == square) {
        targets_.push_back(m.to);
      }
    }
  }

  bool OnMouse(const Mouse& mouse) {
    if (mouse.button != Mouse::Left || mouse.motion != Mouse::Pressed) {
      return false;
    }
    const int x = mouse.x - box_.x_min - origin_x_;
    const int y = mouse.y - box_.y_min - origin_y_;
    if (x < 0 || y < 0 || x >= 8 * cell_w_ || y >= 8 * cell_h_) {
      return false;
    }
    if (demo_) {
      NewGame(false, true);
      return true;
    }
    cursor_x_ = x / cell_w_;
    cursor_y_ = y / cell_h_;
    Activate(CursorSquare());
    return true;
  }

  // -- Drawing -------------------------------------------------------------

  static Color Tint(const Color& base, const Color& with) {
    return Color::Interpolate(0.55F, base, with);
  }

  void DrawBoard(Canvas& c) {
    const int columns = c.width() / 2;
    const int rows = c.height() / 4;
    // The largest squares that fit, beside a column of rank numbers and
    // above a row of file letters.
    if (columns >= 8 * 6 + 2 && rows >= 8 * 3 + 1) {
      cell_w_ = 6;
      cell_h_ = 3;
    } else if (columns >= 8 * 4 + 2 && rows >= 8 * 2 + 1) {
      cell_w_ = 4;
      cell_h_ = 2;
    } else {
      cell_w_ = 3;
      cell_h_ = 1;
    }
    origin_x_ = std::max(2, (columns - 8 * cell_w_ - 2) / 2 + 2);
    origin_y_ = std::max(0, (rows - 8 * cell_h_ - 1) / 2);

    const Position& p = Now();
    const Color light = Color::RGB(150, 175, 200);
    const Color dark = Color::RGB(84, 112, 146);
    const int checked_king =
        InCheck(p, p.white) ? KingSquare(p, p.white) : -1;
    const bool show_cursor = !demo_ && outcome_ == Outcome::Playing;

    const std::string blank(size_t(cell_w_), ' ');
    for (int vy = 0; vy < 8; ++vy) {
      for (int vx = 0; vx < 8; ++vx) {
        const int square = ViewToSquare(vx, vy);
        Color background = (File(square) + Rank(square)) % 2 == 0 ? dark : light;
        if (square == last_from_ || square == last_to_) {
          background = Tint(background, Color::RGB(230, 210, 90));
        }
        if (square == checked_king) {
          background = Tint(background, Color::RGB(255, 60, 60));
        }
        const bool target = std::find(targets_.begin(), targets_.end(),
                                      square) != targets_.end();
        if (target && p.board[size_t(square)] != 0) {
          background = Tint(background, Color::RGB(255, 110, 70));
        }
        if (square == selected_) {
          background = Color::RGB(240, 200, 80);
        } else if (show_cursor && vx == cursor_x_ && vy == cursor_y_) {
          background = Color::RGB(90, 220, 200);
        }

        const int x = origin_x_ + vx * cell_w_;
        const int y = origin_y_ + vy * cell_h_;
        for (int dy = 0; dy < cell_h_; ++dy) {
          c.DrawText(x * 2, (y + dy) * 4, blank, [&](Cell& cell) {
            cell.background_color = background;
          });
        }
        if (target && p.board[size_t(square)] == 0) {
          c.DrawText((x + cell_w_ / 2) * 2, (y + cell_h_ / 2) * 4, "•",
                     [](Cell& cell) {
                       cell.foreground_color = Color::RGB(30, 90, 60);
                       cell.bold = true;
                     });
        }
      }
      // The rank numbers, down the left.
      c.DrawText((origin_x_ - 2) * 2,
                 (origin_y_ + vy * cell_h_ + (cell_h_ - 1) / 2) * 4,
                 std::string(1, char('1' + Rank(ViewToSquare(0, vy)))),
                 [](Cell& cell) { cell.dim = true; });
    }
    // The file letters, along the bottom.
    for (int vx = 0; vx < 8; ++vx) {
      c.DrawText((origin_x_ + vx * cell_w_ + (cell_w_ - 1) / 2) * 2,
                 (origin_y_ + 8 * cell_h_) * 4,
                 std::string(1, char('a' + File(ViewToSquare(vx, 0)))),
                 [](Cell& cell) { cell.dim = true; });
    }

    // The pieces at rest, then the ones on the move, on top.
    for (int square = 0; square < 64; ++square) {
      const int8_t piece = p.board[size_t(square)];
      const bool moving =
          std::any_of(slides_.begin(), slides_.end(),
                      [&](const Slide& s) { return s.to == square; });
      if (piece != 0 && !moving) {
        DrawPiece(c, piece, float(SquareToViewX(square)),
                  float(SquareToViewY(square)));
      }
    }
    for (const Slide& slide : slides_) {
      // Ease out: quick away, gentle arrival.
      const float t = 1.F - (1.F - slide.progress) * (1.F - slide.progress);
      const float x = float(SquareToViewX(slide.from)) +
                      float(SquareToViewX(slide.to) - SquareToViewX(slide.from)) * t;
      const float y = float(SquareToViewY(slide.from)) +
                      float(SquareToViewY(slide.to) - SquareToViewY(slide.from)) * t;
      DrawPiece(c, slide.piece, x, y);
    }
  }

  // Draws a piece with its square's top-left corner at (x, y), in squares.
  void DrawPiece(Canvas& c, int8_t piece, float x, float y) const {
    const Color ink =
        piece > 0 ? Color::RGB(255, 255, 255) : Color::RGB(8, 8, 14);
    const int kind = std::abs(piece);

    if (cell_w_ == 6) {
      const int left = origin_x_ * 2 + int(x * float(cell_w_ * 2) + 0.5F);
      const int top = origin_y_ * 4 + int(y * float(cell_h_ * 4) + 0.5F);
      for (int dy = 0; dy < kSpriteSize; ++dy) {
        for (int dx = 0; dx < kSpriteSize; ++dx) {
          if (kSprites[kind][dy][dx] == '#') {
            c.DrawPoint(left + dx, top + dy, true, [&](Cell& cell) {
              cell.foreground_color = ink;
              cell.bold = true;
            });
          }
        }
      }
      return;
    }
    const int column =
        origin_x_ + int(x * float(cell_w_) + 0.5F) + (cell_w_ - 1) / 2;
    const int row = origin_y_ + int(y * float(cell_h_) + 0.5F);
    c.DrawText(column * 2, row * 4, std::string(1, kLetters[kind]),
               [&](Cell& cell) {
                 cell.foreground_color = ink;
                 cell.bold = true;
               });
  }

  std::string StatusLine() const {
    switch (outcome_) {
      case Outcome::WhiteWins:
        return "checkmate: white wins";
      case Outcome::BlackWins:
        return "checkmate: black wins";
      case Outcome::Stalemate:
        return "stalemate: a draw";
      case Outcome::Draw:
        return "a draw";
      case Outcome::Playing:
        break;
    }
    const std::string side = Now().white ? "white" : "black";
    return side + " to move" + (InCheck(Now(), Now().white) ? ": check" : "");
  }

  // What each side has taken: the start position's pieces that are gone.
  std::string Taken(bool by_white) const {
    const int start[7] = {0, 8, 2, 2, 2, 1, 1};
    std::string out;
    for (int kind = kQueen; kind >= kPawn; --kind) {
      const int8_t piece = by_white ? int8_t(-kind) : int8_t(kind);
      const int left = int(std::count(Now().board.begin(), Now().board.end(), piece));
      out += std::string(size_t(std::max(0, start[kind] - left)), kLetters[kind]);
    }
    return out;
  }

  Element SidePanel() const {
    Elements lines;
    const std::string white = demo_ ? "engine" : human_white_ ? "you" : "engine";
    const std::string black = demo_ ? "engine" : human_white_ ? "engine" : "you";
    lines.push_back(hbox({text(" white ") | bold, text(white) | dim}));
    lines.push_back(text("  took " + Taken(true)) | dim);
    lines.push_back(hbox({text(" black ") | bold, text(black) | dim}));
    lines.push_back(text("  took " + Taken(false)) | dim);
    lines.push_back(separator());

    // The last moves, a pair to a line.
    const size_t pairs = (notation_.size() + 1) / 2;
    const size_t shown = 12;
    for (size_t pair = pairs > shown ? pairs - shown : 0; pair < pairs; ++pair) {
      std::string number = std::to_string(pair + 1) + ".";
      number.resize(4, ' ');
      std::string first = notation_[pair * 2];
      first.resize(9, ' ');
      const std::string second =
          pair * 2 + 1 < notation_.size() ? notation_[pair * 2 + 1] : "";
      lines.push_back(text(" " + number + first + second));
    }
    if (outcome_ != Outcome::Playing && !demo_) {
      lines.push_back(text(""));
      lines.push_back(text(" Enter: play again") | bold);
    }
    return vbox(std::move(lines));
  }

  Engine engine_;
  std::vector<Position> positions_;    // Every position of the game so far.
  std::vector<std::string> notation_;  // One entry for each move played.
  std::vector<Slide> slides_;
  Outcome outcome_ = Outcome::Playing;
  bool demo_ = true;
  bool human_white_ = true;
  int cursor_x_ = 4;  // In view coordinates: (0, 0) is the top-left square.
  int cursor_y_ = 6;
  int selected_ = -1;
  std::vector<int> targets_;  // Where the selected piece may go.
  int last_from_ = -1;
  int last_to_ = -1;
  float waited_ = 0.F;
  float over_for_ = 0.F;

  // Where the board was last drawn, for the mouse. In terminal cells.
  Box box_;
  int origin_x_ = 2;
  int origin_y_ = 0;
  int cell_w_ = 6;
  int cell_h_ = 3;
};

}  // namespace

int main() {
  auto app = App::Fullscreen();
  app.Loop(std::make_shared<Chess>());
  return 0;
}
