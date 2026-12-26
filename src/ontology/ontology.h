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


// [SC:ontology] The evaluation as an ontology (object model).
//
// The evaluation is split in two parts:
//
//  * the DETAILED part: the NNUE network, the C++ code of evaluate() and the feature vocabulary
//    of ont_features.cpp / ont_context.cpp (how an outpost or a passed pawn is recognised). It
//    never changes;
//  * the GENERIC part: the knowledge applied on top of it, described as an ontology: the weights
//    of the network outputs, the constants of the blend of evaluate(), the chess concepts and the
//    principles of the schools (see ont_engine.h for what differs from Alexander).
//
// Metamodel (the classes below; a picture is in doc/ChessSchoolOntologyClassDiagram.svg):
//
//  School ........... a whole ontology: concepts, relations, principles, parameter values. Schools
//                     are layered with 'extends' (base < Cuban school < Capablanca < ...).
//  Concept .......... a chess concept (Knights, KingSafety, Development ...). Attributes: weight
//                     (percent MG/EG), verbal form, 'holds' (the condition under which the concept
//                     is realised for a side), its Parameters.
//  Relation ......... a typed, directed link between two concepts:
//                       is_a      taxonomy (the tree; weights propagate along it)
//                       part_of   composition (structural, verbal form)
//                       requires  precondition: the principles of the concept (and of its
//                                 sub-concepts) apply only if the target concept holds
//                       favours   the source helps the target (verbal form: connections)
//                       opposes   the source works against the target (verbal form)
//                       <other>   any other named relation (structural, verbal form)
//  Parameter ........ a constant of evaluate() owned by a concept (OptimismWeight, Rule50Divisor...)
//  Principle ........ a defeasible production rule of a concept:
//                       when <Expr> [except <Expr>] [requires <concept|principle>]
//                       -> score (mg, eg) x scale, say <sentence>
//                     with the relations between principles: 'overrides' (suspends another
//                     principle when it applies), 'group' + 'priority' (alternatives: the
//                     strongest applicable one prevails), 'requires' (another principle applies).
//  Expr ............. the expressions of conditions and scales (a small typed language)
//  Feature .......... a fact of the position (sensor): typed (flag, count, distance, rank...),
//                     with its range of values and the concept it is about.
//  Firing ........... the outcome of a principle in a position (applied, excepted, overridden,
//                     blocked): the material of the verbal form.
//
// The BASE ontology (built in) reproduces the engine exactly: no principles, every weight at
// 100%, every parameter at its original value. A school file is portable between ShashChess and
// Alexander: the chess concepts and the feature vocabulary are the same; the network concepts and
// the parameters are each engine's own (unknown ones are reported and skipped). A CHESS SCHOOL (.ont file, UCI option
// "Chess School") specialises/extends it.
//
// The file format is documented in doc/ChessSchoolOntology.md; "ontology" at the UCI prompt
// prints the active ontology in the same format (with the base school: the base ontology).

#ifndef ONTOLOGY_H_INCLUDED
#define ONTOLOGY_H_INCLUDED

#include <cstdint>
#include <iosfwd>
#include <memory>
#include <string>
#include <vector>

#include "../types.h"
#include "../bitboard.h"
#include "ont_engine.h"

namespace ShashChess {

namespace Ontology {

// ------------------------------------------------------------------------------------------------
// Parameter: a constant of the detailed part that a school may change
// ------------------------------------------------------------------------------------------------
enum class ParamKind {
    Score,  // ScoreForClassical: "mg eg" pair
    Int     // plain integer
};

struct Parameter {
    std::string              name;       // "Outpost", "MobilityBonus.Knight", "KingDanger"
    std::string              conceptId;  // owning concept
    std::string              doc;
    ParamKind                kind = ParamKind::Score;
    void*                    data = nullptr;  // ScoreForClassical[] or int[]
    int                      size = 1;
    std::vector<std::string> labels;  // optional names of the entries: "knight", "bishop"
    std::vector<int>         base;    // base values, flattened (Score: mg0 eg0 mg1 eg1 ...)
    int                      lo = -1000000000, hi = 1000000000;  // valid range of a value

