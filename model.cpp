#include "fast.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace sm {

// NAMES

char const*
part_name(part p)
{
    switch (p)
    {
        case part::whole:
            return "whole";
        case part::fill:
            return "fill";
        case part::fill_start:
            return "fill (start)";
        case part::fill_end:
            return "fill (end)";
        case part::border:
            return "border";
        case part::border_width:
            return "border width";
        case part::text:
            return "text";
        case part::angle:
            return "angle";
        case part::gradient:
            return "gradient";
    }
    return "?";
}

std::string
states_text(std::uint32_t states)
{
    static char const* const names[]
        = {"hovered", "pressed", "focused", "disabled", "selected", "error"};
    std::string s;
    for (int i = 0; i < 6; ++i)
    {
        if (states & (1u << i))
        {
            if (!s.empty())
                s += ", ";
            s += names[i];
        }
    }
    return s.empty() ? "at rest" : s;
}

// BUILDING

namespace {

symbol_base const* the_mode_symbol = nullptr;

node const*
make(op o, std::vector<node const*> args, bool partial = false)
{
    node* n = new node;
    n->o = o;
    n->partial = partial;
    n->args = std::move(args);
    return n;
}

std::vector<node const*>
nodes(std::initializer_list<expr> args)
{
    std::vector<node const*> out;
    for (expr const& e : args)
        out.push_back(e.n);
    return out;
}

// Give the partial operation `r` its first operand.
node const*
apply(node const* r, node const* first)
{
    node* n = new node(*r);
    n->partial = false;
    n->piped = true;
    n->args.insert(n->args.begin(), first);
    return n;
}

} // namespace

expr::expr(double x)
{
    node* m = new node;
    m->o = op::number;
    m->v.k = kind::number;
    m->v.n = x;
    n = m;
}

expr::expr(color const& c)
{
    node* m = new node;
    m->o = op::color;
    m->v.k = kind::color;
    m->v.c = c;
    n = m;
}

expr::expr(state_t s)
{
    node* m = new node;
    m->o = op::state;
    m->v.n = s.bit;
    n = m;
}

expr::expr(previous_t)
{
    static node const* const p = make(op::previous, {});
    n = p;
}

expr::expr(none_t)
{
    static node const* const p = expr(color{0, 0, 0, 0}).n;
    n = p;
}

namespace {

expr
get(expr e, part p)
{
    node* m = new node;
    m->o = op::get;
    m->get = p;
    m->args = {e.n};
    return m;
}

} // namespace

expr
expr::fill() const
{
    return get(*this, part::fill);
}
expr
expr::text() const
{
    return get(*this, part::text);
}
expr
expr::border() const
{
    return get(*this, part::border);
}
expr
expr::border_width() const
{
    return get(*this, part::border_width);
}

expr
previous_t::fill() const
{
    return expr(*this).fill();
}
expr
previous_t::text() const
{
    return expr(*this).text();
}
expr
previous_t::border() const
{
    return expr(*this).border();
}

expr
operator|(expr lhs, expr rhs)
{
    node const* r = rhs.n;
    if (r->o == op::when)
    {
        node const* x = r->args[1];
        node const* then = x->partial ? apply(x, lhs.n) : x;
        return make(op::if_, {r->args[0], then, lhs.n});
    }
    if (!r->partial)
        throw style_error("only an operation can follow |, not " + show(r));
    return apply(r, lhs.n);
}

expr
operator+(expr a, expr b)
{
    return make(op::add, nodes({a, b}));
}
expr
operator-(expr a, expr b)
{
    return make(op::sub, nodes({a, b}));
}
expr
operator*(expr a, expr b)
{
    return make(op::mul, nodes({a, b}));
}
expr
operator/(expr a, expr b)
{
    return make(op::div, nodes({a, b}));
}

expr
rgb(std::uint32_t hex)
{
    return expr(from_hex(hex));
}
expr
oklch(expr L, expr C, expr h)
{
    return make(op::oklch, nodes({L, C, h}));
}
expr
mix(expr a, expr b, expr t)
{
    return make(op::mix, nodes({a, b, t}));
}
expr
tint(expr s, expr a, expr t)
{
    return make(op::tint, nodes({s, a, t}));
}
expr
chroma(expr c)
{
    return make(op::chroma, nodes({c}));
}
expr
hue(expr c)
{
    return make(op::hue, nodes({c}));
}
expr
lightness(expr c)
{
    return make(op::lightness, nodes({c}));
}
expr
pow(expr a, expr b)
{
    return make(op::pow, nodes({a, b}));
}
expr
min(expr a, expr b)
{
    return make(op::min, nodes({a, b}));
}
expr
max(expr a, expr b)
{
    return make(op::max, nodes({a, b}));
}
expr
on(expr c)
{
    return make(op::on, nodes({c}));
}
expr
lighten(expr x)
{
    return make(op::lighten, nodes({x}), true);
}
expr
darken(expr x)
{
    return make(op::darken, nodes({x}), true);
}
expr
set_lightness(expr x)
{
    return make(op::set_lightness, nodes({x}), true);
}
expr
shift(expr from, expr to, expr t)
{
    return make(op::shift, nodes({from, to, t}), true);
}
expr
shift(expr c, expr from, expr to, expr t)
{
    return make(op::shift, nodes({c, from, to, t}));
}
expr
contrast(expr against, expr ratio)
{
    return make(op::contrast, nodes({against, ratio}), true);
}
expr
contrast(expr c, expr against, expr ratio)
{
    return make(op::contrast, nodes({c, against, ratio}));
}
expr
away(expr from, expr d)
{
    return make(op::away, nodes({from, d}), true);
}
expr
separate(expr from, expr d)
{
    return make(op::separate, nodes({from, d}), true);
}
expr
alpha(expr x)
{
    return make(op::alpha, nodes({x}), true);
}
expr
scale_chroma(expr k)
{
    return make(op::scale_chroma, nodes({k}), true);
}
expr
when(expr condition, expr x)
{
    return make(op::when, nodes({condition, x}));
}
expr
paint(expr fill)
{
    return make(op::paint, nodes({fill}));
}
expr
paint(expr fill, expr text)
{
    return make(op::paint, nodes({fill, text}));
}
expr
with_border(expr c)
{
    return make(op::with_border, nodes({c}), true);
}
expr
with_border_width(expr w)
{
    return make(op::with_border_width, nodes({w}), true);
}
expr
with_gradient(expr end, expr angle)
{
    return make(op::with_gradient, nodes({end, angle}), true);
}
expr
with_text(expr c)
{
    return make(op::with_text, nodes({c}), true);
}
expr
outer(expr x)
{
    return make(op::outer, nodes({x}));
}
expr
base(expr x)
{
    return make(op::base, nodes({x}));
}
expr
theme(expr x)
{
    return make(op::theme, nodes({x}));
}
expr
light(expr x)
{
    return make(op::in_light, nodes({x}));
}

// SYMBOLS

std::vector<symbol_base const*>&
all_symbols()
{
    static std::vector<symbol_base const*> list;
    return list;
}

symbol_base::symbol_base(char const* name, kind k) : name(name), k(k)
{
    id = std::uint32_t(all_symbols().size());
    all_symbols().push_back(this);
    // The first two bits are reserved. (See `mode_bit` and `base_bit`.)
    std::uint32_t const b = 2 + id % 126;
    bit.bits[b / 64] = std::uint64_t(1) << (b % 64);
    // The group is what comes before the dot.
    static std::vector<std::string> groups;
    std::string const g
        = std::string(name).substr(0, std::string(name).find('.'));
    auto const i = std::find(groups.begin(), groups.end(), g);
    group = std::uint32_t(i - groups.begin()) + 1;
    if (i == groups.end())
        groups.push_back(g);
}

expr
ref_expr(symbol_base const* s)
{
    node* m = new node;
    m->o = op::ref;
    m->sym = s;
    return m;
}

mode_symbol::mode_symbol(
    char const* name, expr definition, std::source_location const& where)
    : symbol(name, definition, where)
{
    the_mode_symbol = this;
    bit = mode_bit;
}

expr
mode_symbol::operator()(expr x) const
{
    return make(op::in_dark, nodes({x}));
}

expr
param_expr(int index)
{
    node* m = new node;
    m->o = op::param;
    m->index = index;
    return m;
}

expr
call_expr(symbol_base const* recipe, std::vector<expr> args, bool partial)
{
    node* m = new node;
    m->o = op::call;
    m->sym = recipe;
    m->partial = partial;
    for (expr const& a : args)
        m->args.push_back(a.n);
    return m;
}

// SETS

style
operator+(style a, style const& b)
{
    a.items.insert(a.items.end(), b.items.begin(), b.items.end());
    a.is_base = a.is_base || b.is_base;
    return a;
}

