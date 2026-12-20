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

// [SC:ontology] Engine bindings of the ontology for ShashChess.
//
// ShashChess evaluates with an NNUE network, not with a sum of hand-crafted terms. Its ontology
// therefore has:
//   - the same chess concepts as Alexander (Pieces > MinorPieces > Knights ..., PawnStructure,
//     KingSafety, Space ...), so that a .ont school is portable between the two engines; here they
//     carry no network weight: their weights act on the principles of their branch;
//   - the concepts of the network: its two outputs (PSQT "material and placement", layer stacks
//     "positional judgement"), whose weights scale the outputs in evaluate(), and its three input
//     families (placement, piece relations, pawn pairs), measured by the NNUE Explainer in the trace;
//   - the constants of the blend of evaluate() as parameters.

#ifndef ONT_ENGINE_H_INCLUDED
#define ONT_ENGINE_H_INCLUDED

#include <algorithm>
#include <cstdlib>

#include "../attacks.h"
#include "../bitboard.h"
#include "../position.h"
#include "../types.h"

namespace ShashChess {

namespace Ontology {

// Middlegame / endgame pair of a principle's score (internal units)
struct MgEg {
    int  mg = 0, eg = 0;
    MgEg operator-(const MgEg& o) const { return {mg - o.mg, eg - o.eg}; }
};

// Game phase from the non-pawn material: 128 full middlegame .. 0 pure endgame
constexpr int MidgameLimit = 15258, EndgameLimit = 3915;
inline int    game_phase(const Position& pos) {
    const int npm = std::clamp(int(pos.non_pawn_material()), EndgameLimit, MidgameLimit);
    return (npm - EndgameLimit) * 128 / (MidgameLimit - EndgameLimit);
}
inline int interpolate(const MgEg& s, int phase) {
    return (s.mg * phase + s.eg * (128 - phase)) / 128;
}

// Values of the trace that give the concepts their verbal form (cp, White point of view)
enum Term {
    T_PSQT,        // network output, PSQT part
    T_POSITIONAL,  // network output, layer-stack part
    T_PLACEMENT,   // input family HalfKAv2_hm (Shapley attribution of the Explainer)
    T_RELATIONS,   // input family FullThreats
    T_PAWNPAIRS,   // input family PP_3Wide
    T_SCHOOL,      // principles of the active school
    TERM_NB
};
struct TraceValues {
    int  cp[TERM_NB]    = {};
    bool valid[TERM_NB] = {};
};

// Weights of the concepts that act on evaluate(), percent [index][MG/EG]
enum WeightIndex {
    W_PSQT,
    W_POSITIONAL,
    W_SCHOOL,
    W_NB
};
inline int  ConceptWeights[W_NB][2] = {{100, 100}, {100, 100}, {100, 100}};
inline bool NetWeightsActive        = false;  // some weight of the network outputs is not 100

// Bitboard helpers of the feature vocabulary (Alexander's classical code has them built in)
constexpr Bitboard QueenSide   = FileABB | FileBBB | FileCBB | FileDBB;
constexpr Bitboard KingSide    = FileEBB | FileFBB | FileGBB | FileHBB;
constexpr Bitboard CenterFiles = FileCBB | FileDBB | FileEBB | FileFBB;
constexpr Bitboard Center      = (FileDBB | FileEBB) & (Rank4BB | Rank5BB);
constexpr Bitboard DarkSquares = 0xAA55AA55AA55AA55ULL;

inline int distance(Square a, Square b) {
    return std::max(std::abs(int(file_of(a)) - int(file_of(b))),
                    std::abs(int(rank_of(a)) - int(rank_of(b))));
}
template<Direction D>
constexpr Bitboard shift(Bitboard b) {
    return ShashChess::shift(b, D);
}
inline Bitboard adjacent_files_bb(Square s) {
    return ShashChess::shift(file_bb(s), EAST) | ShashChess::shift(file_bb(s), WEST);
}
// Ranks strictly in front of 's' from the point of view of 'c'
inline Bitboard forward_ranks_bb(Color c, Square s) {
    return c == WHITE ? ~Rank1BB << 8 * (rank_of(s) - RANK_1)
                      : ~Rank8BB >> 8 * (RANK_8 - rank_of(s));
}
template<Color C>
constexpr Bitboard pawn_attacks_bb(Bitboard b) {
    return ShashChess::pawn_attacks_bb<C>(b);
}
inline Bitboard pawn_attacks(Color c, Bitboard b) {
    return c == WHITE ? pawn_attacks_bb<WHITE>(b) : pawn_attacks_bb<BLACK>(b);
}
inline Bitboard attacks_bb(PieceType pt, Square s, Bitboard occupied) {
    return Attacks::attacks_bb(pt, s, occupied);
}
template<PieceType Pt>
inline Bitboard attacks_bb(Square s, Bitboard occupied = 0) {
    return Attacks::attacks_bb(Pt, s, occupied);
}
inline bool opposite_bishops(const Position& pos) {
    return pos.count<BISHOP>(WHITE) == 1 && pos.count<BISHOP>(BLACK) == 1
        && bool(pos.pieces(BISHOP) & DarkSquares) && bool(pos.pieces(BISHOP) & ~DarkSquares);
}
inline int castling_rights(const Position& pos, Color c) {
    return pos.can_castle(c == WHITE ? WHITE_CASTLING : BLACK_CASTLING);
}

}  // namespace Ontology

}  // namespace ShashChess

#endif  // ONT_ENGINE_H_INCLUDED
