/************************************************************************
**
**  This file is part of Sigil.
**
*************************************************************************/

#include "FontPreview/FontGlyphCoverage.h"

#include <QtEndian>
#include <QFile>
#include <QSet>

namespace {

bool IsIgnoredCodepoint(uint codepoint)
{
    if (codepoint <= 0xFFFF && QChar(static_cast<ushort>(codepoint)).isSpace()) {
        return true;
    }
    return false;
}

QString DecodeName(quint16 platform, quint16 encoding, const QByteArray &raw)
{
    if (platform == 0 || (platform == 3 && (encoding == 0 || encoding == 1 || encoding == 10))) {
        QString value;
        value.reserve(raw.size() / 2);
        for (int i = 0; i + 1 < raw.size(); i += 2) {
            const auto *p = reinterpret_cast<const uchar *>(raw.constData() + i);
            const ushort ch = qFromBigEndian<quint16>(p);
            if (ch != 0) {
                value.append(QChar(ch));
            }
        }
        return value;
    }
    if (platform == 1 && encoding == 0) {
        return QString::fromLatin1(raw);
    }
    return QString();
}

int Big16(const QByteArray &data, int offset)
{
    if (offset < 0 || offset + 2 > data.size()) {
        return -1;
    }
    return qFromBigEndian<quint16>(reinterpret_cast<const uchar *>(data.constData() + offset));
}

quint32 Big32(const QByteArray &data, int offset)
{
    if (offset < 0 || offset + 4 > data.size()) {
        return 0;
    }
    return qFromBigEndian<quint32>(reinterpret_cast<const uchar *>(data.constData() + offset));
}

QByteArray ExtractFontTable(const QByteArray &fontBytes, quint32 tag)
{
    if (fontBytes.size() < 12) {
        return QByteArray();
    }
    if (fontBytes.startsWith("wOF2")) {
        return QByteArray();
    }
    if (fontBytes.startsWith("wOFF")) {
        if (fontBytes.size() < 44) {
            return QByteArray();
        }
        const int tableCount = Big16(fontBytes, 12);
        if (tableCount <= 0) {
            return QByteArray();
        }
        for (int i = 0; i < tableCount; ++i) {
            const int record = 44 + i * 20;
            if (record + 20 > fontBytes.size()) {
                break;
            }
            if (Big32(fontBytes, record) != tag) {
                continue;
            }
            const quint32 offset = Big32(fontBytes, record + 4);
            const quint32 compLength = Big32(fontBytes, record + 8);
            const quint32 origLength = Big32(fontBytes, record + 12);
            if (offset > quint32(fontBytes.size())
                || compLength > quint32(fontBytes.size()) - offset
                || origLength == 0 || origLength > 32u * 1024u * 1024u) {
                return QByteArray();
            }
            const QByteArray raw = fontBytes.mid(int(offset), int(compLength));
            if (compLength == origLength) {
                return raw;
            }
            if (compLength < origLength) {
                QByteArray withHeader;
                withHeader.resize(4 + raw.size());
                qToBigEndian<quint32>(origLength, reinterpret_cast<uchar *>(withHeader.data()));
                withHeader.replace(4, raw.size(), raw);
                return qUncompress(withHeader);
            }
            return QByteArray();
        }
        return QByteArray();
    }

    int start = 0;
    if (fontBytes.startsWith("ttcf")) {
        if (Big32(fontBytes, 8) < 1) {
            return QByteArray();
        }
        const quint32 firstFont = Big32(fontBytes, 12);
        if (firstFont >= quint32(fontBytes.size())) {
            return QByteArray();
        }
        start = int(firstFont);
    }
    const int tableCount = Big16(fontBytes, start + 4);
    if (tableCount <= 0) {
        return QByteArray();
    }
    for (int i = 0; i < tableCount; ++i) {
        const int record = start + 12 + i * 16;
        if (record + 16 > fontBytes.size()) {
            break;
        }
        if (Big32(fontBytes, record) != tag) {
            continue;
        }
        const quint32 offset = Big32(fontBytes, record + 8);
        const quint32 length = Big32(fontBytes, record + 12);
        if (offset >= quint32(fontBytes.size())) {
            return QByteArray();
        }
        const quint32 available = quint32(fontBytes.size()) - offset;
        const quint32 sliceLen = (length == 0 || length > available) ? available : length;
        return fontBytes.mid(int(offset), int(sliceLen));
    }
    return QByteArray();
}

QString ParseNameTableFamily(const QByteArray &table)
{
    if (table.size() < 6) {
        return QString();
    }
    const quint16 count = qFromBigEndian<quint16>(reinterpret_cast<const uchar *>(table.constData() + 2));
    const quint16 storage = qFromBigEndian<quint16>(reinterpret_cast<const uchar *>(table.constData() + 4));
    QString unicodeTypographicEn;
    QString unicodeTypographic;
    QString unicodeFamilyEn;
    QString unicodeFamily;
    QString macTypographic;
    QString macFamily;
    for (quint16 i = 0; i < count; ++i) {
        const int record = 6 + i * 12;
        if (record + 12 > table.size()) {
            break;
        }
        const auto *p = reinterpret_cast<const uchar *>(table.constData() + record);
        const quint16 platform = qFromBigEndian<quint16>(p);
        const quint16 encoding = qFromBigEndian<quint16>(p + 2);
        const quint16 language = qFromBigEndian<quint16>(p + 4);
        const quint16 nameId = qFromBigEndian<quint16>(p + 6);
        const quint16 length = qFromBigEndian<quint16>(p + 8);
        const quint16 offset = qFromBigEndian<quint16>(p + 10);
        if (nameId != 1 && nameId != 16) {
            continue;
        }
        if (length == 0 || int(storage) + int(offset) + int(length) > table.size()) {
            continue;
        }
        const bool isUnicode = (platform == 0)
            || (platform == 3 && (encoding == 0 || encoding == 1 || encoding == 10));
        const bool isMacRoman = (platform == 1 && encoding == 0);
        if (!isUnicode && !isMacRoman) {
            continue;
        }
        if (isUnicode && length < 2) {
            continue;
        }
        const QString value = DecodeName(platform, encoding,
                                         table.mid(int(storage) + int(offset), int(length))).trimmed();
        if (value.isEmpty() || value.contains(QChar::ReplacementCharacter)) {
            continue;
        }
        if (isUnicode) {
            const bool isPreferredLang = (platform == 3 && language == 0x0409) || platform == 0;
            if (nameId == 16) {
                if (isPreferredLang && unicodeTypographicEn.isEmpty()) unicodeTypographicEn = value;
                if (unicodeTypographic.isEmpty()) unicodeTypographic = value;
            } else if (nameId == 1) {
                if (isPreferredLang && unicodeFamilyEn.isEmpty()) unicodeFamilyEn = value;
                if (unicodeFamily.isEmpty()) unicodeFamily = value;
            }
        } else if (isMacRoman) {
            if (nameId == 16 && macTypographic.isEmpty()) macTypographic = value;
            if (nameId == 1 && macFamily.isEmpty()) macFamily = value;
        }
    }
    if (!unicodeTypographicEn.isEmpty()) return unicodeTypographicEn;
    if (!unicodeTypographic.isEmpty()) return unicodeTypographic;
    if (!unicodeFamilyEn.isEmpty()) return unicodeFamilyEn;
    if (!unicodeFamily.isEmpty()) return unicodeFamily;
    if (!macTypographic.isEmpty()) return macTypographic;
    if (!macFamily.isEmpty()) return macFamily;
    return QString();
}

}