style
operator+(previous_t, style const& b)
{
    style s;
    style_item item;
    item.is_previous = true;
    s.items.push_back(item);
    return s + b;
}

style
set(symbol_base const& s, expr definition, std::source_location const& where)
{
    style out;
    style_item item;
    item.sym = &s;
    item.def = definition.n;
    item.written_at = where;
    out.items.push_back(item);
    return out;
}

style
set(symbol_base const& named,
    style definition,
    std::source_location const& where)
{
    style out;
    style_item item;
    item.sym = &named;
    item.nested = std::make_shared<style const>(std::move(definition));
    item.written_at = where;
    out.items.push_back(item);
    return out;
}

style
set_value(symbol_base const& s, value v, std::source_location const& where)
{
    auto n = std::make_shared<node>();
    n->o = v.k == kind::color ? op::color : op::number;
    n->v = v;
    style out;
    style_item item;
    item.sym = &s;
    item.def = n.get();
    item.owned = n;
    item.written_at = where;
    out.items.push_back(item);
    return out;
}

style
reset(char const* group, std::source_location const& where)
{
    std::string_view const g = group;
    style out;
    for (symbol_base const* s : all_symbols())
    {
        std::string_view const name = s->name;
        if (!name.starts_with(g)
            || (name.size() > g.size() && name[g.size()] != '.'))
        {
            continue;
        }
        style_item item;
        item.sym = s;
        item.is_reset = true;
        item.written_at = where;
        out.items.push_back(item);
    }
    if (out.items.empty())
        throw style_error("no symbols are in the group " + std::string(g));
    return out;
}

style
apply(named_style const& c, std::source_location const& where)
{
    style out;
    style_item item;
    item.applies = &c;
    item.written_at = where;
    out.items.push_back(item);
    return out;
}

style
carry(style s)
{
    for (style_item& i : s.items)
        i.is_carried = true;
    return s;
}

named_style::named_style(char const* name, style definition)
    : symbol_base(name, kind::style)
{
    default_style = std::make_shared<style const>(std::move(definition));
}

// MEMO KEYS

namespace {

bool
same_key(memo_key const& a, memo_key const& b)
{
    if (a.hash != b.hash || a.what != b.what || a.p != b.p
        || a.nargs != b.nargs)
    {
        return false;
    }
    for (int i = 0; i < a.nargs; ++i)
    {
        if (!(a.args[i] == b.args[i]))
            return false;
    }
    return true;
}

} // namespace

namespace {

void
combine(std::size_t& h, std::size_t x)
{
    h ^= x + 0x9e3779b97f4a7c15ull + (h << 6) + (h >> 2);
}

std::size_t
hash_double(double x)
{
    std::uint64_t bits;
    std::memcpy(&bits, &x, sizeof bits);
    return std::size_t(bits);
}

std::size_t
hash_value(value const& v)
{
    std::size_t h = std::size_t(v.k);
    combine(h, hash_double(v.n));
    combine(h, hash_double(v.c.L));
    combine(h, hash_double(v.c.a));
    combine(h, hash_double(v.c.b));
    combine(h, hash_double(v.c.A));
    return h;
}

} // namespace

namespace {

memo_key
make_key(symbol_base const* s, part p, value const* args, int nargs)
{
    memo_key k;
    k.what = s;
    k.p = p;
    k.nargs = std::uint8_t(nargs);
    k.args = args;
    std::size_t h = s->id * std::size_t(16) + std::size_t(p);
    for (int i = 0; i < nargs; ++i)
        combine(h, hash_value(args[i]));
    // Mix the bits, since the table only uses the low ones.
    std::uint64_t x = h * 0x9e3779b97f4a7c15ull;
    k.hash = x ^ (x >> 32);
    return k;
}

} // namespace

void
memo_table::add(memo_entry e)
{
    if (e.key.nargs > 0)
    {
        // The key refers to the caller's arguments, so keep a copy.
        auto copy = std::make_unique<value[]>(e.key.nargs);
        std::copy(e.key.args, e.key.args + e.key.nargs, copy.get());
        e.key.args = copy.get();
        args.push_back(std::move(copy));
    }
    if (entries.size() >= buckets.size())
    {
        std::size_t const n = buckets.empty() ? 16 : buckets.size() * 2;
        buckets.assign(n, -1);
        entries.reserve(n);
        for (std::size_t i = 0; i < entries.size(); ++i)
        {
            std::int32_t& b = buckets[entries[i].key.hash & (n - 1)];
            entries[i].next = b;
            b = std::int32_t(i);
        }
    }
    std::int32_t& b = buckets[e.key.hash & (buckets.size() - 1)];
    e.next = b;
    b = std::int32_t(entries.size());
    entries.push_back(e);
}

// COUNTERS

stats the_counters;

// SCOPES

namespace {

// Return the definition at item `i` of `x`, or the one that it goes back to.
def_site
site_at(symbol_base const* s, scope const* x, int i)
{
    if (x->items[std::size_t(i)].is_reset)
        return x == x->root ? def_site{} : lookup(s, x->root->window);
    return {const_cast<scope*>(x), i};
}

} // namespace

def_site
lookup(symbol_base const* s, scope const* sc)
{
    for (scope const* x = sc; x; x = x->parent)
    {
        if (!x->defines.intersects(s->bit))
            continue;
        for (int i = int(x->item_symbols.size()); i-- > 0;)
        {
            if (x->item_symbols[i] == s)
                return site_at(s, x, i);
        }
    }
    return {};
}

node const*
definition(symbol_base const* s, def_site d)
{
    node const* n = d.where ? d.where->items[d.pos].def : s->body;
    if (!n)
        throw style_error(std::string(s->name) + " has no definition");
    return n;
}

def_site
previous_site(symbol_base const* s, def_site d)
{
    if (!d.where)
    {
        throw style_error(
            std::string(s->name) + " has no previous definition");
    }
    for (int i = d.pos; i-- > 0;)
    {
        if (d.where->item_symbols[i] == s)
            return site_at(s, d.where, i);
    }
    return lookup(s, d.where->parent);
}

namespace {

bool
same_item(style_item const& a, style_item const& b)
{
    if (a.sym != b.sym || a.is_previous != b.is_previous
        || a.is_reset != b.is_reset || a.is_carried != b.is_carried
        || a.applies != b.applies || a.nested != b.nested)
    {
        return false;
    }
    if (a.def == b.def)
        return true;
    // Constants that were set at run time are compared by value.
    return a.owned && b.owned && a.def->o == b.def->o && a.def->v == b.def->v;
}

std::size_t
hash_items(std::vector<style_item> const& items, bool is_base)
{
    std::size_t h = is_base ? 1 : 0;
    for (style_item const& i : items)
    {
        combine(h, std::hash<void const*>()(i.sym));
        combine(h, std::hash<void const*>()(i.nested.get()));
        combine(h, std::hash<void const*>()(i.applies));
        if (i.owned)
            combine(h, hash_value(i.def->v));
        else
            combine(h, std::hash<void const*>()(i.def));
    }
    return h;
}

void
fill_scope(scope& s, std::vector<style_item> items, bool is_base)
{
    s.items = std::move(items);
    for (style_item const& i : s.items)
    {
        s.item_symbols.push_back(i.sym);
        s.defines |= i.sym->bit;
    }
    static std::uint32_t last_serial = 0;
    s.serial = ++last_serial;
    s.is_base = is_base;
    if (is_base)
        s.defines |= base_bit;
    if (s.parent)
    {
        s.depth = s.parent->depth + 1;
        s.root = s.parent->root;
        s.base = is_base ? &s : s.parent->base;
    }
    else
    {
        s.root = &s;
        s.base = &s;
    }
    ++counters().scopes;
}

scope*
find_child(
    scope const* parent,
    std::vector<style_item> const& items,
    bool is_base,
    std::size_t hash)
{
    for (std::size_t i = 0; i < parent->child_hashes.size(); ++i)
    {
        if (parent->child_hashes[i] != hash)
            continue;
        scope* const c = parent->children[i].get();
        if (c->is_base == is_base
            && std::equal(
                c->items.begin(),
                c->items.end(),
                items.begin(),
                items.end(),
                same_item))
        {
            return c;
        }
    }
    return nullptr;
}

scope*
intern(
    scope* parent,
    std::vector<style_item> const& items,
    bool is_base,
    char const* label)
{
    std::size_t const h = hash_items(items, is_base);
    if (scope* const c = find_child(parent, items, is_base, h))
        return c;
    auto child = std::make_unique<scope>();
    child->parent = parent;
    child->label = label;
    fill_scope(*child, items, is_base);
    parent->children.push_back(std::move(child));
    parent->child_hashes.push_back(h);
    return parent->children.back().get();
}

// Return the style that `d` defines `c` as.
style const&
style_of(symbol_base const* c, def_site d)
{
    style const* const s = d.where ? d.where->items[d.pos].nested.get()
                                   : c->default_style.get();
    if (!s)
        throw style_error(std::string(c->name) + " isn't defined as a style");
    return *s;
}

// Append the items of `s`, which is being entered in `parent`, to `out`,
// with the items that the ones that stand for others stand for. If `s` is
// the definition of a named style, that's `named`, and it's defined at `d`.
void
expand(
    scope* parent,
    symbol_base const* named,
    def_site d,
    style const& s,
    std::vector<style_item>& out,
    bool& is_base,
    int depth = 0)
{
    if (depth > 16)
        throw style_error("a named style applies itself");
    is_base = is_base || s.is_base;
    for (style_item const& item : s.items)
    {
        if (item.applies)
        {
            def_site const a = lookup(item.applies, parent);
            expand(
                parent,
                item.applies,
                a,
                style_of(item.applies, a),
                out,
                is_base,
                depth + 1);
            continue;
        }
        if (item.is_previous && !named)
        {
            throw style_error(
                "previous can only start the definition of a named style");
        }
        if (!item.is_previous)
        {
            out.push_back(item);
            continue;
        }
        def_site const p = previous_site(named, d);
        expand(parent, named, p, style_of(named, p), out, is_base, depth + 1);
    }
}

} // namespace

