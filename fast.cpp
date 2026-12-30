#include "fast.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <new>

namespace sm {

namespace {

std::uint32_t const common_states = 0xffff;

void
need(bool condition)
{
    if (!condition)
        throw fast_failure();
}

// FORMULAS

// a step of a formula - The steps for its operands follow it, in order.
struct step
{
    op o;
    std::uint8_t operand_count;
    part get;
    // Is this the value that a `when` follows, as its operation sees it?
    bool is_working;
    // the number of steps in this operand, including this one
    std::uint32_t size;
    union
    {
        double number;
        color const* constant;
        symbol_base const* sym;
        std::uint32_t bit;
        std::uint32_t index;
    };
};
static_assert(sizeof(step) == 16);

step
make_step(op o)
{
    step s;
    std::memset(&s, 0, sizeof s);
    s.o = o;
    s.size = 1;
    return s;
}

step const*
first_operand(step const* s)
{
    return s + 1;
}
step const*
next_operand(step const* s)
{
    return s + s->size;
}

} // namespace

// a formula as steps, along with what's known about it ahead of time - (In the
// C ABI, the steps would be static, and a declaration would hold the rest.)
struct program
{
    // the symbol that this was prepared as the definition of
    symbol_base const* sym = nullptr;
    std::vector<step> steps;
    kind k = kind::number;
    // Can a call to this be recognized by the values of its arguments?
    bool is_keyed = true;
    bool mentions_previous = false;
    // Is there something wrong with this?
    bool is_bad = false;
    program const* next = nullptr;
};

namespace {

bool
is_scalar(kind k)
{
    return k == kind::number || k == kind::color;
}

// the operand that a `when` follows, while its operation is being prepared
struct working_node
{
    node const* n;
    kind k;
};

// Append the steps for `n` to `p`, and return what kind of value it gives. If
// `w` isn't null, the first operand of `n` is the working value. `is_moved`
// says if this is evaluated somewhere else than the formula that it's in.
kind
append_steps(program& p, node const* n, working_node const* w, bool is_moved)
{
    need(!n->partial);
    std::size_t const at = p.steps.size();
    p.steps.push_back(make_step(n->o));
    p.steps[at].get = n->get;
    p.steps[at].operand_count = std::uint8_t(n->args.size());
    auto operand = [&](std::size_t i) {
        need(i < n->args.size());
        if (i == 0 && w)
        {
            p.steps.push_back(make_step(op::number));
            p.steps.back().is_working = true;
            return w->k;
        }
        return append_steps(p, n->args[i], nullptr, is_moved);
    };
    kind k = kind::number;
    switch (n->o)
    {
        case op::number:
            p.steps[at].number = n->v.n;
            break;
        case op::color:
            p.steps[at].constant = &n->v.c;
            k = kind::color;
            break;
        case op::state:
            p.steps[at].bit = std::uint32_t(n->v.n);
            break;
        case op::ref:
            p.steps[at].sym = n->sym;
            k = n->sym->k;
            need(!n->sym->is_recipe && k != kind::style);
            break;
        case op::param:
            need(p.sym && n->index < p.sym->arity);
            p.steps[at].index = std::uint32_t(n->index);
            k = p.sym->params[std::size_t(n->index)];
            if (is_moved)
                p.is_keyed = false;
            break;
        case op::call:
            p.steps[at].sym = n->sym;
            k = n->sym->k;
            need(
                n->sym->is_recipe && int(n->args.size()) == n->sym->arity
                && n->sym->arity <= 4);
            for (std::size_t i = 0; i < n->args.size(); ++i)
                need(operand(i) == n->sym->params[i]);
            break;
        case op::previous:
            need(p.sym != nullptr);
            k = p.sym->k;
            p.mentions_previous = true;
            break;
        case op::outer:
        case op::base:
        case op::theme:
        case op::in_dark:
        case op::in_light:
            k = append_steps(p, n->args[0], nullptr, true);
            break;
        case op::get:
            need(operand(0) == kind::paint);
            k = n->get == part::border_width || n->get == part::angle
                     || n->get == part::gradient
                  ? kind::number
                  : kind::color;
            break;
        case op::if_: {
            // `a | when(c, f(x))` is stored with `a` in both branches. The
            // steps only have it once, after the condition.
            node const* const a = n->args[2];
            node const* const b = n->args[1];
            need(operand(0) == kind::number);
            working_node const v{a, append_steps(p, a, nullptr, is_moved)};
            k = append_steps(
                p,
                b,
                b->piped && !b->args.empty() && b->args[0] == a ? &v : nullptr,
                is_moved);
            need(k == v.k);
            break;
        }
        case op::paint:
            for (std::size_t i = 0; i < n->args.size(); ++i)
                need(operand(i) == kind::color);
            k = kind::paint;
            break;
        case op::with_border:
        case op::with_text:
            need(operand(0) == kind::paint);
            need(operand(1) == kind::color);
            k = kind::paint;
            break;
        case op::with_border_width:
            need(operand(0) == kind::paint);
            need(operand(1) == kind::number);
            k = kind::paint;
            break;
        case op::with_gradient:
            need(operand(0) == kind::paint);
            need(operand(1) == kind::color);
            need(operand(2) == kind::number);
            k = kind::paint;
            break;
        case op::when:
        case op::count:
            throw fast_failure();
        default: {
            // which operands are colors (as bits)
            unsigned colors = 0;
            switch (n->o)
            {
                case op::mix:
                case op::tint:
                case op::contrast:
                case op::away:
                case op::separate:
                    colors = 3;
                    k = kind::color;
                    break;
                case op::shift:
                    colors = 7;
                    k = kind::color;
                    break;
                case op::chroma:
                case op::hue:
                case op::lightness:
                    colors = 1;
                    break;
                case op::on:
                case op::lighten:
                case op::darken:
                case op::set_lightness:
                case op::alpha:
                case op::scale_chroma:
                    colors = 1;
                    k = kind::color;
                    break;
                case op::oklch:
                    k = kind::color;
                    break;
                default:
                    break;
            }
            for (std::size_t i = 0; i < n->args.size(); ++i)
            {
                need(
                    operand(i)
                    == ((colors >> i) & 1 ? kind::color : kind::number));
            }
            break;
        }
    }
    p.steps[at].size = std::uint32_t(p.steps.size() - at);
    return k;
}

// Return the steps for `n`, as a definition of `sym` (or as an expression on
// its own, if that's null).
program const&
program_for(node const* n, symbol_base const* sym)
{
    for (program const* p = n->fast; p; p = p->next)
    {
        if (p->sym == sym)
        {
            need(!p->is_bad);
            return *p;
        }
    }
    // (Nodes last forever, apart from constants, which never get here.)
    auto* const p = new program;
    p->sym = sym;
    p->next = n->fast;
    p->is_bad = true;
    n->fast = p;
    p->k = append_steps(*p, n, nullptr, false);
    need(!sym || p->k == sym->k);
    if (sym)
    {
        for (kind k : sym->params)
            p->is_keyed = p->is_keyed && is_scalar(k);
    }
    p->is_bad = false;
    return *p;
}

// RESULTS

// `box` is the value of a formula that isn't a paint. A number is in the
// color's lightness.
using box = color;

box
boxed(double x)
{
    return {x, 0, 0, 1};
}

// the parts of a paint that can be asked for separately
enum : std::uint8_t
{
    // both ends of the fill, the angle between them and whether they differ
    want_fill = 1,
    want_text = 2,
    want_border = 4,
    want_border_width = 8,
    want_all = 15,
};

struct paint_box
{
    color start, end, text, border;
    double border_width, angle;
    bool is_gradient;
};

color
fill_of(paint_box const& p)
{
    return p.is_gradient ? mix(p.start, p.end, 0.5) : p.start;
}

// a result that's kept - The arguments follow it, and then the value.
struct entry
{
    entry* next;
    symbol_base const* sym;
    scope const* home;
    symbol_mask deps;
    std::uint32_t hash;
    std::uint32_t states_read;
    std::uint32_t state_values;
    // the parts that this has, if it's a paint
    std::uint8_t parts;
    std::uint8_t arg_count;

