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

#include "shashin_manager.h"
#include "shashin_position.h"
#include "moveconfig.h"
// NOTA: search.h rimosso per evitare crash LTO
#include "../evaluate.h"
#include <algorithm>
#include <array>
#include <cstddef>

namespace ShashChess {

using namespace ShashChess::Shashin;

ShashinManager::ShashinManager(const ShashinParams& params_) :
    params(params_) {
    invalidateCaches();  // Inizializza la cache pulita
}

// ... Logic Functions ...

__attribute__((hot)) bool ShashinManager::useMoveGenCrystalLogic() const {
    const auto& s = state.staticState;
    // Uso l'helper per chiarezza e sicurezza
    return ShashChess::isInRange(state.dynamicBase.currentRange, ShashinPosition::MIDDLE_LOW_TAL,
                                 ShashinPosition::MIDDLE_TAL)
        && s.kingDanger;
}

__attribute__((hot)) bool ShashinManager::useStep17CrystalLogic() const {
    const auto& s = state.staticState;

    if (__builtin_expect((state.dynamicBase.currentRange == ShashinPosition::CAPABLANCA)
                           && !s.kingDanger && s.highMaterial
                           && s.legalMoveCount >= params.highMobilityMoves,
                         0))
    {
        return true;
    }

    // Uso l'helper
    if (__builtin_expect(ShashChess::isInRange(state.dynamicBase.currentRange,
                                               ShashinPosition::MIDDLE_LOW_TAL,
                                               ShashinPosition::MIDDLE_TAL)
                           && s.legalMoveCount < params.highMobilityMoves && s.kingDanger,
                         1))
    {
        return true;
    }

    return false;
}

bool ShashinManager::useCrystalFutility() const {
    const auto& st = state.staticState;
    const auto& dd = state.dynamicDerived;
    return dd.isTacticalReactive && !st.stmKingExposed && !st.isSacrificial
        && st.legalMoveCount <= params.advancedDepthLimit;
}

bool ShashinManager::allowCrystalProbCut() const {
    const auto& s = state.staticState;
    const auto& d = state.dynamicDerived;
    return (d.isHighTal || d.isTacticalReactive) && s.legalMoveCount < params.highMobilityMoves;
}

bool ShashinManager::allowStockfishProbCut() const {
    const auto& s     = state.staticState;
    int         depth = state.dynamicBase.currentDepth;
    return (s.legalMoveCount < 40 && depth <= 6)
        || (s.legalMoveCount < 60 && depth <= params.midDepthLimit);
}

bool ShashinManager::isTacticalReactive() const {
    return anyOf(state.dynamicBase.currentRange, ShashinPosition::CAPABLANCA_PETROSIAN,
                 ShashinPosition::LOW_PETROSIAN);
}

bool ShashinManager::isTacticalDefensive() const {
    return anyOf(state.dynamicBase.currentRange, ShashinPosition::MIDDLE_LOW_PETROSIAN,
                 ShashinPosition::MIDDLE_PETROSIAN);
}

bool ShashinManager::isShashinStyle(std::initializer_list<ShashinPosition> positions) const {
    return std::any_of(positions.begin(), positions.end(), [this](ShashinPosition pos) {
        return state.dynamicBase.currentRange == pos;
    });
}

bool ShashinManager::isTillCategory(ShashinPosition lowerBound, ShashinPosition upperBound) const {
    // Usa la funzione helper definita in shashin_helper.h
    return ShashChess::isInRange(state.dynamicBase.currentRange, lowerBound, upperBound);
}

bool ShashinManager::useNullMoveByShashinForStockfish() const {
    if (state.dynamicDerived.isStrategical)
        return true;

    const auto& staticState    = state.staticState;
    const auto& dynamicDerived = state.dynamicDerived;
    bool        avoidNullMove  = isInRange(ShashinPosition::HIGH_TAL)
                      || (dynamicDerived.isAggressive && staticState.highMaterial);

    return !avoidNullMove;
}

bool ShashinManager::isSimpleIntermediate() const {
    const auto& staticState = state.staticState;
    return isTillCategory(ShashinPosition::MIDDLE_PETROSIAN, ShashinPosition::MIDDLE_TAL)
        && staticState.legalMoveCount <= params.midMobilityMoves && !staticState.kingDanger
        && !isHighPieceDensity() && state.dynamicBase.currentDepth < params.midDepthLimit;
}

bool ShashinManager::isMCTSApplicableByValue() const {
    return isInRange(ShashinPosition::HIGH_PETROSIAN)
        || isInRange(ShashinPosition::MIDDLE_HIGH_PETROSIAN)
        || isInRange(ShashinPosition::MIDDLE_PETROSIAN);
}

bool ShashinManager::isMCTSExplorationApplicable() const {
    size_t legalMoveCount = state.staticState.legalMoveCount;
    return ((isInRange(ShashinPosition::MIDDLE_HIGH_PETROSIAN)
             || isInRange(ShashinPosition::HIGH_TAL))
            && legalMoveCount >= params.highMobilityMoves)
        || isInRange(ShashinPosition::CAPABLANCA) || isPetrosian();
}

bool ShashinManager::isComplexPosition() const {
    const auto& staticState = state.staticState;
    return (staticState.legalMoveCount >= 25 && staticState.highMaterial) || staticState.kingDanger
        || staticState.pawnsNearPromotion;
}

// [SC 43-dev-J] Every zone keeps its own type. In 42.3 the three chaos zones were remapped with the
// ratio depth / rootDepth, but when this function runs rootDepth is still the depth of the previous
// iteration (setDynamicBaseState() updates it afterwards): at the root the ratio is >= 1 from the
// second iteration on, so each remapping was a constant. Total chaos keeps its type since 43-dev,
// Capablanca-Tal since 43-dev-A, Capablanca-Petrosian since 43-dev-J; depth is no longer used.
ShashinPosition ShashinManager::getResilientShashinRange(ShashinPosition      range,
                                                         [[maybe_unused]] int depth) {
    switch (range)
    {
    case ShashinPosition::CAPABLANCA_TAL :
        // [SC 43-dev-A] README table: "Chaos: Capablanca-Tal ... Initiative: playing dictation with
        // active moves and forcing ideas". The zone keeps its own type, like the total chaos below:
        // none of the Capablanca, Tal or Petrosian rules, i.e. the Stockfish search. In 42.3 the
        // depth ratio depth / rootDepth was >= 1 at the root from the second iteration on, so this
        // zone was always searched as Capablanca (strategic rules for a quiescent, equal position).
        return range;

    case ShashinPosition::CAPABLANCA_PETROSIAN :
        // [SC 43-dev-J] README table: "Chaos: Capablanca-Petrosian ... Opponent pressure and
        // initiative: defensive position". The zone keeps its own type, like Capablanca-Tal: none
        // of the Petrosian rules (isPetrosian() is false, isTactical() only with a king in danger),
        // but still the reactive ones of isTacticalReactive(), which lists this zone. Up to
        // 43-dev-I the depth ratio was >= 1 from the second iteration on, so this zone was always
        // searched as Low Petrosian: more quiet moves before move count pruning, smaller
        // reductions, Shashin ordering of the quiet moves (its null move rule was redundant: with
        // the own king in danger the root flags already skip null move). With the opponent view
        // (C) the same holds for the opponent when the root side is in Capablanca-Tal.
        return range;

    case ShashinPosition::TAL_CAPABLANCA_PETROSIAN :
        // [SC 43] README table: "Chaos: Capablanca-Petrosian-Tal ... Total chaos: unclear
        // position, dynamically balanced, with no clear advantage for either side". No style:
        // the Stockfish search. In 42.3 the depth ratio depth / rootDepth was >= 1 at the root from
        // the second iteration on (it divides by the depth of the previous iteration), so this
        // zone was always searched as Low Petrosian, i.e. as a defensive position.
        return range;

    default :
        return range;
    }
}

bool ShashinManager::isHighPieceDensityCapablancaPosition() const {
    return isInRange(ShashinPosition::CAPABLANCA) && isHighPieceDensity();
}

bool ShashinManager::isTacticalReduction() const {
    const auto& staticState = state.staticState;
    return isAggressive() && (staticState.highMaterial || !isHighPieceDensity());
}

bool ShashinManager::avoidStep10() const {
    const auto& staticState    = state.staticState;
    const auto& dynamicDerived = state.dynamicDerived;

    if (staticState.kingDanger || staticState.isSacrificial || staticState.stmKingExposed)
        return true;

    if (dynamicDerived.isStrategical)
    {
        return (staticState.legalMoveCount < 5) && (staticState.allPiecesCount < 8);
    }
    else if (dynamicDerived.isAggressive)
    {
        return staticState.stmKingSafetyScore < 40;
    }

    return false;
}

bool ShashinManager::isTalTacticalHighMiddle() const {
    return isInRange(ShashinPosition::HIGH_TAL) || isInRange(ShashinPosition::MIDDLE_HIGH_TAL);
}

bool ShashinManager::isTacticalInitiative() const {
    return anyOf(state.dynamicBase.currentRange, ShashinPosition::LOW_TAL);
}

bool ShashinManager::isCapablanca() const { return inRange<ShashinPosition::CAPABLANCA>(); }

void ShashinManager::initDynamicBaseState(Value                currentValue,
                                          Position&            rootPos,
                                          const ShashinConfig& config,
                                          int                  rootDepth) {
    state.dynamicBase.currentDepth = 0;
    state.dynamicBase.rootDepth    = rootDepth;
    ShashinPosition currentRange   = getInitialShashinRange(rootPos, currentValue, config);
    if (mirrored)
        currentRange = mirrorRange(currentRange);  // [SC 43-dev-C] opponent view
    state.dynamicBase.currentRange = getResilientShashinRange(currentRange, 0);
}

void ShashinManager::setDynamicBaseState(Value           score,
                                         const Position& rootPos,
                                         int             depth,
                                         int             rootDepth) {
    ShashinPosition range          = getShashinRange(score, rootPos);
    if (mirrored)
        range = mirrorRange(range);  // [SC 43-dev-C] opponent view
    state.dynamicBase.currentRange = getResilientShashinRange(range, depth);
    state.dynamicBase.currentDepth = depth;
    state.dynamicBase.rootDepth    = rootDepth;
}

void ShashinManager::initDynamicRootShashinState(const Eval::NNUE::Network&     networks,
                                                 Eval::NNUE::AccumulatorStack&  accumulators,
                                                 Eval::NNUE::AccumulatorCaches& refreshTable,
                                                 Position&                      rootPos,
                                                 Search::Stack*                 ss,
                                                 int                            optimism,
                                                 const ShashinConfig&           config,
                                                 Depth                          rootDepth) {
    initDynamicBaseState(static_value(networks, accumulators, refreshTable, rootPos, ss, optimism),
                         rootPos, config, rootDepth);
    setDynamicDerivedState();
    // [SC 43-dev-C] Flags of the move picker for each side: [0] side to move at the root,
    // [1] its opponent (opponent view)
    const int view                        = mirrored;
    MoveConfig::rootSide                  = int(rootPos.side_to_move());
    MoveConfig::useMoveShashinLogic[view] = state.dynamicDerived.useMoveGenCrystalLogic;
    MoveConfig::isStrategical[view]       = isStrategical();
    MoveConfig::isAggressive[view]        = state.dynamicDerived.isAggressive;
    MoveConfig::isTactical[view]          = isTactical();
}

void ShashinManager::updateRootShashinState(Value           score,
                                            const Position& rootPos,
                                            int             depth,
                                            int             rootDepth) {
    if (depth <= state.dynamicBase.currentDepth && depth != 0)
        return;

    ShashinPosition newRange = getShashinRange(score, rootPos);
    if (mirrored)
        newRange = mirrorRange(newRange);  // [SC 43-dev-C] opponent view
    if (newRange == state.dynamicBase.currentRange && depth == state.dynamicBase.currentDepth)
        return;

    setDynamicBaseState(score, rootPos, depth, rootDepth);
    setDynamicDerivedState();

    // [SC 43-dev-C] [0] side to move at the root, [1] its opponent (opponent view)
    const int view                        = mirrored;
    MoveConfig::useMoveShashinLogic[view] = useMoveGenCrystalLogic();
    MoveConfig::isStrategical[view]       = state.dynamicDerived.isStrategical;
    MoveConfig::isAggressive[view]        = state.dynamicDerived.isAggressive;
    MoveConfig::isTactical[view]          = isTactical();
}

void ShashinManager::setDynamicDerivedState() {
    auto& derived                  = state.dynamicDerived;
    derived.isStrategical          = isStrategical();
    derived.isAggressive           = isAggressive();
    derived.isTacticalReactive     = isTacticalReactive();
    derived.isHighTal              = isInRange(ShashinPosition::HIGH_TAL);
    derived.useMoveGenCrystalLogic = useMoveGenCrystalLogic();
}

void ShashinManager::setStaticState(const Position& rootPos) {
    StaticState& staticState = state.staticState;

    // 1. Calcolo unico dell'hash all'inizio
    const uint64_t newHash = computePositionHash(rootPos);

    // 2. Se l'hash è diverso, resettiamo la maschera dei calcoli effettuati
    if (positionCache.posHash != newHash)
    {
        positionCache.posHash      = newHash;
        positionCache.computedMask = 0;
    }

    staticState.legalMoveCount = MoveList<LEGAL>(rootPos).size();

    // 3. Chiamata alle funzioni di analisi (ora leggono computedMask invece di ricalcolare l'hash)
    staticState.isSacrificial      = isSacrificialPosition(rootPos);
    staticState.pawnsNearPromotion = isPawnNearPromotion(rootPos);
    MoveConfig::isFortress         = isFortress(rootPos);

    int nonPawnMaterial      = rootPos.non_pawn_material(WHITE) + rootPos.non_pawn_material(BLACK);
    staticState.highMaterial = (nonPawnMaterial > 2400);

    // [SC 43-dev-C] Own side: the side to move at the root, or its opponent in the opponent view
    const Color own            = mirrored ? ~rootPos.side_to_move() : rootPos.side_to_move();
    staticState.kingDanger     = king_danger(rootPos, WHITE) || king_danger(rootPos, BLACK);
    staticState.stmKingDanger  = king_danger(rootPos, own);
    staticState.allPiecesCount = rootPos.count<ALL_PIECES>();

    // 4. Calcolo punteggi per booleani "Exposed"
    staticState.stmKingSafetyScore      = king_safety_score(rootPos, own);
    staticState.opponentKingSafetyScore = king_safety_score(rootPos, ~own);
    staticState.stmKingExposed          = isStmKingExposed();
    staticState.opponentKingExposed     = isOpponentKingExposed();
}

// [SC] Threads that do not analyse the root (all but one, see Worker::start_searching()), as
// the helpers of ShashChess 41 where setStaticState() ran on the main thread only.
// Static flags cleared (null move, futility and ProbCut keep their non-"hot" behaviour) and
// fortress logic disabled for this thread; the WDL zone is set afterwards by
// initDynamicRootShashinState(), so the thread still follows the type of position.
// It must run on the thread's own OS thread (MoveConfig flags are thread_local).
void ShashinManager::setNeutralStaticState() {
    state.staticState = StaticState();

    positionCache.posHash       = 0;
    positionCache.computedMask  = CACHE_FORTRESS;  // fortress "computed" and false
    positionCache.fortress      = false;
    positionCache.pawnNearPromo = false;
    positionCache.sacrificial   = false;

    MoveConfig::isFortress = false;
}

bool ShashinManager::isFortress(const Position& pos) {
    // Check Bitmask: se abbiamo già calcolato fortress per questo hash, ritornalo
    if (positionCache.computedMask & CACHE_FORTRESS)
    {
        return positionCache.fortress;
    }

    auto cacheResult = [&](bool result) {
        positionCache.fortress = result;
        positionCache.computedMask |= CACHE_FORTRESS;
        return result;
    };

    const Color us     = pos.side_to_move();
    const Color them   = ~us;
    const int   MinPly = params.minPlyFortress;

    if (pos.rule50_count() < MinPly + 1 || pos.count<PAWN>(us) < 4
        || pos.non_pawn_material(us) < PieceValue[ROOK])
    {
        return cacheResult(false);
    }

    const Square ourKing   = pos.square<KING>(us);
    const Square theirKing = pos.square<KING>(them);

    if (std::max(std::abs(file_of(ourKing) - file_of(theirKing)),
                 std::abs(rank_of(ourKing) - rank_of(theirKing)))
        <= 4)
        return cacheResult(false);

    if (pos.non_pawn_material(them) > 2 * PieceValue[KNIGHT] || pos.count<QUEEN>(them) > 0)
    {
        return cacheResult(false);
    }

    Bitboard ourPawns = pos.pieces(us, PAWN);
    if (popcount(ourPawns & (shift(ourPawns, NORTH) | shift(ourPawns, SOUTH))) < 3)
        return cacheResult(false);

    int theirMobility = 0;
    for (PieceType pt : {KNIGHT, BISHOP, ROOK})
    {
        Bitboard pieces = pos.pieces(them, pt);
        while (pieces)
        {
            Square   s       = pop_lsb(pieces);
            Bitboard attacks = Attacks::attacks_bb(pt, s, pos.pieces());
            theirMobility += popcount(attacks & ~pos.pieces(us, KING));
        }
    }
    if (theirMobility > 8)
        return cacheResult(false);

    if (count_safe_waiting_moves(pos) < 3)
        return cacheResult(false);

    return cacheResult(true);
}

bool ShashinManager::isSacrificialPosition(const Position& rootPos) {
    if (positionCache.computedMask & CACHE_SACRIFICIAL)
    {
        return positionCache.sacrificial;
    }

    positionCache.sacrificial = false;
    MoveList<LEGAL> legalMoves(rootPos);

    for (const auto& move : legalMoves)
    {
        if (is_sacrifice(rootPos, move))
        {
            positionCache.sacrificial = true;
            break;
        }
    }

    positionCache.computedMask |= CACHE_SACRIFICIAL;
    return positionCache.sacrificial;
}

bool ShashinManager::isPawnNearPromotion(const Position& rootPos) {
    if (positionCache.computedMask & CACHE_PAWN_PROMO)
    {
        return positionCache.pawnNearPromo;
    }

    // [SC] A pawn on its 6th or 7th rank. With the 5th rank too, the flag was true in 78%
    // of the game positions (90% of the suite); now 18% of the game positions and 51% of
    // the suite.
    positionCache.pawnNearPromo = ((rootPos.pieces(WHITE, PAWN) & (Rank6BB | Rank7BB))
                                   || (rootPos.pieces(BLACK, PAWN) & (Rank3BB | Rank2BB)));

    positionCache.computedMask |= CACHE_PAWN_PROMO;
    return positionCache.pawnNearPromo;
}

namespace {
ShashinPosition getPositionForValue(int i) {
    if (i <= HIGH_PETROSIAN_MAX)
        return ShashinPosition::HIGH_PETROSIAN;
    else if (i <= MIDDLE_HIGH_PETROSIAN_MAX)
        return ShashinPosition::MIDDLE_HIGH_PETROSIAN;
    else if (i <= MIDDLE_PETROSIAN_MAX)
        return ShashinPosition::MIDDLE_PETROSIAN;
    else if (i <= MIDDLE_LOW_PETROSIAN_MAX)
        return ShashinPosition::MIDDLE_LOW_PETROSIAN;
    else if (i <= LOW_PETROSIAN_MAX)
        return ShashinPosition::LOW_PETROSIAN;
    else if (i <= CAPABLANCA_PETROSIAN_MAX)
        return ShashinPosition::CAPABLANCA_PETROSIAN;
    else if (i == CAPABLANCA_MAX)
        return ShashinPosition::CAPABLANCA;
    else if (i <= CAPABLANCA_TAL_MAX)
        return ShashinPosition::CAPABLANCA_TAL;
    else if (i <= LOW_TAL_MAX)
        return ShashinPosition::LOW_TAL;
    else if (i <= MIDDLE_LOW_TAL_MAX)
        return ShashinPosition::MIDDLE_LOW_TAL;
    else if (i <= MIDDLE_TAL_MAX)
        return ShashinPosition::MIDDLE_TAL;
    else if (i <= MIDDLE_HIGH_TAL_MAX)
        return ShashinPosition::MIDDLE_HIGH_TAL;
    else
        return ShashinPosition::HIGH_TAL;
}

const std::array<ShashinPosition, 101>& getLookupTable() {
    static const std::array<ShashinPosition, 101> lookup = []() {
        std::array<ShashinPosition, 101> table{};
        for (int i = 0; i <= 100; ++i)
        {
            table[i] = getPositionForValue(i);
        }
        return table;
    }();
    return lookup;
}
}

ShashinPosition ShashinManager::getShashinRange(Value value, const Position& rootPos) {
    WDLModel::WDL wdl            = WDLModel::get_wdl(value, rootPos);
    int           winProbability = wdl.win + (wdl.draw / 2);

    if (winProbability == CAPABLANCA_MAX)
    {
        // [SC] draw == 100 is unreachable with the Stockfish 19 WDL model (see CAPABLANCA_MIN_DRAW)
        return (wdl.draw >= CAPABLANCA_MIN_DRAW) ? ShashinPosition::CAPABLANCA
                                                 : ShashinPosition::TAL_CAPABLANCA_PETROSIAN;
    }

    if (winProbability >= 0 && winProbability <= 100)
    {
        return getLookupTable()[winProbability];
    }

    return ShashinPosition::TAL_CAPABLANCA_PETROSIAN;
}

// [SC:livebook] Same zones of getShashinRange
ShashinPosition shashin_range_by_probability(int winProbability, int drawProbability) {
    if (winProbability == CAPABLANCA_MAX)
    {
        return (drawProbability >= CAPABLANCA_MIN_DRAW) ? ShashinPosition::CAPABLANCA
                                                        : ShashinPosition::TAL_CAPABLANCA_PETROSIAN;
    }

    if (winProbability >= 0 && winProbability <= 100)
    {
        return getLookupTable()[winProbability];
    }

    return ShashinPosition::TAL_CAPABLANCA_PETROSIAN;
}

ShashinPosition ShashinManager::getInitialShashinRange(Position&            rootPos,
                                                       Value                staticValue,
                                                       const ShashinConfig& config) {
    if (!config.highTal && !config.middleTal && !config.lowTal && !config.capablanca
        && !config.highPetrosian && !config.middlePetrosian && !config.lowPetrosian)
    {
        return getShashinRange(staticValue, rootPos);
    }

    if (isFortress(rootPos))
    {
        return ShashinPosition::CAPABLANCA;
    }

    if (config.capablanca && (config.highTal || config.middleTal || config.lowTal))
    {
        return ShashinPosition::CAPABLANCA_TAL;
    }

    if (config.capablanca
        && (config.highPetrosian || config.middlePetrosian || config.lowPetrosian))
    {
        return ShashinPosition::CAPABLANCA_PETROSIAN;
    }

    if (config.highTal)
    {
        return config.middleTal ? ShashinPosition::MIDDLE_HIGH_TAL : ShashinPosition::HIGH_TAL;
    }
    if (config.middleTal)
    {
        return config.lowTal ? ShashinPosition::MIDDLE_LOW_TAL : ShashinPosition::MIDDLE_TAL;
    }
    if (config.lowTal)
    {
        return ShashinPosition::LOW_TAL;
    }

    if (config.highPetrosian)
    {
        return config.middlePetrosian ? ShashinPosition::MIDDLE_HIGH_PETROSIAN
                                      : ShashinPosition::HIGH_PETROSIAN;
    }
    if (config.middlePetrosian)
    {
        return config.lowPetrosian ? ShashinPosition::MIDDLE_LOW_PETROSIAN
                                   : ShashinPosition::MIDDLE_PETROSIAN;
    }
    if (config.lowPetrosian)
    {
        return ShashinPosition::LOW_PETROSIAN;
    }

    if (config.capablanca)
    {
        return ShashinPosition::CAPABLANCA;
    }

    return ShashinPosition::TAL_CAPABLANCA_PETROSIAN;
}

uint64_t ShashinManager::computePositionHash(const Position& pos) {
    return Shashin::shashin_position_hash(pos);
}

}  // namespace ShashChess