scope*
enter(scope* parent, style const& s, char const* label)
{
    bool const applies_any
        = std::any_of(s.items.begin(), s.items.end(), [](style_item const& i) {
              return i.applies != nullptr;
          });
    std::vector<style_item> items;
    bool is_base = false;
    if (!applies_any)
    {
        // (This only checks the style.)
        for (style_item const& i : s.items)
        {
            if (i.is_previous)
                expand(parent, nullptr, {}, s, items, is_base);
        }
        return intern(parent, s.items, s.is_base, label);
    }
    // What a style means in a scope never changes, so entering it again is a
    // lookup.
    std::size_t const h = hash_items(s.items, s.is_base);
    for (scope::applied_entry const& a : parent->applied)
    {
        if (a.hash == h && a.is_base == s.is_base
            && std::equal(
                a.items.begin(),
                a.items.end(),
                s.items.begin(),
                s.items.end(),
                same_item))
        {
            return a.result;
        }
    }
    expand(parent, nullptr, {}, s, items, is_base);
    scope* const result = intern(parent, items, is_base, label);
    parent->applied.push_back({h, s.is_base, s.items, result});
    return result;
}

scope*
enter(scope* parent, named_style const& c)
{
    // What a named style means in a scope never changes, so entering it again
    // is a lookup.
    for (auto const& [entered, result] : parent->entered)
    {
        if (entered == &c)
            return result;
    }
    def_site const d = lookup(&c, parent);
    std::vector<style_item> items;
    bool is_base = false;
    expand(parent, &c, d, style_of(&c, d), items, is_base);
    scope* const result = intern(parent, items, is_base, c.name);
    parent->entered.push_back({&c, result});
    return result;
}

scope*
enter_popup_base(scope* declared)
{
    scope* const b = declared->base;
    std::vector<std::pair<symbol_base const*, value>> carried;
    for (scope* x = declared; x != b; x = x->parent)
    {
        for (style_item const& i : x->items)
        {
            auto const is_known
                = [&](auto const& c) { return c.first == i.sym; };
            if (!i.is_carried
                || std::any_of(carried.begin(), carried.end(), is_known))
            {
                continue;
            }
            if (i.sym->is_recipe
                || (i.sym->k != kind::color && i.sym->k != kind::number))
            {
                throw style_error(
                    std::string(
                        "popups can only keep colors and numbers, not ")
                    + i.sym->name);
            }
            carried.push_back(
                {i.sym, evaluate(ref_expr(i.sym), part::whole, x)});
        }
    }
    // Popups that keep the same values share a scope, whatever order the
    // values were set in.
    std::sort(
        carried.begin(), carried.end(), [](auto const& x, auto const& y) {
            return x.first->id < y.first->id;
        });
    style out;
    for (auto const& [s, v] : carried)
    {
        if (!(v == evaluate(ref_expr(s), part::whole, b)))
            out = out + carry(set_value(*s, v, {}));
    }
    return out.items.empty() ? b : enter(b, out, "carried");
}

namespace {

struct root_entry
{
    std::string key;
    std::unique_ptr<scope> root;
};

std::vector<root_entry>&
roots()
{
    static std::vector<root_entry> list;
    return list;
}

} // namespace

scope*
find_root(std::string const& key)
{
    auto& list = roots();
    for (std::size_t i = 0; i < list.size(); ++i)
    {
        if (list[i].key == key)
        {
            // Move it to the front, as the most recently used.
            std::rotate(list.begin(), list.begin() + i, list.begin() + i + 1);
            return list.front().root->window;
        }
    }
    return nullptr;
}

scope*
make_root(
    std::vector<style> const& theme,
    style const& window,
    std::string const& key)
{
    if (scope* const found = find_root(key))
        return found;
    auto& list = roots();
    std::vector<style_item> items;
    for (style const& s : theme)
    {
        for (style_item const& item : s.items)
        {
            if (item.is_previous || item.applies)
            {
                throw style_error(
                    "a theme's styles can only redefine symbols");
            }
            items.push_back(item);
        }
    }
    auto root = std::make_unique<scope>();
    root->label = "theme";
    fill_scope(*root, std::move(items), true);
    root->window = enter(root.get(), window, "window");
    list.insert(list.begin(), root_entry{key, std::move(root)});
    // Keep a few themes, so that switching back is cheap.
    if (list.size() > 8)
        list.pop_back();
    return list.front().root->window;
}

void
clear_store()
{
    roots().clear();
}

namespace {

int
count_below(scope const& s)
{
    int n = 1;
    for (auto const& c : s.children)
        n += count_below(*c);
    return n;
}

} // namespace

int
count_scopes()
{
    int n = 0;
    for (auto const& r : roots())
        n += count_below(*r.root);
    return n;
}

// RESOLUTION

namespace {

std::uint32_t const common_states = 0xffff;

struct lexical;

// an argument that hasn't been evaluated, with where it was written
struct closure
{
    node const* n;
    lexical const* lex;
};

// what a formula's text refers to: the definition that it's part of (for
// `previous` and `outer`) and the arguments of the call that it's in
struct lexical
{
    symbol_base const* sym = nullptr;
    def_site def;
    bool has_def = false;
    // the group that this was written for, if it isn't that of `sym`
    std::uint32_t group = 0;
    value const* values = nullptr;
    // what each of those values was worked out from, if it's known
    symbol_mask const* value_deps = nullptr;
    // the arguments as they were written (see `question`), if they're known
    node const* const* written = nullptr;
    closure const* closures = nullptr;
    int nargs = 0;
};

// what's been read so far while computing a result
struct tracker
{
    symbol_mask deps;
    std::uint32_t states_read = 0;
};

struct env
{
    scope* cur;
    std::uint32_t states;
    tracker* t;
    // the group of the component that's in those states
    std::uint32_t group = 0;
};

// Return `e` as the formulas of `s` see it. A component's own states only mean
// something in its own group, so they're off in any other.
env
seen_by(symbol_base const* s, env const& e)
{
    env out = e;
    if (s->group != e.group)
        out.states &= common_states;
    return out;
}

// a result that's being computed, within the one that needs it
struct computation
{
    memo_key const* key;
    scope const* where;
    computation const* needed_by;
};

computation const* innermost = nullptr;

// Make `c` the innermost computation for as long as this lives.
struct computing
{
    computing(computation const* c) : previous(innermost)
    {
        innermost = c;
    }
    ~computing()
    {
        innermost = previous;
    }
    computing(computing const&) = delete;

