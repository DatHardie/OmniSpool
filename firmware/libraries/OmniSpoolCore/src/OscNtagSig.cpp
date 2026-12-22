#include "OscNtagSig.h"

#include <array>
#include <cstdint>
#include <string_view>

// Curve secp128r1 (SEC 2); NTAG21x key: AN11350
namespace osc::ntagsig {
namespace {

using U = std::array<std::uint32_t, 4>; // little-endian 32-bit limbs

U fromBytes(std::string_view be) // up to 16 bytes, big-endian
{
    U r{};
    const int n = int(be.size());
    for (int i = 0; i < n && i < 16; ++i)
        r[(n - 1 - i) / 4] |= std::uint32_t(std::uint8_t(be[i])) << (8 * ((n - 1 - i) % 4));
    return r;
}

U hexU(const char *hex)
{
    Bytes b;
    fromHex(hex, &b);
    return fromBytes(b);
}

int cmp(const U &a, const U &b)
{
    for (int i = 3; i >= 0; --i) {
        if (a[i] != b[i])
            return a[i] < b[i] ? -1 : 1;
    }
    return 0;
}

bool isZero(const U &a)
{
    return (a[0] | a[1] | a[2] | a[3]) == 0;
}

// Modulo 2^128; returns the carry
std::uint32_t add(U &r, const U &a, const U &b)
{
    std::uint64_t c = 0;
    for (int i = 0; i < 4; ++i) {
        c += std::uint64_t(a[i]) + b[i];
        r[i] = std::uint32_t(c);
        c >>= 32;
    }
    return std::uint32_t(c);
}

// Modulo 2^128; returns the borrow
std::uint32_t sub(U &r, const U &a, const U &b)
{
    std::uint64_t borrow = 0;
    for (int i = 0; i < 4; ++i) {
        const std::uint64_t d = std::uint64_t(a[i]) - b[i] - borrow;
        r[i] = std::uint32_t(d);
        borrow = (d >> 32) & 1;
    }
    return std::uint32_t(borrow);
}

// Inputs below m
U addMod(const U &a, const U &b, const U &m)
{
    U r;
    if (add(r, a, b) || cmp(r, m) >= 0)
        sub(r, r, m);
    return r;
}

U subMod(const U &a, const U &b, const U &m)
{
    U r;
    if (sub(r, a, b))
        add(r, r, m);
    return r;
}

U mulMod(const U &a, const U &b, const U &m)
{
    std::uint32_t t[8] = {};
    for (int i = 0; i < 4; ++i) {
        std::uint64_t c = 0;
        for (int j = 0; j < 4; ++j) {
            c += std::uint64_t(a[i]) * b[j] + t[i + j];
            t[i + j] = std::uint32_t(c);
            c >>= 32;
        }
        t[i + 4] = std::uint32_t(c);
    }
    // Shift in bit by bit, keep below m
    U r{};
    for (int bit = 255; bit >= 0; --bit) {
        const std::uint32_t top = r[3] >> 31;
        for (int i = 3; i > 0; --i)
            r[i] = (r[i] << 1) | (r[i - 1] >> 31);
        r[0] = (r[0] << 1) | ((t[bit / 32] >> (bit % 32)) & 1);
        if (top || cmp(r, m) >= 0)
            sub(r, r, m);
    }
    return r;
}

// m prime: a^(m-2)
U invMod(const U &a, const U &m)
{
    U e;
    sub(e, m, U{2, 0, 0, 0});
    U r{1, 0, 0, 0};
    for (int bit = 127; bit >= 0; --bit) {
        r = mulMod(r, r, m);
        if ((e[bit / 32] >> (bit % 32)) & 1)
            r = mulMod(r, a, m);
    }
    return r;
}

struct Curve
{
    U p = hexU("FFFFFFFDFFFFFFFFFFFFFFFFFFFFFFFF");
    U a = hexU("FFFFFFFDFFFFFFFFFFFFFFFFFFFFFFFC");
    U n = hexU("FFFFFFFE0000000075A30D1B9038A115");
    U gx = hexU("161FF7528B899B2D0C28607CA52C5B86");
    U gy = hexU("CF5AC8395BAFEB13C02DA292DDED7A83");
    // NXP NTAG21x public key (AN11350)
    U qx = hexU("494E1A386D3D3CFE3DC10E5DE68A499B");
    U qy = hexU("1C202DB5B132393E89ED19FE5BE8BC61");
    // NXP ICODE key: Proxmark3 originality.c, no NXP document
    U ix = hexU("8878A2A2D3EEC336B4F261A082BD71F9");
    U iy = hexU("BE11C4E2E896648B32EFA59CEA6E59F0");
};

struct Point // Jacobian; z == 0 is infinity
{
    U x, y, z;
};

class Math
{
public:
    explicit Math(const Curve &curve) : c(curve) {}

