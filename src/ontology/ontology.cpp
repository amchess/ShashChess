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


// [SC:ontology] Base ontology, chess schools (.ont files), principles and their verbal form.
// See ontology.h for the model and doc/ChessSchoolOntology.md for the file format.

#include "ontology.h"

#include <algorithm>
#include <atomic>
#include <cassert>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <map>
#include <set>
#include <sstream>

#include "../evaluate.h"
#include "../misc.h"
#include "../uci.h"
#include "../wdl/win_probability.h"

namespace ShashChess {

namespace Ontology {

TraceLog traceLog;

namespace {

std::vector<Parameter>               Params;
School                               BaseSchool;
std::vector<std::unique_ptr<School>> Schools;  // every school ever loaded stays alive: a search
                                               // thread may still be reading the previous one
std::atomic<const School*>           Active{&BaseSchool};

void info(const std::string& s) { sync_cout << "info string Chess School: " << s << sync_endl; }

// ================================================================================================
// Base ontology
// ================================================================================================
Concept make_concept(const char* id,
                     const char* parent,
                     const char* name,
                     int         weightIndex,
                     int         term,
                     const char* doc,
                     const char* say) {
    Concept c;
    c.id          = id;
    c.parent      = parent;
    c.name        = name;
    c.weightIndex = weightIndex;
    c.term        = term;
    c.doc         = doc;
    c.say         = say;
    return c;
}

void build_base_concepts(School& s) {
    // The chess concepts are those of Alexander (a school file is portable); here they carry no
    // network weight: their weights act on the principles of their branch. The network concepts
    // are ShashChess's own.
    s.concepts = {
      make_concept("Evaluation", "", "Static evaluation", -1, -1,
                   "Root of the ontology: everything the engine knows about a position", ""),
      // ---- the network
      make_concept("Network", "Evaluation", "NNUE network", -1, -1,
                   "The NNUE network: HalfKAv2_hm + FullThreats + PP_3Wide, 8 layer stacks", ""),
      make_concept("NetMaterial", "Network", "Material and placement (network PSQT)", W_PSQT,
                   T_PSQT, "The linear PSQT output of the network; its weight scales it",
                   "In material and placement the network prefers {Leader} ({value} cp)."),
      make_concept("NetPositional", "Network", "Positional judgement (layer stacks)",
                   W_POSITIONAL, T_POSITIONAL,
                   "The non-linear output of the layer stacks; its weight scales it",
                   "The positional judgement of the network favours {Leader} ({value} cp)."),
      make_concept("PlacementFeatures", "Network", "Piece placement (input family)", -1,
                   T_PLACEMENT, "HalfKAv2_hm: every piece on its square, relative to the own king",
                   "The placement of the pieces speaks for {Leader} ({value} cp)."),
      make_concept("RelationFeatures", "Network", "Piece relations (input family)", -1,
                   T_RELATIONS, "FullThreats: every piece attacking or defending another",
                   "The relations between the pieces (attacks, defences) favour {Leader} ({value} cp)."),
      make_concept("PawnPairFeatures", "Network", "Pawn pairs (input family)", -1, T_PAWNPAIRS,
                   "PP_3Wide: every pair of pawns on the same or adjacent files",
                   "The network reads the pawn structure in favour of {Leader} ({value} cp)."),
      make_concept("Blend", "Evaluation", "Blend of the evaluation", -1, -1,
                   "How evaluate() combines the network output with complexity, optimism, "
                   "material and the 50-move rule",
                   ""),
      // ---- the chess concepts (as in Alexander)
      make_concept("Material", "Evaluation", "Material and piece placement", -1, -1,
                   "Material balance", ""),
      make_concept("Imbalance", "Evaluation", "Material imbalance", -1, -1,
                   "Second-order interaction of the material", ""),
      make_concept("PawnStructure", "Evaluation", "Pawn structure", -1, -1,
                   "Isolated, backward, doubled, connected pawns", ""),
      make_concept("PassedPawns", "PawnStructure", "Passed pawns", -1, -1,
                   "Passed and candidate pawns, with the help of the kings", ""),
      make_concept("Pieces", "Evaluation", "Pieces", -1, -1,
                   "Placement of knights, bishops, rooks and queens", ""),
      make_concept("MinorPieces", "Pieces", "Minor pieces", -1, -1, "Knights and bishops", ""),
      make_concept("Knights", "MinorPieces", "Knights", -1, -1, "Outposts and their reachability",
                   ""),
      make_concept("Bishops", "MinorPieces", "Bishops", -1, -1, "Bad bishops, long diagonals", ""),
      make_concept("MajorPieces", "Pieces", "Major pieces", -1, -1, "Rooks and queens", ""),
      make_concept("Rooks", "MajorPieces", "Rooks", -1, -1, "Open files, seventh rank", ""),
      make_concept("Queens", "MajorPieces", "Queens", -1, -1, "Queen activity and safety", ""),
      make_concept("Mobility", "Evaluation", "Mobility", -1, -1, "Safe squares of the pieces", ""),
      make_concept("KingSafety", "Evaluation", "King safety", -1, -1,
                   "Shelter, storm, attackers, safe checks", ""),
      make_concept("Threats", "Evaluation", "Threats", -1, -1,
                   "Attacks on enemy units, hanging pieces", ""),
      make_concept("Space", "Evaluation", "Space", -1, -1, "Safe squares behind the pawn chain", ""),
      make_concept("Winnable", "Evaluation", "Winning chances", -1, -1,
                   "Initiative and endgame chances", ""),
      make_concept("School", "Evaluation", "Principles of the chess school", W_SCHOOL, T_SCHOOL,
                   "Root of the concepts and principles added by chess schools",
                   "By the principles of this school, {Leader} stands better ({value} cp)."),
    };
    for (auto& p : Params)
        if (Concept* c = s.find_concept(p.conceptId))
            c->params.push_back(p.name);

    // Relations of the base ontology (besides is_a, the tree above)
    s.relations = {
      {RelationKind::Favours, "favours", "Space", "Mobility",
       "With more space, {Side}'s pieces find more squares."},
      {RelationKind::Favours, "favours", "Mobility", "Threats",
       "{Side}'s active pieces turn into threats."},
      {RelationKind::Opposes, "opposes", "Threats", "KingSafety",
       "{Side}'s threats run into {Them}'s solid king position."},
      {RelationKind::PartOf, "part_of", "PassedPawns", "PawnStructure", ""},
      // what the input families of the network measure, among the chess concepts
      {RelationKind::Other, "measures", "PlacementFeatures", "Pieces", ""},
      {RelationKind::Other, "measures", "RelationFeatures", "Threats", ""},
      {RelationKind::Other, "measures", "PawnPairFeatures", "PawnStructure", ""},
    };
    for (auto& r : s.relations)
        r.builtin = true;
}

// ================================================================================================
// Lexer and parser of the expressions
// ================================================================================================
struct Tok {
    enum Kind {
        End,
        Num,
        Ident,
        Op
    } kind;
    std::string text;
    int         num = 0;
};

std::vector<Tok> lex(const std::string& s, std::string& err) {
    std::vector<Tok> t;
    size_t           i = 0;
    while (i < s.size())
    {
        char c = s[i];
        if (std::isspace((unsigned char) c))
        {
            ++i;
            continue;
        }
        if (std::isdigit((unsigned char) c))
        {
            size_t j = i;
            while (j < s.size() && std::isdigit((unsigned char) s[j]))
                ++j;
            t.push_back({Tok::Num, s.substr(i, j - i), std::atoi(s.substr(i, j - i).c_str())});
            i = j;
            continue;
        }
        if (std::isalpha((unsigned char) c) || c == '_')
        {
            size_t j = i;
            while (j < s.size() && (std::isalnum((unsigned char) s[j]) || s[j] == '_'))
                ++j;
            t.push_back({Tok::Ident, s.substr(i, j - i)});
            i = j;
            continue;
        }
        static const char* ops2[] = {"<=", ">=", "==", "!=", "&&", "||"};
        bool               two    = false;
        for (const char* o : ops2)
            if (s.compare(i, 2, o) == 0)
            {
                t.push_back({Tok::Op, o});
                i += 2;
                two = true;
                break;
            }
        if (two)
            continue;
        if (std::strchr("()+-*/%<>=!,", c))
        {
            t.push_back({Tok::Op, std::string(1, c)});
            ++i;
            continue;
        }
        err = std::string("unexpected character '") + c + "'";
        return {};
    }
    t.push_back({Tok::End, ""});
    return t;
}

// The derived facts visible to the expressions being compiled: those of the school being loaded
// that are already defined (so a fact can never refer to itself or to a later one)
thread_local const std::vector<DerivedFact>* CompilingFacts = nullptr;

int derived_id(const std::string& name) {
    if (CompilingFacts)
        for (size_t i = 0; i < CompilingFacts->size(); ++i)
            if ((*CompilingFacts)[i].id == name)
                return int(i);
    return -1;
}

bool side_word(const std::string& w, Side& side) {
    if (w != "us" && w != "them" && w != "white" && w != "black")
        return false;
    side = w == "us" ? Side::Us : w == "them" ? Side::Them : w == "white" ? Side::White : Side::Black;
    return true;
}

class Parser {
   public:
    Parser(std::vector<Tok> t) :
        toks(std::move(t)) {}

    std::unique_ptr<Expr> parse(std::string& e) {
        auto r = expr();
        if (err.empty() && peek().kind != Tok::End)
            err = "unexpected '" + peek().text + "'";
        e = err;
        return err.empty() ? std::move(r) : nullptr;
    }
    int                      firstFeature = -1;
    Side                     firstSide    = Side::Us;
    Colour                   firstColour  = Colour::All;
    std::vector<int>         used;       // features used (also through derived facts)
    std::vector<int>         usedFacts;  // derived facts used
    std::vector<std::string> warnings;   // type checks: comparisons never or always true

   private:
    std::vector<Tok> toks;
    size_t           pos = 0;
    std::string      err;

    const Tok& peek() const { return toks[pos]; }
    bool       is(const char* op) const {
        return (peek().kind == Tok::Op || peek().kind == Tok::Ident) && peek().text == op;
    }
    bool accept(const char* op) {
        if (is(op))
        {
            ++pos;
            return true;
        }
        return false;
    }
    void expect(const char* op) {
        if (!accept(op) && err.empty())
            err = std::string("expected '") + op + "'";
    }
    static std::unique_ptr<Expr> node(Expr::Op op) {
        auto e = std::make_unique<Expr>();
        e->op  = op;
        return e;
    }
    static std::unique_ptr<Expr> bin(Expr::Op op, std::unique_ptr<Expr> a, std::unique_ptr<Expr> b) {
        auto e = node(op);
        e->kids.push_back(std::move(a));
        e->kids.push_back(std::move(b));
        return e;
    }