    computation const* previous;
};

int call_depth = 0;

value
eval(node const* n, part p, env& e, lexical const* l);

value
number(double x)
{
    value v;
    v.k = kind::number;
    v.n = x;
    return v;
}

value
colored(color const& c)
{
    value v;
    v.k = kind::color;
    v.c = c;
    return v;
}

void
need_whole(part p, node const* n)
{
    if (p != part::whole)
    {
        throw style_error(
            std::string("a paint is needed, but this has no ") + part_name(p)
            + ": " + show(n));
    }
}

void
need_paint(part p, node const* n)
{
    if (p == part::whole)
    {
        throw style_error(
            "a paint was used where a color or a number is needed: "
            + show(n));
    }
}

double
num(value const& v, node const* n)
{
    if (v.k != kind::number)
        throw style_error("a number is needed here: " + show(n));
    return v.n;
}

color
col(value const& v, node const* n)
{
    if (v.k != kind::color)
        throw style_error("a color is needed here: " + show(n));
    return v.c;
}

value
whole(node const* n, env& e, lexical const* l)
{
    return eval(n, part::whole, e, l);
}

std::string
key_name(memo_key const& k)
{
    std::string name = k.what->name;
    if (k.nargs > 0)
    {
        name += "(";
        for (int i = 0; i < k.nargs; ++i)
        {
            if (i)
                name += ", ";
            name += k.args[i].k == kind::color ? text_of(k.args[i].c)
                                               : std::to_string(k.args[i].n);
        }
        name += ")";
    }
    if (k.p != part::whole)
        name += std::string(".") + part_name(k.p);
    return name;
}

// Find the kept result for `key` that's valid in `e`, if there is one.
//
// A result is kept in the innermost scope that defines anything it read, so
// it's valid here unless a scope inside that one (up to this one) redefines
// something that it read.
memo_entry const*
find_result(memo_key const& key, env const& e)
{
    symbol_mask redefined;
    for (scope const* s = e.cur; s; s = s->parent)
    {
        for (std::int32_t i = s->memo.first(key.hash); i >= 0;)
        {
            memo_entry const& m = s->memo.entries[i];
            if (same_key(m.key, key)
                && (e.states & m.states_read) == m.state_values
                && !m.deps.intersects(redefined))
            {
                return &m;
            }
            i = m.next;
        }
        redefined |= s->defines;
    }
    return nullptr;
}

[[noreturn]] void
report_cycle(computation const* first, memo_key const& key)
{
    std::string path = key_name(key);
    for (computation const* c = innermost;; c = c->needed_by)
    {
        path = key_name(*c->key) + " -> " + path;
        if (c == first)
            break;
    }
    throw style_error("this would be a cycle: " + path);
}

// Return the result for `key` in `e`, computing it with `compute` if there's
// no kept result that's valid here.
template<class Compute>
value
memoized(memo_key const& key, env& e, Compute&& compute)
{
    if (memo_entry const* m = find_result(key, e))
    {
        ++counters().reused;
        e.t->deps |= m->deps;
        e.t->states_read |= m->states_read;
        return m->v;
    }
    for (computation const* c = innermost; c; c = c->needed_by)
    {
        if (c->where == e.cur && same_key(*c->key, key))
            report_cycle(c, key);
    }

    tracker t;
    memo_entry m;
    {
        computation const c{&key, e.cur, innermost};
        computing const guard(&c);
        env inner{e.cur, e.states, &t, e.group};
        m.v = compute(inner);
    }
    ++counters().computed;
    m.key = key;
    m.deps = t.deps;
    m.states_read = t.states_read;
    m.state_values = e.states & t.states_read;
    e.t->deps |= t.deps;
    e.t->states_read |= t.states_read;

    scope* home = e.cur;
    while (home->parent && !home->defines.intersects(t.deps))
        home = home->parent;
    home->memo.add(m);
    return m.v;
}

value
eval_symbol(symbol_base const* s, part p, env& e, node const* n)
{
    if (s->is_recipe)
    {
        throw style_error(
            std::string(s->name) + " is a recipe, so it has to be called");
    }
    if (s->k == kind::style)
    {
        throw style_error(std::string(s->name) + " is a style, not a value");
    }
    if (s->k == kind::paint)
        need_paint(p, n);
    else
        need_whole(p, n);
    env seen = seen_by(s, e);
    return memoized(make_key(s, p, nullptr, 0), seen, [&](env& inner) {
        def_site const d = lookup(s, inner.cur);
        inner.t->deps |= s->bit;
        lexical lx;
        lx.sym = s;
        lx.def = d;
        lx.has_def = true;
        return eval(definition(s, d), p, inner, &lx);
    });
}

// Does a parameter appear in `n` inside a form that evaluates it somewhere
// else? If so, the call can't be keyed by the values of its arguments.
bool
escapes(node const* n, bool inside)
{
    if (n->escapes[inside] >= 0)
        return n->escapes[inside] != 0;
    bool r = false;
    if (n->o == op::param)
        r = inside;
    else
    {
        bool const moves
            = n->o == op::outer || n->o == op::base || n->o == op::theme
           || n->o == op::in_dark || n->o == op::in_light;
        for (node const* a : n->args)
            r = r || escapes(a, inside || moves);
    }
    n->escapes[inside] = r;
    return r;
}

// Does `n` use the definition that it replaces?
bool
mentions_previous(node const* n)
{
    if (n->mentions_previous < 0)
    {
        bool r = n->o == op::previous;
        for (node const* a : n->args)
            r = r || mentions_previous(a);
        n->mentions_previous = r;
    }
    return n->mentions_previous != 0;
}

// Can a call to `s`, defined at `d`, be keyed by the values of its
// arguments?
bool
keyed_by_values(symbol_base const* s, def_site d)
{
    for (kind k : s->params)
    {
        if (k != kind::number && k != kind::color)
            return false;
    }
    for (int guard = 0; guard < 32; ++guard)
    {
        node const* body = definition(s, d);
        if (escapes(body, false))
            return false;
        if (!mentions_previous(body))
            return true;
        d = previous_site(s, d);
    }
    return false;
}

value
eval_call(node const* n, part p, env& e, lexical const* l)
{
    symbol_base const* s = n->sym;
    if (n->partial)
    {
        throw style_error(
            std::string(s->name) + " is missing an argument: " + show(n));
    }
    if (int(n->args.size()) != s->arity)
    {
        throw style_error(
            std::string(s->name) + " takes " + std::to_string(s->arity)
            + " arguments: " + show(n));
    }
    def_site const d = lookup(s, e.cur);
    if (keyed_by_values(s, d) && s->arity <= 4)
    {
        value args[4];
        symbol_mask deps[4];
        for (int i = 0; i < s->arity; ++i)
        {
            tracker t;
            env inner{e.cur, e.states, &t, e.group};
            args[i] = whole(n->args[i], inner, l);
            deps[i] = t.deps;
            e.t->deps |= t.deps;
            e.t->states_read |= t.states_read;
            if (args[i].k != s->params[i])
            {
                throw style_error(
                    std::string("argument ") + std::to_string(i + 1) + " of "
                    + s->name + " has the wrong type: " + show(n));
            }
        }
        memo_key const key = make_key(s, p, args, s->arity);
        env seen = seen_by(s, e);
        return memoized(key, seen, [&](env& inner) {
            inner.t->deps |= s->bit;
            // The result is only useful where its arguments are, so it's kept
            // no further out than what they were worked out from. Otherwise,
            // the results for every value that something has had would collect
            // in the outermost scope.
            for (int i = 0; i < s->arity; ++i)
                inner.t->deps |= deps[i];
            lexical lx;
            lx.sym = s;
            lx.def = d;
            lx.has_def = true;
            lx.values = args;
            lx.value_deps = deps;
            lx.nargs = s->arity;
            return eval(definition(s, d), p, inner, &lx);
        });
    }
    // Otherwise, the arguments are evaluated where they're used.
    e.t->deps |= s->bit;
    closure args[8];
    for (int i = 0; i < s->arity && i < 8; ++i)
        args[i] = {n->args[i], l};
    lexical lx;
    lx.sym = s;
    lx.def = d;
    lx.has_def = true;
    lx.closures = args;
    lx.nargs = s->arity;
    if (++call_depth > 100)
    {
        call_depth = 0;
        throw style_error(
            std::string("recipes are nested too deeply (does ") + s->name
            + " call itself?)");
    }
    value v;
    try
    {
        v = eval(definition(s, d), p, e, &lx);
    }
    catch (...)
    {
        --call_depth;
        throw;
    }
    --call_depth;
    return v;
}

// Evaluate `x` in `target`, as a constant, with every state off.
value
eval_elsewhere(node const* x, part p, scope* target, lexical const* l)
{
    tracker t;
    env inner{target, 0, &t};
    return eval(x, p, inner, l);
}

} // namespace

scope*
forced_scope(scope* cur, int is_dark)
{
    if (!cur->forced[is_dark])
    {
        if (!the_mode_symbol)
            throw style_error("no symbol is declared as the mode");
        cur->forced[is_dark] = enter(
            cur,
            set_value(*the_mode_symbol, number(is_dark), {}),
            is_dark ? "dark mode (forced)" : "light mode (forced)");
    }
    return cur->forced[is_dark];
}

