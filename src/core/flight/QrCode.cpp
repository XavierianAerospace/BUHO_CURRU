#include "core/flight/QrCode.h"

#include <algorithm>
#include <climits>
#include <cstdlib>

namespace {

using Bytes = std::vector<unsigned char>;

constexpr int kMaxVersion = 10;
// Corrección M, por versión: codewords totales, de corrección por bloque y bloques.
constexpr int kTotal[kMaxVersion + 1] = {0, 26, 44, 70, 100, 134, 172, 196, 242, 292, 346};
constexpr int kEcc[kMaxVersion + 1] = {0, 10, 16, 26, 18, 24, 16, 18, 22, 22, 26};
constexpr int kBlocks[kMaxVersion + 1] = {0, 1, 1, 1, 2, 2, 4, 4, 4, 5, 5};
constexpr int kAlign[kMaxVersion + 1][3] = {{0, 0, 0},   {0, 0, 0},   {6, 18, 0},  {6, 22, 0},
                                            {6, 26, 0},  {6, 30, 0},  {6, 34, 0},  {6, 22, 38},
                                            {6, 24, 42}, {6, 26, 46}, {6, 28, 50}};

int dataCodewords(int version)
{
    return kTotal[version] - kEcc[version] * kBlocks[version];
}

// Producto en GF(2^8) con el polinomio 0x11D.
unsigned char multiply(unsigned char x, unsigned char y)
{
    int z = 0;
    for (int i = 7; i >= 0; --i) {
        z = (z << 1) ^ ((z >> 7) * 0x11D);
        z ^= ((y >> i) & 1) * x;
    }
    return static_cast<unsigned char>(z);
}

Bytes generator(int degree)
{
    Bytes g(std::size_t(degree), 0);
    g.back() = 1;
    unsigned char root = 1;
    for (int i = 0; i < degree; ++i) {
        for (int j = 0; j < degree; ++j) {
            g[std::size_t(j)] = multiply(g[std::size_t(j)], root);
            if (j + 1 < degree)
                g[std::size_t(j)] ^= g[std::size_t(j + 1)];
        }
        root = multiply(root, 2);
    }
    return g;
}

Bytes remainder(const Bytes& data, const Bytes& g)
{
    Bytes r(g.size(), 0);
    for (unsigned char b : data) {
        const unsigned char factor = b ^ r.front();
        r.erase(r.begin());
        r.push_back(0);
        for (std::size_t i = 0; i < r.size(); ++i)
            r[i] ^= multiply(g[i], factor);
    }
    return r;
}

bool maskBit(int mask, int x, int y)
{
    switch (mask) {
    case 0: return (x + y) % 2 == 0;
    case 1: return y % 2 == 0;
    case 2: return x % 3 == 0;
    case 3: return (x + y) % 3 == 0;
    case 4: return (x / 3 + y / 2) % 2 == 0;
    case 5: return x * y % 2 + x * y % 3 == 0;
    case 6: return (x * y % 2 + x * y % 3) % 2 == 0;
    default: return ((x + y) % 2 + x * y % 3) % 2 == 0;
    }
}

} // namespace

