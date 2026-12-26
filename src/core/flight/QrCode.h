#ifndef BUHO_CORE_FLIGHT_QRCODE_H
#define BUHO_CORE_FLIGHT_QRCODE_H

#include <QByteArray>

#include <vector>

// Código QR (ISO/IEC 18004) para llevar la última posición o la dirección de la
// vista móvil al teléfono sin escribirla. Implementación mínima propia para no
// añadir una dependencia: modo byte, corrección M (15 %) y versiones 1 a 10
// (hasta 213 bytes).
class QrCode {
public:
    // Código vacío (size() == 0) si el texto no cabe.
    static QrCode encode(const QByteArray& text);

    int size() const { return m_size; }
    bool dark(int x, int y) const { return m_modules[std::size_t(y * m_size + x)] == 1; }
    int version() const { return m_size ? (m_size - 17) / 4 : 0; }
    int mask() const { return m_mask; }

private:
    void set(int x, int y, bool dark) { m_modules[std::size_t(y * m_size + x)] = dark ? 1 : 0; }
    void setFunction(int x, int y, bool dark);
    void drawFunctionPatterns(int version);
    void drawFormat(int mask);
    void drawData(const std::vector<unsigned char>& codewords);
    void applyMask(int mask);
    int penalty() const;

    int m_size = 0;
    int m_mask = 0;
    std::vector<signed char> m_modules;
    std::vector<signed char> m_function;
};

#endif // BUHO_CORE_FLIGHT_QRCODE_H
