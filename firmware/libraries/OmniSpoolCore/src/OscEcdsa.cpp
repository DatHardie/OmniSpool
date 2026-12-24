#include "OscEcdsa.h"

#include <array>
#include <cstdint>
#include <string_view>

namespace osc::ecdsa {
namespace {

// N 32-bit limbs, little-endian
template <int N>
using Num = std::array<std::uint32_t, N>;

template <int N>
Num<N> fromBytes(std::string_view be) // up to 4 N bytes
{
    Num<N> r{};
    const int n = int(be.size());
    for (int i = 0; i < n && i < 4 * N; ++i)
        r[(n - 1 - i) / 4] |= std::uint32_t(std::uint8_t(be[i])) << (8 * ((n - 1 - i) % 4));
    return r;
}

template <int N>
Num<N> fromHexText(const char *hex)
{
    Bytes b;
    fromHex(hex, &b);
    return fromBytes<N>(b);
}

template <int N>
int cmp(const Num<N> &a, const Num<N> &b)
{
    for (int i = N - 1; i >= 0; --i) {
        if (a[i] != b[i])
            return a[i] < b[i] ? -1 : 1;
    }
    return 0;
}

template <int N>
bool isZero(const Num<N> &a)
{
    std::uint32_t any = 0;
    for (const std::uint32_t limb : a)
        any |= limb;
    return any == 0;
}

template <int N>
bool bitAt(const Num<N> &a, int bit)
{
    return (a[bit / 32] >> (bit % 32)) & 1;
}

// Modulo 2^(32 N); returns the carry
template <int N>
std::uint32_t add(Num<N> &r, const Num<N> &a, const Num<N> &b)
{
    std::uint64_t c = 0;
    for (int i = 0; i < N; ++i) {
        c += std::uint64_t(a[i]) + b[i];
        r[i] = std::uint32_t(c);
        c >>= 32;
    }
    return std::uint32_t(c);
}

// Modulo 2^(32 N); returns the borrow
template <int N>
std::uint32_t sub(Num<N> &r, const Num<N> &a, const Num<N> &b)
{
    std::uint64_t borrow = 0;
    for (int i = 0; i < N; ++i) {
        const std::uint64_t d = std::uint64_t(a[i]) - b[i] - borrow;
        r[i] = std::uint32_t(d);
        borrow = (d >> 32) & 1;
    }
    return std::uint32_t(borrow);
}

// Modulo an odd prime; inputs below it
template <int N>
class Field
{
public:
    explicit Field(const Num<N> &prime) : m(prime)
    {
        // -m^-1 modulo 2^32 (Newton)
        std::uint32_t inv = 1;
        for (int i = 0; i < 5; ++i)
            inv *= 2 - m[0] * inv;
        m_inv = 0u - inv;
        // 2^(64 N) mod m
        m_square = Num<N>{1};
        for (int i = 0; i < 64 * N; ++i)
            m_square = plus(m_square, m_square);
    }

    Num<N> plus(const Num<N> &a, const Num<N> &b) const
    {
        Num<N> r;
        if (add<N>(r, a, b) || cmp<N>(r, m) >= 0)
            sub<N>(r, r, m);
        return r;
    }

    Num<N> minus(const Num<N> &a, const Num<N> &b) const
    {
        Num<N> r;
        if (sub<N>(r, a, b))
            add<N>(r, r, m);
        return r;
    }

    Num<N> mul(const Num<N> &a, const Num<N> &b) const { return montgomery(montgomery(a, b), m_square); }

    Num<N> inverse(const Num<N> &a) const // a^(m-2)
    {
        Num<N> e;
        sub<N>(e, m, Num<N>{2});
        Num<N> r{1};
        for (int bit = 32 * N - 1; bit >= 0; --bit) {
            r = mul(r, r);
            if (bitAt<N>(e, bit))
                r = mul(r, a);
        }
        return r;
    }