namespace {

value
eval_paint_part(node const* n, part p, env& e, lexical const* l)
{
    need_paint(p, n);
    auto const& a = n->args;
    switch (n->o)
    {
        case op::paint:
            switch (p)
            {
                case part::fill:
                case part::fill_start:
                case part::fill_end:
                    return colored(col(whole(a[0], e, l), a[0]));
                case part::text:
                    if (a.size() > 1)
                        return colored(col(whole(a[1], e, l), a[1]));
                    {
                        ++counters().ops;
                        return colored(on_color(col(whole(a[0], e, l), a[0])));
                    }
                case part::border:
                    return colored(color{0, 0, 0, 0});
                default:
                    return number(0);
            }
        case op::with_border:
            if (p == part::border)
                return colored(col(whole(a[1], e, l), a[1]));
            if (p == part::border_width)
            {
                double const w = num(eval(a[0], p, e, l), a[0]);
                return number(w == 0 ? 1 : w);
            }
            return eval(a[0], p, e, l);
        case op::with_border_width:
            if (p == part::border_width)
                return number(num(whole(a[1], e, l), a[1]));
            return eval(a[0], p, e, l);
        case op::with_gradient:
            switch (p)
            {
                case part::fill:
                    ++counters().ops;
                    return colored(mix(
                        col(eval(a[0], part::fill, e, l), a[0]),
                        col(whole(a[1], e, l), a[1]),
                        0.5));
                case part::fill_start:
                    return eval(a[0], part::fill, e, l);
                case part::fill_end:
                    return colored(col(whole(a[1], e, l), a[1]));
                case part::angle:
                    return number(num(whole(a[2], e, l), a[2]));
                case part::gradient:
                    return number(1);
                default:
                    return eval(a[0], p, e, l);
            }
        case op::with_text:
            if (p == part::text)
                return colored(col(whole(a[1], e, l), a[1]));
            return eval(a[0], p, e, l);
        default:
            return number(0);
    }
}

value
run_operation(node const* n, value const* v);

value
eval_operation(node const* n, part p, env& e, lexical const* l)
{
    need_whole(p, n);
    auto const& a = n->args;
    value v[4];
    for (std::size_t i = 0; i < a.size() && i < 4; ++i)
        v[i] = whole(a[i], e, l);
    ++counters().ops;
    stats& st = counters();
    if (!st.time_ops)
        return run_operation(n, v);
    auto const t0 = std::chrono::steady_clock::now();
    value const r = run_operation(n, v);
    st.op_seconds[int(n->o)]
        += std::chrono::duration<double>(std::chrono::steady_clock::now() - t0)
               .count();
    ++st.op_count[int(n->o)];
    return r;
}

value
run_operation(node const* n, value const* v)
{
    auto const& a = n->args;
    auto N = [&](int i) { return num(v[i], a[i]); };
    auto C = [&](int i) { return col(v[i], a[i]); };
    switch (n->o)
    {
        case op::add:
            return number(N(0) + N(1));
        case op::sub:
            return number(N(0) - N(1));
        case op::mul:
            return number(N(0) * N(1));
        case op::div:
            return number(N(0) / N(1));
        case op::mix:
            return colored(mix(C(0), C(1), N(2)));
        case op::tint:
            return colored(tint(C(0), C(1), N(2)));
        case op::oklch:
            return colored(lch(N(0), N(1), N(2)));
        case op::chroma:
            return number(chroma_of(C(0)));
        case op::hue:
            return number(hue_of(C(0)));
        case op::lightness:
            return number(C(0).L);
        case op::pow:
            return number(std::pow(N(0), N(1)));
        case op::min:
            return number(std::min(N(0), N(1)));
        case op::max:
            return number(std::max(N(0), N(1)));
        case op::on:
            return colored(on_color(C(0)));
        case op::lighten:
            return colored(with_lightness(C(0), C(0).L + N(1)));
        case op::darken:
            return colored(with_lightness(C(0), C(0).L - N(1)));
        case op::set_lightness:
            return colored(with_lightness(C(0), N(1)));
        case op::shift: {
            color const c = C(0);
            return colored(with_lightness(c, c.L + (C(2).L - C(1).L) * N(3)));
        }
        case op::contrast:
            return colored(ensure_contrast(C(0), C(1), N(2)));
        case op::away:
            return colored(away_from(C(0), C(1), N(2)));
        case op::separate:
            return colored(separate_from(C(0), C(1), N(2)));
        case op::alpha: {
            color c = C(0);
            c.A = N(1);
            return colored(c);
        }
        case op::scale_chroma: {
            color c = C(0);
            c.a *= N(1);
            c.b *= N(1);
            return colored(c);
        }
        default:
            throw style_error("unknown operation: " + show(n));
    }
}

value
eval(node const* n, part p, env& e, lexical const* l)
{
    switch (n->o)
    {
        case op::number:
        case op::color:
            need_whole(p, n);
            return n->v;
        case op::state: {
            need_whole(p, n);
            auto const bit = std::uint32_t(n->v.n);
            // (A recipe whose arguments are evaluated where they're used sees
            // the states as they are, so this checks who wrote the formula.)
            if ((bit & ~common_states)
                && (!l || (l->group ? l->group : l->sym->group) != e.group))
            {
                return number(0);
            }
            e.t->states_read |= bit;
            return number((e.states & bit) ? 1 : 0);
        }
        case op::ref:
            return eval_symbol(n->sym, p, e, n);
        case op::param: {
            if (!l || n->index >= l->nargs)
                throw style_error("a parameter was used outside a recipe");
            if (l->values)
            {
                need_whole(p, n);
                if (l->value_deps)
                    e.t->deps |= l->value_deps[n->index];
                return l->values[n->index];
            }
            closure const& c = l->closures[n->index];
            return eval(c.n, p, e, c.lex);
        }
        case op::call:
            return eval_call(n, p, e, l);
        case op::previous: {
            if (!l || !l->has_def)
            {
                throw style_error(
                    "previous only means something in a definition");
            }
            lexical lx = *l;
            lx.def = previous_site(l->sym, l->def);
            return eval(definition(l->sym, lx.def), p, e, &lx);
        }
        case op::outer: {
            if (!l || !l->has_def || !l->def.where || !l->def.where->parent)
            {
                throw style_error(
                    "outer() needs a surrounding scope: " + show(n));
            }
            return eval_elsewhere(n->args[0], p, l->def.where->parent, l);
        }
        case op::base:
            e.t->deps |= base_bit;
            return eval_elsewhere(n->args[0], p, e.cur->base, l);
        case op::theme:
            return eval_elsewhere(n->args[0], p, e.cur->root, l);
        case op::in_dark:
        case op::in_light: {
            scope* const f = forced_scope(e.cur, n->o == op::in_dark);
            tracker t;
            env inner{f, e.states, &t, e.group};
            value const v = eval(n->args[0], p, inner, l);
            // What it read resolves the same way here, apart from the mode.
            t.deps.bits[0] &= ~mode_bit.bits[0];
            e.t->deps |= t.deps;
            e.t->states_read |= t.states_read;
            return v;
        }
        case op::get:
            need_whole(p, n);
            return eval(n->args[0], n->get, e, l);
        case op::if_: {
            double const c = num(whole(n->args[0], e, l), n->args[0]);
            return eval(c != 0 ? n->args[1] : n->args[2], p, e, l);
        }
        case op::paint:
        case op::with_border:
        case op::with_border_width:
        case op::with_gradient:
        case op::with_text:
            if (n->partial)
                throw style_error("this has to follow |: " + show(n));
            return eval_paint_part(n, p, e, l);
        case op::when:
            throw style_error("when() has to follow |: " + show(n));
        default:
            if (n->partial)
                throw style_error("this has to follow |: " + show(n));
            return eval_operation(n, p, e, l);
    }
}

} // namespace

namespace {

// Return the group of the component that `e` is asked for. (That's only known
// if it's one of the component's own symbols.)
std::uint32_t
group_of(expr e)
{
    return e.n->o == op::ref ? e.n->sym->group : 0;
}

} // namespace

bool use_reference = false;

namespace {

// Evaluate part `p` of `e`, and report the states that it read.
value
evaluate_tracked(
    expr e, part p, scope* s, std::uint32_t states, std::uint32_t& states_read)
{
    if (!use_reference)
    {
        try
        {
            return fast_evaluate(e, p, s, states, states_read);
        }
        catch (fast_failure)
        {
            ++counters().fallbacks;
        }
    }
    tracker t;
    env x{s, states, &t, group_of(e)};
    innermost = nullptr;
    call_depth = 0;
    value const v = eval(e.n, p, x, nullptr);
    states_read |= t.states_read;
    return v;
}

} // namespace

value
evaluate(expr e, part p, scope* s, std::uint32_t states)
{
    std::uint32_t states_read = 0;
    return evaluate_tracked(e, p, s, states, states_read);
}