    std::unique_ptr<Expr> expr() {
        auto a = conj();
        while (err.empty() && (accept("or") || accept("||")))
            a = bin(Expr::Or, std::move(a), conj());
        return a;
    }
    std::unique_ptr<Expr> conj() {
        auto a = negation();
        while (err.empty() && (accept("and") || accept("&&")))
            a = bin(Expr::And, std::move(a), negation());
        return a;
    }
    std::unique_ptr<Expr> negation() {
        if (accept("not") || accept("!"))
        {
            auto e = node(Expr::Not);
            e->kids.push_back(negation());
            return e;
        }
        return comparison();
    }
    std::unique_ptr<Expr> comparison() {
        auto a = sum();
        static const std::pair<const char*, Expr::Op> ops[] = {
          {"<=", Expr::Le}, {">=", Expr::Ge}, {"==", Expr::Eq}, {"!=", Expr::Ne},
          {"<", Expr::Lt},  {">", Expr::Gt},  {"=", Expr::Eq}};
        for (auto& [t, op] : ops)
            if (accept(t))
            {
                auto e = bin(op, std::move(a), sum());
                if (err.empty())
                    check_range(op, *e->kids[0], *e->kids[1]);
                return e;
            }
        return a;
    }

    static bool compare(Expr::Op op, int x, int y) {
        switch (op)
        {
        case Expr::Lt :
            return x < y;
        case Expr::Le :
            return x <= y;
        case Expr::Gt :
            return x > y;
        case Expr::Ge :
            return x >= y;
        case Expr::Eq :
            return x == y;
        default :
            return x != y;
        }
    }

    // A feature compared with a constant: the range of its type tells if the comparison can be
    // true at all (e.g. "bishop_pair(us) >= 2", a flag, is never true).
    static bool ranged(const Expr& x) {
        return x.op == Expr::Feature
            || (x.op == Expr::Derived && CompilingFacts && (*CompilingFacts)[x.value].ranged);
    }
    void check_range(Expr::Op op, const Expr& a, const Expr& b) {
        const bool left = ranged(a) && b.op == Expr::Num;
        if (!left && !(ranged(b) && a.op == Expr::Num))
            return;
        const Expr& f = left ? a : b;
        const int   k = left ? b.value : a.value;
        std::string name;
        FeatureType type;
        int         lo, hi;
        if (f.op == Expr::Feature)
        {
            const FeatureInfo& fi = features()[f.value];
            name = fi.name, type = fi.type, lo = fi.lo, hi = fi.hi;
        }
        else
        {
            const DerivedFact& df = (*CompilingFacts)[f.value];
            name = df.id, type = df.type, lo = df.lo, hi = df.hi;
        }
        int yes = 0, all = 0;
        for (int v = lo; v <= hi; ++v, ++all)
            yes += left ? compare(op, v, k) : compare(op, k, v);
        if (yes == 0 || yes == all)
            warnings.push_back(name + " is a " + type_name(type) + " in [" + std::to_string(lo)
                               + ".." + std::to_string(hi) + "]: the comparison with "
                               + std::to_string(k) + " is " + (yes ? "always" : "never") + " true");
    }
    std::unique_ptr<Expr> sum() {
        auto a = product();
        while (err.empty())
        {
            if (accept("+"))
                a = bin(Expr::Add, std::move(a), product());
            else if (accept("-"))
                a = bin(Expr::Sub, std::move(a), product());
            else
                break;
        }
        return a;
    }
    std::unique_ptr<Expr> product() {
        auto a = unary();
        while (err.empty())
        {
            if (accept("*"))
                a = bin(Expr::Mul, std::move(a), unary());
            else if (accept("/"))
                a = bin(Expr::Div, std::move(a), unary());
            else if (accept("%"))
                a = bin(Expr::Mod, std::move(a), unary());
            else
                break;
        }
        return a;
    }
    std::unique_ptr<Expr> unary() {
        if (accept("-"))
        {
            auto e = node(Expr::Neg);
            e->kids.push_back(unary());
            return e;
        }
        return primary();
    }
    std::unique_ptr<Expr> primary() {
        const Tok t = peek();
        if (t.kind == Tok::Num)
        {
            ++pos;
            auto e   = node(Expr::Num);
            e->value = t.num;
            return e;
        }
        if (accept("("))
        {
            auto e = expr();
            expect(")");
            return e;
        }
        if (t.kind != Tok::Ident)
        {
            if (err.empty())
                err = t.kind == Tok::End ? "unexpected end of expression"
                                         : "unexpected '" + t.text + "'";
            return node(Expr::Num);
        }
        ++pos;
        if (t.text == "true" || t.text == "false")
        {
            auto e   = node(Expr::Num);
            e->value = t.text == "true";
            return e;
        }
        static const std::pair<const char*, Expr::Op> funcs[] = {
          {"min", Expr::Min}, {"max", Expr::Max}, {"abs", Expr::Abs}, {"clamp", Expr::Clamp},
          {"if", Expr::If}};
        for (auto& [name, op] : funcs)
            if (t.text == name)
            {
                auto e = node(op);
                expect("(");
                do
                    e->kids.push_back(expr());
                while (err.empty() && accept(","));
                expect(")");
                size_t need = op == Expr::Abs ? 1 : op == Expr::Clamp || op == Expr::If ? 3 : 2;
                if (err.empty() && e->kids.size() != need)
                    err = t.text + "() takes " + std::to_string(need) + " argument(s)";
                return e;
            }
        const int id = feature_id(t.text);
        if (id < 0)
        {
            const int d = derived_id(t.text);
            if (d >= 0)
                return derived(t, d);
            if (err.empty())
                err = "unknown feature '" + t.text + "' (the UCI command 'ontology' lists them)";
            return node(Expr::Num);
        }
        auto e   = node(Expr::Feature);
        e->value = id;
        used.push_back(id);
        if (accept("("))
        {
            if (side_word(peek().text, e->side))
                ++pos;
            else if (err.empty())
                err = "side expected in " + t.text + "(): us, them, white or black";
            if (accept(","))
            {
                const std::string k = peek().text;
                if (k == "light" || k == "dark" || k == "all")
                {
                    ++pos;
                    e->colour = k == "light" ? Colour::Light : k == "dark" ? Colour::Dark : Colour::All;
                    if (e->colour != Colour::All && !features()[id].colourable && err.empty())
                        err = t.text + " is not a count of squares: it takes no colour";
                }
                else if (err.empty())
                    err = "colour expected in " + t.text + "(side, colour): light, dark or all";
            }
            expect(")");
        }
        if (firstFeature < 0 && features()[id].sided)
        {
            firstFeature = id;
            firstSide    = e->side;
            firstColour  = e->colour;
        }
        return e;
    }
    // A derived fact of the school: name or name(side); its value comes from its definition
    std::unique_ptr<Expr> derived(const Tok& t, int d) {
        auto e   = node(Expr::Derived);
        e->value = d;
        const DerivedFact& f = (*CompilingFacts)[d];
        used.insert(used.end(), f.used.begin(), f.used.end());
        usedFacts.push_back(d);
        if (accept("("))
        {
            if (side_word(peek().text, e->side))
                ++pos;
            else if (err.empty())
                err = "side expected in " + t.text + "(): us, them, white or black";
            if (is(",") && err.empty())
                err = t.text + " is a derived fact: its colour, if any, is in its definition";
            expect(")");
        }
        return e;
    }
};

// Compiles an expression; 'info' receives the features it uses, the first sided one (for
// {where}) and the warnings of the type checks
struct CompileInfo {
    int                      first       = -1;
    Side                     firstSide   = Side::Us;
    Colour                   firstColour = Colour::All;
    std::vector<int>         used;
    std::vector<int>         usedFacts;
    std::vector<std::string> warnings;
};

std::unique_ptr<Expr> compile(const std::string& text, std::string& err, CompileInfo* info = nullptr) {
    std::vector<Tok> t = lex(text, err);
    if (!err.empty())
        return nullptr;
    Parser p(std::move(t));
    auto   e = p.parse(err);
    if (info)
    {
        info->first       = p.firstFeature;
        info->firstSide   = p.firstSide;
        info->firstColour = p.firstColour;
        info->used        = p.used;
        info->usedFacts   = p.usedFacts;
        info->warnings    = p.warnings;
    }
    return e;
}

// "a" / "(a) and (b)"
std::string join(const std::vector<std::string>& v, const char* op) {
    if (v.size() == 1)
        return v[0];
    std::string t;
    for (const auto& x : v)
        t += (t.empty() ? "(" : std::string(") ") + op + " (") + x;
    return t + ")";
}

// ================================================================================================
// Evaluation of the principles
// ================================================================================================
struct FeatureCache {
    const EvalContext&              ctx;
    const std::vector<DerivedFact>* facts;
    int                             value[128][COLOR_NB][3];  // [feature][side][Colour]
    bool                            done[128][COLOR_NB][3];
    int                             dvalue[MaxDerivedFacts][COLOR_NB];
    bool                            ddone[MaxDerivedFacts][COLOR_NB];
    explicit FeatureCache(const EvalContext& c, const std::vector<DerivedFact>* f = nullptr) :
        ctx(c),
        facts(f) {
        assert(features().size() <= 128);
        std::memset(done, 0, sizeof(done));
        std::memset(ddone, 0, sizeof(ddone));
    }
    int get(int id, Color c, Colour k = Colour::All) {
        const int i = int(k);
        if (!done[id][c][i])
        {
            if (k == Colour::All)
                value[id][c][0] = features()[id].fn(ctx, c, nullptr);
            else
            {
                // a count of squares: its squares of each colour, from one computation
                Bitboard w      = 0;
                value[id][c][0] = features()[id].fn(ctx, c, &w);
                value[id][c][1] = popcount(w & ~DarkSquares);
                value[id][c][2] = popcount(w & DarkSquares);
                done[id][c][0] = done[id][c][1] = done[id][c][2] = true;
            }
            done[id][c][i] = true;
        }
        return value[id][c][i];
    }
    int derived(int d, Color c);
};

inline Color resolve(Side s, Color us) {
    return s == Side::Us ? us : s == Side::Them ? ~us : s == Side::White ? WHITE : BLACK;
}

int eval(const Expr& e, FeatureCache& fc, Color us) {
    auto k = [&](int i) { return eval(*e.kids[i], fc, us); };
    switch (e.op)
    {
    case Expr::Num :
        return e.value;
    case Expr::Feature :
        return fc.get(e.value, resolve(e.side, us), e.colour);
    case Expr::Derived :
        return fc.derived(e.value, resolve(e.side, us));
    case Expr::Neg :
        return -k(0);
    case Expr::Not :
        return !k(0);
    case Expr::Add :
        return k(0) + k(1);
    case Expr::Sub :
        return k(0) - k(1);
    case Expr::Mul :
        return k(0) * k(1);
    case Expr::Div : {
        int d = k(1);
        return d ? k(0) / d : 0;
    }
    case Expr::Mod : {
        int d = k(1);
        return d ? k(0) % d : 0;
    }
    case Expr::Lt :
        return k(0) < k(1);
    case Expr::Le :
        return k(0) <= k(1);
    case Expr::Gt :
        return k(0) > k(1);
    case Expr::Ge :
        return k(0) >= k(1);
    case Expr::Eq :
        return k(0) == k(1);
    case Expr::Ne :
        return k(0) != k(1);
    case Expr::And :
        return k(0) && k(1);
    case Expr::Or :
        return k(0) || k(1);
    case Expr::Min :
        return std::min(k(0), k(1));
    case Expr::Max :
        return std::max(k(0), k(1));
    case Expr::Abs :
        return std::abs(k(0));
    case Expr::Clamp :
        return std::clamp(k(0), std::min(k(1), k(2)), std::max(k(1), k(2)));
    case Expr::If :
        return k(0) ? k(1) : k(2);
    }
    return 0;
}

// A derived fact for a side: its value, evaluated once per position and side
int FeatureCache::derived(int d, Color c) {
    if (!facts || d < 0 || d >= int(facts->size()) || d >= MaxDerivedFacts)
        return 0;
    if (!ddone[d][c])
    {
        const DerivedFact& f = (*facts)[d];
        dvalue[d][c]         = f.body ? eval(*f.body, *this, c) : 0;
        ddone[d][c]          = true;
    }
    return dvalue[d][c];
}

// ================================================================================================
// .ont files
// ================================================================================================
std::string trim(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    size_t b = s.find_last_not_of(" \t\r\n");
    return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}

// Strips a trailing comment ('#' outside quotes)
std::string strip_comment(const std::string& s) {
    bool q = false;
    for (size_t i = 0; i < s.size(); ++i)
    {
        if (s[i] == '"' && (i == 0 || s[i - 1] != '\\'))
            q = !q;
        else if (s[i] == '#' && !q)
            return s.substr(0, i);
    }
    return s;
}

// Value of a quoted (or bare) string
std::string unquote(const std::string& s) {
    std::string t = trim(s);
    if (t.size() >= 2 && t.front() == '"' && t.back() == '"')
    {
        std::string r;
        for (size_t i = 1; i + 1 < t.size(); ++i)
            if (t[i] == '\\' && i + 2 < t.size())
            {
                char n = t[++i];
                r += n == 'n' ? '\n' : n;
            }
            else
                r += t[i];
        return r;
    }
    return t;
}

std::string quote(const std::string& s) {
    std::string r = "\"";
    for (char c : s)
        r += c == '"' ? std::string("\\\"") : c == '\n' ? std::string("\\n") : std::string(1, c);
    return r + "\"";
}

// Centipawns of the trace (UCI scale) to internal units, with the WDL normalisation of the
// anchor material (58 points): the inverse of UCIEngine::to_cp() for a typical middlegame.
int cp_to_internal(int cp) {
    return int(std::lround(cp * WDLModel::win_rate_params(58).a / 100.0));
}

// Numbers of a value list: "54 34", "(54, 34)", "20cp 35cp". 'cp' converts centipawns.
bool numbers(const std::string& s, std::vector<int>& out, std::vector<bool>* cp = nullptr) {
    std::string t;
    for (char c : s)
        t += (c == ',' || c == '(' || c == ')' || c == '=') ? ' ' : c;
    std::istringstream is(t);
    std::string        w;
    while (is >> w)
    {
        bool isCp = w.size() > 2 && w.compare(w.size() - 2, 2, "cp") == 0;
        if (isCp)
            w.resize(w.size() - 2);
        char* end = nullptr;
        long  v   = std::strtol(w.c_str(), &end, 10);
        if (!end || *end)
            return false;
        out.push_back(int(v));
        if (cp)
            cp->push_back(isCp);
    }
    return !out.empty();
}

std::string dir_of(const std::string& f) {
    size_t k = f.find_last_of("/\\");
    return k == std::string::npos ? "" : f.substr(0, k + 1);
}

bool is_absolute(const std::string& f) {
    return (!f.empty() && (f[0] == '/' || f[0] == '\\'))
        || (f.size() > 1 && f[1] == ':' && std::isalpha((unsigned char) f[0]));
}

bool is_base_spec(const std::string& s) {
    std::string l;
    for (char c : trim(s))
        l += char(std::tolower((unsigned char) c));
    return l.empty() || l == "base" || l == "<base>" || l == "<empty>" || l == "none";
}

struct Loader {
    School&               s;
    std::set<std::string> visiting;
    bool                  ok = true;

