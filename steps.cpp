#include "steps.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <set>

namespace sm {

namespace {

// Steps are compared byte for byte, so they can't have any padding.
static_assert(sizeof(alia_style_step) == 8 + sizeof(void*));

struct op_pair
{
    op from;
    int to;
};
op_pair const ops[] = {
    {op::number, ALIA_STYLE_OP_NUMBER},
    {op::color, ALIA_STYLE_OP_COLOR},
    {op::ref, ALIA_STYLE_OP_SYMBOL},
    {op::param, ALIA_STYLE_OP_PARAMETER},
    {op::call, ALIA_STYLE_OP_CALL},
    {op::previous, ALIA_STYLE_OP_PREVIOUS},
    {op::state, ALIA_STYLE_OP_STATE},
    {op::outer, ALIA_STYLE_OP_OUTER},
    {op::base, ALIA_STYLE_OP_BASE},
    {op::theme, ALIA_STYLE_OP_THEME},
    {op::in_dark, ALIA_STYLE_OP_DARK},
    {op::in_light, ALIA_STYLE_OP_LIGHT},
    {op::get, ALIA_STYLE_OP_PART},
    {op::if_, ALIA_STYLE_OP_WHEN},
    {op::paint, ALIA_STYLE_OP_PAINT},
    {op::with_border, ALIA_STYLE_OP_WITH_BORDER},
    {op::with_border_width, ALIA_STYLE_OP_WITH_BORDER_WIDTH},
    {op::with_gradient, ALIA_STYLE_OP_WITH_GRADIENT},
    {op::with_text, ALIA_STYLE_OP_WITH_TEXT},
    {op::add, ALIA_STYLE_OP_ADD},
    {op::sub, ALIA_STYLE_OP_SUBTRACT},
    {op::mul, ALIA_STYLE_OP_MULTIPLY},
    {op::div, ALIA_STYLE_OP_DIVIDE},
    {op::pow, ALIA_STYLE_OP_POWER},
    {op::min, ALIA_STYLE_OP_MIN},
    {op::max, ALIA_STYLE_OP_MAX},
    {op::mix, ALIA_STYLE_OP_MIX},
    {op::tint, ALIA_STYLE_OP_TINT},
    {op::oklch, ALIA_STYLE_OP_OKLCH},
    {op::chroma, ALIA_STYLE_OP_CHROMA},
    {op::hue, ALIA_STYLE_OP_HUE},
    {op::lightness, ALIA_STYLE_OP_LIGHTNESS},
    {op::on, ALIA_STYLE_OP_ON},
    {op::lighten, ALIA_STYLE_OP_LIGHTEN},
    {op::darken, ALIA_STYLE_OP_DARKEN},
    {op::set_lightness, ALIA_STYLE_OP_SET_LIGHTNESS},
    {op::shift, ALIA_STYLE_OP_SHIFT},
    {op::contrast, ALIA_STYLE_OP_CONTRAST},
    {op::away, ALIA_STYLE_OP_AWAY},
    {op::separate, ALIA_STYLE_OP_SEPARATE},
    {op::alpha, ALIA_STYLE_OP_ALPHA},
    {op::scale_chroma, ALIA_STYLE_OP_SCALE_CHROMA},
};

struct part_pair
{
    part from;
    int to;
};
part_pair const parts[] = {
    {part::whole, ALIA_STYLE_WHOLE},
    {part::fill, ALIA_STYLE_FILL},
    {part::fill_start, ALIA_STYLE_FILL_START},
    {part::fill_end, ALIA_STYLE_FILL_END},
    {part::border, ALIA_STYLE_BORDER},
    {part::border_width, ALIA_STYLE_BORDER_WIDTH},
    {part::text, ALIA_STYLE_TEXT},
    {part::angle, ALIA_STYLE_ANGLE},
    {part::gradient, ALIA_STYLE_GRADIENT},
};

// Find the pair in `table` for which `is_it` holds.
template<class Pair, std::size_t N, class F>
Pair const&
find_pair(Pair const (&table)[N], F&& is_it)
{
    for (Pair const& p : table)
    {
        if (is_it(p))
            return p;
    }
    throw style_error("there's no step for this");
}

// The lab's symbols have no counterparts in the ABI, so a step holds the
// address of the lab's own symbol. It's only ever converted back.
alia_style_symbol const*
to_abi(symbol_base const* s)
{
    return reinterpret_cast<alia_style_symbol const*>(s);
}
symbol_base const*
from_abi(alia_style_symbol const* s)
{
    return reinterpret_cast<symbol_base const*>(s);
}

alia_style_step
make_step(int op, std::size_t operand_count)
{
    alia_style_step s;
    std::memset(&s, 0, sizeof s);
    s.op = alia_style_op(op);
    s.operand_count = std::uint8_t(operand_count);
    return s;
}

void
append(std::vector<alia_style_step>& out, node const* n)
{
    if (n->partial)
        throw style_error("this isn't a whole formula: " + show(n));
    alia_style_step s = make_step(
        find_pair(ops, [&](op_pair const& p) { return p.from == n->o; }).to,
        n->args.size());
    if (n->piped)
        s.flags |= ALIA_STYLE_STEP_PIPED;
    switch (n->o)
    {
        case op::number:
            s.value.number = float(n->v.n);
            break;
        case op::color: {
            rgb8 const c = to_rgb8(n->v.c);
            s.value.color
                = {c.r, c.g, c.b, std::uint8_t(n->v.c.A * 255 + 0.5)};
            break;
        }
        case op::state:
            s.value.state = std::uint32_t(n->v.n);
            break;
        case op::param:
            s.value.index = std::uint32_t(n->index);
            break;
        case op::ref:
        case op::call:
            s.symbol = to_abi(n->sym);
            break;
        case op::get:
            s.part = alia_style_part(find_pair(parts, [&](part_pair const& p) {
                                         return p.from == n->get;
                                     }).to);
            break;
        case op::if_: {
            // The lab stores `a | when(c, b)` as (c, b, a). As steps, it's in
            // the order that it's written in, so that `a` is only there once.
            node const* const a = n->args[2];
            node const* const b = n->args[1];
            append(out, a);
            append(out, n->args[0]);
            if (b->piped && b->args[0] == a)
            {
                node then = *b;
                std::vector<alia_style_step> rest;
                then.args.erase(then.args.begin());
                append(rest, &then);
                rest.back().operand_count = std::uint8_t(b->args.size());
                out.push_back(make_step(ALIA_STYLE_OP_WORKING, 0));
                out.insert(out.end(), rest.begin(), rest.end());
            }
            else
                append(out, b);
            out.push_back(s);
            return;
        }
        default:
            break;
    }
    for (node const* a : n->args)
        append(out, a);
    out.push_back(s);
}

// Read the formula that ends just before `end`, and move `end` to its start.
// `working` is what a `WORKING` step stands for.
node const*
read(
    std::vector<alia_style_step> const& steps,
    std::size_t& end,
    node const* working)
{
    if (end == 0)
        throw style_error("a formula has too few steps");
    alia_style_step const& s = steps[--end];
    if (s.op == ALIA_STYLE_OP_WORKING)
        return working;
    node* const n = new node;
    n->o = find_pair(ops, [&](op_pair const& p) { return p.to == s.op; }).from;
    n->piped = (s.flags & ALIA_STYLE_STEP_PIPED) != 0;
    if (s.op == ALIA_STYLE_OP_WHEN)
    {
        // The operands come out last one first, but reading `b` takes `a`, so
        // skip to `a` first.
        auto skip = [&](std::size_t from) {
            std::size_t open = 1;
            while (open > 0)
                open += steps[--from].operand_count - std::size_t(1);
            return from;
        };
        std::size_t const b_end = end;
        std::size_t c_end = skip(b_end);
        std::size_t a_end = skip(c_end);
        end = a_end;
        node const* const a = read(steps, end, working);
        node const* const c = read(steps, c_end, working);
        std::size_t e = b_end;
        n->args = {c, read(steps, e, a), a};
        return n;
    }
    n->args.resize(s.operand_count);
    for (std::size_t i = s.operand_count; i-- > 0;)
        n->args[i] = read(steps, end, working);
    switch (s.op)
    {
        case ALIA_STYLE_OP_NUMBER:
            n->v.n = s.value.number;
            break;
        case ALIA_STYLE_OP_COLOR: {
            alia_srgba8 const c = s.value.color;
            n->v.k = kind::color;
            if (c.a != 0)
            {
                n->v.c = from_hex(
                    std::uint32_t(c.r) << 16 | std::uint32_t(c.g) << 8 | c.b);
                n->v.c.A = c.a / 255.0;
            }
            else
                n->v.c = color{0, 0, 0, 0};
            break;
        }
        case ALIA_STYLE_OP_STATE:
            n->v.n = s.value.state;
            break;
        case ALIA_STYLE_OP_PARAMETER:
            n->index = int(s.value.index);
            break;
        case ALIA_STYLE_OP_SYMBOL:
        case ALIA_STYLE_OP_CALL:
            n->sym = from_abi(s.symbol);
            break;
        case ALIA_STYLE_OP_PART:
            n->get = find_pair(parts, [&](part_pair const& p) {
                         return p.to == s.part;
                     }).from;
            break;
        default:
            break;
    }
    return n;
}

// Return `n` after it's been through its steps, which has to read the same.
node const*
through_steps(node const* n)
{
    node const* const r = from_steps(to_steps(n));
    if (show(r) != show(n))
    {
        throw style_error(
            "steps changed a formula: " + show(n) + " became " + show(r));
    }
    return r;
}

} // namespace

std::vector<alia_style_step>
to_steps(node const* n)
{
    std::vector<alia_style_step> steps;
    append(steps, n);
    return steps;
}

node const*
from_steps(std::vector<alia_style_step> const& steps)
{
    std::size_t end = steps.size();
    node const* const n = read(steps, end, nullptr);
    if (end != 0)
        throw style_error("a formula has too many steps");
    return n;
}

style
through_steps(style const& s)
{
    style out = s;
    for (style_item& i : out.items)
    {
        // (Constants that were set at run time aren't formulas.)
        if (i.def && !i.owned)
            i.def = through_steps(i.def);
        if (i.nested)
        {
            i.nested = std::make_shared<style const>(through_steps(*i.nested));
        }
    }
    return out;
}

void
put_defaults_through_steps()
{
    for (symbol_base const* s : all_symbols())
    {
        auto* const m = const_cast<symbol_base*>(s);
        if (m->body)
            m->body = through_steps(m->body);
        if (m->default_style)
        {
            m->default_style = std::make_shared<style const>(
                through_steps(*m->default_style));
        }
    }
}

void
measure_steps()
{
    std::vector<std::vector<alia_style_step>> formulas;
    auto add_style = [&](style const& s, auto& self) -> void {
        for (style_item const& i : s.items)
        {
            if (i.def)
                formulas.push_back(to_steps(i.def));
            if (i.nested)
                self(*i.nested, self);
        }
    };
    symbol_base const* longest_symbol = nullptr;
    std::size_t longest_body = 0;
    for (symbol_base const* s : all_symbols())
    {
        if (s->body)
        {
            formulas.push_back(to_steps(s->body));
            if (formulas.back().size() > longest_body)
            {
                longest_body = formulas.back().size();
                longest_symbol = s;
            }
        }
        if (s->default_style)
            add_style(*s->default_style, add_style);
    }
    std::size_t steps = 0, longest = 0, references = 0;
    std::vector<std::size_t> lengths;
    for (auto const& f : formulas)
    {
        steps += f.size();
        longest = std::max(longest, f.size());
        lengths.push_back(f.size());
        std::set<alia_style_symbol const*> used;
        for (alia_style_step const& s : f)
        {
            if (s.symbol)
                used.insert(s.symbol);
        }
        references += used.size();
    }
    std::sort(lengths.begin(), lengths.end());
    std::printf(
        "Alia's %zu symbols have %zu formulas of %zu steps in all: half have "
        "%zu or\n  fewer, 9 in 10 have %zu or fewer, and the longest has "
        "%zu (%s).\n",
        all_symbols().size(),
        formulas.size(),
        steps,
        lengths[lengths.size() / 2],
        lengths[lengths.size() * 9 / 10],
        longest,
        longest_symbol->name);
    std::printf(
        "  With the symbols in the steps (%zu bytes each), that's %zu bytes. "
        "With a table\n  of symbols for each formula (8 bytes each), it's "
        "%zu, "
        "and formulas need two\n  arrays. A declaration is %zu bytes more.\n",
        sizeof(alia_style_step),
        steps * sizeof(alia_style_step),
        steps * 8 + references * sizeof(void*),
        sizeof(alia_style_symbol));

    // Recognize an inline style with one formula of 6 steps among the styles
    // that have been entered in the same scope, by hashing its content and
    // then comparing it.
    struct entry
    {
        std::uint64_t hash;
        symbol_base const* sym;
        std::vector<alia_style_step> steps;
    };
    auto hash_steps = [](alia_style_step const* s, std::size_t n) {
        std::uint64_t h = n;
        auto const* p = reinterpret_cast<unsigned char const*>(s);
        for (std::size_t i = 0; i < n * sizeof *s; i += 8)
        {
            std::uint64_t x;
            std::memcpy(&x, p + i, 8);
            h = (h ^ x) * 0x9e3779b97f4a7c15ull;
            h ^= h >> 32;
        }
        return h;
    };
    std::vector<alia_style_step> inline_style(6, make_step(0, 0));
    for (std::size_t i = 0; i < inline_style.size(); ++i)
        inline_style[i].value.index = std::uint32_t(i);
    symbol_base const* const sym = all_symbols()[0];
    for (int count : {1, 8, 64})
    {
        std::vector<entry> entries;
        for (int i = 0; i < count; ++i)
        {
            entry e;
            e.sym = sym;
            e.steps = inline_style;
            e.steps[5].value.index = std::uint32_t(100 + i);
            e.hash = hash_steps(e.steps.data(), e.steps.size());
            entries.push_back(e);
        }
        double best = 1e30;
        static std::size_t volatile sink = 0;
        for (int batch = 0; batch < 20; ++batch)
        {
            int const n = 2000;
            auto const t0 = std::chrono::steady_clock::now();
            for (int i = 0; i < n; ++i)
            {
                inline_style[5].value.index
                    = std::uint32_t(100 + (i * 7) % count);
                std::uint64_t const h
                    = hash_steps(inline_style.data(), inline_style.size());
                for (entry const& e : entries)
                {
                    if (e.hash == h && e.sym == sym
                        && e.steps.size() == inline_style.size()
                        && std::memcmp(
                               e.steps.data(),
                               inline_style.data(),
                               e.steps.size() * sizeof(alia_style_step))
                               == 0)
                    {
                        sink = sink + e.steps.size();
                        break;
                    }
                }
            }
            best = std::min(
                best,
                std::chrono::duration<double, std::nano>(
                    std::chrono::steady_clock::now() - t0)
                        .count()
                    / n);
        }
        std::printf(
            "%s%d: %.0f ns",
            count == 1 ? "Finding an inline style by its content, among "
                       : ", ",
            count,
            best);
    }
    std::printf("\n");
}

} // namespace sm
