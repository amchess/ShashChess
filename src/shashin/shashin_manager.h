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

#ifndef SHASHIN_MANAGER_H
#define SHASHIN_MANAGER_H

#include "shashin_position.h"
#include "shashin_params.h"
#include "../types.h"
// Rimosso movegen/movepick/evaluate per pulizia header, ma li teniamo se servono al compilatore
#include "../movegen.h"
#include "../movepick.h"
#include "../evaluate.h"
#include <array>
#include "../wdl/win_probability.h"
#include "shashin_types.h"
#include "shashin_helper.h"

namespace ShashChess {
namespace Eval {
namespace NNUE {
class Network;
struct AccumulatorCaches;
struct AccumulatorStack;  // Forward dec necessaria
}
}

namespace Search {
class Worker;
struct Stack;
}

// --- FIX 1: DEFINIZIONE MASCHERE PER LA CACHE ---
// Serve per tracciare singolarmente cosa è stato calcolato
enum CacheMask : uint8_t {
    CACHE_SACRIFICIAL = 1,
    CACHE_PAWN_PROMO  = 2,
    CACHE_FORTRESS    = 4
};

class ShashinManager {
   public:
    explicit ShashinManager(const ShashinParams& params_ = {});

    // Core interface
    ShashinPosition getResilientShashinRange(ShashinPosition range, int depth);
    void updateRootShashinState(Value score, const Position& rootPos, int depth, int rootDepth);
    ShashinPosition         getShashinRange(Value value, const Position& rootPos);
    const RootShashinState& getState() const { return state; }
    // [SC 43-dev-C] Opponent view (see `mirrored`): the Worker keeps a second manager with
    // mirrored = true, updated together with the first one.
    void setMirrored(bool m) { mirrored = m; }
    bool isMirrored() const { return mirrored; }
    // Mirror image of a zone: Tal <-> Petrosian, Capablanca-Tal <-> Capablanca-Petrosian,
    // Capablanca and total chaos unchanged.
    static ShashinPosition mirrorRange(ShashinPosition p) {
        return p == ShashinPosition::TAL_CAPABLANCA_PETROSIAN
               ? p
               : static_cast<ShashinPosition>(static_cast<int>(ShashinPosition::HIGH_TAL)
                                              - static_cast<int>(p));
    }
    void                    setDepth(int depth) { state.dynamicBase.currentDepth = depth; }
    int                     getDepth() const { return state.dynamicBase.currentDepth; }

    ShashinPosition
    getInitialShashinRange(Position& rootPos, Value staticValue, const ShashinConfig& config);

    // Position analysis
    bool isFortress(const Position& pos);
    void setStaticState(const Position& rootPos);
    // [SC] Threads that do not analyse the root: no static analysis, only the WDL zone
    // (as the helpers of ShashChess 41). Clears the static flags and the fortress logic.
    void setNeutralStaticState();
    bool isSacrificialPosition(const Position& rootPos);
    bool isPawnNearPromotion(const Position& rootPos);

    // Evaluation - Definita in search.cpp
    Value static_value(const Eval::NNUE::Network&    networks,
                       Eval::NNUE::AccumulatorStack&  accumulators,
                       Eval::NNUE::AccumulatorCaches& refreshTable,
                       Position&                      rootPos,
                       Search::Stack*                 ss,
                       Value                          optimism);

    // Initialization
    void initDynamicRootShashinState(const Eval::NNUE::Network&    networks,
                                     Eval::NNUE::AccumulatorStack&  accumulators,
                                     Eval::NNUE::AccumulatorCaches& refreshTable,
                                     Position&                      rootPos,
                                     Search::Stack*                 ss,
                                     Value                          optimism,
                                     const ShashinConfig&           config,
                                     Depth                          rootDepth);

    void setDynamicBaseState(Value score, const Position& rootPos, int depth, int rootDepth);
    void setDynamicDerivedState();
    void initDynamicBaseState(Value                currentValue,
                              Position&            rootPos,
                              const ShashinConfig& config,
                              int                  rootDepth);

    // Feature flags
    bool useMoveGenCrystalLogic() const;
    bool useStep17CrystalLogic() const;
    bool isComplexPosition() const;
    bool isLowActivity() const { return state.staticState.legalMoveCount < 20; }
    bool isTacticalInitiative() const;
    bool isTacticalReactive() const;
    bool isTacticalDefensive() const;

    // Style checks
    bool isShashinStyle(std::initializer_list<ShashinPosition> positions) const;
    bool isTillCategory(ShashinPosition lowerBound, ShashinPosition upperBound) const;

    // Search optimizations
    bool allowCrystalProbCut() const;
    bool allowStockfishProbCut() const;
    bool useNullMoveByShashinForStockfish() const;
    bool isSimpleIntermediate() const;
    bool isMCTSApplicableByValue() const;
    bool isMCTSExplorationApplicable() const;
    bool isCapablanca() const;
    bool isHighPieceDensityCapablancaPosition() const;
    bool isTacticalReduction() const;
    bool avoidStep10() const;
    bool isTalTacticalHighMiddle() const;
    bool useCrystalFutility() const;
    bool isStmKingExposed() const { return state.staticState.stmKingSafetyScore < -30; }
    bool isOpponentKingExposed() const { return state.staticState.opponentKingSafetyScore < -30; }

    // Inline methods for performance