QrCode QrCode::encode(const QByteArray& text)
{
    QrCode qr;
    int version = 1;
    // 4 bits de modo + 8 o 16 de longitud (16 desde la versión 10) + los datos.
    while (version <= kMaxVersion
           && 4 + (version < 10 ? 8 : 16) + 8 * int(text.size()) > 8 * dataCodewords(version))
        ++version;
    if (version > kMaxVersion)
        return qr;

    std::vector<bool> bits;
    const auto append = [&bits](int value, int count) {
        for (int i = count - 1; i >= 0; --i)
            bits.push_back((value >> i) & 1);
    };
    append(4, 4);
    append(int(text.size()), version < 10 ? 8 : 16);
    for (char c : text)
        append(static_cast<unsigned char>(c), 8);
    const int capacity = 8 * dataCodewords(version);
    append(0, std::min(4, capacity - int(bits.size())));
    while (bits.size() % 8)
        bits.push_back(false);
    Bytes data;
    for (std::size_t i = 0; i < bits.size(); i += 8) {
        int b = 0;
        for (std::size_t j = 0; j < 8; ++j)
            b = (b << 1) | (bits[i + j] ? 1 : 0);
        data.push_back(static_cast<unsigned char>(b));
    }
    for (unsigned char pad = 0xEC; int(data.size()) < dataCodewords(version); pad ^= 0xEC ^ 0x11)
        data.push_back(pad);

    // Bloques (los últimos, con un codeword de datos más) e intercalado.
    const int blocks = kBlocks[version];
    const int ecc = kEcc[version];
    const int shortBlocks = blocks - kTotal[version] % blocks;
    const int shortData = kTotal[version] / blocks - ecc;
    const Bytes g = generator(ecc);
    std::vector<Bytes> dataBlocks, eccBlocks;
    std::size_t at = 0;
    for (int b = 0; b < blocks; ++b) {
        const std::size_t n = std::size_t(shortData + (b >= shortBlocks ? 1 : 0));
        dataBlocks.emplace_back(data.begin() + long(at), data.begin() + long(at + n));
        eccBlocks.push_back(remainder(dataBlocks.back(), g));
        at += n;
    }
    Bytes all;
    for (std::size_t i = 0; i <= std::size_t(shortData); ++i)
        for (const Bytes& b : dataBlocks)
            if (i < b.size())
                all.push_back(b[i]);
    for (std::size_t i = 0; i < std::size_t(ecc); ++i)
        for (const Bytes& b : eccBlocks)
            all.push_back(b[i]);

    qr.m_size = 17 + 4 * version;
    qr.m_modules.assign(std::size_t(qr.m_size * qr.m_size), 0);
    qr.m_function = qr.m_modules;
    qr.drawFunctionPatterns(version);
    qr.drawData(all);
    int best = INT_MAX;
    for (int m = 0; m < 8; ++m) {
        qr.applyMask(m);
        qr.drawFormat(m);
        const int p = qr.penalty();
        if (p < best) {
            best = p;
            qr.m_mask = m;
        }
        qr.applyMask(m);   // la máscara es su propia inversa
    }
    qr.applyMask(qr.m_mask);
    qr.drawFormat(qr.m_mask);
    return qr;
}

void QrCode::setFunction(int x, int y, bool dark)
{
    set(x, y, dark);
    m_function[std::size_t(y * m_size + x)] = 1;
}

void QrCode::drawFunctionPatterns(int version)
{
    for (int i = 0; i < m_size; ++i) {
        setFunction(6, i, i % 2 == 0);
        setFunction(i, 6, i % 2 == 0);
    }
    const auto finder = [this](int cx, int cy) {
        for (int dy = -4; dy <= 4; ++dy) {
            for (int dx = -4; dx <= 4; ++dx) {
                const int x = cx + dx, y = cy + dy;
                const int d = std::max(std::abs(dx), std::abs(dy));
                if (x >= 0 && x < m_size && y >= 0 && y < m_size)
                    setFunction(x, y, d != 2 && d != 4);
            }
        }
    };
    finder(3, 3);
    finder(m_size - 4, 3);
    finder(3, m_size - 4);
    const int count = version == 1 ? 0 : (version < 7 ? 2 : 3);
    for (int i = 0; i < count; ++i) {
        for (int j = 0; j < count; ++j) {
            if ((i == 0 && j == 0) || (i == 0 && j == count - 1) || (i == count - 1 && j == 0))
                continue;   // ahí van los patrones de posición
            for (int dy = -2; dy <= 2; ++dy)
                for (int dx = -2; dx <= 2; ++dx)
                    setFunction(kAlign[version][i] + dx, kAlign[version][j] + dy,
                                std::max(std::abs(dx), std::abs(dy)) != 1);
        }
    }
    drawFormat(0);   // reserva los módulos de formato
    if (version >= 7) {
        int rem = version;
        for (int i = 0; i < 12; ++i)
            rem = (rem << 1) ^ ((rem >> 11) * 0x1F25);
        const long info = long(version) << 12 | rem;
        for (int i = 0; i < 18; ++i) {
            const bool bit = (info >> i) & 1;
            setFunction(m_size - 11 + i % 3, i / 3, bit);
            setFunction(i / 3, m_size - 11 + i % 3, bit);
        }
    }
}