    void warn(const std::string& file, int line, const std::string& msg) {
        info(file + ":" + std::to_string(line) + ": " + msg);
    }

    bool apply_param(const std::string& file, int line, const std::string& lhs, const std::string& rhs) {
        std::string name = trim(lhs), idx;
        size_t      b    = name.find('[');
        if (b != std::string::npos)
        {
            size_t e = name.find(']', b);
            if (e == std::string::npos)
                return warn(file, line, "missing ']'"), false;
            idx  = trim(name.substr(b + 1, e - b - 1));
            name = trim(name.substr(0, b));
        }
        const Parameter* p = parameter(name);
        if (!p)
            return warn(file, line, "unknown parameter '" + name + "'"), false;
        std::vector<int> v;
        if (!numbers(rhs, v))
            return warn(file, line, "bad value list '" + trim(rhs) + "'"), false;
        const int per = p->kind == ParamKind::Score ? 2 : 1;
        int       first = 0, count = p->size;
        if (!idx.empty())
        {
            if ((first = p->index_of(idx)) < 0)
                return warn(file, line, "unknown index '" + idx + "' of " + name), false;
            count = 1;
        }
        if (per == 2 && count == 1 && v.size() == 1)
            v.push_back(v[0]);  // "param X[i] = 30" sets MG and EG
        if (int(v.size()) != count * per)
            return warn(file, line,
                        name + " needs " + std::to_string(count * per) + " value(s), got "
                          + std::to_string(v.size())),
                   false;
        for (int x : v)
            if (x < p->lo || x > p->hi)
                return warn(file, line,
                            name + ": " + std::to_string(x) + " is outside its range ["
                              + std::to_string(p->lo) + ", " + std::to_string(p->hi) + "]"),
                       false;
        // The values of a school describe it (export, technical part of the trace): they are
        // never applied to the evaluation, because the engine plays according to the avatar
        for (int i = 0; i < count; ++i)
        {
            int mg = v[i * per], eg = per == 2 ? v[i * per + 1] : 0;
            s.paramSets.push_back({name, first + i, mg, eg});
        }
        return true;
    }

    bool apply_weight(const std::string& file, int line, const std::string& lhs, const std::string& rhs) {
        Concept* c = s.find_concept(trim(lhs));
        if (!c)
            return warn(file, line, "unknown concept '" + trim(lhs) + "'"), false;
        std::vector<int> v;
        if (!numbers(rhs, v) || v.size() > 2)
            return warn(file, line, "weight needs 'mg [eg]' in percent"), false;
        c->weight[0] = std::clamp(v[0], 0, 400);
        c->weight[1] = std::clamp(v.size() > 1 ? v[1] : v[0], 0, 400);
        return true;
    }

    static std::string canonical(const std::string& k) { return k == "favors" ? "favours" : k; }

    // A relation from a concept: "<To> [\"say\"]". Endpoints are checked by finalize().
    void add_relation(const std::string& file, int line, const std::string& from,
                      const std::string& kindWord, const std::string& rest) {
        std::string kind = canonical(kindWord), to, say;
        size_t      q    = rest.find('"');
        to               = trim(q == std::string::npos ? rest : rest.substr(0, q));
        if (q != std::string::npos)
            say = unquote(rest.substr(q));
        if (kind.empty() || to.empty() || to.find(' ') != std::string::npos)
            return warn(file, line, "relation needs '<kind> <concept> [\"say\"]'");
        if (kind == "is_a" || kind == "parent")
            return warn(file, line, "is_a is the 'parent' of the concept");
        Relation r;
        r.kind = kind == "requires" ? RelationKind::Requires
               : kind == "part_of"  ? RelationKind::PartOf
               : kind == "favours"  ? RelationKind::Favours
               : kind == "opposes"  ? RelationKind::Opposes
                                    : RelationKind::Other;
        r.name = kind;
        r.from = from;
        r.to   = to;
        r.say  = say;
        for (auto& x : s.relations)
            if (x.from == r.from && x.to == r.to && x.name == r.name)
            {
                x.say = r.say;  // redefined by a school: only the verbal form changes
                return;
            }
        s.relations.push_back(r);
    }

    // "key value" / "key = value"
    static void split(const std::string& line, std::string& key, std::string& rest) {
        size_t k = line.find_first_of(" \t=");
        key      = line.substr(0, k);
        rest     = k == std::string::npos ? "" : trim(line.substr(k));
        if (!rest.empty() && rest[0] == '=')
            rest = trim(rest.substr(1));
    }

