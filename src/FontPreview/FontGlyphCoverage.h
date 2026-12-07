/************************************************************************
**
**  This file is part of Sigil.
**
*************************************************************************/

#pragma once
#ifndef FONTGLYPHCOVERAGE_H
#define FONTGLYPHCOVERAGE_H

#include <QByteArray>
#include <QList>
#include <QRawFont>
#include <QString>

struct GlyphCoverageResult {
    int supported = 0;
    int total = 0;
    QList<uint> missing;
};

GlyphCoverageResult AnalyzeGlyphCoverage(const QRawFont &font, const QString &text);

// A cmap hit whose glyph has no outline still "supports" the character.
// Those blanks are what make a title font look like scattered text.
bool GlyphHasInk(const QRawFont &font, uint codepoint);

// Prefer the Unicode name table over a broken Mac Roman family name,
// and read from raw font bytes when available to avoid Qt 5 Windows GDI
// synthetic random family names.
QString PreferredFontFamilyName(const QRawFont &font);
QString PreferredFontFamilyName(const QByteArray &fontBytes);
QString PreferredFontFamilyName(const QByteArray &fontBytes, const QRawFont &fallbackFont);

// Glyph count from the font's maxp table. -1 when the file has no readable count.
int CountFontGlyphs(const QByteArray &fontBytes);
int CountFontGlyphs(const QString &path);

#endif