namespace {

look const&
reference_pick(scope* s, symbol_base const& field, std::uint32_t states)
{
    if (std::size_t(field.id) >= s->looks.size())
        s->looks.resize(field.id + 1);
    for (auto const& l : s->looks[field.id])
    {
        if ((states & l->states_read) == l->state_values)
            return *l;
    }

    auto l = std::make_unique<look>();
    tracker t;
    env x{s, states, &t, field.group};
    innermost = nullptr;
    call_depth = 0;
    expr const e = ref_expr(&field);
    auto get = [&](part p) { return eval(e.n, p, x, nullptr); };
    if (field.k == kind::paint)
    {
        l->gradient = get(part::gradient).n != 0;
        l->fill = get(part::fill).c;
        l->fill_start = l->fill_end = l->fill;
        if (l->gradient)
        {
            l->fill_start = get(part::fill_start).c;
            l->fill_end = get(part::fill_end).c;
            l->angle = get(part::angle).n;
        }
        l->text = get(part::text).c;
        l->border = get(part::border).c;
        l->border_width = get(part::border_width).n;
        l->fill_start_rgb = to_rgb8(l->fill_start);
        l->fill_end_rgb
            = l->gradient ? to_rgb8(l->fill_end) : l->fill_start_rgb;
        l->text_rgb = to_rgb8(l->text);
        l->border_rgb = to_rgb8(l->border);
    }
    else
    {
        value const v = get(part::whole);
        l->number = v.n;
        l->fill = l->fill_start = l->fill_end = v.c;
        if (v.k == kind::color)
            l->fill_start_rgb = l->fill_end_rgb = to_rgb8(v.c);
    }
    l->states_read = t.states_read;
    l->state_values = states & t.states_read;
    ++counters().looks;
    // (Evaluating can't have added looks to this scope, but it can have added
    // scopes.)
    s->looks[field.id].push_back(std::move(l));
    return *s->looks[field.id].back();
}

look const&
untimed_pick(scope* s, symbol_base const& field, std::uint32_t states)
{
    if (!use_reference)
    {
        try
        {
            return fast_pick(s, field, states);
        }
        catch (fast_failure)
        {
            ++counters().fallbacks;
        }
    }
    return reference_pick(s, field, states);
}

} // namespace

look const&
pick(scope* s, symbol_base const& field, std::uint32_t states)
{
    stats& st = counters();
    if (!st.time_looks)
        return untimed_pick(s, field, states);
    std::uint64_t const looks_before = st.looks;
    auto const t0 = std::chrono::steady_clock::now();
    look const& l = untimed_pick(s, field, states);
    if (st.looks != looks_before)
    {
        double const seconds = std::chrono::duration<double>(
                                   std::chrono::steady_clock::now() - t0)
                                   .count();
        st.look_seconds += seconds;
        if (seconds > st.slowest_look)
        {
            st.slowest_look = seconds;
            st.slowest_field = &field;
        }
    }
    return l;
}

void
evaluate_states(
    expr e,
    part p,
    scope* s,
    std::uint32_t const* states,
    int count,
    value* results)
{
    std::uint32_t read[32];
    if (count > 32)
        throw style_error("too many combinations of states");
    for (int i = 0; i < count; ++i)
    {
        int same = 0;
        while (same < i && ((states[same] ^ states[i]) & read[same]) != 0)
            ++same;
        if (same < i)
        {
            results[i] = results[same];
            read[i] = read[same];
            continue;
        }
        read[i] = 0;
        results[i] = evaluate_tracked(e, p, s, states[i], read[i]);
    }
}

color
eval_color(expr e, scope* s, std::uint32_t states)
{
    value const v = evaluate(e, part::whole, s, states);
    if (v.k != kind::color)
        throw style_error("a color is needed: " + show(e.n));
    return v.c;
}

double
eval_number(expr e, scope* s, std::uint32_t states)
{
    value const v = evaluate(e, part::whole, s, states);
    if (v.k != kind::number)
        throw style_error("a number is needed: " + show(e.n));
    return v.n;
}

color
eval_part(expr e, part p, scope* s, std::uint32_t states)
{
    value const v = evaluate(e, p, s, states);
    if (v.k != kind::color)
        throw style_error("a color is needed: " + show(e.n));
    return v.c;
}

// SHOWING FORMULAS

char const*
op_name(op o)
{
    switch (o)
    {
        case op::outer:
            return "outer";
        case op::base:
            return "base";
        case op::theme:
            return "theme";
        case op::in_dark:
            return "dark";
        case op::in_light:
            return "light";
        case op::paint:
            return "paint";
        case op::with_border:
            return "with_border";
        case op::with_border_width:
            return "with_border_width";
        case op::with_gradient:
            return "with_gradient";
        case op::with_text:
            return "with_text";
        case op::when:
            return "when";
        case op::mix:
            return "mix";
        case op::tint:
            return "tint";
        case op::oklch:
            return "oklch";
        case op::chroma:
            return "chroma";
        case op::hue:
            return "hue";
        case op::lightness:
            return "lightness";
        case op::pow:
            return "pow";
        case op::min:
            return "min";
        case op::max:
            return "max";
        case op::on:
            return "on";
        case op::lighten:
            return "lighten";
        case op::darken:
            return "darken";
        case op::set_lightness:
            return "set_lightness";
        case op::shift:
            return "shift";
        case op::contrast:
            return "contrast";
        case op::away:
            return "away";
        case op::separate:
            return "separate";
        case op::alpha:
            return "alpha";
        case op::scale_chroma:
            return "scale_chroma";
        case op::add:
            return "add";
        case op::sub:
            return "sub";
        case op::mul:
            return "mul";
        case op::div:
            return "div";
        default:
            return "?";
    }
}

namespace {

// what the parameters in the formula that's being shown stand for, if that's
// known
lexical const* showing_in = nullptr;

// Show parameters as what they stand for in `l` for as long as this lives.
struct showing
{
    showing(lexical const* l) : previous(showing_in)
    {
        showing_in = l;
    }
    ~showing()
    {
        showing_in = previous;
    }
    showing(showing const&) = delete;

    lexical const* previous;
};

// Return the argument that the parameter `n` stands for, if it's known as a
// formula.
closure
argument_of(node const* n, lexical const* l)
{
    if (!l || n->index >= l->nargs)
        return {nullptr, nullptr};
    if (l->closures)
        return l->closures[n->index];
    return {l->written ? l->written[n->index] : nullptr, nullptr};
}

std::string
param_text(node const* n)
{
    lexical const* const l = showing_in;
    if (closure const a = argument_of(n, l); a.n)
    {
        showing const there(a.lex);
        return show(a.n);
    }
    if (l && l->values && n->index < l->nargs)
        return show(l->values[n->index]);
    return "$" + std::to_string(n->index + 1);
}

std::string
number_text(double x)
{
    char buffer[32];
    std::snprintf(buffer, sizeof buffer, "%.4g", x);
    return buffer;
}

std::string
args_text(node const* n, std::size_t from)
{
    std::string s;
    for (std::size_t i = from; i < n->args.size(); ++i)
    {
        if (i > from)
            s += ", ";
        s += show(n->args[i]);
    }
    return s;
}

// Return how tightly the text for `n` holds together, from 0 (`a | b`) to 3 (a
// name or a call).
int
tightness(node const* n)
{
    switch (n->o)
    {
        case op::if_:
            return 0;
        case op::add:
        case op::sub:
            return 1;
        case op::mul:
        case op::div:
            return 2;
        case op::param: {
            closure const a = argument_of(n, showing_in);
            if (!a.n)
                return 3;
            showing const there(a.lex);
            return tightness(a.n);
        }
        default:
            return n->piped ? 0 : 3;
    }
}

// Show `n`, with parentheses if it's looser than `at_least`.
std::string
operand_text(node const* n, int at_least)
{
    return tightness(n) < at_least ? "(" + show(n) + ")" : show(n);
}

std::string
binary_text(node const* n, char const* symbol)
{
    int const own = tightness(n);
    return operand_text(n->args[0], own) + symbol
         + operand_text(n->args[1], own + 1);
}

// Return the text for the operation or the call `n`, leaving out its first
// operand if that was written before it.
std::string
operation_text(node const* n)
{
    if (tightness(n) == 1 || tightness(n) == 2)
        return show(n);
    std::string const name = n->o == op::call ? n->sym->name : op_name(n->o);
    std::size_t const from = n->piped ? 1 : 0;
    // `c | interaction` has nothing left to show.
    if (n->o == op::call && n->args.size() == from)
        return name;
    return name + "(" + args_text(n, from) + ")";
}

} // namespace

std::string
show(node const* n)
{
    switch (n->o)
    {
        case op::number:
            return number_text(n->v.n);
        case op::color:
            return text_of(n->v.c);
        case op::state:
            return states_text(std::uint32_t(n->v.n));
        case op::ref:
            return n->sym->name;
        case op::param:
            return param_text(n);
        case op::previous:
            return "previous";
        case op::get:
            return operand_text(n->args[0], 3) + "." + part_name(n->get);
        case op::if_: {
            node const* const then = n->args[1];
            // In `a | when(c, f(x))`, `a` is what `f` is applied to.
            bool const is_applied = then->piped && then->args[0] == n->args[2];
            return show(n->args[2]) + " | when(" + show(n->args[0]) + ", "
                 + (is_applied ? operation_text(then) : show(then)) + ")";
        }
        case op::add:
            return binary_text(n, " + ");
        case op::sub:
            return binary_text(n, " - ");
        case op::mul:
            return binary_text(n, " * ");
        case op::div:
            return binary_text(n, " / ");
        default:
            if (n->piped)
                return show(n->args[0]) + " | " + operation_text(n);
            return operation_text(n);
    }
}