    box*
    args()
    {
        return reinterpret_cast<box*>(this + 1);
    }
    void*
    result()
    {
        return args() + arg_count;
    }
};

// a look that's been resolved, and the next one for the same field and scope
struct kept_look
{
    look l;
    kept_look* next = nullptr;
};

} // namespace

// what's been found for a symbol in a scope
struct fast_slot
{
    // the last result for it that was valid there, wherever it's kept (if it's
    // a color or a number)
    entry* last;
    // its looks
    kept_look* looks;
};

// what's kept for a theme
struct fast_store
{
    // the blocks of the arena, and what's left of the last one
    std::vector<std::unique_ptr<std::byte[]>> blocks;
    std::byte* at = nullptr;
    std::size_t left = 0;

    // the first entry in each bucket - The size is a power of two.
    std::vector<entry*> buckets;
    std::uint32_t entry_count = 0;

    void*
    allocate(std::size_t size)
    {
        size = (size + 15) & ~std::size_t(15);
        if (size > left)
        {
            std::size_t const block = std::max<std::size_t>(size, 16 * 1024);
            blocks.emplace_back(new std::byte[block]);
            at = blocks.back().get();
            left = block;
        }
        void* const p = at;
        at += size;
        left -= size;
        return p;
    }

    void
    add(entry* e)
    {
        if (entry_count >= buckets.size())
        {
            std::vector<entry*> const old = std::move(buckets);
            buckets.assign(old.empty() ? 256 : old.size() * 2, nullptr);
            for (entry* i : old)
            {
                while (i)
                {
                    entry* const next = i->next;
                    link(i);
                    i = next;
                }
            }
        }
        link(e);
        ++entry_count;
    }