void QrCode::drawFormat(int mask)
{
    const int data = mask;   // corrección M = 00
    int rem = data;
    for (int i = 0; i < 10; ++i)
        rem = (rem << 1) ^ ((rem >> 9) * 0x537);
    const int bits = (data << 10 | rem) ^ 0x5412;
    const auto bit = [bits](int i) { return ((bits >> i) & 1) != 0; };
    for (int i = 0; i <= 5; ++i)
        setFunction(8, i, bit(i));
    setFunction(8, 7, bit(6));
    setFunction(8, 8, bit(7));
    setFunction(7, 8, bit(8));
    for (int i = 9; i < 15; ++i)
        setFunction(14 - i, 8, bit(i));
    for (int i = 0; i < 8; ++i)
        setFunction(m_size - 1 - i, 8, bit(i));
    for (int i = 8; i < 15; ++i)
        setFunction(8, m_size - 15 + i, bit(i));
    setFunction(8, m_size - 8, true);
}

void QrCode::drawData(const Bytes& codewords)
{
    std::size_t i = 0;
    for (int right = m_size - 1; right >= 1; right -= 2) {
        if (right == 6)
            right = 5;
        for (int vert = 0; vert < m_size; ++vert) {
            for (int j = 0; j < 2; ++j) {
                const int x = right - j;
                const bool upward = ((right + 1) & 2) == 0;
                const int y = upward ? m_size - 1 - vert : vert;
                if (m_function[std::size_t(y * m_size + x)] || i >= codewords.size() * 8)
                    continue;
                set(x, y, (codewords[i >> 3] >> (7 - (i & 7))) & 1);
                ++i;
            }
        }
    }
}

void QrCode::applyMask(int mask)
{
    for (int y = 0; y < m_size; ++y)
        for (int x = 0; x < m_size; ++x)
            if (!m_function[std::size_t(y * m_size + x)] && maskBit(mask, x, y))
                set(x, y, !dark(x, y));
}

// Penalización de la norma: rachas, bloques 2×2, falsos patrones de posición y
// equilibrio entre claros y oscuros.
int QrCode::penalty() const
{
    int result = 0;
    int darkCount = 0;
    for (int axis = 0; axis < 2; ++axis) {
        for (int a = 0; a < m_size; ++a) {
            int run = 0;
            bool color = false;
            int history = 0;
            for (int b = 0; b < m_size; ++b) {
                const bool d = axis == 0 ? dark(b, a) : dark(a, b);
                if (b > 0 && d == color) {
                    ++run;
                } else {
                    color = d;
                    run = 1;
                }
                if (run == 5)
                    result += 3;
                else if (run > 5)
                    ++result;
                history = ((history << 1) & 0x7FF) | (d ? 1 : 0);
                if (b >= 10 && (history == 0x05D || history == 0x5D0))
                    result += 40;
            }
        }
    }
    for (int y = 0; y < m_size; ++y) {
        for (int x = 0; x < m_size; ++x) {
            const bool d = dark(x, y);
            darkCount += d ? 1 : 0;
            if (x + 1 < m_size && y + 1 < m_size && d == dark(x + 1, y) && d == dark(x, y + 1) && d == dark(x + 1, y + 1))
                result += 3;
        }
    }
    const int total = m_size * m_size;
    return result + 10 * (std::abs(darkCount * 20 - total * 10) / total);
}