std::string
show(value const& v)
{
    return v.k == kind::color ? text_of(v.c) : number_text(v.n);
}

std::string
show(question const& q)
{
    std::string s = q.has_def ? "previous" : q.sym->name;
    if (!q.args.empty())
    {
        s += "(";
        for (std::size_t i = 0; i < q.args.size(); ++i)
        {
            if (i > 0)
                s += ", ";
            s += show(q.args[i]);
        }
        s += ")";
    }
    if (q.p != part::whole)
        s += std::string(".") + part_name(q.p);
    return s;
}

// TRACING

namespace {

// Return the formula for part `p` of what `n` gives. This leaves out whatever
// only matters to the other parts, so the fill of `paint(a, b)` is just `a`.
std::string
part_text(node const* n, part p)
{
    if (p == part::whole)
        return n->o == op::get ? part_text(n->args[0], n->get) : show(n);
    auto const& a = n->args;
    bool const is_fill
        = p == part::fill || p == part::fill_start || p == part::fill_end;
    switch (n->o)
    {
        case op::paint:
            if (is_fill)
                return part_text(a[0], part::whole);
            if (p == part::text)
            {
                return a.size() > 1 ? part_text(a[1], part::whole)
                                    : "on(" + show(a[0]) + ")";
            }
            return p == part::border ? "none" : "0";
        case op::with_border:
            if (p == part::border)
                return part_text(a[1], part::whole);
            return part_text(a[0], p);
        case op::with_border_width:
            return p == part::border_width ? part_text(a[1], part::whole)
                                           : part_text(a[0], p);
        case op::with_text:
            return p == part::text ? part_text(a[1], part::whole)
                                   : part_text(a[0], p);
        case op::with_gradient:
            switch (p)
            {
                case part::fill:
                    return "mix(" + part_text(a[0], p) + ", " + show(a[1])
                         + ", 0.5)";
                case part::fill_start:
                    return part_text(a[0], part::fill);
                case part::fill_end:
                    return part_text(a[1], part::whole);
                case part::angle:
                    return part_text(a[2], part::whole);
                case part::gradient:
                    return "1";
                default:
                    return part_text(a[0], p);
            }
        case op::outer:
        case op::base:
        case op::theme:
        case op::in_dark:
        case op::in_light:
            return std::string(op_name(n->o)) + "(" + part_text(a[0], p) + ")";
        case op::if_:
            return part_text(a[2], p) + " | when(" + show(a[0]) + ", "
                 + part_text(a[1], p) + ")";
        case op::param:
            if (closure const x = argument_of(n, showing_in); x.n)
            {
                showing const there(x.lex);
                return part_text(x.n, p);
            }
            return param_text(n) + "." + part_name(p);
        default:
            return operand_text(n, 3) + "." + part_name(p);
    }
}

// Does `n` change part `p` of the paint that it's applied to?
bool
changes_part(node const* n, part p)
{
    switch (n->o)
    {
        case op::with_border:
            return p == part::border || p == part::border_width;
        case op::with_border_width:
            return p == part::border_width;
        case op::with_text:
            return p == part::text;
        case op::with_gradient:
            return p != part::text && p != part::border
                && p != part::border_width;
        default:
            return true;
    }
}

// Return where `d` defines `s`.
definition_site
site_of(symbol_base const* s, def_site d)
{
    std::source_location const& at
        = d.where ? d.where->items[d.pos].written_at : s->written_at;
    definition_site out;
    out.scope = d.where ? d.where->label : "Alia";
    out.line = int(at.line());
    out.file = at.file_name();
    out.file.erase(0, out.file.find_last_of("/\\") + 1);
    return out;
}

// Return the argument `n` (of a call in `l`) if it's a symbol or a constant,
// or null if it's anything else.
node const*
simple_argument(node const* n, lexical const* l)
{
    if (n->o == op::param)
    {
        closure const a = argument_of(n, l);
        return a.n ? simple_argument(a.n, a.lex) : nullptr;
    }
    return n->o == op::ref || n->o == op::number || n->o == op::color
             ? n
             : nullptr;
}

// `walker` writes down a formula as lines, with what each one gives. It asks
// the evaluator for every value, so it can't disagree with it. All that it
// knows by itself is which parts of a formula are used.
struct walker
{
    // Return the lines for part `p` of `n`: the value that it starts from, and
    // then whatever it goes through. If `is_unused`, the result isn't used, so
    // this only gives the text.
    std::vector<trace_line>
    lines(
        node const* n,
        part p,
        env const& e,
        lexical const* l,
        bool is_unused = false)
    {
        showing const here(l);
        auto const& a = n->args;
        auto follow = [&](node const* to, part q) {
            return lines(to, q, e, l, is_unused);
        };
        bool const is_fill
            = p == part::fill || p == part::fill_start || p == part::fill_end;
        switch (n->o)
        {
            case op::get:
                return follow(a[0], n->get);
            case op::paint:
                if (is_fill)
                    return follow(a[0], part::whole);
                if (p == part::text && a.size() > 1)
                    return follow(a[1], part::whole);
                break;
            case op::with_border:
                if (p == part::border)
                    return follow(a[1], part::whole);
                if (p == part::border_width
                    && (is_unused || value_of(a[0], p, e, l).n == 0))
                {
                    break;
                }
                return follow(a[0], p);
            case op::with_border_width:
                return p == part::border_width ? follow(a[1], part::whole)
                                               : follow(a[0], p);
            case op::with_text:
                return p == part::text ? follow(a[1], part::whole)
                                       : follow(a[0], p);
            case op::with_gradient:
                if (p == part::fill || p == part::gradient)
                    break;
                if (p == part::fill_start)
                    return follow(a[0], part::fill);
                if (p == part::fill_end)
                    return follow(a[1], part::whole);
                if (p == part::angle)
                    return follow(a[2], part::whole);
                return follow(a[0], p);
            case op::if_:
                return conditional(n, p, e, l, is_unused);
            case op::param:
                if (closure const x = argument_of(n, l); x.n)
                    return lines(x.n, p, e, x.lex, is_unused);
                break;
            default:
                if (n->piped && p == part::whole)
                {
                    std::vector<trace_line> out = follow(a[0], part::whole);
                    trace_line stage = line(n, p, e, l, is_unused);
                    stage.text = operation_text(n);
                    add_stage(out, std::move(stage));
                    return out;
                }
        }
        return {line(n, p, e, l, is_unused)};
    }

    value
    value_of(node const* n, part p, env const& e, lexical const* l)
    {
        env inner = e;
        return eval(n, p, inner, l);
    }

    // Add something that the value goes through after `out`.
    static void
    add_stage(std::vector<trace_line>& out, trace_line stage)
    {
        stage.is_stage = true;
        for (auto i = out.rbegin(); i != out.rend(); ++i)
        {
            if (i->is_unused)
                continue;
            stage.is_unchanged
                = !stage.is_unused && show(i->v) == show(stage.v);
            break;
        }
        out.push_back(std::move(stage));
    }

    // Return the lines for `n`, which is `a | when(condition, then)`.
    std::vector<trace_line>
    conditional(
        node const* n, part p, env const& e, lexical const* l, bool is_unused)
    {
        node const* const condition = n->args[0];
        node const* const then = n->args[1];
        // In `a | when(c, f(x))`, `a` is what `f` is applied to.
        bool const is_applied = then->piped && then->args[0] == n->args[2];
        if (is_applied && !changes_part(then, p))
            return lines(n->args[2], p, e, l, is_unused);

        bool const holds
            = !is_unused && value_of(condition, part::whole, e, l).n != 0;
        // Is this something that's done to `a`, rather than replacing it?
        bool const is_operation = is_applied && p == part::whole;
        std::vector<trace_line> out = lines(
            n->args[2], p, e, l, is_unused || (holds && !is_operation));

        trace_line stage;
        if (is_operation)
            stage = line(then, p, e, l, !holds);
        else
            stage = as_one(then, p, e, l, !holds);
        stage.text
            = "when(" + show(condition) + ", "
            + (is_operation ? operation_text(then) : part_text(then, p)) + ")";
        // What a state is doesn't need explaining, but a symbol might.
        if (!is_unused && condition->o != op::state)
        {
            stage.parts.insert(
                stage.parts.begin(),
                as_one(condition, part::whole, e, l, false));
        }
        add_stage(out, std::move(stage));
        return out;
    }