    bool load(const std::string& file, const std::string& from, int depth) {
        if (depth > 16)
            return info("'extends' chain too deep at " + file), false;
        // A parent school is looked for next to the file that extends it, then as given
        // (relative to the current folder): a file with the same name elsewhere never wins
        std::vector<std::string> tried;
        if (!from.empty() && !is_absolute(file) && !dir_of(from).empty())
            tried.push_back(dir_of(from) + file);
        tried.push_back(file);
        std::string   path;
        std::ifstream in;
        for (const auto& t : tried)
        {
            in.clear();
            in.open(t);
            if (in.is_open())
            {
                path = t;
                break;
            }
        }
        if (!in.is_open())
        {
            std::string where;
            for (const auto& t : tried)
                where += (where.empty() ? "" : ", ") + t;
            return info("unable to open " + file + " (looked for " + where + ")"), false;
        }
        if (!visiting.insert(path).second)
            return info("'extends' cycle at " + path), false;
        CompilingFacts = &s.facts;  // the derived facts of this school, as they are defined

        std::vector<std::string> lines;
        for (std::string l; std::getline(in, l);)
            lines.push_back(l);

        // Pass 1: 'extends' first, whatever its place in the file
        for (size_t i = 0; i < lines.size(); ++i)
        {
            std::string key, rest;
            split(trim(strip_comment(lines[i])), key, rest);
            if (key == "extends")
            {
                std::string parent = unquote(rest);
                if (!is_base_spec(parent) && !load(parent, path, depth + 1))
                    return false;
            }
        }
        s.chain.push_back(path);

        // Pass 2: the directives, in order
        enum {
            TOP,
            CONCEPT,
            PRINCIPLE,
            FACT
        } mode = TOP;
        Concept*                     cur  = nullptr;
        std::unique_ptr<Principle>   pr;
        std::unique_ptr<DerivedFact> df;
        std::vector<std::pair<int, int>> factConcepts;  // facts of this file: index, line
        std::vector<std::string>   whens;
        int                        blockLine = 0;
        bool                       holdsSeen = false;

        auto finish_principle = [&]() {
            if (!pr)
                return;
            std::string err;
            // compiles one part of the principle; 'where' may come from 'when', then 'scale'
            auto part = [&](const std::string& text, const char* what, bool where,
                            std::unique_ptr<Expr>& out) {
                CompileInfo ci;
                if (!(out = compile(text, err, &ci)))
                {
                    warn(file, blockLine, "principle " + pr->id + ", " + what + ": " + err);
                    return false;
                }
                for (const auto& w : ci.warnings)
                    warn(file, blockLine, "principle " + pr->id + ", " + what + ": " + w);
                pr->used.insert(pr->used.end(), ci.used.begin(), ci.used.end());
                pr->usedFacts.insert(pr->usedFacts.end(), ci.usedFacts.begin(), ci.usedFacts.end());
                if (where && pr->whereFeature < 0 && ci.first >= 0)
                {
                    pr->whereFeature = ci.first;
                    pr->whereSide    = ci.firstSide;
                    pr->whereColour  = ci.firstColour;
                }
                return true;
            };
            if (!whens.empty() && !part(pr->whenText = join(whens, "and"), "when", true, pr->when))
                return pr.reset();
            if (!pr->exceptText.empty())
            {
                std::string t = join(pr->exceptText, "or");
                pr->exceptText = {t};
                if (!part(t, "except", false, pr->except))
                    return pr.reset();
            }
            if (!pr->scaleText.empty() && !part(pr->scaleText, "scale", true, pr->scale))
                return pr.reset();
            if (!s.find_concept(pr->conceptId))
                return warn(file, blockLine,
                            "principle " + pr->id + ": unknown concept '" + pr->conceptId + "'"),
                       pr.reset();
            pr->file = path;
            auto it  = std::find_if(s.principles.begin(), s.principles.end(),
                                    [&](auto& q) { return q->id == pr->id; });
            if (it != s.principles.end())
                *it = std::move(pr);  // a school redefines a principle of its parent
            else
                s.principles.push_back(std::move(pr));
        };

        // checks and compiles the derived fact of the block that ends
        auto finish_fact = [&]() {
            if (!df)
                return;
            std::unique_ptr<DerivedFact> f = std::move(df);
            const std::string&           id = f->id;
            static const char* reserved[] = {"min", "max", "abs", "clamp", "if",    "and",
                                             "or",  "not", "true", "false", "us",   "them",
                                             "white", "black", "light", "dark", "all"};
            bool word = !id.empty() && (std::isalpha((unsigned char) id[0]) || id[0] == '_')
                     && std::all_of(id.begin(), id.end(), [](char c) {
                            return std::isalnum((unsigned char) c) || c == '_';
                        });
            if (!word)
                return warn(file, blockLine, "fact '" + id + "': a name of letters, digits and '_' is needed");
            for (const char* r : reserved)
                if (id == r)
                    return warn(file, blockLine, "fact '" + id + "': reserved word");
            if (feature_id(id) >= 0)
                return warn(file, blockLine,
                            "fact " + id + ": a feature of the vocabulary has this name; choose another");
            if (int k = s.fact_index(id); k >= 0)
                return warn(file, blockLine,
                            "fact " + id + " is already defined in " + s.facts[k].file
                              + ": a school extends the facts it inherits, it does not redefine them");
            if (int(s.facts.size()) >= MaxDerivedFacts)
                return warn(file, blockLine,
                            "fact " + id + ": at most " + std::to_string(MaxDerivedFacts)
                              + " derived facts");
            if (f->bodyText.empty())
                return warn(file, blockLine, "fact " + id + " has no 'value'");
            std::string err;
            CompileInfo ci;
            auto        e = compile(f->bodyText, err, &ci);  // sees only the facts defined before
            if (!e)
                return warn(file, blockLine, "fact " + id + ", value: " + err);
            for (const auto& w : ci.warnings)
                warn(file, blockLine, "fact " + id + ", value: " + w);
            f->used = ci.used;
            f->body = std::shared_ptr<const Expr>(std::move(e));
            f->file = path;
            factConcepts.emplace_back(int(s.facts.size()), blockLine);  // concept: checked at the end
            s.facts.push_back(std::move(*f));
        };

        // compiles the 'holds' of the concept block that ends
        auto finish_concept = [&]() {
            if (!cur || !holdsSeen)
                return;
            cur->holds.reset();
            if (cur->holdsText.empty())
                return;
            std::string err;
            CompileInfo ci;
            auto        e = compile(join(cur->holdsText, "and"), err, &ci);
            if (!e)
                return warn(file, blockLine, "concept " + cur->id + ", holds: " + err),
                       cur->holdsText.clear();
            for (const auto& w : ci.warnings)
                warn(file, blockLine, "concept " + cur->id + ", holds: " + w);
            cur->holds = std::shared_ptr<const Expr>(std::move(e));
        };

        for (size_t i = 0; i < lines.size(); ++i)
        {
            const int   ln = int(i) + 1;
            std::string line = trim(strip_comment(lines[i]));
            while (!line.empty() && line.back() == '\\' && i + 1 < lines.size())
                line = trim(line.substr(0, line.size() - 1)) + " " + trim(strip_comment(lines[++i]));
            if (line.empty())
                continue;
            std::string key, rest;
            split(line, key, rest);

            if (key == "end")
            {
                if (mode == PRINCIPLE)
                    finish_principle();
                else if (mode == CONCEPT)
                    finish_concept();
                else if (mode == FACT)
                    finish_fact();
                mode = TOP;
                cur  = nullptr;
                continue;
            }

            if (mode == CONCEPT)
            {
                if (key == "name")
                    cur->name = unquote(rest);
                else if (key == "doc")
                    cur->doc = unquote(rest);
                else if (key == "say")
                    cur->say = unquote(rest);
                else if (key == "weight")
                    apply_weight(file, ln, cur->id, rest);
                else if (key == "holds")
                {
                    if (!holdsSeen)  // a new block replaces the condition of the parent school
                        cur->holdsText.clear();
                    holdsSeen = true;
                    if (rest != "none")
                        cur->holdsText.push_back(rest);
                }
                else if (key == "requires" || key == "part_of" || key == "favours"
                         || key == "favors" || key == "opposes")
                    add_relation(file, ln, cur->id, key, rest);
                else if (key == "relation")
                {
                    std::string kind, target;
                    split(rest, kind, target);
                    add_relation(file, ln, cur->id, kind, target);
                }
                else if (key == "parent")
                {
                    if (cur->builtin)
                        warn(file, ln, "the parent of a base concept cannot change");
                    else if (!s.find_concept(rest))
                        warn(file, ln, "unknown parent concept '" + rest + "'");
                    else
                        cur->parent = rest;
                }
                else
                    warn(file, ln, "unknown concept attribute '" + key + "'");
                continue;
            }

            if (mode == FACT)
            {
                if (key == "name")
                    df->name = unquote(rest);
                else if (key == "doc")
                    df->doc = unquote(rest);
                else if (key == "concept")
                    df->conceptId = rest;
                else if (key == "value")
                    df->bodyText = rest;
                else if (key == "type")
                {
                    int t = 0;
                    while (t < 7 && rest != type_name(FeatureType(t)))
                        ++t;
                    if (t == 7)
                        warn(file, ln, "unknown type '" + rest
                                         + "': flag, count, distance, rank, phase, ply or points");
                    else
                        df->type = FeatureType(t);
                }
                else if (key == "range")
                {
                    std::vector<int> v;
                    if (!numbers(rest, v) || v.size() != 2 || v[0] > v[1])
                        warn(file, ln, "range needs 'lo hi'");
                    else
                        df->lo = v[0], df->hi = v[1], df->ranged = true;
                }
                else
                    warn(file, ln, "unknown fact attribute '" + key + "'");
                continue;
            }

            if (mode == PRINCIPLE)
            {
                if (key == "name")
                    pr->name = unquote(rest);
                else if (key == "concept")
                    pr->conceptId = rest;
                else if (key == "when")
                    whens.push_back(rest);
                else if (key == "scale")
                    pr->scaleText = rest;
                else if (key == "where")
                {
                    // where <feature>[(side[, colour])]
                    std::string f = rest, sd, col;
                    size_t      b = f.find('(');
                    if (b != std::string::npos)
                    {
                        sd = trim(f.substr(b + 1, f.find(')') - b - 1));
                        f  = trim(f.substr(0, b));
                    }
                    if (size_t k = sd.find(','); k != std::string::npos)
                    {
                        col = trim(sd.substr(k + 1));
                        sd  = trim(sd.substr(0, k));
                    }
                    pr->whereText    = rest;
                    pr->whereFeature = feature_id(f);
                    pr->whereSide    = sd == "them" ? Side::Them : Side::Us;
                    pr->whereColour  = col == "light" ? Colour::Light
                                     : col == "dark"  ? Colour::Dark
                                                      : Colour::All;
                    if (pr->whereFeature < 0)
                        warn(file, ln,
                             s.fact_index(f) >= 0
                               ? "'" + f + "' is a derived fact: 'where' needs a feature with squares"
                               : "unknown feature '" + f + "' in where");
                    else if (!col.empty() && col != "light" && col != "dark" && col != "all")
                        warn(file, ln, "colour expected in where: light, dark or all");
                    else if (pr->whereColour != Colour::All
                             && !features()[pr->whereFeature].colourable)
                    {
                        warn(file, ln, f + " is not a count of squares: it takes no colour");
                        pr->whereColour = Colour::All;
                    }
                }
                else if (key == "score")
                {
                    std::vector<int>  v;
                    std::vector<bool> cp;
                    if (!numbers(rest, v, &cp) || v.size() > 2)
                        warn(file, ln, "score needs 'mg [eg]' (internal units, or with 'cp')");
                    else
                    {
                        if (v.size() == 1)
                            v.push_back(v[0]), cp.push_back(cp[0]);
                        pr->mg = cp[0] ? cp_to_internal(v[0]) : v[0];
                        pr->eg = cp[1] ? cp_to_internal(v[1]) : v[1];
                    }
                }
                else if (key == "except")
                    pr->exceptText.push_back(rest);
                else if (key == "priority")
                    pr->priority = std::atoi(rest.c_str());
                else if (key == "group")
                    pr->group = rest;
                else if (key == "overrides" || key == "requires")
                {
                    std::string t;
                    for (char c : rest)
                        t += c == ',' ? ' ' : c;
                    std::istringstream is(t);
                    for (std::string id; is >> id;)
                        (key == "overrides" ? pr->overrides : pr->requires_).push_back(id);
                }
                else if (key == "say")
                    pr->say = unquote(rest);
                else if (key == "source")
                    pr->source = unquote(rest);
                else
                    warn(file, ln, "unknown principle attribute '" + key + "'");
                continue;
            }

            // Top level
            if (key == "extends")
                continue;  // done in pass 1
            else if (key == "school")
                s.name = unquote(rest);
            else if (key == "author")
                s.author = unquote(rest);
            else if (key == "description")
                s.description = unquote(rest);
            else if (key == "verbal_threshold")
                s.verbalThreshold = std::atoi(rest.c_str());
            else if (key == "weight" || key == "param")
            {
                size_t eq = rest.find('=');
                if (eq == std::string::npos)
                    warn(file, ln, key + " needs '<name> = <values>'");
                else if (key == "weight")
                    apply_weight(file, ln, rest.substr(0, eq), rest.substr(eq + 1));
                else
                    apply_param(file, ln, rest.substr(0, eq), rest.substr(eq + 1));
            }
            else if (key == "relation" || key == "unrelate")
            {
                // relation <From> <kind> <To> ["say"]   /   unrelate <From> <kind> <To>
                std::string src, more, kind, target;
                split(rest, src, more);
                split(more, kind, target);
                if (key == "relation")
                    add_relation(file, ln, src, kind, target);
                else
                {
                    std::istringstream is(target);
                    std::string        to;
                    is >> to;
                    // A school extends the base ontology, it never removes its knowledge
                    bool base = std::any_of(s.relations.begin(), s.relations.end(),
                                            [&](const Relation& r) {
                                                return r.builtin && r.from == src && r.to == to
                                                    && r.name == canonical(kind);
                                            });
                    if (base)
                    {
                        warn(file, ln,
                             "unrelate: " + src + " " + kind + " " + to
                               + " belongs to the base ontology, which a school extends but "
                                 "cannot reduce");
                        continue;
                    }
                    auto n = s.relations.size();
                    s.relations.erase(std::remove_if(s.relations.begin(), s.relations.end(),
                                                     [&](const Relation& r) {
                                                         return r.from == src && r.to == to
                                                             && r.name == canonical(kind);
                                                     }),
                                      s.relations.end());
                    if (n == s.relations.size())
                        warn(file, ln, "unrelate: no relation " + src + " " + kind + " " + to);
                }
            }
            else if (key == "disable")
            {
                auto it = std::remove_if(s.principles.begin(), s.principles.end(),
                                         [&](auto& q) { return q->id == rest; });
                if (it == s.principles.end())
                    warn(file, ln, "disable: no principle '" + rest + "'");
                s.principles.erase(it, s.principles.end());
            }
            else if (key == "concept")
            {
                std::string id = rest, parent;
                size_t      k  = rest.find(" parent ");
                if (k != std::string::npos)
                {
                    id     = trim(rest.substr(0, k));
                    parent = trim(rest.substr(k + 8));
                }
                mode      = CONCEPT;
                holdsSeen = false;
                blockLine = ln;
                if (!(cur = s.find_concept(id)))
                {
                    if (parent.empty())
                        parent = "School";
                    if (!s.find_concept(parent))
                    {
                        warn(file, ln, "unknown parent concept '" + parent + "'");
                        parent = "School";
                    }
                    Concept c = make_concept(id.c_str(), parent.c_str(), id.c_str(), -1, -1, "", "");
                    c.builtin = false;
                    s.concepts.push_back(c);
                    cur = &s.concepts.back();
                }
                else if (!parent.empty() && parent != cur->parent)
                    warn(file, ln, "concept " + id + " already exists: parent ignored");
            }
            else if (key == "fact")
            {
                mode          = FACT;
                df            = std::make_unique<DerivedFact>();
                df->id        = rest;
                df->name      = rest;
                blockLine     = ln;
            }
            else if (key == "principle")
            {
                mode = PRINCIPLE;
                pr   = std::make_unique<Principle>();
                pr->id      = rest;
                pr->name    = rest;
                pr->conceptId = "School";
                whens.clear();
                blockLine = ln;
                if (rest.empty())
                    warn(file, ln, "principle without id");
            }
            else
                warn(file, ln, "unknown directive '" + key + "'");
        }
        if (mode != TOP)
            warn(file, int(lines.size()), "missing 'end'");
        // the concept of a fact may come later in its file (the export lists the facts first)
        for (const auto& [k, line] : factConcepts)
            if (!s.find_concept(s.facts[k].conceptId))
            {
                warn(file, line, "fact " + s.facts[k].id + ": unknown concept '"
                                   + s.facts[k].conceptId + "'");
                s.facts[k].conceptId = "School";
            }
        visiting.erase(path);
        return true;
    }
};

// Weight of a concept path (the concept and its ancestors), percent. 'skip': a concept whose
// weight is applied elsewhere (the School concept is the weight of the whole School term).
void path_weight(const School& s, const std::string& id, int w[2], const char* skip = nullptr) {
    w[0] = w[1] = 100;
    for (const Concept* c = s.find_concept(id); c;
         c = c->parent.empty() ? nullptr : s.find_concept(c->parent))
        if (!skip || c->id != skip)
            for (int p = 0; p < 2; ++p)
                w[p] = w[p] * c->weight[p] / 100;
}

// Concepts required by a concept and its ancestors, through 'requires' (transitively)
void required_concepts(const School& s, int start, std::vector<int>& out) {
    std::vector<int>  stack, seen(s.concepts.size(), 0);
    for (int k = start; k >= 0; k = s.concept_index(s.concepts[k].parent))
        stack.push_back(k);
    while (!stack.empty())
    {
        int k = stack.back();
        stack.pop_back();
        for (const auto& r : s.relations)
            if (r.kind == RelationKind::Requires && r.from == s.concepts[k].id)
            {
                int t = s.concept_index(r.to);
                if (t >= 0 && !seen[t])
                {
                    seen[t] = 1;
                    out.push_back(t);
                    stack.push_back(t);
                }
            }
    }
}

// Resolves the references of the school (relations, requirements, overrides, groups) and computes
// the evaluation order of the principles: what a principle depends on is evaluated before it.
void finalize(School& s) {
    // Relations: both ends must be concepts
    s.relations.erase(std::remove_if(s.relations.begin(), s.relations.end(),
                                     [&](const Relation& r) {
                                         bool ok = s.find_concept(r.from) && s.find_concept(r.to);
                                         if (!ok)
                                             info("relation " + r.from + " " + r.name + " " + r.to
                                                  + ": unknown concept, ignored");
                                         return !ok;
                                     }),
                      s.relations.end());

    const int n = int(s.principles.size());
    for (auto& up : s.principles)
    {
        Principle& p = *up;
        p.needConcepts.clear();
        p.needPrinciples.clear();
        p.overriddenBy.clear();
        p.about.clear();
    }
    auto need_concept = [&](Principle& p, int k) {
        if (!s.concepts[k].holds)
            return info("principle " + p.id + " requires " + s.concepts[k].id
                        + ", a concept without 'holds': requirement ignored");
        if (std::find(p.needConcepts.begin(), p.needConcepts.end(), k) == p.needConcepts.end())
            p.needConcepts.push_back(k);
    };
    for (int i = 0; i < n; ++i)
    {
        Principle&       p = *s.principles[i];
        std::vector<int> req;
        required_concepts(s, s.concept_index(p.conceptId), req);
        for (int k : req)
            need_concept(p, k);
        for (const auto& id : p.requires_)
        {
            int k = s.concept_index(id), q = s.principle_index(id);
            if (k >= 0)
            {
                std::vector<int> more{k};
                required_concepts(s, k, more);
                for (int x : more)
                    need_concept(p, x);
            }
            else if (q >= 0 && q != i)
                p.needPrinciples.push_back(q);
            else
                info("principle " + p.id + " requires '" + id + "': unknown, ignored");
        }
        for (const auto& id : p.overrides)
        {
            int q = s.principle_index(id);
            if (q >= 0 && q != i)
                s.principles[q]->overriddenBy.push_back(i);
            else
                info("principle " + p.id + " overrides '" + id + "': unknown, ignored");
        }
        for (int f : p.used)
        {
            int k = s.concept_index(features()[f].conceptId);
            if (k >= 0 && std::find(p.about.begin(), p.about.end(), k) == p.about.end())
                p.about.push_back(k);
        }
        for (int d : p.usedFacts)
        {
            int k = s.concept_index(s.facts[d].conceptId);
            if (k >= 0 && std::find(p.about.begin(), p.about.end(), k) == p.about.end())
                p.about.push_back(k);
        }
    }
    // Groups: the stronger alternative (higher priority, then the one defined first) prevails
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j)
        {
            const Principle &a = *s.principles[i], &b = *s.principles[j];
            if (i != j && !a.group.empty() && a.group == b.group
                && (a.priority > b.priority || (a.priority == b.priority && i < j)))
                s.principles[j]->overriddenBy.push_back(i);
        }
    for (auto& up : s.principles)
    {
        auto& v = up->overriddenBy;
        std::sort(v.begin(), v.end());
        v.erase(std::unique(v.begin(), v.end()), v.end());
    }

