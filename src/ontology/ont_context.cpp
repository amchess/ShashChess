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

// [SC:ontology] The facts the feature vocabulary is computed from. Alexander gets them from its
// classical evaluation (attack maps, pawn hash, material hash); ShashChess evaluates with a
// network, so they are computed here from the position, with the classical definitions (only when
// a school with principles is active, or in the trace).

#include <cstring>

#include "ontology.h"

namespace ShashChess {

namespace Ontology {

EvalContext::EvalContext(const Position& p) :
    pos(p) {
    std::memset(attackedBy, 0, sizeof(attackedBy));
    std::memset(attackedBy2, 0, sizeof(attackedBy2));
    phase = game_phase(pos);

    const Bitboard occ = pos.pieces();
    for (Color c : {WHITE, BLACK})
    {
        const Bitboard pawns = pos.pieces(c, PAWN);
        const Square   ksq   = pos.square<KING>(c);
        const Bitboard dbl   = c == WHITE ? shift<NORTH_WEST>(pawns) & shift<NORTH_EAST>(pawns)
                                          : shift<SOUTH_WEST>(pawns) & shift<SOUTH_EAST>(pawns);
        attackedBy[c][PAWN]       = pawn_attacks(c, pawns);
        attackedBy[c][KING]       = attacks_bb<KING>(ksq);
        attackedBy[c][ALL_PIECES] = attackedBy[c][PAWN] | attackedBy[c][KING];
        attackedBy2[c]            = dbl | (attackedBy[c][KING] & attackedBy[c][PAWN]);

        // King ring: the king's square and its neighbours, moved away from the edges, minus the
        // squares defended twice by own pawns
        const Square s = make_square(std::clamp(file_of(ksq), FILE_B, FILE_G),
                                     std::clamp(rank_of(ksq), RANK_2, RANK_7));
        kingRing[c]    = (attacks_bb<KING>(s) | s) & ~dbl;

        // Passed pawns and the squares the pawns can ever attack
        passed[c] = attackSpan[c] = 0;
        Bitboard b                = pawns;
        while (b)
        {
            const Square sq    = pop_lsb(b);
            const Bitboard front = forward_ranks_bb(c, sq);
            attackSpan[c] |= adjacent_files_bb(sq) & front;
            if (!(pos.pieces(~c, PAWN) & (adjacent_files_bb(sq) | file_bb(sq)) & front))
                passed[c] |= sq;
        }
    }
    for (Color c : {WHITE, BLACK})
    {
        const Square ksq = pos.square<KING>(c);
        // Mobility area: not the own blocked or low pawns, king, queen, pinned units, nor the
        // squares attacked by enemy pawns
        const Bitboard low = c == WHITE ? Rank2BB | Rank3BB : Rank7BB | Rank6BB;
        const Bitboard down = c == WHITE ? shift<SOUTH>(occ) : shift<NORTH>(occ);
        mobilityArea[c] = ~((pos.pieces(c, PAWN) & (down | low)) | pos.pieces(c, KING, QUEEN)
                            | (pos.blockers_for_king(c) & pos.pieces(c)) | attackedBy[~c][PAWN]);
        for (PieceType pt : {KNIGHT, BISHOP, ROOK, QUEEN})
        {
            Bitboard b = pos.pieces(c, pt);
            while (b)
            {
                const Square s = pop_lsb(b);
                // sliders see through own queens (and rooks along files and ranks), as in the
                // classical evaluation
                Bitboard a = pt == BISHOP ? attacks_bb(BISHOP, s, occ ^ pos.pieces(QUEEN))
                           : pt == ROOK   ? attacks_bb(ROOK, s, occ ^ pos.pieces(QUEEN)
                                                                    ^ pos.pieces(c, ROOK))
                                          : attacks_bb(pt, s, occ);
                if (pos.blockers_for_king(c) & s)
                    a &= Attacks::line_bb(ksq, s);
                attackedBy2[c] |= attackedBy[c][ALL_PIECES] & a;
                attackedBy[c][pt] |= a;
                attackedBy[c][ALL_PIECES] |= a;
            }
        }
    }
}

}  // namespace Ontology

}  // namespace ShashChess
