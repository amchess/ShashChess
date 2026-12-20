/*
  ShashChess, a UCI chess playing engine derived from Stockfish
  Copyright (C) 2004-2026 The Stockfish developers (see AUTHORS file)
  Copyright (C) 2018-2026 The ShashChess developers (see AUTHORS file)

  ShashChess is free software: you can redistribute it and/or modify
  it under the terms of the GNU General Public License as published by
  the Free Software Foundation, either version 3 of the License, or
  (at your option) any later version.

  ShashChess is distributed in the hope that it will be useful,
  but WITHOUT ANY WARRANTY; without even the implied warranty of
  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
  GNU General Public License for more details.

  You should have received a copy of the GNU General Public License
  along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#ifndef QUIESCENCE_H_INCLUDED
#define QUIESCENCE_H_INCLUDED

// [SC:quiescence] Is the position quiescent? Static analysis (the evaluation, the Master's
// Verdict, the school's view, the technical modules) has a meaning only in a quiescent position:
// one where nothing is pending for either side. This module decides it (see quiescence.cpp and the
// README, "Quiescence"); when the position is not quiescent the trace says why and stops there.
//
// Definition. A position is QUIESCENT when
//   - the side to move has a legal move and is not in check;
//   - the side to move has no TACTIC: no move (quiet, check or capture) that, against every reply,
//     wins material (at least a pawn) or mates, the captures and checks that follow included, and
//     whose gain survives the defender's quiet resources (verification at five plies);
//   - the opponent has no THREAT: no such tactic if the side to move passed (null move). Quiet
//     threats (forks, double attacks, discovered attacks, mate threats) are tactics of the
//     opponent and are therefore included.

#include <string>
#include <vector>

#include "position.h"
#include "types.h"

namespace ShashChess {

namespace Eval {

struct QuiescenceReport {
    enum Status {
        Quiescent,     // nothing pending: the static analysis is meaningful
        NotQuiescent,  // a check, a tactic or a threat is pending: static analysis is meaningless
        Terminal       // checkmate or stalemate
    };

    // Result of the tactical search for one side
    struct Tactic {
        bool              searched  = false;
        bool              mate      = false;
        int               mateIn    = 0;  // moves
        int               gainCp    = 0;  // material won, cp (P 100, N 300, B 300, R 500, Q 900)
        bool              exhausted = false;  // node budget reached
        bool              refuted   = false;  // apparent gain, refuted by the verification
        std::vector<Move> pv;
        std::vector<Move> refutation;  // best line of the verification, when refuted
        int               nodes = 0;
        bool found(int marginCp) const { return mate || (gainCp >= marginCp && !refuted); }
    };

    Status                   status   = Quiescent;
    bool                     inCheck  = false;
    int                      legal    = 0;
    Tactic                   own;     // tactic of the side to move
    Tactic                   threat;  // tactic of the opponent after a null move
    std::vector<Move>        tension;  // even exchanges of the side to move (SEE = 0)
    std::vector<std::string> reasons;
};

// Minimum material gain (cp) of a tactic: one pawn
constexpr int QuiescenceMarginCp = 100;

QuiescenceReport analyze_quiescence(Position& pos);
const char*      quiescence_status_name(QuiescenceReport::Status s);

// Block that opens the trace: the status and its reasons. For a position that is not quiescent
// it states that the static analysis is not meaningful and is not produced.
std::string quiescence_summary(const QuiescenceReport& r, const Position& pos);
// Technical module: every step of the algorithm
std::string quiescence_details(const QuiescenceReport& r, const Position& pos);

}  // namespace Eval

}  // namespace ShashChess

#endif  // QUIESCENCE_H_INCLUDED
