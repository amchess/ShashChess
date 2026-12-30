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


// [SC:ontology] Feature vocabulary: the facts of a position that the principles of a chess school
// can talk about. Every feature is an integer seen from the side 'us' (a count, a distance, a
// flag 0/1); many also return the squares they are about ('where'), used by the verbal form.
// Features belong to the detailed part of the evaluation: adding one here makes it available to
// every school. Keep the names stable: they are the words of the .ont language.

#include <algorithm>

#include "ontology.h"
#include "../bitboard.h"
#include "../position.h"

namespace ShashChess {

namespace Ontology {

namespace {

constexpr Bitboard BigCenter = (FileCBB | FileDBB | FileEBB | FileFBB)
                             & (Rank3BB | Rank4BB | Rank5BB | Rank6BB);

inline Bitboard pawn_attacks(Color c, Bitboard b) {
    return c == WHITE ? pawn_attacks_bb<WHITE>(b) : pawn_attacks_bb<BLACK>(b);
}
inline Bitboard up(Color c, Bitboard b) { return c == WHITE ? shift<NORTH>(b) : shift<SOUTH>(b); }
inline Bitboard down(Color c, Bitboard b) {
    return c == WHITE ? shift<SOUTH>(b) : shift<NORTH>(b);
}
inline Bitboard relative_rank_bb(Color c, Rank r) {
    return rank_bb(Rank(c == WHITE ? r : RANK_8 - r));
}
inline int ret(Bitboard b, Bitboard* where) {
    if (where)
        *where = b;
    return popcount(b);
}
inline int flag(bool v, Bitboard b, Bitboard* where) {
    if (where && v)
        *where = b;
    return v;
}
inline int points(const Position& pos, Color c) {
    return pos.count<PAWN>(c) + 3 * (pos.count<KNIGHT>(c) + pos.count<BISHOP>(c))
         + 5 * pos.count<ROOK>(c) + 9 * pos.count<QUEEN>(c);
}
Bitboard files_with(Bitboard b) {
    Bitboard f = 0;
    for (File x = FILE_A; x <= FILE_H; ++x)
        if (b & file_bb(x))
            f |= file_bb(x);
    return f;
}
Bitboard isolated(const Position& pos, Color us) {
    Bitboard own = pos.pieces(us, PAWN), r = 0, b = own;
    while (b)
    {
        Square s = pop_lsb(b);
        if (!(own & adjacent_files_bb(s)))
            r |= s;
    }
    return r;
}
Bitboard outposts(const EvalContext& x, Color us) {
    const Bitboard ranks = us == WHITE ? Rank4BB | Rank5BB | Rank6BB : Rank5BB | Rank4BB | Rank3BB;
    return ranks & (x.attackedBy[us][PAWN] | down(us, x.pos.pieces(PAWN)))
         & ~x.attackSpan[~us];
}
Square most_advanced(Color us, Bitboard b) {
    return b ? (us == WHITE ? msb(b) : lsb(b)) : SQ_NONE;
}

// ---- global facts --------------------------------------------------------------------------------
int f_phase(const EvalContext& x, Color, Bitboard*) { return x.phase; }
int f_ply(const EvalContext& x, Color, Bitboard*) { return x.pos.game_ply(); }
int f_open_files(const EvalContext& x, Color, Bitboard* w) {
    Bitboard f = ~files_with(x.pos.pieces(PAWN));
    if (w)
        *w = f & (Rank1BB | Rank8BB);
    return popcount(f & Rank1BB);
}
int f_pawns_both_flanks(const EvalContext& x, Color, Bitboard*) {
    return bool(x.pos.pieces(PAWN) & QueenSide) && bool(x.pos.pieces(PAWN) & KingSide);
}
int f_opposite_bishops(const EvalContext& x, Color, Bitboard*) { return opposite_bishops(x.pos); }
int f_queens_on(const EvalContext& x, Color, Bitboard*) { return x.pos.count<QUEEN>(); }
int f_total_pieces(const EvalContext& x, Color, Bitboard*) {
    return popcount(x.pos.pieces() & ~x.pos.pieces(PAWN, KING));
}
int f_total_pawns(const EvalContext& x, Color, Bitboard*) { return x.pos.count<PAWN>(); }
int f_closed_center(const EvalContext& x, Color, Bitboard* w) {
    // blocked pawns facing each other on the d and e files
    Bitboard b = x.pos.pieces(WHITE, PAWN) & shift<SOUTH>(x.pos.pieces(BLACK, PAWN))
               & (FileDBB | FileEBB);
    return ret(b, w);
}

// ---- material ------------------------------------------------------------------------------------
int f_pawns(const EvalContext& x, Color us, Bitboard* w) { return ret(x.pos.pieces(us, PAWN), w); }
int f_knights(const EvalContext& x, Color us, Bitboard* w) {
    return ret(x.pos.pieces(us, KNIGHT), w);
}
int f_bishops(const EvalContext& x, Color us, Bitboard* w) {
    return ret(x.pos.pieces(us, BISHOP), w);
}
int f_rooks(const EvalContext& x, Color us, Bitboard* w) { return ret(x.pos.pieces(us, ROOK), w); }
int f_queens(const EvalContext& x, Color us, Bitboard* w) { return ret(x.pos.pieces(us, QUEEN), w); }
int f_minors(const EvalContext& x, Color us, Bitboard* w) {
    return ret(x.pos.pieces(us, KNIGHT, BISHOP), w);
}
int f_majors(const EvalContext& x, Color us, Bitboard* w) {
    return ret(x.pos.pieces(us, ROOK, QUEEN), w);
}
int f_pieces(const EvalContext& x, Color us, Bitboard* w) {
    return ret(x.pos.pieces(us) & ~x.pos.pieces(PAWN, KING), w);
}
int f_material(const EvalContext& x, Color us, Bitboard*) { return points(x.pos, us); }
int f_material_diff(const EvalContext& x, Color us, Bitboard*) {
    return points(x.pos, us) - points(x.pos, ~us);
}
int f_bishop_pair(const EvalContext& x, Color us, Bitboard* w) {
    Bitboard b = x.pos.pieces(us, BISHOP);
    return flag(bool(b & DarkSquares) && bool(b & ~DarkSquares), b, w);
}
int f_to_move(const EvalContext& x, Color us, Bitboard*) { return x.pos.side_to_move() == us; }

// ---- pawn structure ------------------------------------------------------------------------------
int f_isolated_pawns(const EvalContext& x, Color us, Bitboard* w) {
    return ret(isolated(x.pos, us), w);
}
int f_doubled_pawns(const EvalContext& x, Color us, Bitboard* w) {
    Bitboard own = x.pos.pieces(us, PAWN);
    return ret(own & up(us, own), w);
}
int f_pawn_islands(const EvalContext& x, Color us, Bitboard*) {
    int  n = 0;
    bool in = false;
    for (File f = FILE_A; f <= FILE_H; ++f)
    {
        bool p = x.pos.pieces(us, PAWN) & file_bb(f);
        n += p && !in;
        in = p;
    }
    return n;
}
int f_passed_pawns(const EvalContext& x, Color us, Bitboard* w) {
    return ret(x.passed[us], w);
}
int f_advanced_passers(const EvalContext& x, Color us, Bitboard* w) {
    Bitboard r = relative_rank_bb(us, RANK_5) | relative_rank_bb(us, RANK_6)
               | relative_rank_bb(us, RANK_7);
    return ret(x.passed[us] & r, w);
}
int f_protected_passers(const EvalContext& x, Color us, Bitboard* w) {
    return ret(x.passed[us] & x.attackedBy[us][PAWN], w);
}
int f_passer_rank(const EvalContext& x, Color us, Bitboard* w) {
    Square s = most_advanced(us, x.passed[us]);
    if (s == SQ_NONE)
        return 0;
    if (w)
        *w = square_bb(s);
    return int(relative_rank(us, s)) + 1;
}
int f_blocked_pawns(const EvalContext& x, Color us, Bitboard* w) {
    return ret(x.pos.pieces(us, PAWN) & down(us, x.pos.pieces()), w);
}
int f_central_pawns(const EvalContext& x, Color us, Bitboard* w) {
    return ret(x.pos.pieces(us, PAWN) & (FileDBB | FileEBB), w);
}
int f_pawn_center(const EvalContext& x, Color us, Bitboard* w) {
    return ret(x.pos.pieces(us, PAWN) & Center, w);
}
int f_pawns_queenside(const EvalContext& x, Color us, Bitboard* w) {
    return ret(x.pos.pieces(us, PAWN) & QueenSide, w);
}
int f_pawns_kingside(const EvalContext& x, Color us, Bitboard* w) {
    return ret(x.pos.pieces(us, PAWN) & KingSide, w);
}
int f_queenside_majority(const EvalContext& x, Color us, Bitboard* w) {
    Bitboard qs = FileABB | FileBBB | FileCBB;
    return flag(popcount(x.pos.pieces(us, PAWN) & qs) > popcount(x.pos.pieces(~us, PAWN) & qs),
                x.pos.pieces(us, PAWN) & qs, w);
}
int f_kingside_majority(const EvalContext& x, Color us, Bitboard* w) {
    Bitboard ks = FileFBB | FileGBB | FileHBB;
    return flag(popcount(x.pos.pieces(us, PAWN) & ks) > popcount(x.pos.pieces(~us, PAWN) & ks),
                x.pos.pieces(us, PAWN) & ks, w);
}
// Our pawns on the colour of our bishop (only with a single bishop: 0 otherwise)
int f_pawns_on_bishop_color(const EvalContext& x, Color us, Bitboard* w) {
    Bitboard b = x.pos.pieces(us, BISHOP);
    if (!b || more_than_one(b))
        return 0;
    Bitboard color = (b & DarkSquares) ? DarkSquares : ~DarkSquares;
    return ret(x.pos.pieces(us, PAWN) & color, w);
}
int f_blocked_pawns_on_bishop_color(const EvalContext& x, Color us, Bitboard* w) {
    Bitboard b = x.pos.pieces(us, BISHOP);
    if (!b || more_than_one(b))
        return 0;
    Bitboard color = (b & DarkSquares) ? DarkSquares : ~DarkSquares;
    return ret(x.pos.pieces(us, PAWN) & color & down(us, x.pos.pieces()), w);
}
// Holes of our camp: squares of the central files on our 3rd-4th ranks no pawn of ours can guard
int f_holes(const EvalContext& x, Color us, Bitboard* w) {
    Bitboard camp = CenterFiles & (relative_rank_bb(us, RANK_3) | relative_rank_bb(us, RANK_4));
    return ret(camp & ~x.attackSpan[us] & ~x.pos.pieces(us, PAWN), w);
}

#define SPAN(x, c) (x.attackSpan[(c)])
// ---- colour of the squares (school of Lexy Ortega: the "colour advantage") ----------------------
// The weight of a side on a colour complex: the pieces that can act on squares of that colour,
// i.e. knights and queens (both colours) and the bishops standing on that colour. Rooks act on
// files and ranks, not on a colour. The colour of a side is the complex where its weight exceeds
// the enemy's most (ties: where the enemy has more permissive squares).
constexpr Bitboard LightSquares = ~DarkSquares;

// the enemy half without its back rank: the own 5th to 7th rank
inline Bitboard enemy_half(Color us) {
    return us == WHITE ? Rank5BB | Rank6BB | Rank7BB : Rank4BB | Rank3BB | Rank2BB;
}
inline int colour_weight(const Position& pos, Color c, Bitboard colour) {
    return pos.count<KNIGHT>(c) + pos.count<QUEEN>(c) + popcount(pos.pieces(c, BISHOP) & colour);
}
// squares of 'colour' on our 5th-7th rank that no enemy pawn can ever guard
inline Bitboard permissive(const EvalContext& x, Color us, Bitboard colour) {
    return colour & enemy_half(us) & ~SPAN(x, ~us) & ~x.pos.pieces(~us, PAWN);
}
Bitboard our_colour(const EvalContext& x, Color us) {
    int el = colour_weight(x.pos, us, LightSquares) - colour_weight(x.pos, ~us, LightSquares);
    int ed = colour_weight(x.pos, us, DarkSquares) - colour_weight(x.pos, ~us, DarkSquares);
    if (el != ed)
        return el > ed ? LightSquares : DarkSquares;
    return popcount(permissive(x, us, LightSquares)) >= popcount(permissive(x, us, DarkSquares))
           ? LightSquares
           : DarkSquares;
}
// Extra weight on our colour: the "peso in più"
int f_colour_weight_edge(const EvalContext& x, Color us, Bitboard* w) {
    Bitboard c = our_colour(x, us);
    int      e = colour_weight(x.pos, us, c) - colour_weight(x.pos, ~us, c);
    if (w)
        *w = x.pos.pieces(us, BISHOP) & c;
    return std::max(e, 0);
}
// Permissive enemy pawn structure on our colour
int f_colour_holes(const EvalContext& x, Color us, Bitboard* w) {
    return ret(permissive(x, us, our_colour(x, us)), w);
}
// The colour advantage: both components, extra weight and at least two permissive squares
int f_colour_advantage(const EvalContext& x, Color us, Bitboard* w) {
    Bitboard c     = our_colour(x, us);
    int      e     = colour_weight(x.pos, us, c) - colour_weight(x.pos, ~us, c);
    Bitboard holes = permissive(x, us, c);
    if (e < 1 || popcount(holes) < 2)
        return 0;
    if (w)
        *w = holes;
    return e;
}
// Squares of our colour on our 5th-7th rank that we control
int f_colour_control(const EvalContext& x, Color us, Bitboard* w) {
    return ret(our_colour(x, us) & enemy_half(us) & x.attackedBy[us][ALL_PIECES], w);
}
// Our minor pieces and queen on squares of our colour beyond our 3rd rank
int f_pieces_on_colour(const EvalContext& x, Color us, Bitboard* w) {
    Bitboard fwd = us == WHITE ? ~(Rank1BB | Rank2BB | Rank3BB) : ~(Rank8BB | Rank7BB | Rank6BB);
    return ret((x.pos.pieces(us, KNIGHT, BISHOP) | x.pos.pieces(us, QUEEN)) & our_colour(x, us) & fwd,
               w);
}
// Fianchetto: own pawn on g3/b3 (g6/b6) with the bishop on g2/b2 (g7/b7)
int f_fianchetto(const EvalContext& x, Color us, Bitboard* w) {
    Bitboard b = 0;
    const Square p[2] = {relative_square(us, SQ_G3), relative_square(us, SQ_B3)};
    const Square s[2] = {relative_square(us, SQ_G2), relative_square(us, SQ_B2)};
    for (int i = 0; i < 2; ++i)
        if ((x.pos.pieces(us, PAWN) & p[i]) && (x.pos.pieces(us, BISHOP) & s[i]))
            b |= s[i];
    return ret(b, w);
}
// Weak colour around the own king: squares near the king that no own pawn can guard, of the
// colour of a bishop we no longer have while the enemy keeps one there (e.g. a fianchetto
// without its bishop)
int f_king_colour_holes(const EvalContext& x, Color us, Bitboard* w) {
    Bitboard zone = x.kingRing[us] | attacks_bb<KING>(x.pos.square<KING>(us));
    Bitboard weak = 0;
    for (Bitboard c : {LightSquares, DarkSquares})
        if (!(x.pos.pieces(us, BISHOP) & c) && (x.pos.pieces(~us, BISHOP) & c))
            weak |= c;
    return ret(zone & weak & ~relative_rank_bb(us, RANK_1) & ~SPAN(x, us) & ~x.pos.pieces(us, PAWN), w);
}
// The enemy majority is spoiled: a flank (a-c or f-h) where the enemy has more pawns but its
// pawns there are blocked by our units, doubled or isolated
int f_majority_spoiled(const EvalContext& x, Color us, Bitboard* w) {
    const Color them = ~us;
    Bitboard    r    = 0;
    for (Bitboard flank : {FileABB | FileBBB | FileCBB, FileFBB | FileGBB | FileHBB})
    {
        Bitboard theirs = x.pos.pieces(them, PAWN) & flank, ours = x.pos.pieces(us, PAWN) & flank;
        if (popcount(theirs) <= popcount(ours))
            continue;
        Bitboard blocked = theirs & down(them, x.pos.pieces(us));
        Bitboard doubled = theirs & up(them, theirs);
        if (blocked || doubled || (isolated(x.pos, them) & theirs))
            r |= theirs;
    }
    return ret(r, w);
}
// Hanging pawns (Lexy Ortega, lesson 4: Capablanca's template): the own c+d or d+e pawns, alone on
// their files, with no own pawn on the neighbouring files and no enemy pawn on the two files,
// beyond the own 2nd rank, side by side or one step apart (c4/d4, or c3/d4 before c3-c4)
int f_hanging_pawns(const EvalContext& x, Color us, Bitboard* w) {
    const Bitboard own = x.pos.pieces(us, PAWN), theirs = x.pos.pieces(~us, PAWN);
    Bitboard       r   = 0;
    for (File f : {FILE_C, FILE_D})
    {
        const Bitboard a = own & file_bb(f), b = own & file_bb(File(f + 1));
        if (popcount(a) != 1 || popcount(b) != 1
            || (own & (file_bb(File(f - 1)) | file_bb(File(f + 2))))
            || (theirs & (file_bb(f) | file_bb(File(f + 1)))))
            continue;
        const int ra = relative_rank(us, lsb(a)), rb = relative_rank(us, lsb(b));
        if (ra >= RANK_3 && rb >= RANK_3 && ra - rb <= 1 && rb - ra <= 1)
            r |= a | b;
    }
    return ret(r, w);
}
#undef SPAN

// Small centre: the own e-pawn on the relative 4th rank, the only pawn of the e-file, against the
// enemy d-pawn on the relative 6th rank, the only pawn of the d-file (e4 against d6 for White, e5
// against d3 for Black). The side with the e-pawn has more space; the other side has the
// half-open e-file, the breaks (...d5, ...f5) and wants the minor pieces off (its two pawns)
int f_small_centre(const EvalContext& x, Color us, Bitboard* w) {
    const Bitboard e = x.pos.pieces(PAWN) & FileEBB, d = x.pos.pieces(PAWN) & FileDBB;
    const Square   se = relative_square(us, SQ_E4), sd = relative_square(us, SQ_D6);
    return flag(e == square_bb(se) && d == square_bb(sd) && (x.pos.pieces(us, PAWN) & se)
                  && (x.pos.pieces(~us, PAWN) & sd),
                e | d, w);
}

// Blocked flank: one flank (a-c or f-h files) with two or more blocked pawn pairs (an own pawn with
// an enemy pawn right in front of it) and the other flank with fewer, while the own king is not on
// it: the flank where the king would be safe and would close the files, freeing the pawns of the
// other flank (its blocked pawns)
int f_blocked_flank(const EvalContext& x, Color us, Bitboard* w) {
    const Bitboard rams = x.pos.pieces(us, PAWN) & down(us, x.pos.pieces(~us, PAWN));
    const Bitboard qside = FileABB | FileBBB | FileCBB, kside = FileFBB | FileGBB | FileHBB;
    const int      q = popcount(rams & qside), k = popcount(rams & kside);
    const Bitboard flank = q >= 2 && k < 2 ? qside : k >= 2 && q < 2 ? kside : 0;
    return flag(flank && !(flank & x.pos.square<KING>(us)), rams & flank, w);
}

// ---- pieces --------------------------------------------------------------------------------------
int f_semiopen_files(const EvalContext& x, Color us, Bitboard*) {
    return popcount(~files_with(x.pos.pieces(us, PAWN)) & Rank1BB);
}
int f_rooks_open_file(const EvalContext& x, Color us, Bitboard* w) {
    return ret(x.pos.pieces(us, ROOK) & ~files_with(x.pos.pieces(PAWN)), w);
}
int f_rooks_semiopen_file(const EvalContext& x, Color us, Bitboard* w) {
    Bitboard semi = ~files_with(x.pos.pieces(us, PAWN)) & files_with(x.pos.pieces(~us, PAWN));
    return ret(x.pos.pieces(us, ROOK) & semi, w);
}
int f_doubled_rooks(const EvalContext& x, Color us, Bitboard* w) {
    Bitboard r = x.pos.pieces(us, ROOK), d = 0, b = r;
    while (b)
    {
        Square s = pop_lsb(b);
        if (attacks_bb<ROOK>(s, x.pos.pieces()) & r & file_bb(s))
            d |= s;
    }
    return flag(bool(d), d, w);
}
int f_connected_rooks(const EvalContext& x, Color us, Bitboard* w) {
    Bitboard r = x.pos.pieces(us, ROOK);
    if (popcount(r) < 2)
        return 0;
    Square s = lsb(r);
    return flag(bool(attacks_bb<ROOK>(s, x.pos.pieces()) & r), r, w);
}
// Rooks (and queens) on the 7th rank with enemy pawns there or the enemy king on the 8th
int f_rooks_on_seventh(const EvalContext& x, Color us, Bitboard* w) {
    Bitboard r7 = relative_rank_bb(us, RANK_7);
    if (!(x.pos.pieces(~us, PAWN) & r7)
        && !(x.pos.pieces(~us, KING) & relative_rank_bb(us, RANK_8)))
        return 0;
    return ret(x.pos.pieces(us, ROOK, QUEEN) & r7, w);
}
int f_knight_outposts(const EvalContext& x, Color us, Bitboard* w) {
    return ret(x.pos.pieces(us, KNIGHT) & outposts(x, us), w);
}
int f_bishop_outposts(const EvalContext& x, Color us, Bitboard* w) {
    return ret(x.pos.pieces(us, BISHOP) & outposts(x, us), w);
}
int f_outpost_squares(const EvalContext& x, Color us, Bitboard* w) {
    return ret(outposts(x, us) & ~x.pos.pieces(us, PAWN), w);
}
int f_central_knights(const EvalContext& x, Color us, Bitboard* w) {
    return ret(x.pos.pieces(us, KNIGHT) & BigCenter, w);
}
int f_knights_on_rim(const EvalContext& x, Color us, Bitboard* w) {
    return ret(x.pos.pieces(us, KNIGHT) & (FileABB | FileHBB), w);
}
int f_long_diagonal_bishops(const EvalContext& x, Color us, Bitboard* w) {
    Bitboard b = x.pos.pieces(us, BISHOP), r = 0;
    while (b)
    {
        Square s = pop_lsb(b);
        if (more_than_one(attacks_bb<BISHOP>(s, x.pos.pieces(PAWN)) & Center))
            r |= s;
    }
    return ret(r, w);
}
int f_undeveloped_minors(const EvalContext& x, Color us, Bitboard* w) {
    return ret(x.pos.pieces(us, KNIGHT, BISHOP) & relative_rank_bb(us, RANK_1), w);
}
int f_queen_out_early(const EvalContext& x, Color us, Bitboard* w) {
    Bitboard q = x.pos.pieces(us, QUEEN) & ~relative_rank_bb(us, RANK_1);
    return flag(q && popcount(x.pos.pieces(us, KNIGHT, BISHOP) & relative_rank_bb(us, RANK_1)) >= 2,
                q, w);
}

// ---- king ----------------------------------------------------------------------------------------
int f_king_center_distance(const EvalContext& x, Color us, Bitboard* w) {
    Square k = x.pos.square<KING>(us);
    if (w)
        *w = square_bb(k);
    return std::min({distance(k, SQ_D4), distance(k, SQ_E4), distance(k, SQ_D5), distance(k, SQ_E5)});
}
int f_king_rank(const EvalContext& x, Color us, Bitboard* w) {
    Square k = x.pos.square<KING>(us);
    if (w)
        *w = square_bb(k);
    return int(relative_rank(us, k)) + 1;
}
int f_king_shelter(const EvalContext& x, Color us, Bitboard* w) {
    Square   k   = x.pos.square<KING>(us);
    Bitboard zone = (adjacent_files_bb(k) | file_bb(k)) & forward_ranks_bb(us, k);
    zone &= up(us, square_bb(k)) | up(us, up(us, square_bb(k))) | up(us, attacks_bb<KING>(k))
          | up(us, up(us, attacks_bb<KING>(k)));
    return ret(x.pos.pieces(us, PAWN) & zone, w);
}
int f_castled(const EvalContext& x, Color us, Bitboard* w) {
    Square k = x.pos.square<KING>(us);
    File   f = file_of(k);
    return flag(relative_rank(us, k) == RANK_1 && (f <= FILE_C || f >= FILE_G), square_bb(k), w);
}
int f_can_castle(const EvalContext& x, Color us, Bitboard*) {
    return bool(castling_rights(x.pos, us));
}
int f_king_ring_attacks(const EvalContext& x, Color us, Bitboard* w) {
    return ret(x.attackedBy[us][ALL_PIECES] & x.kingRing[~us], w);
}
int f_king_ring_attackers(const EvalContext& x, Color us, Bitboard* w) {
    Bitboard r = 0;
    for (PieceType pt : {KNIGHT, BISHOP, ROOK, QUEEN})
    {
        Bitboard b = x.pos.pieces(us, pt);
        while (b)
        {
            Square s = pop_lsb(b);
            if (attacks_bb(pt, s, x.pos.pieces()) & x.kingRing[~us])
                r |= s;
        }
    }
    return ret(r, w);
}
int f_king_passer_distance(const EvalContext& x, Color us, Bitboard* w) {
    Square s = most_advanced(us, x.passed[us]);
    if (s == SQ_NONE)
        return 8;
    if (w)
        *w = square_bb(s);
    return distance(x.pos.square<KING>(us), s);
}
int f_king_enemy_passer_distance(const EvalContext& x, Color us, Bitboard* w) {
    Square s = most_advanced(~us, x.passed[~us]);
    if (s == SQ_NONE)
        return 8;
    if (w)
        *w = square_bb(s);
    return distance(x.pos.square<KING>(us), s);
}

// ---- activity, space, threats --------------------------------------------------------------------
int f_mobility(const EvalContext& x, Color us, Bitboard* w) {
    return ret(x.attackedBy[us][ALL_PIECES] & x.mobilityArea[us], w);
}
int f_center_control(const EvalContext& x, Color us, Bitboard* w) {
    Bitboard c = x.attackedBy[us][ALL_PIECES] & BigCenter;
    if (w)
        *w = c;
    return popcount(c) + popcount(x.attackedBy2[us] & Center);
}
int f_enemy_camp_control(const EvalContext& x, Color us, Bitboard* w) {
    Bitboard camp = us == WHITE ? Rank5BB | Rank6BB | Rank7BB | Rank8BB
                                : Rank4BB | Rank3BB | Rank2BB | Rank1BB;
    return ret(x.attackedBy[us][ALL_PIECES] & camp, w);
}
int f_space(const EvalContext& x, Color us, Bitboard* w) {
    Bitboard mask = CenterFiles
                  & (relative_rank_bb(us, RANK_2) | relative_rank_bb(us, RANK_3)
                     | relative_rank_bb(us, RANK_4));
    return ret(mask & ~x.pos.pieces(us, PAWN) & ~x.attackedBy[~us][PAWN], w);
}
int f_attacked_pieces(const EvalContext& x, Color us, Bitboard* w) {
    return ret(x.pos.pieces(~us) & ~x.pos.pieces(PAWN, KING) & x.attackedBy[us][ALL_PIECES], w);
}
int f_hanging(const EvalContext& x, Color us, Bitboard* w) {
    return ret(x.pos.pieces(~us) & ~x.pos.pieces(KING) & x.attackedBy[us][ALL_PIECES]
                 & ~x.attackedBy[~us][ALL_PIECES],
               w);
}
int f_pinned(const EvalContext& x, Color us, Bitboard* w) {
    return ret(x.pos.blockers_for_king(us) & x.pos.pieces(us), w);
}

const std::vector<FeatureInfo> Vocabulary = {
  // global
  {"phase", false, f_phase, "game phase of the material: 128 full middlegame .. 0 pure endgame",
   FeatureType::Phase, 0, 128, "Evaluation"},
  {"ply", false, f_ply, "plies played since the start of the game",
   FeatureType::Ply, 0, 1000, "Evaluation"},
  {"open_files", false, f_open_files, "files without pawns",
   FeatureType::Count, 0, 8, "Rooks"},
  {"pawns_both_flanks", false, f_pawns_both_flanks, "1 if there are pawns on both flanks",
   FeatureType::Flag, 0, 1, "PawnStructure"},
  {"opposite_bishops", false, f_opposite_bishops, "1 with one bishop each, on opposite colours",
   FeatureType::Flag, 0, 1, "Bishops"},
  {"queens_on", false, f_queens_on, "queens on the board",
   FeatureType::Count, 0, 18, "Queens"},
  {"total_pieces", false, f_total_pieces, "knights, bishops, rooks and queens on the board",
   FeatureType::Count, 0, 30, "Material"},
  {"total_pawns", false, f_total_pawns, "pawns on the board",
   FeatureType::Count, 0, 16, "PawnStructure"},
  {"closed_center", false, f_closed_center, "blocked pawn pairs on the d and e files",
   FeatureType::Count, 0, 2, "PawnStructure"},
  // material
  {"pawns", true, f_pawns, "pawns",
   FeatureType::Count, 0, 8, "Material"},
  {"knights", true, f_knights, "knights",
   FeatureType::Count, 0, 10, "Knights"},
  {"bishops", true, f_bishops, "bishops",
   FeatureType::Count, 0, 10, "Bishops"},
  {"rooks", true, f_rooks, "rooks",
   FeatureType::Count, 0, 10, "Rooks"},
  {"queens", true, f_queens, "queens",
   FeatureType::Count, 0, 9, "Queens"},
  {"minors", true, f_minors, "knights and bishops",
   FeatureType::Count, 0, 20, "MinorPieces"},
  {"majors", true, f_majors, "rooks and queens",
   FeatureType::Count, 0, 19, "MajorPieces"},
  {"pieces", true, f_pieces, "knights, bishops, rooks and queens",
   FeatureType::Count, 0, 15, "Material"},
  {"material", true, f_material, "material in points (P1 N3 B3 R5 Q9)",
   FeatureType::Points, 0, 103, "Material"},
  {"material_diff", true, f_material_diff, "material(us) - material(them), points",
   FeatureType::Points, -103, 103, "Material"},
  {"bishop_pair", true, f_bishop_pair, "1 with bishops on both colours",
   FeatureType::Flag, 0, 1, "Bishops"},
  {"to_move", true, f_to_move, "1 if the side is to move",
   FeatureType::Flag, 0, 1, "Evaluation"},
  // pawn structure
  {"isolated_pawns", true, f_isolated_pawns, "isolated pawns",
   FeatureType::Count, 0, 8, "PawnStructure"},
  {"doubled_pawns", true, f_doubled_pawns, "pawns with a friendly pawn behind them on the file",
   FeatureType::Count, 0, 7, "PawnStructure"},
  {"pawn_islands", true, f_pawn_islands, "groups of pawns on adjacent files",
   FeatureType::Count, 0, 4, "PawnStructure"},
  {"passed_pawns", true, f_passed_pawns, "passed pawns",
   FeatureType::Count, 0, 8, "PassedPawns"},
  {"advanced_passers", true, f_advanced_passers, "passed pawns on the 5th-7th rank",
   FeatureType::Count, 0, 8, "PassedPawns"},
  {"protected_passers", true, f_protected_passers, "passed pawns defended by a pawn",
   FeatureType::Count, 0, 8, "PassedPawns"},
  {"passer_rank", true, f_passer_rank, "relative rank (2..7) of the most advanced passer, 0: none",
   FeatureType::Rank, 0, 7, "PassedPawns"},
  {"blocked_pawns", true, f_blocked_pawns, "pawns blocked by any unit",
   FeatureType::Count, 0, 8, "PawnStructure"},
  {"central_pawns", true, f_central_pawns, "pawns on the d and e files",
   FeatureType::Count, 0, 8, "PawnStructure"},
  {"pawn_center", true, f_pawn_center, "pawns on d4 e4 d5 e5",
   FeatureType::Count, 0, 4, "PawnStructure"},
  {"pawns_queenside", true, f_pawns_queenside, "pawns on the a-d files",
   FeatureType::Count, 0, 8, "PawnStructure"},
  {"pawns_kingside", true, f_pawns_kingside, "pawns on the e-h files",
   FeatureType::Count, 0, 8, "PawnStructure"},
  {"queenside_majority", true, f_queenside_majority, "1 with more pawns on the a-c files",
   FeatureType::Flag, 0, 1, "PawnStructure"},
  {"kingside_majority", true, f_kingside_majority, "1 with more pawns on the f-h files",
   FeatureType::Flag, 0, 1, "PawnStructure"},
  {"pawns_on_bishop_color", true, f_pawns_on_bishop_color, "pawns on the colour of the only bishop (0 without exactly one bishop)",
   FeatureType::Count, 0, 8, "Bishops"},
  {"blocked_pawns_on_bishop_color", true, f_blocked_pawns_on_bishop_color, "blocked pawns on the colour of the only bishop",
   FeatureType::Count, 0, 8, "Bishops"},
  {"holes", true, f_holes, "squares c-f of the own 3rd-4th rank that no own pawn can guard",
   FeatureType::Count, 0, 8, "PawnStructure"},
  // colour of the squares (Lexy Ortega)
  {"colour_weight_edge", true, f_colour_weight_edge, "extra weight (knights, queens, bishops of that colour) on the own colour complex",
   FeatureType::Count, 0, 4, "Bishops"},
  {"colour_holes", true, f_colour_holes, "squares of the own colour on the own 5th-7th rank that no enemy pawn can guard",
   FeatureType::Count, 0, 12, "PawnStructure"},
  {"colour_advantage", true, f_colour_advantage, "extra weight on the own colour with at least 2 permissive enemy squares (else 0)",
   FeatureType::Count, 0, 4, "Space"},
  {"colour_control", true, f_colour_control, "squares of the own colour on the own 5th-7th rank controlled",
   FeatureType::Count, 0, 12, "Space"},
  {"pieces_on_colour", true, f_pieces_on_colour, "own minors and queen beyond the 3rd rank on squares of the own colour",
   FeatureType::Count, 0, 5, "Space"},
  {"fianchetto", true, f_fianchetto, "fianchettoed bishops (pawn g3/b3, bishop g2/b2)",
   FeatureType::Count, 0, 2, "Bishops"},
  {"king_colour_holes", true, f_king_colour_holes, "squares near the king, of a colour without own bishop but with an enemy one, no pawn can guard",
   FeatureType::Count, 0, 8, "KingSafety"},
  {"majority_spoiled", true, f_majority_spoiled, "enemy flank majority with a blocked, doubled or isolated pawn (its pawns)",
   FeatureType::Count, 0, 4, "PawnStructure"},
  {"hanging_pawns", true, f_hanging_pawns, "own c+d or d+e pawns alone on half-open files, no own neighbours, side by side or one step apart (its pawns)",
   FeatureType::Count, 0, 4, "PawnStructure"},
  {"small_centre", true, f_small_centre, "1 with the own e-pawn on the relative 4th rank alone on the e-file and the enemy d-pawn on the relative 6th rank alone on the d-file (e4 against d6, e5 against d3)",
   FeatureType::Flag, 0, 1, "PawnStructure"},
  // pieces
  {"semiopen_files", true, f_semiopen_files, "files without own pawns",
   FeatureType::Count, 0, 8, "Rooks"},
  {"rooks_open_file", true, f_rooks_open_file, "rooks on files without pawns",
   FeatureType::Count, 0, 10, "Rooks"},
  {"rooks_semiopen_file", true, f_rooks_semiopen_file, "rooks on files with enemy pawns only",
   FeatureType::Count, 0, 10, "Rooks"},
  {"doubled_rooks", true, f_doubled_rooks, "1 with two rooks defending each other on a file",
   FeatureType::Flag, 0, 1, "Rooks"},
  {"connected_rooks", true, f_connected_rooks, "1 with two rooks defending each other",
   FeatureType::Flag, 0, 1, "Rooks"},
  {"rooks_on_seventh", true, f_rooks_on_seventh, "rooks/queens on the 7th rank, with enemy pawns there or the enemy king on the 8th",
   FeatureType::Count, 0, 10, "Rooks"},
  {"knight_outposts", true, f_knight_outposts, "knights on outposts (as in the evaluation)",
   FeatureType::Count, 0, 10, "Knights"},
  {"bishop_outposts", true, f_bishop_outposts, "bishops on outposts",
   FeatureType::Count, 0, 10, "Bishops"},
  {"outpost_squares", true, f_outpost_squares, "outpost squares available",
   FeatureType::Count, 0, 24, "MinorPieces"},
  {"central_knights", true, f_central_knights, "knights on c3-f6",
   FeatureType::Count, 0, 10, "Knights"},
  {"knights_on_rim", true, f_knights_on_rim, "knights on the a and h files",
   FeatureType::Count, 0, 10, "Knights"},
  {"long_diagonal_bishops", true, f_long_diagonal_bishops, "bishops seeing two center squares",
   FeatureType::Count, 0, 10, "Bishops"},
  {"undeveloped_minors", true, f_undeveloped_minors, "knights and bishops on the 1st rank",
   FeatureType::Count, 0, 20, "MinorPieces"},
  {"queen_out_early", true, f_queen_out_early, "1 with the queen off the 1st rank and two minors still at home",
   FeatureType::Flag, 0, 1, "Queens"},
  // king
  {"king_center_distance", true, f_king_center_distance, "distance of the king from d4-e5",
   FeatureType::Distance, 0, 7, "KingSafety"},
  {"king_rank", true, f_king_rank, "relative rank (1..8) of the king",
   FeatureType::Rank, 1, 8, "KingSafety"},
  {"king_shelter", true, f_king_shelter, "own pawns in front of the king (2 ranks)",
   FeatureType::Count, 0, 6, "KingSafety"},
  {"castled", true, f_castled, "1 with the king on the 1st rank, a-c or g-h files",
   FeatureType::Flag, 0, 1, "KingSafety"},
  {"can_castle", true, f_can_castle, "1 with castling rights",
   FeatureType::Flag, 0, 1, "KingSafety"},
  {"blocked_flank", true, f_blocked_flank, "1 with one flank (a-c or f-h files) of two or more blocked pawn pairs, the other with fewer, and the own king not on it (its blocked pawns)",
   FeatureType::Flag, 0, 1, "KingSafety"},
  {"king_ring_attacks", true, f_king_ring_attacks, "squares of the enemy king ring attacked",
   FeatureType::Count, 0, 24, "KingSafety"},
  {"king_ring_attackers", true, f_king_ring_attackers, "pieces attacking the enemy king ring",
   FeatureType::Count, 0, 15, "KingSafety"},
  {"king_passer_distance", true, f_king_passer_distance, "distance of the king from the own most advanced passer (8: none)",
   FeatureType::Distance, 0, 8, "PassedPawns"},
  {"king_enemy_passer_distance", true, f_king_enemy_passer_distance, "distance of the king from the enemy most advanced passer (8: none)",
   FeatureType::Distance, 0, 8, "PassedPawns"},
  // activity
  {"mobility", true, f_mobility, "squares controlled in the mobility area",
   FeatureType::Count, 0, 64, "Mobility"},
  {"center_control", true, f_center_control, "control of c3-f6, d4-e5 counted twice if doubled",
   FeatureType::Count, 0, 20, "Space"},
  {"enemy_camp_control", true, f_enemy_camp_control, "squares controlled in the enemy half",
   FeatureType::Count, 0, 32, "Space"},
  {"space", true, f_space, "safe squares c-f on the own 2nd-4th ranks",
   FeatureType::Count, 0, 12, "Space"},
  {"attacked_pieces", true, f_attacked_pieces, "enemy pieces attacked",
   FeatureType::Count, 0, 15, "Threats"},
  {"hanging", true, f_hanging, "enemy units attacked and undefended",
   FeatureType::Count, 0, 15, "Threats"},
  {"pinned", true, f_pinned, "own units pinned or shielding the own king",
   FeatureType::Count, 0, 15, "Threats"},
};

}  // namespace

// The counts of squares: the value is the number of squares the feature marks, so it can be
// restricted to a colour complex (holes(them, light))
const char* const Colourable[] = {
  "pawns", "knights", "bishops", "rooks", "queens", "minors", "majors", "pieces", "isolated_pawns",
  "doubled_pawns", "passed_pawns", "advanced_passers", "protected_passers", "blocked_pawns",
  "central_pawns", "pawn_center", "pawns_queenside", "pawns_kingside", "pawns_on_bishop_color",
  "blocked_pawns_on_bishop_color", "holes", "colour_holes", "colour_control", "pieces_on_colour",
  "fianchetto", "king_colour_holes", "majority_spoiled", "hanging_pawns", "rooks_open_file",
  "rooks_semiopen_file", "rooks_on_seventh", "knight_outposts", "bishop_outposts",
  "outpost_squares", "central_knights", "knights_on_rim", "long_diagonal_bishops",
  "undeveloped_minors", "king_shelter", "king_ring_attacks", "king_ring_attackers", "mobility",
  "enemy_camp_control", "space", "attacked_pieces", "hanging", "pinned"};

const std::vector<FeatureInfo>& features() {
    static const std::vector<FeatureInfo> v = [] {
        std::vector<FeatureInfo> r = Vocabulary;
        for (auto& f : r)
            for (const char* n : Colourable)
                if (std::string(f.name) == n)
                    f.colourable = true;
        return r;
    }();
    return v;
}

const char* type_name(FeatureType t) {
    static const char* names[] = {"flag", "count", "distance", "rank", "phase", "ply", "points"};
    return names[int(t)];
}

int feature_id(const std::string& name) {
    for (size_t i = 0; i < Vocabulary.size(); ++i)
        if (name == Vocabulary[i].name)
            return int(i);
    return -1;
}

}  // namespace Ontology

}  // namespace ShashChess