    int  index_of(const std::string& label) const;  // label or number, -1 if unknown
    void get(int i, int& mg, int& eg) const;
    void set(int i, int mg, int eg) const;
    void reset() const;
    bool changed() const;
};

// ------------------------------------------------------------------------------------------------
// Feature: a typed fact of the position (the vocabulary of the expressions)
// ------------------------------------------------------------------------------------------------
enum class FeatureType : uint8_t {
    Flag,      // 0 / 1
    Count,     // number of units, squares, files
    Distance,  // king distance, 0..8
    Rank,      // relative rank, 1..8 (0: none)
    Phase,     // 0 (endgame) .. 128 (middlegame)
    Ply,       // plies played
    Points     // material points
};
const char* type_name(FeatureType t);

// The facts of the position the features are computed from (ont_context.cpp)
struct EvalContext {
    const Position& pos;
    Bitboard        attackedBy[COLOR_NB][PIECE_TYPE_NB];
    Bitboard        attackedBy2[COLOR_NB];
    Bitboard        kingRing[COLOR_NB];
    Bitboard        mobilityArea[COLOR_NB];
    Bitboard        passed[COLOR_NB];      // passed pawns
    Bitboard        attackSpan[COLOR_NB];  // squares the pawns can ever attack
    int             phase;                 // 128 middlegame .. 0 endgame
    explicit EvalContext(const Position& p);
};

using FeatureFn = int (*)(const EvalContext&, Color us, Bitboard* where);

struct FeatureInfo {
    const char* name;
    bool        sided;  // takes a side argument (default: us)
    FeatureFn   fn;
    const char* doc;
    FeatureType type;
    int         lo, hi;     // range of values
    const char* conceptId;  // the base concept the fact is about
    bool        colourable = false;  // a count of squares: it takes a colour (holes(them, light))
};

const std::vector<FeatureInfo>& features();
int                             feature_id(const std::string& name);  // -1 if unknown

// ------------------------------------------------------------------------------------------------
// Expr: conditions and scales, compiled to a tree
// ------------------------------------------------------------------------------------------------
enum class Side : uint8_t {
    Us,
    Them,
    White,
    Black
};

// The colour complex a count of squares is restricted to: holes(them, light) counts only the
// light squares of holes(them). All: the whole board (default).
enum class Colour : uint8_t {
    All,
    Light,
    Dark
};

struct Expr {
    enum Op : uint8_t {
        Num,
        Feature,
        Derived,  // a derived fact of the school (DerivedFact)
        Neg,
        Not,
        Add,
        Sub,
        Mul,
        Div,
        Mod,
        Lt,
        Le,
        Gt,
        Ge,
        Eq,
        Ne,
        And,
        Or,
        Min,
        Max,
        Abs,
        Clamp,
        If
    };
    Op                                 op    = Num;
    int    value  = 0;  // Num: constant; Feature: feature id; Derived: index in School::facts
    Side   side   = Side::Us;
    Colour colour = Colour::All;  // Feature only: the colour complex it is restricted to
    std::vector<std::unique_ptr<Expr>> kids;
};

// ------------------------------------------------------------------------------------------------
// Concept and Relation
// ------------------------------------------------------------------------------------------------
struct Concept {
    std::string                 id;      // "Knights"
    std::string                 parent;  // is_a ("" for the root "Evaluation")
    std::string                 name;    // human name
    std::string                 doc;
    int                         weightIndex = -1;  // WeightIndex acting on evaluate(), or -1
    int                         term        = -1;  // Term of its verbal form (trace), or -1
    std::string                 say;  // verbal form: {Leader} {leader} {Trailer} {value} {name}
    int                         weight[2] = {100, 100};  // school weight, percent (MG, EG)
    std::vector<std::string>    holdsText;               // joined with 'and'
    std::shared_ptr<const Expr> holds;  // nullptr: no condition (state from its term, if any)
    std::vector<std::string>    params;
    bool                        builtin = true;
};

enum class RelationKind : uint8_t {
    IsA,
    PartOf,
    Requires,
    Favours,
    Opposes,
    Other
};
const char* relation_name(RelationKind k);

struct Relation {
    RelationKind kind = RelationKind::Other;
    std::string  name;      // keyword in the .ont file ("favours", or the name of another kind)
    std::string  from, to;  // concept ids
    std::string  say;       // verbal form: {Side} {Them} {A} {B} (optional)
    bool         builtin = false;  // relation of the base ontology: a school cannot remove it
};

// ------------------------------------------------------------------------------------------------
// Principle: a defeasible production rule
// ------------------------------------------------------------------------------------------------
struct Principle {
    std::string                 id;         // "CAPA-001"
    std::string                 name;       // "Two bishops in open positions"
    std::string                 conceptId;  // concept it belongs to
    std::string                 whenText, scaleText, whereText;
    std::vector<std::string>    exceptText;  // joined with 'or'
    std::unique_ptr<Expr>       when;        // nullptr: always
    std::unique_ptr<Expr>       except;      // nullptr: no exception
    std::unique_ptr<Expr>       scale;       // nullptr: 1
    int                         whereFeature = -1;  // feature whose squares fill {where}
    Side                        whereSide    = Side::Us;
    Colour                      whereColour  = Colour::All;
    int                         mg = 0, eg = 0;  // internal units
    int                         priority = 0;    // within its group / against equal overrides
    std::string                 group;           // alternatives: the strongest applicable wins
    std::vector<std::string>    overrides;       // principles it suspends when it applies
    std::vector<std::string>    requires_;       // concepts that must hold / principles that
                                                 // must apply (same side)
    std::string                 say;
    std::string                 source;  // game, book, chapter it was extracted from
    std::string                 file;    // school file that defined it
    std::vector<int>            used;    // features used (when, except, scale)
    std::vector<int>            usedFacts;  // derived facts used (indices in School::facts)