    const Num<N> m;

private:
    // a b 2^(-32 N) mod m
    Num<N> montgomery(const Num<N> &a, const Num<N> &b) const
    {
        std::uint32_t t[N + 2] = {};
        for (int i = 0; i < N; ++i) {
            std::uint64_t c = 0;
            for (int j = 0; j < N; ++j) {
                c += std::uint64_t(a[i]) * b[j] + t[j];
                t[j] = std::uint32_t(c);
                c >>= 32;
            }
            c += t[N];
            t[N] = std::uint32_t(c);
            t[N + 1] = std::uint32_t(c >> 32);
            const std::uint32_t q = t[0] * m_inv;
            c = (std::uint64_t(q) * m[0] + t[0]) >> 32;
            for (int j = 1; j < N; ++j) {
                c += std::uint64_t(q) * m[j] + t[j];
                t[j - 1] = std::uint32_t(c);
                c >>= 32;
            }
            c += t[N];
            t[N - 1] = std::uint32_t(c);
            t[N] = t[N + 1] + std::uint32_t(c >> 32);
        }
        Num<N> r;
        for (int i = 0; i < N; ++i)
            r[i] = t[i];
        if (t[N] || cmp<N>(r, m) >= 0)
            sub<N>(r, r, m);
        return r;
    }

    std::uint32_t m_inv = 0;
    Num<N> m_square{};
};

template <int N>
struct Point // Jacobian; z == 0 is infinity
{
    Num<N> x{}, y{}, z{};
};

template <int N>
struct Params // y^2 = x^3 - 3 x + b
{
    Field<N> p;
    Field<N> n;
    Point<N> g;
};

template <int N>
class Math
{
public:
    explicit Math(const Field<N> &field) : f(field) {}

    Point<N> dbl(const Point<N> &q) const
    {
        if (isZero<N>(q.z) || isZero<N>(q.y))
            return {};
        const auto yy = f.mul(q.y, q.y);
        auto s = f.mul(q.x, yy);
        s = f.plus(s, s);
        s = f.plus(s, s); // 4 x y^2
        const auto zz = f.mul(q.z, q.z);
        const auto t = f.mul(f.minus(q.x, zz), f.plus(q.x, zz));
        const auto m = f.plus(f.plus(t, t), t); // 3 (x^2 - z^4), a = -3
        const auto x3 = f.minus(f.mul(m, m), f.plus(s, s));
        auto y8 = f.mul(yy, yy);
        y8 = f.plus(y8, y8);
        y8 = f.plus(y8, y8);
        y8 = f.plus(y8, y8); // 8 y^4
        const auto y3 = f.minus(f.mul(m, f.minus(s, x3)), y8);
        const auto z3 = f.mul(f.plus(q.y, q.y), q.z);
        return {x3, y3, z3};
    }

    Point<N> add(const Point<N> &a, const Point<N> &b) const
    {
        if (isZero<N>(a.z))
            return b;
        if (isZero<N>(b.z))
            return a;
        const auto z1z1 = f.mul(a.z, a.z);
        const auto z2z2 = f.mul(b.z, b.z);
        const auto u1 = f.mul(a.x, z2z2);
        const auto u2 = f.mul(b.x, z1z1);
        const auto s1 = f.mul(a.y, f.mul(b.z, z2z2));
        const auto s2 = f.mul(b.y, f.mul(a.z, z1z1));
        if (cmp<N>(u1, u2) == 0)
            return cmp<N>(s1, s2) == 0 ? dbl(a) : Point<N>{};
        const auto h = f.minus(u2, u1);
        const auto r = f.minus(s2, s1);
        const auto hh = f.mul(h, h);
        const auto hhh = f.mul(hh, h);
        const auto u1hh = f.mul(u1, hh);
        const auto x3 = f.minus(f.minus(f.mul(r, r), hhh), f.plus(u1hh, u1hh));
        const auto y3 = f.minus(f.mul(r, f.minus(u1hh, x3)), f.mul(s1, hhh));
        const auto z3 = f.mul(h, f.mul(a.z, b.z));
        return {x3, y3, z3};
    }