    // Evaluation order (topological, stable): requirements and overriding principles first
    std::vector<int> indeg(n, 0);
    for (int i = 0; i < n; ++i)
        indeg[i] = int(s.principles[i]->needPrinciples.size() + s.principles[i]->overriddenBy.size());
    std::vector<int> done(n, 0);
    s.order.clear();
    for (bool progress = true; progress;)
    {
        progress = false;
        for (int i = 0; i < n; ++i)
            if (!done[i] && indeg[i] == 0)
            {
                done[i] = 1;
                s.order.push_back(i);
                progress = true;
                for (int j = 0; j < n; ++j)
                {
                    const Principle& q = *s.principles[j];
                    indeg[j] -= int(std::count(q.needPrinciples.begin(), q.needPrinciples.end(), i)
                                    + std::count(q.overriddenBy.begin(), q.overriddenBy.end(), i));
                }
                break;  // restart: keeps the order of definition among the ready ones
            }
    }
    if (int(s.order.size()) < n)
    {
        std::string ids;
        for (int i = 0; i < n; ++i)
            if (!done[i])
                ids += " " + s.principles[i]->id;
        info("cycle of requires/overrides/groups, these principles are excluded:" + ids);
    }

    // In the search only the principles count; the 'holds' are evaluated in the trace
    s.evaluated = !s.order.empty();
    s.hasHolds  = false;
    for (const auto& c : s.concepts)
        s.hasHolds |= bool(c.holds);
}

// Parameter values of a school that differ from the base (the last value declared for each
// parameter and index): described, never applied
int declared_params(const School& s) {
    std::map<std::pair<std::string, int>, std::pair<int, int>> last;
    for (const auto& ps : s.paramSets)
        last[{ps.name, ps.index}] = {ps.mg, ps.eg};
    int n = 0;
    for (const auto& [key, v] : last)
        for (const auto& p : Params)
            if (p.name == key.first)
            {
                const int i = key.second;
                n += p.kind == ParamKind::Score
                     ? (v.first != p.base[2 * i] || v.second != p.base[2 * i + 1])
                     : v.first != p.base[i];
                break;
            }
    return n;
}

void install(School* s) {
    // Concept weights of the terms of the detailed part: always those of the base. The weights
    // of a school are its emphasis, shown in its view and in the export, never applied to the
    // evaluation (the engine plays according to the avatar)
    for (int i = 0; i < W_NB; ++i)
        ConceptWeights[i][0] = ConceptWeights[i][1] = 100;
    for (auto& p : s->principles)
    {
        // the weight of the School concept is applied to the whole term (SCHOOL_INDEX), the
        // weights of the other concepts of its path (e.g. Pieces > Rooks) to the principle
        int w[2];
        path_weight(*s, p->conceptId, w, "School");
        p->wmg = w[0];
        p->weg = w[1];
    }
    NetWeightsActive = false;  // the weights of the network outputs stay those of the base
    s->isBase = s->principles.empty() && s->paramSets.empty() && s->chain.empty();
    Active.store(s, std::memory_order_release);
}

const char* side_name(Color c) { return c == WHITE ? "White" : "Black"; }

std::string replace_all(std::string s, const std::string& a, const std::string& b) {
    for (size_t k = 0; (k = s.find(a, k)) != std::string::npos; k += b.size())
        s.replace(k, a.size(), b);
    return s;
}

std::string squares(Bitboard b) {
    std::string r;
    while (b)
        r += (r.empty() ? "" : ", ") + UCIEngine::square(pop_lsb(b));
    return r;
}

}  // namespace

// ================================================================================================
// Parameter
// ================================================================================================
int Parameter::index_of(const std::string& label) const {
    for (size_t i = 0; i < labels.size(); ++i)
        if (labels[i] == label)
            return int(i);
    char* end = nullptr;
    long  v   = std::strtol(label.c_str(), &end, 10);
    return (end && !*end && !label.empty() && v >= 0 && v < size) ? int(v) : -1;
}

void Parameter::get(int i, int& mg, int& eg) const {
    if (kind == ParamKind::Score)
    {
        mg = static_cast<int*>(data)[2 * i];  // Score: pairs of ints (mg, eg)
        eg = static_cast<int*>(data)[2 * i + 1];
    }
    else
    {
        mg = static_cast<int*>(data)[i];
        eg = 0;
    }
}

void Parameter::set(int i, int mg, int eg) const {
    if (kind == ParamKind::Score)
    {
        static_cast<int*>(data)[2 * i]     = mg;
        static_cast<int*>(data)[2 * i + 1] = eg;
    }
    else
        static_cast<int*>(data)[i] = mg;
}

void Parameter::reset() const {
    for (int i = 0; i < size; ++i)
        kind == ParamKind::Score ? set(i, base[2 * i], base[2 * i + 1]) : set(i, base[i], 0);
}

bool Parameter::changed() const {
    for (int i = 0; i < size; ++i)
    {
        int mg, eg;
        get(i, mg, eg);
        if (kind == ParamKind::Score ? (mg != base[2 * i] || eg != base[2 * i + 1]) : mg != base[i])
            return true;
    }
    return false;
}

void add_parameter(Parameter p) {
    p.base.clear();
    for (int i = 0; i < p.size; ++i)
    {
        int mg, eg;
        p.get(i, mg, eg);
        p.base.push_back(mg);
        if (p.kind == ParamKind::Score)
            p.base.push_back(eg);
    }
    Params.push_back(std::move(p));
}

const std::vector<Parameter>& parameters() { return Params; }

const Parameter* parameter(const std::string& name) {
    for (const auto& p : Params)
        if (p.name == name)
            return &p;
    return nullptr;
}

// ================================================================================================
// School
// ================================================================================================
const Concept* School::find_concept(const std::string& id) const {
    for (const auto& c : concepts)
        if (c.id == id)
            return &c;
    return nullptr;
}
Concept* School::find_concept(const std::string& id) {
    for (auto& c : concepts)
        if (c.id == id)
            return &c;
    return nullptr;
}

int School::concept_index(const std::string& id) const {
    for (size_t i = 0; i < concepts.size(); ++i)
        if (concepts[i].id == id)
            return int(i);
    return -1;
}

int School::fact_index(const std::string& id) const {
    for (size_t i = 0; i < facts.size(); ++i)
        if (facts[i].id == id)
            return int(i);
    return -1;
}

int School::principle_index(const std::string& id) const {
    for (size_t i = 0; i < principles.size(); ++i)
        if (principles[i]->id == id)
            return int(i);
    return -1;
}

bool School::descends(int k, int ancestor) const {
    for (; k >= 0; k = concept_index(concepts[k].parent))
        if (k == ancestor)
            return true;
    return false;
}

const char* relation_name(RelationKind k) {
    static const char* names[] = {"is_a", "part_of", "requires", "favours", "opposes", "relation"};
    return names[int(k)];
}

void init() {
    if (Params.empty())
        Eval::register_parameters();
    build_base_concepts(BaseSchool);
    finalize(BaseSchool);
    install(&BaseSchool);
}

const School& active() { return *Active.load(std::memory_order_acquire); }

bool has_principles() { return Active.load(std::memory_order_relaxed)->evaluated; }

void load_school(const std::string& spec) {
    for (const auto& p : Params)
        p.reset();
    if (is_base_spec(spec))
    {
        install(&BaseSchool);
        info("base ontology active");
        return;
    }
    auto s = std::make_unique<School>();
    build_base_concepts(*s);
    s->name = "";
    Loader ld{*s, {}, true};
    const bool loaded = ld.load(trim(spec), "", 0);
    CompilingFacts    = nullptr;
    if (!loaded)
    {
        for (const auto& p : Params)
            p.reset();
        install(&BaseSchool);
        info("school not loaded, base ontology active");
        return;
    }
    if (s->name.empty())
        s->name = s->chain.back();
    finalize(*s);
    install(s.get());
    info("'" + s->name + "' loaded (" + std::to_string(s->principles.size()) + " principles, "
         + std::to_string(s->paramSets.size()) + " parameter values, "
         + std::to_string(s->chain.size()) + " file(s))");
    // The school is the base ontology plus its additions and specialisations: say so
    int added = 0, addedRel = 0, weights = 0, voices = 0, params = 0;
    for (const auto& c : s->concepts)
    {
        const Concept* b = BaseSchool.find_concept(c.id);
        added += !b;
        weights += b && (c.weight[0] != b->weight[0] || c.weight[1] != b->weight[1]);
        voices += b && c.say != b->say;
    }
    for (const auto& r : s->relations)
        addedRel += !r.builtin;
    params = declared_params(*s);
    info("extends the base ontology: all its " + std::to_string(BaseSchool.concepts.size())
         + " concepts, " + std::to_string(BaseSchool.relations.size()) + " relations and "
         + std::to_string(Params.size()) + " parameters kept; added " + std::to_string(added)
         + " concepts, " + std::to_string(addedRel) + " relations, "
         + std::to_string(s->principles.size()) + " principles; specialised "
         + std::to_string(weights) + " weights, " + std::to_string(params) + " parameters, "
         + std::to_string(voices) + " verbal forms");
    info("the school speaks only in the trace: the evaluation, and so the play, is that of the "
         "engine and its avatar");
    Schools.push_back(std::move(s));
}

void evaluate_principles(const EvalContext& ctx, MgEg out[COLOR_NB], bool log) {
    const School&                    s = active();
    FeatureCache                     fc(ctx, &s.facts);
    thread_local std::vector<int8_t> holds;  // per concept: -1 not computed yet
    thread_local std::vector<int8_t> fired;  // per principle: applied
    for (Color c : {WHITE, BLACK})
    {
        holds.assign(s.concepts.size(), -1);
        fired.assign(s.principles.size(), 0);
        auto concept_holds = [&](int k) {
            if (holds[k] < 0)
                holds[k] = s.concepts[k].holds ? eval(*s.concepts[k].holds, fc, c) != 0 : 1;
            return holds[k] != 0;
        };
        int mg = 0, eg = 0;
        for (int i : s.order)
        {
            const Principle& p = *s.principles[i];
            if (p.when && !eval(*p.when, fc, c))
                continue;  // not relevant here: not even recorded
            Firing::Status     st = Firing::Applied;
            const std::string* by = nullptr;
            for (int k : p.needConcepts)
                if (!concept_holds(k))
                {
                    st = Firing::Blocked, by = &s.concepts[k].id;
                    break;
                }
            if (st == Firing::Applied)
                for (int q : p.needPrinciples)
                    if (!fired[q])
                    {
                        st = Firing::Blocked, by = &s.principles[q]->id;
                        break;
                    }
            if (st == Firing::Applied && p.except && eval(*p.except, fc, c))
                st = Firing::Excepted;
            if (st == Firing::Applied)
                for (int o : p.overriddenBy)
                    if (fired[o])
                    {
                        st = Firing::Overridden, by = &s.principles[o]->id;
                        break;
                    }
            int k = 0, pmg = 0, peg = 0;
            if (st == Firing::Applied)
            {
                k = p.scale ? eval(*p.scale, fc, c) : 1;
                if (!k)
                    continue;
                fired[i] = 1;
                pmg      = p.mg * k * p.wmg / 100;
                peg      = p.eg * k * p.weg / 100;
                mg += pmg;
                eg += peg;
            }
            if (log)
            {
                Bitboard w = 0;
                if (p.whereFeature >= 0)
                    features()[p.whereFeature].fn(ctx, resolve(p.whereSide, c), &w);
                if (p.whereColour == Colour::Light)
                    w &= ~DarkSquares;
                else if (p.whereColour == Colour::Dark)
                    w &= DarkSquares;
                traceLog.firings.push_back({&p, c, st, pmg, peg, k, w, by ? *by : std::string()});
            }
        }
        out[c] = {mg, eg};
        if (log)
        {
            traceLog.holds[c].resize(s.concepts.size());
            for (size_t k = 0; k < s.concepts.size(); ++k)
                traceLog.holds[c][k] = s.concepts[k].holds ? int8_t(concept_holds(int(k))) : -1;
        }
    }
}

int school_value(const Position& pos, bool log) {
    if (!has_principles() && !(log && active().hasHolds))
        return 0;
    const EvalContext ctx(pos);
    MgEg              sc[COLOR_NB];
    evaluate_principles(ctx, sc, log);
    const MgEg net = pos.side_to_move() == WHITE ? sc[WHITE] - sc[BLACK] : sc[BLACK] - sc[WHITE];
    const int  w   = interpolate({ConceptWeights[W_SCHOOL][0], ConceptWeights[W_SCHOOL][1]},
                                 ctx.phase);
    return interpolate(net, ctx.phase) * w / 100;
}

// ================================================================================================
// Export in .ont syntax
// ================================================================================================
void dump(std::ostream& os) {
    const School& s = active();
    os << "# ShashChess chess school ontology (.ont)\n"
       << "# " << (s.isBase ? "BASE ontology: the generic part of the evaluation (network weights, blend, concepts)."
                            : "Active school, with all the concepts it inherits.")
       << "\n# Format: doc/ChessSchoolOntology.md\n\n"
       << "school " << quote(s.isBase ? "Base" : s.name) << "\n";
    if (!s.author.empty())
        os << "author " << quote(s.author) << "\n";
    if (!s.description.empty())
        os << "description " << quote(s.description) << "\n";
    for (size_t i = 0; i < s.chain.size(); ++i)
        os << "# layer " << i + 1 << ": " << s.chain[i] << "\n";
    os << "verbal_threshold " << s.verbalThreshold << "\n\n";

    if (!s.facts.empty())
        os << "# ---- Derived facts (defined by the schools: words usable like the features;\n"
              "#      listed first because concepts may use them) ----\n";
    for (const auto& f : s.facts)
    {
        os << "fact " << f.id << "\n";
        if (f.name != f.id)
            os << "  name " << quote(f.name) << "\n";
        os << "  concept " << f.conceptId << "\n  type " << type_name(f.type) << "\n";
        if (f.ranged)
            os << "  range " << f.lo << " " << f.hi << "\n";
        if (!f.doc.empty())
            os << "  doc " << quote(f.doc) << "\n";
        os << "  value " << f.bodyText << "\nend\n\n";
    }

    // Concepts in tree order, each with its relations, parameters and indicators
    std::function<void(const std::string&, int)> walk = [&](const std::string& id, int depth) {
        const Concept* c = s.find_concept(id);
        os << "# " << std::string(depth * 2, ' ') << (depth ? "+- " : "") << c->id << "\n";
        std::string ind;
        for (const auto& f : features())
            if (c->id == f.conceptId)
                ind += std::string(ind.empty() ? "" : ", ") + f.name;
        if (!ind.empty())
            os << "# indicators: " << ind << "\n";
        os << "concept " << c->id;
        if (!c->parent.empty())
            os << " parent " << c->parent;
        os << "\n  name " << quote(c->name) << "\n";
        if (!c->doc.empty())
            os << "  doc " << quote(c->doc) << "\n";
        if (!c->say.empty())
            os << "  say " << quote(c->say) << "\n";
        os << "  weight " << c->weight[0] << " " << c->weight[1] << "\n";
        for (const auto& h : c->holdsText)
            os << "  holds " << h << "\n";
        for (const auto& r : s.relations)
            if (r.from == c->id)
            {
                os << "  " << (r.kind == RelationKind::Other ? "relation " + r.name : r.name) << " "
                   << r.to;
                if (!r.say.empty())
                    os << " " << quote(r.say);
                os << "\n";
            }
        os << "end\n";
        for (const auto& pn : c->params)
        {
            const Parameter* p = parameter(pn);
            if (!p->doc.empty())
                os << "# " << p->name << ": " << p->doc
                   << (p->kind == ParamKind::Score ? " (mg eg)" : "") << "\n";
            for (int i = 0; i < p->size; ++i)
            {
                int mg, eg;
                p->get(i, mg, eg);
                for (auto it = s.paramSets.rbegin(); it != s.paramSets.rend(); ++it)
                    if (it->name == p->name && it->index == i)
                    {
                        mg = it->mg, eg = it->eg;  // the value declared by the school
                        break;
                    }
                os << "param " << p->name;
                if (p->size > 1)
                    os << "[" << (i < int(p->labels.size()) ? p->labels[i] : std::to_string(i)) << "]";
                os << " = " << mg;
                if (p->kind == ParamKind::Score)
                    os << " " << eg;
                bool changed = p->kind == ParamKind::Score
                               ? (mg != p->base[2 * i] || eg != p->base[2 * i + 1])
                               : mg != p->base[i];
                if (changed)
                    os << "   # base " << p->base[p->kind == ParamKind::Score ? 2 * i : i]
                       << (p->kind == ParamKind::Score ? " " + std::to_string(p->base[2 * i + 1]) : "");
                os << "\n";
            }
        }
        os << "\n";
        for (const auto& k : s.concepts)
            if (k.parent == id)
                walk(k.id, depth + 1);
    };
    walk("Evaluation", 0);

    os << "# ---- Principles (in evaluation order) ----\n";
    if (s.principles.empty())
        os << "# (the base ontology has no principles: they are added by the schools)\n";
    for (int i : s.order)
    {
        const Principle& p = *s.principles[i];
        std::string      about;
        for (int k : p.about)
            about += std::string(about.empty() ? "" : ", ") + s.concepts[k].id;
        if (!about.empty())
            os << "# about: " << about << "\n";
        os << "principle " << p.id << "\n  name " << quote(p.name) << "\n  concept " << p.conceptId
           << "\n";
        if (!p.whenText.empty())
            os << "  when " << p.whenText << "\n";
        for (const auto& e : p.exceptText)
            os << "  except " << e << "\n";
        for (const auto& r : p.requires_)
            os << "  requires " << r << "\n";
        for (const auto& o : p.overrides)
            os << "  overrides " << o << "\n";
        if (!p.group.empty())
            os << "  group " << p.group << "\n";
        if (p.priority)
            os << "  priority " << p.priority << "\n";
        if (!p.scaleText.empty())
            os << "  scale " << p.scaleText << "\n";
        if (!p.whereText.empty())
            os << "  where " << p.whereText << "\n";
        os << "  score " << p.mg << " " << p.eg << "\n";
        if (!p.say.empty())
            os << "  say " << quote(p.say) << "\n";
        if (!p.source.empty())
            os << "  source " << quote(p.source) << "\n";
        os << "end\n\n";
    }

    os << "# ---- Feature vocabulary (words usable in 'holds', 'when', 'except', 'scale', 'where') ----\n"
       << "# side argument: us (default), them, white, black. Operators: + - * / % < <= > >= ==\n"
       << "# != and or not, min(a,b) max(a,b) abs(a) clamp(x,lo,hi) if(c,a,b)\n"
       << "# colour argument, after the side, for the counts of squares (marked *): light, dark,\n"
       << "# all, as in holes(them, light). New words: 'fact' blocks (doc/ChessSchoolOntology.md)\n"
       << "#   name                           type [range]          concept        meaning\n";
    for (const auto& f : features())
    {
        std::string range = std::string(type_name(f.type)) + " [" + std::to_string(f.lo) + ".."
                          + std::to_string(f.hi) + "]";
        os << "#   " << std::left << std::setw(31)
           << (std::string(f.name) + (f.sided ? "(side)" : "") + (f.colourable ? " *" : ""))
           << std::setw(22) << range
           << std::setw(15) << f.conceptId << f.doc << "\n";
    }
}

// ================================================================================================
// Verbal form (trace)
// ================================================================================================
namespace {

// State of a concept for a side in the traced position: 1 realised, 0 not, -1 unknown.
// With 'holds' it is its condition; otherwise the term of the evaluation, if it favours the side.
int concept_state(const School& s, int k, Color c, const TraceValues& tv) {
    const Concept& cn = s.concepts[k];
    if (k < int(traceLog.holds[c].size()) && traceLog.holds[c][k] >= 0)
        return traceLog.holds[c][k];
    if (cn.term < 0 || !tv.valid[cn.term])
        return -1;
    const int v = tv.cp[cn.term];
    if (std::abs(v) < s.verbalThreshold)
        return 0;
    return (v > 0) == (c == WHITE);
}

std::string fill_side(std::string t, Color c) {
    t = replace_all(t, "{Side}", side_name(c));
    t = replace_all(t, "{side}", side_name(c));
    t = replace_all(t, "{Them}", side_name(~c));
    return replace_all(t, "{them}", side_name(~c));
}

}  // namespace

std::string verbalize(const Position& pos, const TraceValues& tv) {
    const School& s = active();
    if (s.isBase)
        return "";
    std::stringstream ss;
    auto cp = [&](int mg, int eg) {
        return UCIEngine::to_cp(interpolate({mg, eg}, game_phase(pos)), pos);
    };
    const Color us = pos.side_to_move();

    ss << "================================================================\n"
       << ">>> THE SCHOOL'S VIEW: " << s.name << " <<<\n";
    if (!s.author.empty())
        ss << "Formalised by " << s.author << ".\n";
    if (!s.description.empty())
        ss << s.description << "\n";
    ss << "Static analysis (depth 0) of the position as this school sees it.\n\n";

    // Emphasis
    std::vector<std::string> emph;
    for (const auto& c : s.concepts)
        if (c.builtin && (c.weight[0] != 100 || c.weight[1] != 100))
            emph.push_back(c.name + " " + std::to_string(c.weight[0]) + "%/"
                           + std::to_string(c.weight[1]) + "%");
    if (!emph.empty())
    {
        ss << "EMPHASIS (weight the school gives to the concepts, middlegame/endgame; it does not "
              "change the evaluation):\n  ";
        for (size_t i = 0; i < emph.size(); ++i)
            ss << (i ? ", " : "") << emph[i];
        ss << ".\n\n";
    }

    // Reading of the concepts of the evaluation in the words of the school
    struct Line {
        int         cp;
        std::string text;
    };
    std::vector<Line> reading;
    for (const auto& c : s.concepts)
    {
        if (c.term < 0 || c.say.empty() || c.term == T_SCHOOL || !tv.valid[c.term])
            continue;
        const int v = tv.cp[c.term];
        if (std::abs(v) < s.verbalThreshold)
            continue;
        const Color lead = v > 0 ? WHITE : BLACK;
        std::string t    = c.say;
        t = replace_all(t, "{Leader}", side_name(lead));
        t = replace_all(t, "{Trailer}", side_name(~lead));
        t = replace_all(t, "{leader}", side_name(lead));
        t = replace_all(t, "{trailer}", side_name(~lead));
        t = replace_all(t, "{value}", std::to_string(std::abs(v)));
        t = replace_all(t, "{name}", c.name);
        reading.push_back({std::abs(v), t});
    }
    // Concepts of the school that are realised (with 'holds' and a verbal form)
    for (size_t k = 0; k < s.concepts.size(); ++k)
    {
        const Concept& c = s.concepts[k];
        if (!c.holds || c.say.empty() || c.term >= 0)
            continue;
        for (Color side : {WHITE, BLACK})
            if (concept_state(s, int(k), side, tv) == 1)
            {
                std::string t = fill_side(c.say, side);
                t = replace_all(t, "{Leader}", side_name(side));
                t = replace_all(t, "{Trailer}", side_name(~side));
                t = replace_all(t, "{name}", c.name);
                t = replace_all(t, " ({value} cp)", "");
                reading.push_back({0, t});
            }
    }
    std::stable_sort(reading.begin(), reading.end(),
                     [](const Line& a, const Line& b) { return a.cp > b.cp; });
    ss << "HOW THE SCHOOL READS THE POSITION:\n";
    if (reading.empty())
        ss << "  No factor stands out: the position is balanced in every respect.\n";
    for (const auto& l : reading)
        ss << "  - " << l.text << "\n";
    ss << "\n";

    // Principles that apply
    std::vector<const Firing*> applied, other;
    for (const auto& f : traceLog.firings)
        (f.status == Firing::Applied ? applied : other).push_back(&f);
    std::stable_sort(applied.begin(), applied.end(), [&](const Firing* a, const Firing* b) {
        return std::abs(cp(a->mg, a->eg)) > std::abs(cp(b->mg, b->eg));
    });
    ss << "PRINCIPLES OF THE SCHOOL THAT APPLY:\n";
    if (applied.empty())
        ss << "  None of the " << s.principles.size() << " principles applies here.\n";
    int total[COLOR_NB] = {0, 0};
    for (const Firing* f : applied)
    {
        const int   v = cp(f->mg, f->eg);
        std::string t = fill_side(f->p->say.empty() ? f->p->name : f->p->say, f->c);
        t = replace_all(t, "{value}", std::to_string(v));
        t = replace_all(t, "{scale}", std::to_string(f->scale));
        t = replace_all(t, "{where}", f->where ? squares(f->where) : std::string("-"));
        t = replace_all(t, "{name}", f->p->name);
        total[f->c] += v;
        ss << "  - " << (f->c == us ? "You" : side_name(f->c)) << " " << std::showpos << v
           << std::noshowpos << " cp  [" << f->p->id << "] " << t << "\n";
        if (!f->p->source.empty())
            ss << "      (" << f->p->source << ")\n";
    }

    // Principles that are relevant but do not apply: the reasoning of the school
    if (!other.empty())
    {
        ss << "\nEXCEPTIONS, PRIORITIES AND REQUIREMENTS:\n";
        for (const Firing* f : other)
        {
            auto name = [&](const std::string& id) {
                const Concept* c = s.find_concept(id);
                if (c)
                    return c->name;
                int q = s.principle_index(id);
                return q >= 0 ? "[" + id + "] " + s.principles[q]->name : id;
            };
            ss << "  - [" << f->p->id << "] " << f->p->name << ", for " << side_name(f->c) << ": ";
            if (f->status == Firing::Excepted)
                ss << "does not apply, its exception holds (" << f->p->exceptText[0] << ").\n";
            else if (f->status == Firing::Overridden)
                ss << "gives way to " << name(f->by) << ".\n";
            else
                ss << "would apply, but it requires " << name(f->by) << ".\n";
        }
    }

    // Connections between the concepts (relations of the ontology)
    std::vector<std::string> links;
    for (const auto& r : s.relations)
    {
        int a = s.concept_index(r.from), b = s.concept_index(r.to);
        const std::string A = s.concepts[a].name, B = s.concepts[b].name;
        for (Color c : {WHITE, BLACK})
        {
            int sa = concept_state(s, a, c, tv);
            if (sa != 1)
                continue;
            std::string t;
            if (r.kind == RelationKind::Favours && concept_state(s, b, c, tv) == 1)
                t = r.say.empty() ? "For {Side}, " + A + " supports " + B + "." : r.say;
            else if (r.kind == RelationKind::Opposes && concept_state(s, b, ~c, tv) == 1)
                t = r.say.empty() ? "{Side}'s " + A + " is set against {Them}'s " + B + "." : r.say;
            else if (r.kind == RelationKind::Requires && concept_state(s, b, c, tv) == 0)
                t = r.say.empty() ? "{Side} has " + A + " but not yet " + B + ", which it needs."
                                  : r.say;
            else if ((r.kind == RelationKind::Other || r.kind == RelationKind::PartOf)
                     && !r.say.empty() && concept_state(s, b, c, tv) == 1)
                t = r.say;
            if (!t.empty())
                links.push_back(replace_all(replace_all(fill_side(t, c), "{A}", A), "{B}", B)
                                + "  (" + r.from + " " + r.name + " " + r.to + ")");
        }
    }
    if (!links.empty())
    {
        ss << "\nCONNECTIONS BETWEEN THE CONCEPTS:\n";
        for (const auto& l : links)
            ss << "  - " << l << "\n";
    }

    const int net = total[us] - total[~us];
    ss << "\nIN THE SCHOOL'S WORDS: "
       << (applied.empty()      ? "its principles are silent here: the base evaluation decides."
           : std::abs(net) < 10 ? "its principles balance each other out."
           : net > 0            ? std::string("its principles favour you (") + side_name(us) + "), "
                                    + std::to_string(net) + " cp."
                                : std::string("its principles favour ") + side_name(~us) + ", "
                                    + std::to_string(-net) + " cp.")
       << "\n================================================================\n";
    return ss.str();
}

std::string technical(const Position& pos) {
    const int phase = game_phase(pos);
    const School&     s = active();
    std::stringstream ss;
    ss << "================================================================\n"
       << "=== CHESS SCHOOL: " << (s.isBase ? std::string("Base (no principles)") : s.name)
       << " ===\n";
    if (s.isBase)
        return ss.str() + "  The base ontology is active: the evaluation is the original one.\n";
    for (size_t i = 0; i < s.chain.size(); ++i)
        ss << "  layer " << i + 1 << ": " << s.chain[i] << "\n";
    int changed = declared_params(s), holding = 0;
    for (const auto& c : s.concepts)
        holding += bool(c.holds);
    ss << "  concepts: " << s.concepts.size() << " (" << holding << " with 'holds'), relations: "
       << s.relations.size() << ", principles: " << s.principles.size() << " ("
       << s.order.size() << " in evaluation order), parameters specialised by the school (not applied): "
       << changed << "\n";
    std::string held[COLOR_NB];
    for (Color c : {WHITE, BLACK})
        for (size_t k = 0; k < traceLog.holds[c].size(); ++k)
            if (traceLog.holds[c][k] >= 0)
                held[c] += " " + s.concepts[k].id + (traceLog.holds[c][k] ? "=yes" : "=no");
    if (!held[WHITE].empty())
        ss << "  concepts realised, White:" << held[WHITE] << "\n"
           << "  concepts realised, Black:" << held[BLACK] << "\n";
    ss << "   +-----------+----------------------+-------+------------+-------------+-------+-------+\n"
       << "   | Principle | Concept              | Side  | Outcome    |  MG    EG   | Total | Scale |\n"
       << "   +-----------+----------------------+-------+------------+-------------+-------+-------+\n";
    static const char* outcome[] = {"applied", "exception", "overridden", "blocked"};
    for (const auto& f : traceLog.firings)
    {
        ss << "   | " << std::left << std::setw(9) << f.p->id.substr(0, 9) << " | " << std::setw(20)
           << f.p->conceptId.substr(0, 20) << " | " << std::setw(5) << side_name(f.c) << " | "
           << std::setw(10) << outcome[f.status] << std::right << " | " << std::setw(5)
           << UCIEngine::to_cp(f.mg, pos) << " " << std::setw(5) << UCIEngine::to_cp(f.eg, pos)
           << " | " << std::setw(5)
           << UCIEngine::to_cp(interpolate({f.mg, f.eg}, phase), pos)
           << " | " << std::setw(5) << f.scale << " |";
        if (!f.by.empty())
            ss << " by " << f.by;
        if (f.where)
            ss << " " << squares(f.where);
        ss << "\n";
    }
    ss << "   +-----------+----------------------+-------+------------+-------------+-------+-------+\n";
    return ss.str();
}

}  // namespace Ontology

}  // namespace ShashChess