bool GlyphHasInk(const QRawFont &font, uint codepoint)
{
    if (!font.isValid() || !font.supportsCharacter(codepoint)) {
        return false;
    }
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    const char32_t character = codepoint;
#else
    const uint character = codepoint;
#endif
    const auto glyphs = font.glyphIndexesForString(QString::fromUcs4(&character, 1));
    if (glyphs.isEmpty() || glyphs.first() == 0) {
        return false;
    }
    const QRectF bounds = font.boundingRect(glyphs.first());
    return bounds.width() > 0.0 && bounds.height() > 0.0;
}

QString PreferredFontFamilyName(const QByteArray &fontBytes)
{
    const QByteArray table = ExtractFontTable(fontBytes, 0x6e616d65u);
    return ParseNameTableFamily(table);
}

QString PreferredFontFamilyName(const QRawFont &font)
{
    const QString parsed = ParseNameTableFamily(font.fontTable("name"));
    if (!parsed.isEmpty()) {
        return parsed;
    }
    return font.familyName();
}

QString PreferredFontFamilyName(const QByteArray &fontBytes, const QRawFont &fallbackFont)
{
    const QString fromFile = PreferredFontFamilyName(fontBytes);
    if (!fromFile.isEmpty()) {
        return fromFile;
    }
    return PreferredFontFamilyName(fallbackFont);
}

GlyphCoverageResult AnalyzeGlyphCoverage(const QRawFont &font, const QString &text)
{
    GlyphCoverageResult result;
    QSet<uint> seen;
    for (int i = 0; i < text.size();) {
        uint codepoint = text.at(i).unicode();
        if (text.at(i).isHighSurrogate() && i + 1 < text.size() && text.at(i + 1).isLowSurrogate()) {
            codepoint = QChar::surrogateToUcs4(text.at(i), text.at(i + 1));
            i += 2;
        } else {
            ++i;
        }
        if (IsIgnoredCodepoint(codepoint) || seen.contains(codepoint)) {
            continue;
        }
        seen.insert(codepoint);
        ++result.total;
        if (GlyphHasInk(font, codepoint)) {
            ++result.supported;
        } else {
            result.missing.append(codepoint);
        }
    }
    return result;
}

int CountFontGlyphs(const QByteArray &fontBytes)
{
    const QByteArray maxp = ExtractFontTable(fontBytes, 0x6d617870u);
    return Big16(maxp, 4);
}

int CountFontGlyphs(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return -1;
    }
    return CountFontGlyphs(file.readAll());
}