    // Return a single line for part `p` of `n`, even if it goes through
    // several things.
    trace_line
    as_one(
        node const* n, part p, env const& e, lexical const* l, bool is_unused)
    {
        std::vector<trace_line> all = lines(n, p, e, l, is_unused);
        if (all.size() == 1)
            return std::move(all[0]);
        showing const here(l);
        trace_line out;
        out.text = part_text(n, p);
        out.is_unused = is_unused;
        if (!is_unused)
        {
            out.v = value_of(n, p, e, l);
            out.parts = std::move(all);
        }
        return out;
    }

    // Return the line for `n` itself, with what it's worked out from.
    trace_line
    line(node const* n, part p, env const& e, lexical const* l, bool is_unused)
    {
        showing const here(l);
        trace_line out;
        out.text = part_text(n, p);
        out.is_unused = is_unused;
        if (is_unused)
            return out;
        out.v = value_of(n, p, e, l);

        auto ask = [&](symbol_base const* s) {
            out.has_next = true;
            out.next.sym = s;
            out.next.p = p;
            out.next.where = e.cur;
            out.next.states = seen_by(s, e).states;
        };
        auto look_in = [&](env const& there) {
            trace_line inner = as_one(n->args[0], p, there, l, false);
            inner.text = out.text;
            return inner;
        };
        switch (n->o)
        {
            case op::number:
            case op::color:
            case op::state:
                break;
            case op::ref:
                ask(n->sym);
                break;
            case op::param:
                break;
            case op::call:
                call(out, n, p, e, l, ask);
                break;
            case op::previous: {
                lexical lx = *l;
                lx.def = previous_site(l->sym, l->def);
                if (l->closures)
                {
                    out.inlined = lines(definition(l->sym, lx.def), p, e, &lx);
                    out.inlined_site = site_of(l->sym, lx.def);
                    break;
                }
                ask(l->sym);
                out.next.args.assign(l->values, l->values + l->nargs);
                if (l->written)
                {
                    out.next.written.assign(l->written, l->written + l->nargs);
                }
                out.next.def = lx.def;
                out.next.has_def = true;
                break;
            }
            case op::outer:
                return look_in({l->def.where->parent, 0, &elsewhere});
            case op::base:
                return look_in({e.cur->base, 0, &elsewhere});
            case op::theme:
                return look_in({e.cur->root, 0, &elsewhere});
            case op::in_dark:
            case op::in_light:
                return look_in(
                    {forced_scope(e.cur, n->o == op::in_dark),
                     e.states,
                     e.t,
                     e.group});
            case op::paint:
                if (p == part::text)
                    add_part(out, n->args[0], part::whole, e, l);
                break;
            case op::with_gradient:
                if (p == part::fill)
                {
                    add_part(out, n->args[0], p, e, l);
                    add_part(out, n->args[1], part::whole, e, l);
                }
                break;
            case op::with_border:
                out.text = "1";
                break;
            default:
                // What was written before `|` has lines of its own.
                for (std::size_t i = n->piped ? 1 : 0; i < n->args.size(); ++i)
                    add_part(out, n->args[i], part::whole, e, l);
        }
        return out;
    }

    // Add what an operation is worked out from, unless there's nothing more to
    // say about it.
    void
    add_part(
        trace_line& out, node const* n, part p, env const& e, lexical const* l)
    {
        trace_line part = as_one(n, p, e, l, false);
        if (part.has_next || !part.parts.empty() || !part.inlined.empty())
            out.parts.push_back(std::move(part));
    }

    template<class Ask>
    void
    call(
        trace_line& out,
        node const* n,
        part p,
        env const& e,
        lexical const* l,
        Ask& ask)
    {
        symbol_base const* const s = n->sym;
        def_site const d = lookup(s, e.cur);
        if (keyed_by_values(s, d) && s->arity <= 4)
        {
            ask(s);
            for (std::size_t i = 0; i < n->args.size(); ++i)
            {
                node const* const a = n->args[i];
                out.next.args.push_back(value_of(a, part::whole, e, l));
                out.next.written.push_back(simple_argument(a, l));
                // The recipe's formula shows symbols and constants as they
                // are, and what was written before `|` has lines of its own.
                // That leaves the arguments that are formulas.
                bool const is_known = out.next.written.back()
                                   || (i == 0 && n->piped && p == part::whole);
                if (!is_known)
                    add_part(out, a, part::whole, e, l);
            }
            return;
        }
        // The arguments are evaluated where they're used, so this can't be
        // asked about separately.
        closure args[8];
        for (int i = 0; i < s->arity && i < 8; ++i)
            args[i] = {n->args[i], l};
        lexical lx;
        lx.sym = s;
        lx.def = d;
        lx.has_def = true;
        lx.closures = args;
        lx.nargs = s->arity;
        out.inlined = lines(definition(s, d), p, e, &lx);
        out.inlined_site = site_of(s, d);
    }

    // what's read in other scopes, which has no effect on what the answer
    // depends on here
    tracker elsewhere;
};

} // namespace

trace
explain(question const& q)
{
    trace out;
    def_site d = q.has_def ? q.def : lookup(q.sym, q.where);
    out.site = site_of(q.sym, d);

    lexical lx;
    lx.sym = q.sym;
    lx.def = d;
    lx.has_def = true;
    lx.values = q.args.data();
    lx.written = q.written.empty() ? nullptr : q.written.data();
    lx.nargs = int(q.args.size());

    tracker t;
    env x{q.where, q.states, &t, q.sym->group};
    innermost = nullptr;
    call_depth = 0;
    node const* const body = definition(q.sym, d);
    out.v = eval(body, q.p, x, &lx);
    out.lines = walker().lines(body, q.p, x, &lx);
    out.states_read = t.states_read;

    while (d.where)
    {
        d = previous_site(q.sym, d);
        // (Only named styles and parts of Alia's theme have no default.)
        if (!d.where && !q.sym->body)
            break;
        showing const here(&lx);
        out.replaced.push_back(
            {site_of(q.sym, d), part_text(definition(q.sym, d), q.p)});
    }
    return out;
}

std::vector<question>
questions_about(symbol_base const& field, scope* where, std::uint32_t states)
{
    std::vector<part> parts;
    if (field.k != kind::paint)
        parts = {part::whole};
    else
    {
        look const& l = pick(where, field, states);
        if (l.gradient)
            parts = {part::fill_start, part::fill_end, part::angle};
        else
            parts = {part::fill};
        parts.push_back(part::text);
        if (l.border.A > 0 && l.border_width > 0)
        {
            parts.push_back(part::border);
            parts.push_back(part::border_width);
        }
    }
    std::vector<question> out;
    for (part p : parts)
    {
        question q;
        q.sym = &field;
        q.p = p;
        q.where = where;
        q.states = states;
        out.push_back(std::move(q));
    }
    return out;
}

// CONTENTS

scope*
enter_contents(
    scope* surrounding,
    scope* own,
    named_style const& definition,
    std::uint32_t states,
    symbol_base const& surface)
{
    for (scope::contents_entry const& c : own->contents)
    {
        if (c.definition == &definition && c.surrounding == surrounding
            && (states & c.states_read) == c.state_values)
        {
            return c.result;
        }
    }
    // This is only a place for the definition, so that `outer` and `previous`
    // in it mean the same as in any other style. Everything else that it
    // refers to is looked up in `own`.
    scope* const written = enter(own, definition);
    std::uint32_t states_read = 0;
    style out;
    for (int i = 0; i < int(written->items.size()); ++i)
    {
        style_item const& item = written->items[i];
        symbol_base const* const s = item.sym;
        if (!(lookup(s, written) == def_site{written, i}))
            continue;
        if (s->is_recipe || (s->k != kind::color && s->k != kind::number))
        {
            out.items.push_back(item);
            continue;
        }
        value v;
        bool is_done = false;
        if (!use_reference)
        {
            try
            {
                v = fast_evaluate_definition(
                    item.def,
                    s,
                    {written, i},
                    definition.group,
                    own,
                    states,
                    states_read);
                is_done = true;
            }
            catch (fast_failure)
            {
                ++counters().fallbacks;
            }
        }
        if (!is_done)
        {
            tracker t;
            env x{own, states, &t, definition.group};
            innermost = nullptr;
            call_depth = 0;
            lexical lx;
            lx.sym = s;
            lx.def = {written, i};
            lx.has_def = true;
            lx.group = definition.group;
            v = eval(item.def, part::whole, x, &lx);
            states_read |= t.states_read;
        }
        if (v.k == kind::color && s == &surface && v.c.A < 1)
            v.c = over(v.c, eval_color(ref_expr(s), surrounding));
        out = out + set_value(*s, v, item.written_at);
    }
    scope* const result = enter(surrounding, out, "contents");
    own->contents.push_back(
        {&definition, surrounding, states_read, states & states_read, result});
    return result;
}

std::vector<std::string>
scope_path(scope const* s)
{
    std::vector<std::string> path;
    for (; s; s = s->parent)
        path.insert(path.begin(), s->label);
    return path;
}

} // namespace sm