    // REFACTORING: Aggiunto metodo non-template richiesto
    inline __attribute__((always_inline)) bool isInRange(ShashinPosition position) const {
        return state.dynamicBase.currentRange == position;
    }

    template<ShashinPosition P>
    inline __attribute__((always_inline)) bool inRange() const {
        return state.dynamicBase.currentRange == P;
    }

    inline __attribute__((always_inline)) bool isStrategical() const {
        // È strategico solo se è Capablanca E non ci sono pericoli immediati.
        // [SC] A sacrifice against the enemy king is an immediate danger too (isSacrificial
        // is now true only for losing captures with check or on the enemy king zone).
        return inRange<ShashinPosition::CAPABLANCA>() && !state.staticState.kingDanger
            && !state.staticState.pawnsNearPromotion && !state.staticState.isSacrificial;
    }

    inline __attribute__((always_inline)) bool isPassive() const {
        return anyOf(state.dynamicBase.currentRange, ShashinPosition::MIDDLE_HIGH_PETROSIAN,
                     ShashinPosition::HIGH_PETROSIAN);
    }

    inline __attribute__((always_inline)) bool isTactical() const {
        return isTal() || isPetrosian() || state.staticState.kingDanger;
    }

    inline __attribute__((always_inline)) bool isPetrosian() const {
        // [SC] The enum grows with the win probability: HIGH_PETROSIAN = 0 ... LOW_PETROSIAN = 4.
        // The bounds were swapped (LOW_PETROSIAN, HIGH_PETROSIAN), i.e. 4 <= v <= 0:
        // isPetrosian() was always false and every Petrosian branch was dead code.
        return ShashChess::isInRange(state.dynamicBase.currentRange, ShashinPosition::HIGH_PETROSIAN,
                                     ShashinPosition::LOW_PETROSIAN);
    }
    inline __attribute__((always_inline)) bool isTal() const {
        return ShashChess::isInRange(state.dynamicBase.currentRange, ShashinPosition::LOW_TAL,
                                     ShashinPosition::HIGH_TAL);
    }
    inline __attribute__((always_inline)) bool isHighPieceDensity() const {
        return state.staticState.allPiecesCount > 14;
    }

    inline __attribute__((always_inline)) bool isAggressive() const {
        return anyOf(state.dynamicBase.currentRange, ShashinPosition::MIDDLE_LOW_TAL,
                     ShashinPosition::MIDDLE_TAL);
    }

    // Helper functions for styles intensity
    static inline __attribute__((always_inline)) double getTalIntensity(ShashinPosition style) {
        switch (style)
        {
        case ShashinPosition::HIGH_TAL :
            return 1.00;
        case ShashinPosition::MIDDLE_HIGH_TAL :
            return 0.85;
        case ShashinPosition::MIDDLE_TAL :
            return 0.73;
        case ShashinPosition::MIDDLE_LOW_TAL :
            return 0.60;
        case ShashinPosition::LOW_TAL :
            return 0.45;
        default :
            return 0.0;
        }
    }

    static inline __attribute__((always_inline)) double
    getPetrosianIntensity(ShashinPosition style) {
        switch (style)
        {
        case ShashinPosition::HIGH_PETROSIAN :
            return 0.55;
        case ShashinPosition::MIDDLE_HIGH_PETROSIAN :
            return 0.50;
        case ShashinPosition::MIDDLE_PETROSIAN :
            return 0.40;
        case ShashinPosition::MIDDLE_LOW_PETROSIAN :
            return 0.30;
        case ShashinPosition::LOW_PETROSIAN :
            return 0.20;
        default :
            return 0.0;
        }
    }

   private:
    ShashinParams params;

    // --- FIX 1 (Parte Struct): Struttura aggiornata ---
    struct PositionCache {
        uint64_t posHash       = 0;
        uint8_t  computedMask  = 0;  // Maschera per tracciare i singoli calcoli
        bool     fortress      = false;
        bool     pawnNearPromo = false;
        bool     sacrificial   = false;
    };

    RootShashinState state;
    PositionCache    positionCache;

    // [SC 43-dev-C] Shashin's styles belong to a side: the side that is better plays as Tal, the
    // side that is worse as Petrosian. Up to 42.3 the zone of the root, computed for the side to
    // move at the root, was applied to every node of the tree, also to the moves of its
    // opponent. With mirrored = true this manager is the opponent's view of the same root: the
    // mirror image of the zone (computed from the same root score, then mapped by
    // getResilientShashinRange as for the root side) and the static flags with the two kings
    // swapped (own king = the opponent of the side to move at the root). The search uses it at
    // the nodes where that opponent is to move. The legal move count and the sacrifice flag
    // stay those of the root position. Diagnostic build: with -DSC43C_OFF the search uses the
    // root view everywhere (bench 2665031); with -DSC43I_QS_ASSIGN too, which restores the old
    // assignment of bestValue in the quiescence search, it is that of 43-dev-A (bench 2932436).
    bool mirrored = false;

    uint64_t computePositionHash(const Position& pos);

    // --- FIX 2: Reset completo ---
    void invalidateCaches() {
        positionCache.posHash       = 0;
        positionCache.computedMask  = 0;
        positionCache.fortress      = false;
        positionCache.pawnNearPromo = false;
        positionCache.sacrificial   = false;
    }
};

}  // namespace ShashChess

#endif  // SHASHIN_MANAGER_H