    // j a + k b, both in one pass
    Point<N> sum(const Num<N> &j, const Point<N> &a, const Num<N> &k, const Point<N> &b) const
    {
        const Point<N> both = add(a, b);
        Point<N> r{};
        for (int bit = 32 * N - 1; bit >= 0; --bit) {
            r = dbl(r);
            const bool useA = bitAt<N>(j, bit);
            const bool useB = bitAt<N>(k, bit);
            if (useA || useB)
                r = add(r, useA && useB ? both : useA ? a : b);
        }
        return r;
    }

private:
    const Field<N> &f;
};

template <int N>
bool check(const Params<N> &c, const Bytes &key, const Bytes &hash, const Bytes &signature)
{
    constexpr std::size_t Size = 4 * N;
    if (key.size() != 2 * Size || hash.empty() || hash.size() > Size || signature.size() != 2 * Size)
        return false;
    const Num<N> r = fromBytes<N>(std::string_view(signature).substr(0, Size));
    const Num<N> s = fromBytes<N>(std::string_view(signature).substr(Size));
    if (isZero<N>(r) || isZero<N>(s) || cmp<N>(r, c.n.m) >= 0 || cmp<N>(s, c.n.m) >= 0)
        return false;
    Num<N> e = fromBytes<N>(hash);
    if (cmp<N>(e, c.n.m) >= 0)
        sub<N>(e, e, c.n.m);
    const Num<N> w = c.n.inverse(s);
    const Point<N> q{fromBytes<N>(std::string_view(key).substr(0, Size)),
                     fromBytes<N>(std::string_view(key).substr(Size)), Num<N>{1}};
    const Point<N> x = Math<N>(c.p).sum(c.n.mul(e, w), c.g, c.n.mul(r, w), q);
    if (isZero<N>(x.z))
        return false;
    const Num<N> zinv = c.p.inverse(x.z);
    Num<N> v = c.p.mul(x.x, c.p.mul(zinv, zinv));
    if (cmp<N>(v, c.n.m) >= 0)
        sub<N>(v, v, c.n.m);
    return cmp<N>(v, r) == 0;
}

template <int N>
Params<N> params(const char *p, const char *n, const char *gx, const char *gy)
{
    return {Field<N>(fromHexText<N>(p)), Field<N>(fromHexText<N>(n)),
            {fromHexText<N>(gx), fromHexText<N>(gy), Num<N>{1}}};
}

} // namespace

bool verify(Curve curve, const Bytes &key, const Bytes &hash, const Bytes &signature)
{
    if (curve == Curve::Secp128r1) { // SEC 2, 2.8.1 of version 1
        static const auto c = params<4>("FFFFFFFDFFFFFFFFFFFFFFFFFFFFFFFF", "FFFFFFFE0000000075A30D1B9038A115",
                                        "161FF7528B899B2D0C28607CA52C5B86", "CF5AC8395BAFEB13C02DA292DDED7A83");
        return check<4>(c, key, hash, signature);
    }
    // FIPS 186-4, D.1.2.3
    static const auto c = params<8>("FFFFFFFF00000001000000000000000000000000FFFFFFFFFFFFFFFFFFFFFFFF",
                                    "FFFFFFFF00000000FFFFFFFFFFFFFFFFBCE6FAADA7179E84F3B9CAC2FC632551",
                                    "6B17D1F2E12C4247F8BCE6E563A440F277037D812DEB33A0F4A13945D898C296",
                                    "4FE342E2FE1A7F9B8EE7EB4A7C0F9E162BCE33576B315ECECBB6406837BF51F5");
    return check<8>(c, key, hash, signature);
}

} // namespace osc::ecdsa