 private:
    void
    link(entry* e)
    {
        entry*& b = buckets[e->hash & (buckets.size() - 1)];
        e->next = b;
        b = e;
    }
};

std::size_t
count_results_in(scope const* s)
{
    return s->result_count;
}

void
fast_store_deleter::operator()(fast_store* s) const
{
    delete s;
}

namespace {

fast_store&
store_of(scope* s)
{
    scope* const r = s->root;
    if (!r->fast)
        r->fast.reset(new fast_store);
    return *r->fast;
}

// EVALUATION

struct tracker
{
    symbol_mask deps;
    std::uint32_t states_read = 0;
};

void
merge(tracker& t, symbol_mask const& deps, std::uint32_t states_read)
{
    t.deps |= deps;
    t.states_read |= states_read;
}

struct frame;
struct working;

// `place` is where a formula is evaluated.
struct place
{
    scope* cur;
    std::uint32_t states;
    // the group of the component that's in those states
    std::uint32_t group;
    tracker* t;
    // the definition that the formula is part of (or null)
    frame const* f;
    // what a working step stands for
    working const* w;
};

// the operand that a `when` follows
struct working
{
    step const* s;
    working const* outer;
};

// an argument that's evaluated where it's used
struct closure
{
    step const* s;
    frame const* f;
    working const* w;
};

struct frame
{
    symbol_base const* sym;
    def_site def;
    // the group that this was written for
    std::uint32_t group;
    // the arguments, either as values (with what they were worked out from)
    // or as formulas
    box const* values = nullptr;
    symbol_mask const* value_deps = nullptr;
    closure const* closures = nullptr;
};

// how deeply definitions are nested at the moment - A cycle is recognized by
// this getting too high.
int depth = 0;

struct deeper
{
    deeper()
    {
        need(depth < 64);
        ++depth;
    }
    ~deeper()
    {
        --depth;
    }
    deeper(deeper const&) = delete;
};

box
eval(step const* s, place const& x);
void
eval_paint(step const* s, place const& x, std::uint8_t want, paint_box& out);

double
eval_number(step const* s, place const& x)
{
    return s->o == op::number && !s->is_working ? s->number : eval(s, x).L;
}

std::uint32_t
states_seen_by(symbol_base const* s, place const& x)
{
    return s->group == x.group ? x.states : x.states & common_states;
}

std::uint64_t
mixed(std::uint64_t h)
{
    h *= 0x9e3779b97f4a7c15ull;
    return h ^ (h >> 32);
}

std::uint64_t
hash_key(symbol_base const* s, box const* args, int arg_count)
{
    std::uint64_t h = s->id + 1;
    for (int i = 0; i < arg_count; ++i)
    {
        std::uint64_t bits[4];
        std::memcpy(bits, &args[i], sizeof bits);
        h = mixed(h ^ bits[0]) + bits[1] * 3 + bits[2] * 5 + bits[3];
    }
    return h;
}

std::uint32_t
hash_in(std::uint64_t key, scope const* s)
{
    return std::uint32_t(mixed(key ^ (std::uint64_t(s->serial) << 40)));
}

// Find the kept result for a symbol or a call that's valid in `cur`, if there
// is one. (See `find_result` in model.cpp.)
entry*
find(
    fast_store const& store,
    symbol_base const* sym,
    box const* args,
    int arg_count,
    std::uint64_t key,
    scope const* cur,
    std::uint32_t states,
    std::uint8_t want)
{
    symbol_mask redefined;
    for (scope const* s = cur; s; s = s->parent)
    {
        if (s->has_results.intersects(sym->bit))
        {
            std::uint32_t const h = hash_in(key, s);
            for (entry* e = store.buckets[h & (store.buckets.size() - 1)]; e;
                 e = e->next)
            {
                // (A result with more parts than it takes would have the right
                // colors, but it can depend on more than they do.)
                if (e->hash == h && e->sym == sym && e->home == s
                    && e->parts == want
                    && (states & e->states_read) == e->state_values
                    && !e->deps.intersects(redefined)
                    && std::equal(args, args + arg_count, e->args()))
                {
                    return e;
                }
            }
        }
        redefined |= s->defines;
    }
    return nullptr;
}

// Keep the result for a symbol or a call in the innermost scope that it
// depends on.
template<class Result>
entry*
keep(
    fast_store& store,
    symbol_base const* sym,
    box const* args,
    int arg_count,
    std::uint64_t key,
    scope* cur,
    std::uint32_t states,
    std::uint8_t parts,
    tracker const& t,
    Result const& result)
{
    scope* home = cur;
    while (home->parent && !home->defines.intersects(t.deps))
        home = home->parent;
    auto* const e = static_cast<entry*>(store.allocate(
        sizeof(entry) + std::size_t(arg_count) * sizeof(box)
        + sizeof(Result)));
    e->sym = sym;
    e->home = home;
    e->deps = t.deps;
    e->hash = hash_in(key, home);
    e->states_read = t.states_read;
    e->state_values = states & t.states_read;
    e->parts = parts;
    e->arg_count = std::uint8_t(arg_count);
    for (int i = 0; i < arg_count; ++i)
        e->args()[i] = args[i];
    std::memcpy(e->result(), &result, sizeof result);
    home->has_results |= sym->bit;
    ++home->result_count;
    store.add(e);
    return e;
}

// Return the slot for `sym` in `s`.
fast_slot&
slot_for(fast_store& store, scope* s, symbol_base const* sym)
{
    // (There are as many as it takes from the start, unless a symbol is
    // declared later on.)
    if (sym->id >= s->slot_count)
    {
        auto const count = std::uint32_t(all_symbols().size() + 1);
        auto* const list = static_cast<fast_slot*>(
            store.allocate(count * sizeof(fast_slot)));
        std::fill(list, list + count, fast_slot{});
        std::copy(s->slots, s->slots + s->slot_count, list);
        s->slots = list;
        s->slot_count = count;
    }
    return s->slots[sym->id];
}

bool
is_constant(node const* n)
{
    return n->o == op::number || n->o == op::color;
}

box
eval_symbol(symbol_base const* sym, place const& x)
{
    fast_store& store = store_of(x.cur);
    std::uint32_t const states = states_seen_by(sym, x);
    // (A result that was valid here once still is, if the states match.)
    fast_slot& slot = slot_for(store, x.cur, sym);
    entry* e = slot.last;
    std::uint64_t const key = hash_key(sym, nullptr, 0);
    if (!e || (states & e->states_read) != e->state_values)
        e = find(store, sym, nullptr, 0, key, x.cur, states, 0);
    if (e)
    {
        slot.last = e;
        ++counters().reused;
        merge(*x.t, e->deps, e->states_read);
        return *static_cast<box const*>(e->result());
    }
    deeper const guard;
    def_site const d = lookup(sym, x.cur);
    node const* const n = definition(sym, d);
    if (is_constant(n))
    {
        need((n->o == op::number) == (sym->k == kind::number));
        x.t->deps |= sym->bit;
        return n->o == op::number ? boxed(n->v.n) : n->v.c;
    }
    program const& p = program_for(n, sym);
    frame const f{sym, d, sym->group};
    if (p.steps[0].o == op::ref)
    {
        // This is another name for something that's kept.
        x.t->deps |= sym->bit;
        return eval_symbol(
            p.steps[0].sym, {x.cur, states, x.group, x.t, &f, nullptr});
    }
    tracker t;
    box const r
        = eval(p.steps.data(), {x.cur, states, x.group, &t, &f, nullptr});
    t.deps |= sym->bit;
    ++counters().computed;
    slot.last = keep(store, sym, nullptr, 0, key, x.cur, states, 0, t, r);
    merge(*x.t, t.deps, t.states_read);
    return r;
}

// Can calls to `sym`, defined at `d` as `p`, be recognized by the values of
// their arguments?
bool
is_keyed(symbol_base const* sym, def_site d, program const& p)
{
    program const* i = &p;
    for (int guard = 0; guard < 32; ++guard)
    {
        if (!i->is_keyed)
            return false;
        if (!i->mentions_previous)
            return true;
        d = previous_site(sym, d);
        i = &program_for(definition(sym, d), sym);
    }
    return false;
}

void
eval_into(step const* s, place const& x, std::uint8_t, box& out)
{
    out = eval(s, x);
}
void
eval_into(step const* s, place const& x, std::uint8_t want, paint_box& out)
{
    eval_paint(s, x, want, out);
}

template<class Result>
void
eval_call(step const* s, place const& x, std::uint8_t want, Result& out)
{
    symbol_base const* const sym = s->sym;
    deeper const guard;
    def_site const d = lookup(sym, x.cur);
    program const& p = program_for(definition(sym, d), sym);
    frame f{sym, d, sym->group};
    int const n = sym->arity;
    step const* a = first_operand(s);
    if (!is_keyed(sym, d, p))
    {
        // The arguments are evaluated where they're used.
        closure closures[4];
        for (int i = 0; i < n; ++i, a = next_operand(a))
            closures[i] = {a, x.f, x.w};
        x.t->deps |= sym->bit;
        f.closures = closures;
        eval_into(
            p.steps.data(),
            {x.cur, x.states, x.group, x.t, &f, nullptr},
            want,
            out);
        return;
    }
    box args[4];
    symbol_mask deps[4];
    for (int i = 0; i < n; ++i, a = next_operand(a))
    {
        tracker t;
        place y = x;
        y.t = &t;
        args[i] = eval(a, y);
        deps[i] = t.deps;
        merge(*x.t, t.deps, t.states_read);
    }
    fast_store& store = store_of(x.cur);
    std::uint32_t const states = states_seen_by(sym, x);
    std::uint64_t const key = hash_key(sym, args, n);
    if (entry* const e = find(store, sym, args, n, key, x.cur, states, want))
    {
        ++counters().reused;
        merge(*x.t, e->deps, e->states_read);
        std::memcpy(&out, e->result(), sizeof out);
        return;
    }
    tracker t;
    f.values = args;
    f.value_deps = deps;
    Result r{};
    eval_into(
        p.steps.data(), {x.cur, states, x.group, &t, &f, nullptr}, want, r);
    t.deps |= sym->bit;
    // The result is kept no further out than its arguments. (See `eval_call`
    // in model.cpp.)
    for (int i = 0; i < n; ++i)
        t.deps |= deps[i];
    ++counters().computed;
    keep(store, sym, args, n, key, x.cur, states, want, t, r);
    merge(*x.t, t.deps, t.states_read);
    out = r;
}

// Evaluate a step that gets its result by evaluating others in a different
// place.
template<class Result>
void
eval_moved(step const* s, place const& x, std::uint8_t want, Result& out)
{
    if (s->is_working)
    {
        place y = x;
        y.w = x.w->outer;
        eval_into(x.w->s, y, want, out);
        return;
    }
    switch (s->o)
    {
        case op::call:
            eval_call(s, x, want, out);
            return;
        case op::param: {
            closure const& c = x.f->closures[s->index];
            place y = x;
            y.f = c.f;
            y.w = c.w;
            eval_into(c.s, y, want, out);
            return;
        }
        case op::previous: {
            deeper const guard;
            frame f = *x.f;
            f.def = previous_site(f.sym, f.def);
            place y = x;
            y.f = &f;
            y.w = nullptr;
            eval_into(
                program_for(definition(f.sym, f.def), f.sym).steps.data(),
                y,
                want,
                out);
            return;
        }
        case op::outer: {
            need(x.f && x.f->def.where && x.f->def.where->parent);
            tracker t;
            eval_into(
                first_operand(s),
                {x.f->def.where->parent, 0, 0, &t, x.f, x.w},
                want,
                out);
            return;
        }
        case op::base:
        case op::theme: {
            tracker t;
            scope* target = x.cur->root;
            if (s->o == op::base)
            {
                x.t->deps |= base_bit;
                target = x.cur->base;
            }
            eval_into(
                first_operand(s), {target, 0, 0, &t, x.f, x.w}, want, out);
            return;
        }
        case op::in_dark:
        case op::in_light: {
            tracker t;
            place y = x;
            y.cur = forced_scope(x.cur, s->o == op::in_dark);
            y.t = &t;
            eval_into(first_operand(s), y, want, out);
            // What it read resolves the same way here, apart from the mode.
            t.deps.bits[0] &= ~mode_bit.bits[0];
            merge(*x.t, t.deps, t.states_read);
            return;
        }
        case op::if_: {
            step const* const condition = first_operand(s);
            step const* const a = next_operand(condition);
            if (eval_number(condition, x) != 0)
            {
                working const w{a, x.w};
                place y = x;
                y.w = &w;
                eval_into(next_operand(a), y, want, out);
            }
            else
                eval_into(a, x, want, out);
            return;
        }
        default:
            throw fast_failure();
    }
}

box
eval_part(step const* s, place const& x)
{
    paint_box p{};
    std::uint8_t const want
        = s->get == part::text         ? want_text
        : s->get == part::border       ? want_border
        : s->get == part::border_width ? want_border_width
                                       : want_fill;
    eval_paint(first_operand(s), x, want, p);
    switch (s->get)
    {
        case part::fill:
            return fill_of(p);
        case part::fill_start:
            return p.start;
        case part::fill_end:
            return p.end;
        case part::text:
            return p.text;
        case part::border:
            return p.border;
        case part::border_width:
            return boxed(p.border_width);
        case part::angle:
            return boxed(p.angle);
        case part::gradient:
            return boxed(p.is_gradient ? 1 : 0);
        default:
            throw fast_failure();
    }
}

box
eval_operation(step const* s, place const& x)
{
    ++counters().ops;
    step const* const a = first_operand(s);
    if (s->o == op::oklch)
    {
        step const* const b = next_operand(a);
        double const L = eval_number(a, x);
        double const C = eval_number(b, x);
        return lch(L, C, eval_number(next_operand(b), x));
    }
    box r = eval(a, x);
    // the operations that take one color
    switch (s->o)
    {
        case op::chroma:
            return boxed(chroma_of(r));
        case op::hue:
            return boxed(hue_of(r));
        case op::lightness:
            return boxed(r.L);
        case op::on:
            return on_color(r);
        default:
            break;
    }
    need(s->operand_count > 1);
    step const* const b = next_operand(a);
    if (s->operand_count == 2)
    {
        double const n = eval_number(b, x);
        switch (s->o)
        {
            case op::add:
                return boxed(r.L + n);
            case op::sub:
                return boxed(r.L - n);
            case op::mul:
                return boxed(r.L * n);
            case op::div:
                return boxed(r.L / n);
            case op::pow:
                return boxed(std::pow(r.L, n));
            case op::min:
                return boxed(std::min(r.L, n));
            case op::max:
                return boxed(std::max(r.L, n));
            case op::lighten:
                return with_lightness(r, r.L + n);
            case op::darken:
                return with_lightness(r, r.L - n);
            case op::set_lightness:
                return with_lightness(r, n);
            case op::alpha:
                r.A = n;
                return r;
            case op::scale_chroma:
                r.a *= n;
                r.b *= n;
                return r;
            default:
                throw fast_failure();
        }
    }
    box const o = eval(b, x);
    step const* const c = next_operand(b);
    if (s->o == op::shift)
    {
        double const to = eval(c, x).L;
        return with_lightness(
            r, r.L + (to - o.L) * eval_number(next_operand(c), x));
    }
    double const n = eval_number(c, x);
    switch (s->o)
    {
        case op::mix:
            return mix(r, o, n);
        case op::tint:
            return tint(r, o, n);
        case op::contrast:
            return ensure_contrast(r, o, n);
        case op::away:
            return away_from(r, o, n);
        case op::separate:
            return separate_from(r, o, n);
        default:
            throw fast_failure();
    }
}

box
eval(step const* s, place const& x)
{
    box r;
    if (s->is_working)
    {
        eval_moved(s, x, 0, r);
        return r;
    }
    switch (s->o)
    {
        case op::number:
            return boxed(s->number);
        case op::color:
            return *s->constant;
        case op::ref:
            return eval_symbol(s->sym, x);
        case op::state:
            // (See `eval` in model.cpp.)
            if ((s->bit & ~common_states) && (!x.f || x.f->group != x.group))
                return boxed(0);
            x.t->states_read |= s->bit;
            return boxed((x.states & s->bit) ? 1 : 0);
        case op::param:
            if (x.f->values)
            {
                x.t->deps |= x.f->value_deps[s->index];
                return x.f->values[s->index];
            }
            eval_moved(s, x, 0, r);
            return r;
        case op::call:
        case op::previous:
        case op::outer:
        case op::base:
        case op::theme:
        case op::in_dark:
        case op::in_light:
        case op::if_:
            eval_moved(s, x, 0, r);
            return r;
        case op::get:
            return eval_part(s, x);
        default:
            return eval_operation(s, x);
    }
}

void
eval_paint(step const* s, place const& x, std::uint8_t want, paint_box& out)
{
    if (s->is_working)
    {
        eval_moved(s, x, want, out);
        return;
    }
    step const* const a = first_operand(s);
    switch (s->o)
    {
        case op::ref: {
            // (This isn't kept. The look of a field is, and so are the calls
            // that it's made of.)
            symbol_base const* const sym = s->sym;
            deeper const guard;
            def_site const d = lookup(sym, x.cur);
            frame const f{sym, d, sym->group};
            x.t->deps |= sym->bit;
            eval_paint(
                program_for(definition(sym, d), sym).steps.data(),
                {x.cur, states_seen_by(sym, x), x.group, x.t, &f, nullptr},
                want,
                out);
            return;
        }
        case op::paint: {
            bool const has_text = s->operand_count > 1;
            if ((want & want_fill) || ((want & want_text) && !has_text))
            {
                out.start = out.end = eval(a, x);
                out.is_gradient = false;
                out.angle = 0;
            }
            if (want & want_text)
            {
                if (has_text)
                    out.text = eval(next_operand(a), x);
                else
                {
                    ++counters().ops;
                    out.text = on_color(out.start);
                }
            }
            out.border = {0, 0, 0, 0};
            out.border_width = 0;
            return;
        }
        case op::with_border:
            if (want & ~want_border)
                eval_paint(a, x, want & ~want_border, out);
            if (want & want_border)
                out.border = eval(next_operand(a), x);
            if ((want & want_border_width) && out.border_width == 0)
                out.border_width = 1;
            return;
        case op::with_border_width:
            if (want & ~want_border_width)
                eval_paint(a, x, want & ~want_border_width, out);
            if (want & want_border_width)
                out.border_width = eval_number(next_operand(a), x);
            return;
        case op::with_text:
            if (want & ~want_text)
                eval_paint(a, x, want & ~want_text, out);
            if (want & want_text)
                out.text = eval(next_operand(a), x);
            return;
        case op::with_gradient:
            eval_paint(a, x, want, out);
            if (want & want_fill)
            {
                step const* const b = next_operand(a);
                out.start = fill_of(out);
                out.end = eval(b, x);
                out.angle = eval_number(next_operand(b), x);
                out.is_gradient = true;
            }
            return;
        default:
            eval_moved(s, x, want, out);
            return;
    }
}

value
as_value(kind k, box const& b)
{
    value v;
    v.k = k;
    if (k == kind::number)
        v.n = b.L;
    else
        v.c = b;
    return v;
}

} // namespace

value
fast_evaluate(
    expr e, part p, scope* s, std::uint32_t states, std::uint32_t& states_read)
{
    depth = 0;
    node const* const n = e.n;
    if (is_constant(n))
    {
        need(p == part::whole);
        return n->v;
    }
    // (A reference is only one step, so it can be made here.)
    step own[2] = {make_step(op::get), make_step(op::ref)};
    own[0].get = p;
    step const* first = &own[1];
    kind k = kind::number;
    std::uint32_t group = 0;
    if (n->o == op::ref)
    {
        k = n->sym->k;
        need(!n->sym->is_recipe && k != kind::style);
        own[1].sym = n->sym;
        group = n->sym->group;
    }
    else
    {
        program const& prepared = program_for(n, nullptr);
        k = prepared.k;
        first = prepared.steps.data();
    }
    need((k == kind::paint) == (p != part::whole));
    tracker t;
    place x{s, states, group, &t, nullptr, nullptr};
    value v;
    if (p == part::whole)
        v = as_value(k, eval(first, x));
    else
    {
        // Ask for the part through a parameter that stands for the paint.
        own[1] = make_step(op::param);
        step ref = make_step(op::ref);
        ref.sym = n->sym;
        closure const c{n->o == op::ref ? &ref : first, nullptr, nullptr};
        frame f{nullptr, {}, 0};
        f.closures = &c;
        x.f = &f;
        v = as_value(
            p == part::border_width || p == part::angle || p == part::gradient
                ? kind::number
                : kind::color,
            eval_part(own, x));
    }
    states_read |= t.states_read;
    return v;
}

value
fast_evaluate_definition(
    node const* def,
    symbol_base const* sym,
    def_site site,
    std::uint32_t group,
    scope* s,
    std::uint32_t states,
    std::uint32_t& states_read)
{
    depth = 0;
    if (is_constant(def))
        return def->v;
    tracker t;
    frame const f{sym, site, group};
    box const b = eval(
        program_for(def, sym).steps.data(),
        {s, states, group, &t, &f, nullptr});
    states_read |= t.states_read;
    return as_value(sym->k, b);
}

look const&
fast_pick(scope* s, symbol_base const& field, std::uint32_t states)
{
    if (field.id < s->slot_count)
    {
        for (kept_look const* i = s->slots[field.id].looks; i; i = i->next)
        {
            if ((states & i->l.states_read) == i->l.state_values)
                return i->l;
        }
    }

    depth = 0;
    fast_store& store = store_of(s);
    auto* const kept = new (store.allocate(sizeof(kept_look))) kept_look;
    look& l = kept->l;
    tracker t;
    place const x{s, states, field.group, &t, nullptr, nullptr};
    need(!field.is_recipe);
    if (field.k == kind::paint)
    {
        step ref = make_step(op::ref);
        ref.sym = &field;
        paint_box p{};
        eval_paint(&ref, x, want_all, p);
        l.fill = fill_of(p);
        l.fill_start = p.start;
        l.fill_end = p.end;
        l.gradient = p.is_gradient;
        l.angle = p.angle;
        l.text = p.text;
        l.border = p.border;
        l.border_width = p.border_width;
        l.fill_start_rgb = to_rgb8(p.start);
        l.fill_end_rgb = p.is_gradient ? to_rgb8(p.end) : l.fill_start_rgb;
        l.text_rgb = to_rgb8(p.text);
        if (p.border.A != 0)
            l.border_rgb = to_rgb8(p.border);
    }
    else
    {
        need(is_scalar(field.k));
        box const b = eval_symbol(&field, x);
        if (field.k == kind::color)
        {
            l.fill = l.fill_start = l.fill_end = b;
            l.fill_start_rgb = l.fill_end_rgb = to_rgb8(b);
        }
        else
            l.number = b.L;
    }
    l.states_read = t.states_read;
    l.state_values = states & t.states_read;
    ++counters().looks;

    // The first one that's asked for stays first, since it's normally the one
    // for the resting state.
    kept_look*& head = slot_for(store, s, &field).looks;
    if (head)
    {
        kept->next = head->next;
        head->next = kept;
    }
    else
        head = kept;
    return l;
}

} // namespace sm
