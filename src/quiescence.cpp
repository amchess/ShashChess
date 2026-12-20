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

// [SC:quiescence] Quiescence of the position, for the trace (definition in quiescence.h).
//
// Algorithm (the side to move is "us"); every step is printed in the trace:
//
//  0. TERMINAL   no legal move: checkmate or stalemate.
//  1. CHECK      us in check: the reply is forced, not quiescent.
//  2. TACTICS    tactical search for us: every legal move (quiet moves, checks and captures),
//     OF US      every legal reply, then a quiescence search for us (captures with SEE >= 0 and
//                promotions; at its first ply also the quiet checks, so that mates in two and
//                forks with check are seen; all evasions when in check; a side without legal
//                moves in check is mated). Alpha-beta, material only (P 100, N 300, B 300,
//                R 500, Q 900): the positional terms of the evaluation would make every move look
//                like a "gain". Found if it mates or wins at least one pawn.
//                VERIFICATION: a material gain is confirmed by a null-window search of five full
//                plies (attacker, defender, attacker, defender, attacker, then the quiescence
//                search of the defender), which gives the defender its quiet resources, e.g. the
//                double attack 5...Qd4 that refutes 4.Bxc6 dxc6 5.Nxe5 in the Ruy Lopez. A gain
//                that does not survive it is reported as refuted. A mate needs no verification:
//                every move of the defender has been searched. Confirmed: not quiescent.
//  3. THREATS    the same search for the opponent after a null move (what it would do if it were
//     OF THEM    its turn): the quiet threats (forks, double attacks, discovered attacks, mate
//                threats) and the material en prise. Found: not quiescent.
//  4. TENSION    the even exchanges available to us (SEE = 0): reported, they do not break the
//                quiescence because they do not change the material.
//  5. VERDICT    QUIESCENT only if steps 0-3 find nothing.
//
// Horizon: two full plies plus the captures and checks that follow (five plies for the
// verification). Combinations that need two quiet moves of the attacker are left to the search
// (they are no longer "static").

#include "quiescence.h"

#include <algorithm>
#include <sstream>

#include "movegen.h"
#include "uci.h"

namespace ShashChess {

namespace Eval {

namespace {

constexpr int TACTIC_DEPTH = 2;        // full-width plies before the quiescence search
constexpr int VERIFY_DEPTH = 5;        // full-width plies of the verification
constexpr int MAX_QPLY     = 12;       // plies of the quiescence search
constexpr int NODE_LIMIT   = 400000;   // detection, per side
constexpr int VERIFY_LIMIT = 3000000;  // verification, per side
constexpr int MATE         = 100000;
constexpr int INF          = 1000000;

constexpr int Value_[PIECE_TYPE_NB] = {0, 100, 300, 300, 500, 900, 0, 0};

int material(const Position& pos, Color c) {
    int v = 0;
    for (PieceType pt : {PAWN, KNIGHT, BISHOP, ROOK, QUEEN})
        v += Value_[pt] * popcount(pos.pieces(c, pt));
    return v;
}

// Material balance, side to move point of view
int balance(const Position& pos) {
    return material(pos, pos.side_to_move()) - material(pos, ~pos.side_to_move());
}

std::string side(Color c) { return c == WHITE ? "White" : "Black"; }

std::string line(const std::vector<Move>& pv, const Position& pos) {
    std::string s;
    for (Move m : pv)
        s += (s.empty() ? "" : " ") + UCIEngine::move(m, pos.is_chess960());
    return s;
}

struct TacticalSearch {
    int  limit     = NODE_LIMIT;
    int  nodes     = 0;
    bool exhausted = false;

    using Moves = std::vector<std::pair<int, Move>>;

    // Order: captures by MVV-LVA, then promotions, then checks, then the rest
    int order(const Position& pos, Move m) const {
        int o = 0;
        if (pos.capture(m))
            o += 10000 + 10 * Value_[type_of(pos.piece_on(m.to_sq()))]
               - Value_[type_of(pos.piece_on(m.from_sq()))] / 10;
        if (m.type_of() == PROMOTION)
            o += 5000;
        if (pos.gives_check(m))
            o += 1000;
        return o;
    }

    int run(Position& pos, Moves& moves, int alpha, int beta, int best, int depth, int qply,
            int ply, bool quiescence, std::vector<Move>& pv) {
        std::stable_sort(moves.begin(), moves.end(),
                         [](const auto& a, const auto& b) { return a.first > b.first; });
        std::vector<Move> child;
        for (const auto& [o, m] : moves)
        {
            StateInfo st;
            pos.do_move(m, st);
            const int v = quiescence ? -qsearch(pos, -beta, -alpha, qply + 1, ply + 1, child)
                                     : -search(pos, -beta, -alpha, depth - 1, ply + 1, child);
            pos.undo_move(m);
            if (v > best)
            {
                best = v;
                pv.assign(1, m);
                pv.insert(pv.end(), child.begin(), child.end());
                if (v > alpha)
                {
                    alpha = v;
                    if (v >= beta)
                        break;
                }
            }
        }
        return best;
    }