    // Compiled by the school (finalize): indices in School::concepts / School::principles
    int              wmg = 100, weg = 100;  // weight of its concept path, percent
    std::vector<int> needConcepts;          // must hold (own + inherited 'requires')
    std::vector<int> needPrinciples;        // must apply
    std::vector<int> overriddenBy;          // suspended if one of these applies
    std::vector<int> about;                 // concepts of the features it uses
};

// ------------------------------------------------------------------------------------------------
// School: a whole ontology
// ------------------------------------------------------------------------------------------------
// ------------------------------------------------------------------------------------------------
// DerivedFact: a word of the language defined by a school as an expression of other facts. It is
// evaluated for a side: 'us' and 'them' in its value are relative to that side. A school can only
// add derived facts: it cannot redefine a feature of the vocabulary or a fact it inherits.
// ------------------------------------------------------------------------------------------------
constexpr int MaxDerivedFacts = 64;

struct DerivedFact {
    std::string                 id;         // the word: "weight_light"
    std::string                 name;       // human name
    std::string                 doc;
    std::string                 conceptId = "School";  // the concept it is about
    FeatureType                 type      = FeatureType::Count;
    int                         lo = 0, hi = 0;  // range, when declared ('range lo hi')
    bool                        ranged = false;
    std::string                 bodyText;  // the 'value' expression, as written
    std::shared_ptr<const Expr> body;
    std::vector<int>            used;  // features of the vocabulary it uses, directly or not
    std::string                 file;  // school file that defined it
};

struct School {
    std::string                             name = "Base";
    std::string                             author;
    std::string                             description;
    std::vector<std::string>                chain;  // files, base first
    std::vector<Concept>                    concepts;
    std::vector<Relation>                   relations;  // all but is_a (the 'parent' field)
    std::vector<std::unique_ptr<Principle>> principles;
    std::vector<int>                        order;  // evaluation order of the principles
    std::vector<DerivedFact>                facts;  // derived facts, in definition order
    int                                     verbalThreshold = 15;  // cp, verbal form
    bool                                    isBase          = true;
    bool                                    evaluated       = false;  // has principles
    bool                                    hasHolds        = false;  // some concept has 'holds'
    struct ParamSet {
        std::string name;
        int         index, mg, eg;
    };
    std::vector<ParamSet> paramSets;  // parameter values set by the school

    const Concept* find_concept(const std::string& id) const;
    Concept*       find_concept(const std::string& id);
    int            concept_index(const std::string& id) const;    // -1 if unknown
    int            principle_index(const std::string& id) const;  // -1 if unknown
    int            fact_index(const std::string& id) const;       // -1 if unknown
    bool           descends(int conceptIndex, int ancestor) const;     // is_a*, reflexive
};

// ------------------------------------------------------------------------------------------------
// Firing: the outcome of a principle in a position (traced evaluation only)
// ------------------------------------------------------------------------------------------------
struct Firing {
    enum Status : uint8_t {
        Applied,
        Excepted,    // its exception holds
        Overridden,  // a principle that prevails over it applies ('by')
        Blocked      // a requirement is missing ('by': concept or principle id)
    };
    const Principle* p;
    Color            c;
    Status           status;
    int              mg, eg;  // internal units, after the scale (Applied only)
    int              scale;
    Bitboard         where;
    std::string      by;
};

struct TraceLog {
    std::vector<Firing> firings;
    std::vector<int8_t> holds[COLOR_NB];  // per concept: 1 holds, 0 not, -1 no condition
    void                clear() {
        firings.clear();
        holds[WHITE].clear();
        holds[BLACK].clear();
    }
};
extern TraceLog traceLog;

// ------------------------------------------------------------------------------------------------
// API
// ------------------------------------------------------------------------------------------------
// Registry of the parameters of the detailed part (filled by Eval::register_parameters())
void                          add_parameter(Parameter p);
const std::vector<Parameter>& parameters();
const Parameter*              parameter(const std::string& name);

void          init();  // builds the base ontology (call once, before the UCI loop)
void          load_school(const std::string& spec);  // "" / "base" / path of a .ont file
const School& active();
bool          has_principles();  // fast test for the evaluation: anything to evaluate

// Principles of the active school, for both sides (internal units, before the School weight).
// 'log': traced evaluation, the outcome of every principle and the concept states are recorded.
void evaluate_principles(const EvalContext& ctx, MgEg out[COLOR_NB], bool log);

// Correction of the evaluation by the principles of the active school, side to move point of
// view, internal units (0 without principles); 'log': traced
int school_value(const Position& pos, bool log = false);

// The active ontology in .ont syntax (base ontology when the base school is active)
void dump(std::ostream& os);

// Trace sections: the school's view (plain language) and the technical table of the principles.
// 'values': the values of the network concepts in this position (cp, White point of view).
std::string verbalize(const Position& pos, const TraceValues& values);
std::string technical(const Position& pos);

}  // namespace Ontology

}  // namespace ShashChess

#endif  // #ifndef ONTOLOGY_H_INCLUDED
