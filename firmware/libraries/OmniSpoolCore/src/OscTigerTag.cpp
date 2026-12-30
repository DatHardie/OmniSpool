#include "OscTigerTag.h"
#include "OscEcdsa.h"
#include "OscSha256.h"

#include <algorithm>
#include <tuple>

namespace osc::tiger {
namespace {

// database/id_version.json
constexpr std::uint32_t IdStandard = 0x5BF59264;
constexpr std::uint32_t IdPlus = 0xBC0FCB97;
constexpr std::uint32_t IdInit = 0x6C41A2E1;
constexpr std::uint8_t UnitMilligram = 10;

// Same file: one key for all three
const char *const PublicKey = "C2D5FC25160CA005D36E453B117258297EE0E0C7F4677594BAE1B395FCA21224"
                              "B952C7974FA975B7565B320CEC8392150344C1EFEFF0E9EC939609F3FC75CE37";

#if OSC_FEATURE_PC_EXTRAS
Bytes &testKey()
{
    static Bytes key;
    return key;
}
#endif

std::uint32_t number(const Bytes &b, std::size_t at, std::size_t size)
{
    std::uint32_t v = 0;
    for (std::size_t i = 0; i < size; ++i)
        v = v << 8 | std::uint8_t(b[at + i]);
    return v;
}

void put(Bytes *b, std::size_t at, std::size_t size, std::uint32_t v)
{
    for (std::size_t i = 0; i < size; ++i)
        (*b)[at + i] = char(v >> (8 * (size - 1 - i)));
}

Rgb colorAt(const Bytes &b, std::size_t at)
{
    return {std::uint8_t(b[at]), std::uint8_t(b[at + 1]), std::uint8_t(b[at + 2])};
}

void putColor(Bytes *b, std::size_t at, const Rgb &c)
{
    for (std::size_t i = 0; i < c.size(); ++i)
        (*b)[at + i] = char(c[i]);
}

auto fields(const Data &d)
{
    return std::tie(d.kind, d.product, d.material, d.aspect1, d.aspect2, d.type, d.diameter, d.brand, d.color,
                    d.alpha, d.measure, d.unit, d.nozzleMin, d.nozzleMax, d.dryTemp, d.dryTime, d.bedMin, d.bedMax,
                    d.timestamp, d.color2, d.tagIndex, d.color3, d.td, d.message, d.available);
}

} // namespace

bool Data::operator==(const Data &o) const
{
    return fields(*this) == fields(o);
}

Data parse(const Bytes &b)
{
    Data d;
    if (b.size() < FieldBytes)
        return d;
    switch (number(b, 0, 4)) {
    case IdStandard:
        d.kind = Kind::Standard;
        break;
    case IdPlus:
        d.kind = Kind::Plus;
        break;
    case IdInit:
        d.kind = Kind::Init;
        break;
    default:
        return d;
    }
    d.product = number(b, 4, 4);
    d.material = std::uint16_t(number(b, 8, 2));
    d.aspect1 = std::uint8_t(b[10]);
    d.aspect2 = std::uint8_t(b[11]);
    d.type = std::uint8_t(b[12]);
    d.diameter = std::uint8_t(b[13]);
    d.brand = std::uint16_t(number(b, 14, 2));
    d.color = colorAt(b, 16);
    d.alpha = std::uint8_t(b[19]);
    d.measure = number(b, 20, 3);
    d.unit = std::uint8_t(b[23]);
    d.nozzleMin = std::uint16_t(number(b, 24, 2));
    d.nozzleMax = std::uint16_t(number(b, 26, 2));
    d.dryTemp = std::uint8_t(b[28]);
    d.dryTime = std::uint8_t(b[29]);
    d.bedMin = std::uint8_t(b[30]);
    d.bedMax = std::uint8_t(b[31]);
    d.timestamp = number(b, 32, 4);
    d.color2 = colorAt(b, 36);
    d.tagIndex = std::uint8_t(b[39]);
    d.color3 = colorAt(b, 40);
    d.td = std::uint16_t(number(b, 44, 2));
    const Bytes text = b.substr(48, MessageBytes);
    d.message = text.substr(0, std::min(text.find('\0'), text.size()));
    d.available = number(b, 76, 3);
    return d;
}

Bytes build(const Data &d)
{
    Bytes b(TagBytes, '\0');
    const bool plus = d.kind == Kind::Plus;
    put(&b, 0, 4, plus ? IdPlus : IdStandard);
    put(&b, 4, 4, plus ? d.product : NoProduct);
    put(&b, 8, 2, d.material);
    put(&b, 10, 1, d.aspect1);
    put(&b, 11, 1, d.aspect2);
    put(&b, 12, 1, d.type);
    put(&b, 13, 1, d.diameter);
    put(&b, 14, 2, d.brand);
    putColor(&b, 16, d.color);
    put(&b, 19, 1, d.alpha);
    put(&b, 20, 3, d.measure);
    put(&b, 23, 1, d.unit);
    put(&b, 24, 2, d.nozzleMin);
    put(&b, 26, 2, d.nozzleMax);
    put(&b, 28, 1, d.dryTemp);
    put(&b, 29, 1, d.dryTime);
    put(&b, 30, 1, d.bedMin);
    put(&b, 31, 1, d.bedMax);
    put(&b, 32, 4, d.timestamp);
    putColor(&b, 36, d.color2);
    put(&b, 39, 1, d.tagIndex);
    putColor(&b, 40, d.color3);
    put(&b, 44, 2, d.td);
    const std::string text = fitMessage(d.message);
    std::copy(text.begin(), text.end(), b.begin() + 48);
    put(&b, 76, 3, d.available);
    return b;
}

// Only UID, kind and product are signed
constexpr std::size_t SignedBytes = 8;

Signature signature(const Bytes &uid, const Bytes &area, const Bytes &key)
{
    if (area.size() < TagBytes || uid.size() != 7)
        return Signature::None;
    const Bytes sig = area.substr(FieldBytes, TagBytes - FieldBytes);
    if (sig.find_first_not_of('\0') == Bytes::npos)
        return Signature::None;
    const bool valid = ecdsa::verify(ecdsa::Curve::P256, key, sha256(uid + area.substr(0, SignedBytes)), sig);
    return valid ? Signature::Valid : Signature::Invalid;
}

#if OSC_FEATURE_TAG_CLONE
bool keepsSignature(const Bytes &before, const Bytes &after)
{
    return before.size() >= TagBytes && after.size() >= TagBytes
           && before.compare(0, SignedBytes, after, 0, SignedBytes) == 0
           && before.compare(FieldBytes, TagBytes - FieldBytes, after, FieldBytes, TagBytes - FieldBytes) == 0;
}
#endif // OSC_FEATURE_TAG_CLONE

Signature signature(const Bytes &uid, const Bytes &area)
{
    if (parse(area).kind == Kind::None)
        return Signature::None;
    Bytes key;
    fromHex(PublicKey, &key);
#if OSC_FEATURE_PC_EXTRAS
    if (!testKey().empty())
        key = testKey();
#endif
    return signature(uid, area, key);
}

#if OSC_FEATURE_PC_EXTRAS
void setSignatureKey(const Bytes &key)
{
    testKey() = key;
}
#endif

std::string fitMessage(const std::string &text)
{
    std::size_t n = std::min(text.size(), MessageBytes);
    while (n > 0 && n < text.size() && (std::uint8_t(text[n]) & 0xC0) == 0x80)
        --n;
    return text.substr(0, n);
}

static std::uint32_t gramsOf(std::uint32_t amount, std::uint8_t unit)
{
    switch (unit) {
    case UnitMilligram:
        return (amount + 500) / 1000;
    case UnitGram:
        return amount;
    case UnitKilogram:
        return amount <= MaxMeasure / 1000 ? amount * 1000 : 0; // no real weight
    default:
        return 0;
    }
}

std::uint32_t grams(const Data &d)
{
    return gramsOf(d.measure, d.unit);
}

std::uint32_t gramsLeft(const Data &d)
{
    return gramsOf(d.available, d.unit);
}

bool isUsed(const Data &d)
{
    return d.available > 0 && d.available < d.measure;
}

bool sameFilament(const Data &a, const Data &b)
{
    if (a.kind != b.kind || a.kind == Kind::Plus) // its number says it all
        return a.kind == b.kind && a.product == b.product;
    const auto brand = [](const Data &d) { return d.brand ? d.brand : GenericBrand; };
    const auto fits = [](const Rgb &x, const Rgb &y) { return x == y || x == Rgb() || y == Rgb(); };
    return brand(a) == brand(b) && a.material == b.material && a.aspect1 == b.aspect1 && a.aspect2 == b.aspect2
        && a.diameter == b.diameter && a.color == b.color && fits(a.color2, b.color2) && fits(a.color3, b.color3);
}

Data ownData()
{
    Data d;
    d.kind = Kind::Standard;
    d.brand = GenericBrand;
    d.diameter = Diameter175;
    return d;
}

void setFull(Data *data)
{
    data->available = data->measure;
}

const char *diameterMm(std::uint8_t diameter)
{
    return diameter == Diameter175 ? "1.75" : diameter == Diameter285 ? "2.85" : "";
}

std::uint8_t diameterFor(const std::string &mm)
{
    for (const std::uint8_t d : Diameters) {
        if (mm == diameterMm(d))
            return d;
    }
    return 0;
}

void singleIfUndated(Data *data)
{
    // Keeps readers from pairing two spools
    if (data->timestamp == 0)
        data->tagIndex = 0x11;
}

} // namespace osc::tiger