    int qsearch(Position& pos, int alpha, int beta, int qply, int ply, std::vector<Move>& pv) {
        ++nodes;
        pv.clear();
        const bool inCheck = bool(pos.checkers());
        Moves      moves;
        if (inCheck)
        {
            for (const auto& m : MoveList<LEGAL>(pos))
                moves.emplace_back(order(pos, m), m);
            if (moves.empty())
                return -MATE + ply;
            if (qply >= MAX_QPLY || nodes >= limit)
                return exhausted |= nodes >= limit, balance(pos);
            return run(pos, moves, alpha, beta, -MATE + ply, 0, qply, ply, true, pv);
        }
        const int stand = balance(pos);
        if (stand >= beta || qply >= MAX_QPLY || nodes >= limit)
            return exhausted |= nodes >= limit, stand;
        alpha = std::max(alpha, stand);
        for (const auto& m : MoveList<LEGAL>(pos))
        {
            if (pos.capture_stage(m))
            {
                if (pos.see_ge(m, 0))
                    moves.emplace_back(order(pos, m), m);
            }
            else if (qply == 0 && pos.gives_check(m))
                moves.emplace_back(order(pos, m), m);
        }
        return run(pos, moves, alpha, beta, stand, 0, qply, ply, true, pv);
    }

    int search(Position& pos, int alpha, int beta, int depth, int ply, std::vector<Move>& pv) {
        if (depth <= 0)
            return qsearch(pos, alpha, beta, 0, ply, pv);
        ++nodes;
        pv.clear();
        if (nodes >= limit)
            return exhausted = true, balance(pos);
        Moves moves;
        for (const auto& m : MoveList<LEGAL>(pos))
            moves.emplace_back(order(pos, m), m);
        if (moves.empty())
            return pos.checkers() ? -MATE + ply : 0;
        return run(pos, moves, alpha, beta, -INF, depth, 0, ply, false, pv);
    }
};

QuiescenceReport::Tactic find_tactic(Position& pos) {
    QuiescenceReport::Tactic t;
    TacticalSearch           s;
    const int                v = s.search(pos, -INF, INF, TACTIC_DEPTH, 0, t.pv);
    t.searched                 = true;
    t.nodes                    = s.nodes;
    t.exhausted                = s.exhausted;
    if (v >= MATE - 100)
    {
        t.mate   = true;
        t.mateIn = (MATE - v + 1) / 2;
    }
    else
        t.gainCp = v - balance(pos);

    // Verification of a material gain against the defender's quiet resources
    if (!t.mate && t.gainCp >= QuiescenceMarginCp && !t.exhausted)
    {
        TacticalSearch    s2;
        std::vector<Move> pv2;
        s2.limit       = VERIFY_LIMIT;
        const int beta = balance(pos) + QuiescenceMarginCp;
        const int v2   = s2.search(pos, beta - 1, beta, VERIFY_DEPTH, 0, pv2);
        t.nodes += s2.nodes;
        t.exhausted = s2.exhausted;
        if (v2 < beta && !s2.exhausted)
        {
            t.refuted    = true;
            t.refutation = pv2;
        }
    }
    return t;
}

std::string describe(const QuiescenceReport::Tactic& t, const Position& pos) {
    if (t.mate)
        return "mate in " + std::to_string(t.mateIn) + " (" + line(t.pv, pos) + ")";
    return line(t.pv, pos) + ", winning " + std::to_string(t.gainCp) + " cp of material";
}

}  // namespace

const char* quiescence_status_name(QuiescenceReport::Status s) {
    return s == QuiescenceReport::Quiescent    ? "QUIESCENT"
         : s == QuiescenceReport::NotQuiescent ? "NOT QUIESCENT"
                                               : "TERMINAL";
}

QuiescenceReport analyze_quiescence(Position& pos) {
    QuiescenceReport r;
    const Color      us = pos.side_to_move();
    const int        M  = QuiescenceMarginCp;

    // 0. Terminal / 1. Check
    r.legal   = int(MoveList<LEGAL>(pos).size());
    r.inCheck = bool(pos.checkers());
    if (!r.legal)
    {
        r.status = QuiescenceReport::Terminal;
        r.reasons.push_back(r.inCheck ? side(us) + " is checkmated."
                                      : side(us) + " has no legal move: stalemate.");
        return r;
    }
    if (r.inCheck)
        r.reasons.push_back(side(us) + " is in check: the reply is forced ("
                            + std::to_string(r.legal) + " legal moves).");

    // 2. Tactics of the side to move
    r.own = find_tactic(pos);
    if (r.own.found(M))
        r.reasons.push_back(side(us) + " has a tactic: " + describe(r.own, pos) + ".");

    // 3. Threats of the opponent (null move; not when in check)
    if (!r.inCheck)
    {
        StateInfo st;
        pos.do_null_move(st);
        r.threat = find_tactic(pos);
        pos.undo_null_move();
        if (r.threat.found(M))
            r.reasons.push_back(side(~us) + " threatens, if it were its move: "
                                + describe(r.threat, pos) + ".");
    }

    // 4. Tension: even exchanges
    for (const auto& m : MoveList<LEGAL>(pos))
        if (pos.capture(m) && pos.see_ge(m, 0) && !pos.see_ge(m, 1))
            r.tension.push_back(m);

    // 5. Verdict
    r.status = r.reasons.empty() ? QuiescenceReport::Quiescent : QuiescenceReport::NotQuiescent;
    if (r.reasons.empty())
        r.reasons.push_back("no check, and neither side has a tactic or a threat that mates or "
                            "wins material.");
    return r;
}

std::string quiescence_summary(const QuiescenceReport& r, const Position& pos) {
    std::stringstream ss;
    ss << std::string(64, '=') << "\n"
       << ">>> QUIESCENCE: " << quiescence_status_name(r.status) << " <<<\n";
    for (const auto& x : r.reasons)
        ss << "  - " << x << "\n";
    if (r.status == QuiescenceReport::Quiescent)
    {
        if (!r.tension.empty())
            ss << "  - Tension: " << r.tension.size() << " even exchange(s) available ("
               << line(r.tension, pos) << "); they do not change the material.\n";
        if (r.own.exhausted || r.threat.exhausted)
            ss << "  - The tactical search reached its node budget: deeper tactics are possible.\n";
        ss << "The static analysis that follows is meaningful.\n";
    }
    else if (r.status == QuiescenceReport::Terminal)
        ss << "The game is over: there is no position to analyse.\n";
    else
        ss << "STATIC ANALYSIS HAS NO MEANING HERE, so it is not produced: the evaluation, the\n"
              "Master's Verdict, the school's view and the technical modules would describe a\n"
              "position in flux. Search the position (go), or evaluate the quiet position that\n"
              "follows the forced play.\n";
    ss << std::string(64, '=') << "\n";
    return ss.str();
}

std::string quiescence_details(const QuiescenceReport& r, const Position& pos) {
    std::stringstream ss;
    const Color       us = pos.side_to_move();
    auto tactic = [&](const QuiescenceReport::Tactic& t) {
        if (!t.searched)
            return std::string("not searched (in check)");
        std::string s = t.found(QuiescenceMarginCp) ? describe(t, pos)
                      : t.refuted
                        ? "none: " + line(t.pv, pos) + " seemed to win " + std::to_string(t.gainCp)
                            + " cp, refuted at " + std::to_string(VERIFY_DEPTH) + " plies"
                            + (t.refutation.empty() ? std::string() : " (" + line(t.refutation, pos) + ")")
                      : t.gainCp > 0
                        ? "none (best line " + line(t.pv, pos) + " wins only "
                            + std::to_string(t.gainCp) + " cp)"
                        : std::string("none");
        return s + "  [" + std::to_string(t.nodes) + " nodes" + (t.exhausted ? ", budget reached" : "")
             + "]";
    };
    ss << "\n" << std::string(64, '=') << "\n"
       << "=== QUIESCENCE ANALYSIS: " << quiescence_status_name(r.status) << " ===\n"
       << "  Side to move: " << side(us) << ". A tactic mates or wins at least "
       << QuiescenceMarginCp << " cp of material\n"
       << "  (P 100, N 300, B 300, R 500, Q 900) within two full plies plus captures and checks.\n"
       << "  0. Terminal          : " << (r.legal ? "no (" + std::to_string(r.legal) + " legal moves)" : r.reasons[0])
       << "\n";
    if (r.status == QuiescenceReport::Terminal)
        return ss.str();
    ss << "  1. Check             : " << (r.inCheck ? "yes" : "no") << "\n"
       << "  2. Tactics of " << side(us) << "  : " << tactic(r.own) << "\n"
       << "  3. Threats of " << side(~us) << " : " << tactic(r.threat) << "\n"
       << "  4. Tension           : "
       << (r.tension.empty() ? std::string("none") : line(r.tension, pos)) << "\n"
       << "  5. Verdict           : " << quiescence_status_name(r.status) << "\n";
    for (const auto& x : r.reasons)
        ss << "     - " << x << "\n";
    return ss.str();
}

}  // namespace Eval

}  // namespace ShashChess