    U mul(const U &a, const U &b) const { return mulMod(a, b, c.p); }
    U plus(const U &a, const U &b) const { return addMod(a, b, c.p); }
    U minus(const U &a, const U &b) const { return subMod(a, b, c.p); }

    Point dbl(const Point &q) const
    {
        if (isZero(q.z) || isZero(q.y))
            return {};
        const U yy = mul(q.y, q.y);
        U s = mul(q.x, yy);
        s = plus(s, s);
        s = plus(s, s); // 4 x y^2
        const U zz = mul(q.z, q.z);
        const U xx = mul(q.x, q.x);
        const U m = plus(plus(plus(xx, xx), xx), mul(c.a, mul(zz, zz)));
        const U x3 = minus(mul(m, m), plus(s, s));
        U y8 = mul(yy, yy);
        y8 = plus(y8, y8);
        y8 = plus(y8, y8);
        y8 = plus(y8, y8); // 8 y^4
        const U y3 = minus(mul(m, minus(s, x3)), y8);
        const U z3 = mul(plus(q.y, q.y), q.z);
        return {x3, y3, z3};
    }

    Point add(const Point &a, const Point &b) const
    {
        if (isZero(a.z))
            return b;
        if (isZero(b.z))
            return a;
        const U z1z1 = mul(a.z, a.z);
        const U z2z2 = mul(b.z, b.z);
        const U u1 = mul(a.x, z2z2);
        const U u2 = mul(b.x, z1z1);
        const U s1 = mul(a.y, mul(b.z, z2z2));
        const U s2 = mul(b.y, mul(a.z, z1z1));
        if (cmp(u1, u2) == 0)
            return cmp(s1, s2) == 0 ? dbl(a) : Point{};
        const U h = minus(u2, u1);
        const U r = minus(s2, s1);
        const U hh = mul(h, h);
        const U hhh = mul(hh, h);
        const U u1hh = mul(u1, hh);
        const U x3 = minus(minus(mul(r, r), hhh), plus(u1hh, u1hh));
        const U y3 = minus(mul(r, minus(u1hh, x3)), mul(s1, hhh));
        const U z3 = mul(h, mul(a.z, b.z));
        return {x3, y3, z3};
    }

    Point times(const U &k, const Point &q) const
    {
        Point r{};
        for (int bit = 127; bit >= 0; --bit) {
            r = dbl(r);
            if ((k[bit / 32] >> (bit % 32)) & 1)
                r = add(r, q);
        }
        return r;
    }

private:
    const Curve &c;
};

} // namespace

bool verify(const Bytes &uid, const Bytes &signature, Key key)
{
    if (uid.empty() || signature.size() != 32)
        return false;
    static const Curve c;
    const U r = fromBytes(std::string_view(signature).substr(0, 16));
    const U s = fromBytes(std::string_view(signature).substr(16));
    if (isZero(r) || isZero(s) || cmp(r, c.n) >= 0 || cmp(s, c.n) >= 0)
        return false;
    // The UID is the message, not hashed
    U e = fromBytes(std::string_view(uid).substr(0, 16));
    if (cmp(e, c.n) >= 0)
        sub(e, e, c.n);
    const U w = invMod(s, c.n);
    const U u1 = mulMod(e, w, c.n);
    const U u2 = mulMod(r, w, c.n);
    const Math m(c);
    const U one{1, 0, 0, 0};
    const Point q = key == Key::Icode ? Point{c.ix, c.iy, one} : Point{c.qx, c.qy, one};
    const Point x = m.add(m.times(u1, {c.gx, c.gy, one}), m.times(u2, q));
    if (isZero(x.z))
        return false;
    const U zinv = invMod(x.z, c.p);
    U v = mulMod(x.x, mulMod(zinv, zinv, c.p), c.p);
    if (cmp(v, c.n) >= 0)
        sub(v, v, c.n);
    return cmp(v, r) == 0;
}

Origin origin(const Bytes &uid, const Bytes &signature, bool sigRead, Key key)
{
    if (!sigRead)
        return Origin::Unknown;
    return verify(uid, signature, key) ? Origin::Nxp : Origin::Other;
}

} // namespace osc::ntagsig
